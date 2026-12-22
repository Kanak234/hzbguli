// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGCityBuilderCommandlet.h"
#include "HazaribaghGaliz.h"
#include "HGVoxelTypes.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "IAssetTools.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "LidarPointCloud.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionFrac.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialParameterCollection.h"
#include "MeshAttributes.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PhysicsAssetUtils.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BoxElem.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"
#include "WorldPartition/WorldPartition.h"
#endif

UHGCityBuilderCommandlet::UHGCityBuilderCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

#if WITH_EDITOR
namespace HGCityBuilderImpl
{
	/**
	 * Helper building a crisp unit cube MeshDescription with explicit 0..1 upright UVs per face
	 * so every 16x16 nearest-neighbor voxel texture stays right-side-up on all 4 walls.
	 */
	struct FVoxelCubeMeshHelper
	{
		FMeshDescription Desc;
		FStaticMeshAttributes Attrs;
		FPolygonGroupID PolyGroup;
		TVertexAttributesRef<FVector3f> VertexPositions;
		TVertexInstanceAttributesRef<FVector3f> Normals;
		TVertexInstanceAttributesRef<FVector2f> UVs;

		FVoxelCubeMeshHelper()
			: Attrs(Desc)
		{
			Attrs.Register();
			PolyGroup = Desc.CreatePolygonGroup();
			VertexPositions = Attrs.GetVertexPositions();
			Normals = Attrs.GetVertexInstanceNormals();
			UVs = Attrs.GetVertexInstanceUVs();
			UVs.SetNumChannels(1);
		}

		// Adds one face where P0=bottom-left, P1=bottom-right, P2=top-right, P3=top-left
		void AddFace(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FVector& Nrm)
		{
			const FVertexID V0 = Desc.CreateVertex(); VertexPositions[V0] = FVector3f(P0);
			const FVertexID V1 = Desc.CreateVertex(); VertexPositions[V1] = FVector3f(P1);
			const FVertexID V2 = Desc.CreateVertex(); VertexPositions[V2] = FVector3f(P2);
			const FVertexID V3 = Desc.CreateVertex(); VertexPositions[V3] = FVector3f(P3);

			auto MakeVI = [&](FVertexID V, float U, float VCoord)
			{
				const FVertexInstanceID VI = Desc.CreateVertexInstance(V);
				Normals[VI] = FVector3f(Nrm);
				UVs.Set(VI, 0, FVector2f(U, VCoord));
				return VI;
			};

			// Map P0..P3 upright in UE's V-down texture space (top=0, bottom=1)
			const FVertexInstanceID I0 = MakeVI(V0, 0.0f, 1.0f);
			const FVertexInstanceID I1 = MakeVI(V1, 1.0f, 1.0f);
			const FVertexInstanceID I2 = MakeVI(V2, 1.0f, 0.0f);
			const FVertexInstanceID I3 = MakeVI(V3, 0.0f, 0.0f);

			// CW winding in UE left-handed coordinates points outward along Nrm
			Desc.CreateTriangle(PolyGroup, { I0, I2, I1 });
			Desc.CreateTriangle(PolyGroup, { I0, I3, I2 });
		}

		void BuildUnitVoxelCube(float HalfExtent)
		{
			const float H = HalfExtent;
			// +Z Top, -Z Bottom
			AddFace(FVector(-H, -H,  H), FVector( H, -H,  H), FVector( H,  H,  H), FVector(-H,  H,  H), FVector::UpVector);
			AddFace(FVector(-H,  H, -H), FVector( H,  H, -H), FVector( H, -H, -H), FVector(-H, -H, -H), FVector::DownVector);
			// +X Front, -X Back, +Y Right, -Y Left (all wall faces upright)
			AddFace(FVector( H, -H, -H), FVector( H,  H, -H), FVector( H,  H,  H), FVector( H, -H,  H), FVector::ForwardVector);
			AddFace(FVector(-H,  H, -H), FVector(-H, -H, -H), FVector(-H, -H,  H), FVector(-H,  H,  H), FVector::BackwardVector);
			AddFace(FVector( H,  H, -H), FVector(-H,  H, -H), FVector(-H,  H,  H), FVector( H,  H,  H), FVector::RightVector);
			AddFace(FVector(-H, -H, -H), FVector( H, -H, -H), FVector( H, -H,  H), FVector(-H, -H,  H), FVector::LeftVector);
		}
	};

	static bool SavePackageToDisk(UPackage* Pkg, UObject* Asset)
	{
		if (!Pkg || !Asset) return false;
		Pkg->FullyLoad();
		Pkg->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(Asset);
		const FString Filename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Pkg, Asset, *Filename, Args);
	}

	/**
	 * Decodes a 16x16 PNG on disk and saves it as an uncompressed nearest-neighbor UTexture2D
	 * (no mipmaps, no DXT compression blur) so voxel surfaces look crisp pixel-by-pixel.
	 */
	static UTexture2D* CreatePixelTextureFromPng(const FString& PackagePath, const FString& AssetName, const FString& PngFilePath, bool bWrapUV = false)
	{
		TArray<uint8> PngBytes;
		if (!FFileHelper::LoadFileToArray(PngBytes, *PngFilePath))
		{
			UE_LOG(LogHG, Error, TEXT("Missing voxel PNG: %s"), *PngFilePath);
			return nullptr;
		}

		IImageWrapperModule& ImgMod = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TSharedPtr<IImageWrapper> Wrapper = ImgMod.CreateImageWrapper(EImageFormat::PNG);
		if (!Wrapper.IsValid() || !Wrapper->SetCompressed(PngBytes.GetData(), PngBytes.Num()))
		{
			UE_LOG(LogHG, Error, TEXT("Failed to parse PNG: %s"), *PngFilePath);
			return nullptr;
		}

		TArray<uint8> RawBGRA;
		if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, RawBGRA))
		{
			UE_LOG(LogHG, Error, TEXT("Failed to extract BGRA from PNG: %s"), *PngFilePath);
			return nullptr;
		}

		const FString PkgName = PackagePath / AssetName;
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UTexture2D* Tex = FindObject<UTexture2D>(Pkg, *AssetName);
		if (!Tex)
		{
			Tex = NewObject<UTexture2D>(Pkg, *AssetName, RF_Public | RF_Standalone);
		}

		Tex->Source.Init(Wrapper->GetWidth(), Wrapper->GetHeight(), 1, 1, TSF_BGRA8, RawBGRA.GetData());
		Tex->SRGB = true;
		// Step 3 anti-flicker: generate mipmaps (TMGS_SimpleAverage) to stop distant building/ground shimmering
		// while keeping crisp TF_Nearest voxel blocks up close.
		Tex->Filter = TF_Nearest;
		Tex->MipGenSettings = TMGS_SimpleAverage;
		Tex->CompressionNone = true;
		Tex->CompressionSettings = TC_Default;
		Tex->NeverStream = true;
		Tex->AddressX = bWrapUV ? TA_Wrap : TA_Clamp;
		Tex->AddressY = bWrapUV ? TA_Wrap : TA_Clamp;
		Tex->UpdateResource();
		Tex->PostEditChange();

		SavePackageToDisk(Pkg, Tex);
		return Tex;
	}

	/**
	 * Creates or updates /Game/City/Voxel/MPC_VoxelWorld holding the shared NightGlow scalar (0..1)
	 * driven by UHGEnvironmentSubsystem to illuminate windows, streetlamps, and shop signs at night.
	 */
	static UMaterialParameterCollection* CreateOrUpdateVoxelMPC(const FString& PackagePath, FGuid& OutNightGlowGuid)
	{
		const FString AssetName = TEXT("MPC_VoxelWorld");
		const FString PkgName = PackagePath / AssetName;
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UMaterialParameterCollection* MPC = FindObject<UMaterialParameterCollection>(Pkg, *AssetName);
		if (!MPC)
		{
			MPC = NewObject<UMaterialParameterCollection>(Pkg, *AssetName, RF_Public | RF_Standalone);
		}
		MPC->ScalarParameters.Reset();
		FCollectionScalarParameter NightParam;
		NightParam.ParameterName = TEXT("NightGlow");
		NightParam.DefaultValue = 0.0f;
		NightParam.Id = FGuid::NewGuid();
		MPC->ScalarParameters.Add(NightParam);
		OutNightGlowGuid = NightParam.Id;

		MPC->PostEditChange();
		SavePackageToDisk(Pkg, MPC);
		return MPC;
	}

	/**
	 * Creates an HISM-ready voxel PBR material driven by a crisp 16x16 texture,
	 * optionally wired to MPC NightGlow emissive output for dusk/night illumination.
	 */
	static UMaterial* CreateVoxelBlockMaterial(const FString& PackagePath, const FString& AssetName, UTexture2D* Tex,
		float Roughness, UMaterialParameterCollection* MPC, const FGuid& NightGlowGuid,
		const FLinearColor& NightEmitTint, float NightEmitStrength, float DayAmbientLift = 0.0f)
	{
		const FString PkgName = PackagePath / AssetName;
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UMaterial* Mat = FindObject<UMaterial>(Pkg, *AssetName);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, *AssetName, RF_Public | RF_Standalone);
		}
		Mat->GetExpressionCollection().Empty();

		UMaterialExpressionTextureSample* TexExpr = NewObject<UMaterialExpressionTextureSample>(Mat);
		TexExpr->Texture = Tex;
		TexExpr->SamplerType = SAMPLERTYPE_Color;
		Mat->GetExpressionCollection().AddExpression(TexExpr);
		Mat->GetEditorOnlyData()->BaseColor.Expression = TexExpr;

		UMaterialExpressionConstant* RoughExpr = NewObject<UMaterialExpressionConstant>(Mat);
		RoughExpr->R = Roughness;
		Mat->GetExpressionCollection().AddExpression(RoughExpr);
		Mat->GetEditorOnlyData()->Roughness.Expression = RoughExpr;

		UMaterialExpressionCollectionParameter* NightExpr = nullptr;
		if (MPC && (NightEmitStrength > 0.0f || DayAmbientLift > 0.0f))
		{
			NightExpr = NewObject<UMaterialExpressionCollectionParameter>(Mat);
			NightExpr->Collection = MPC;
			NightExpr->ParameterName = TEXT("NightGlow");
			NightExpr->ParameterId = NightGlowGuid;
			Mat->GetExpressionCollection().AddExpression(NightExpr);
		}

		UMaterialExpression* NightEmitExpr = nullptr;
		if (NightEmitStrength > 0.0f && NightExpr)
		{
			UMaterialExpressionConstant3Vector* TintExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			TintExpr->Constant = NightEmitTint * NightEmitStrength;
			Mat->GetExpressionCollection().AddExpression(TintExpr);

			UMaterialExpressionMultiply* MulNight = NewObject<UMaterialExpressionMultiply>(Mat);
			MulNight->A.Expression = TintExpr;
			MulNight->B.Expression = NightExpr;
			Mat->GetExpressionCollection().AddExpression(MulNight);
			NightEmitExpr = MulNight;
		}

		UMaterialExpression* AmbientExpr = nullptr;
		if (DayAmbientLift > 0.0f && NightExpr)
		{
			// Subtle sky-bounce indirect fill so shaded building walls always show crisp colour & texture
			UMaterialExpressionLinearInterpolate* AmbientScaleLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
			AmbientScaleLerp->ConstA = DayAmbientLift;
			AmbientScaleLerp->ConstB = 0.025f;
			AmbientScaleLerp->Alpha.Expression = NightExpr;
			Mat->GetExpressionCollection().AddExpression(AmbientScaleLerp);

			UMaterialExpressionMultiply* MulAmbient = NewObject<UMaterialExpressionMultiply>(Mat);
			MulAmbient->A.Expression = TexExpr;
			MulAmbient->B.Expression = AmbientScaleLerp;
			Mat->GetExpressionCollection().AddExpression(MulAmbient);
			AmbientExpr = MulAmbient;
		}

		if (NightEmitExpr && AmbientExpr)
		{
			UMaterialExpressionAdd* SumEmit = NewObject<UMaterialExpressionAdd>(Mat);
			SumEmit->A.Expression = AmbientExpr;
			SumEmit->B.Expression = NightEmitExpr;
			Mat->GetExpressionCollection().AddExpression(SumEmit);
			Mat->GetEditorOnlyData()->EmissiveColor.Expression = SumEmit;
		}
		else if (NightEmitExpr)
		{
			Mat->GetEditorOnlyData()->EmissiveColor.Expression = NightEmitExpr;
		}
		else if (AmbientExpr)
		{
			Mat->GetEditorOnlyData()->EmissiveColor.Expression = AmbientExpr;
		}

		// Essential for HISM rendering in packaged Shipping builds
		Mat->bUsedWithInstancedStaticMeshes = true;
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SavePackageToDisk(Pkg, Mat);
		return Mat;
	}

	/**
	 * Creates a Far-LOD architectural wall material keeping the building's true brick/plaster texture
	 * while projecting a repeating 2.5m x 3.0m pixel window grid on vertical walls (and glowing at night).
	 */
	static UMaterial* CreateVoxelMacroWallMaterial(const FString& PackagePath, const FString& AssetName,
		UTexture2D* WallTex, UTexture2D* WindowMaskTex, float Roughness,
		UMaterialParameterCollection* MPC, const FGuid& NightGlowGuid)
	{
		const FString PkgName = PackagePath / AssetName;
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UMaterial* Mat = FindObject<UMaterial>(Pkg, *AssetName);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, *AssetName, RF_Public | RF_Standalone);
		}
		Mat->GetExpressionCollection().Empty();

		UMaterialExpressionTextureSample* WallExpr = NewObject<UMaterialExpressionTextureSample>(Mat);
		WallExpr->Texture = WallTex;
		WallExpr->SamplerType = SAMPLERTYPE_Color;
		Mat->GetExpressionCollection().AddExpression(WallExpr);

		UMaterialExpressionWorldPosition* WP = NewObject<UMaterialExpressionWorldPosition>(Mat);
		Mat->GetExpressionCollection().AddExpression(WP);

		UMaterialExpressionComponentMask* MaskX = NewObject<UMaterialExpressionComponentMask>(Mat);
		MaskX->R = 1; MaskX->G = 0; MaskX->B = 0; MaskX->A = 0;
		MaskX->Input.Expression = WP;
		Mat->GetExpressionCollection().AddExpression(MaskX);

		UMaterialExpressionComponentMask* MaskY = NewObject<UMaterialExpressionComponentMask>(Mat);
		MaskY->R = 0; MaskY->G = 1; MaskY->B = 0; MaskY->A = 0;
		MaskY->Input.Expression = WP;
		Mat->GetExpressionCollection().AddExpression(MaskY);

		UMaterialExpressionAdd* SumXY = NewObject<UMaterialExpressionAdd>(Mat);
		SumXY->A.Expression = MaskX;
		SumXY->B.Expression = MaskY;
		Mat->GetExpressionCollection().AddExpression(SumXY);

		UMaterialExpressionConstant* ScaleU = NewObject<UMaterialExpressionConstant>(Mat);
		ScaleU->R = 0.004f; // 1 tile per 2.5m horizontal wall span
		Mat->GetExpressionCollection().AddExpression(ScaleU);

		UMaterialExpressionMultiply* WinU = NewObject<UMaterialExpressionMultiply>(Mat);
		WinU->A.Expression = SumXY;
		WinU->B.Expression = ScaleU;
		Mat->GetExpressionCollection().AddExpression(WinU);

		UMaterialExpressionComponentMask* MaskZ = NewObject<UMaterialExpressionComponentMask>(Mat);
		MaskZ->R = 0; MaskZ->G = 0; MaskZ->B = 1; MaskZ->A = 0;
		MaskZ->Input.Expression = WP;
		Mat->GetExpressionCollection().AddExpression(MaskZ);

		UMaterialExpressionConstant* ScaleV = NewObject<UMaterialExpressionConstant>(Mat);
		ScaleV->R = -0.0033333f; // 1 floor per 3.0m vertical height
		Mat->GetExpressionCollection().AddExpression(ScaleV);

		UMaterialExpressionMultiply* WinV = NewObject<UMaterialExpressionMultiply>(Mat);
		WinV->A.Expression = MaskZ;
		WinV->B.Expression = ScaleV;
		Mat->GetExpressionCollection().AddExpression(WinV);

		UMaterialExpressionAppendVector* AppendUV = NewObject<UMaterialExpressionAppendVector>(Mat);
		AppendUV->A.Expression = WinU;
		AppendUV->B.Expression = WinV;
		Mat->GetExpressionCollection().AddExpression(AppendUV);

		UMaterialExpressionFrac* FracUV = NewObject<UMaterialExpressionFrac>(Mat);
		FracUV->Input.Expression = AppendUV;
		Mat->GetExpressionCollection().AddExpression(FracUV);

		UMaterialExpressionTextureSample* MaskExpr = NewObject<UMaterialExpressionTextureSample>(Mat);
		MaskExpr->Texture = WindowMaskTex;
		MaskExpr->SamplerType = SAMPLERTYPE_Color;
		MaskExpr->Coordinates.Expression = FracUV;
		Mat->GetExpressionCollection().AddExpression(MaskExpr);

		// Suppress windows on flat roof tops (vertical faces only: |Normal.Z| ~ 0)
		UMaterialExpressionVertexNormalWS* VNorm = NewObject<UMaterialExpressionVertexNormalWS>(Mat);
		Mat->GetExpressionCollection().AddExpression(VNorm);

		UMaterialExpressionComponentMask* NormZ = NewObject<UMaterialExpressionComponentMask>(Mat);
		NormZ->R = 0; NormZ->G = 0; NormZ->B = 1; NormZ->A = 0;
		NormZ->Input.Expression = VNorm;
		Mat->GetExpressionCollection().AddExpression(NormZ);

		UMaterialExpressionAbs* AbsNormZ = NewObject<UMaterialExpressionAbs>(Mat);
		AbsNormZ->Input.Expression = NormZ;
		Mat->GetExpressionCollection().AddExpression(AbsNormZ);

		UMaterialExpressionLinearInterpolate* VerticalWallMask = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
		VerticalWallMask->ConstA = 1.0f;
		VerticalWallMask->ConstB = 0.0f;
		VerticalWallMask->Alpha.Expression = AbsNormZ;
		Mat->GetExpressionCollection().AddExpression(VerticalWallMask);

		UMaterialExpressionMultiply* FinalWinAlpha = NewObject<UMaterialExpressionMultiply>(Mat);
		FinalWinAlpha->A.Expression = MaskExpr;
		FinalWinAlpha->A.OutputIndex = 4; // Texture Alpha channel
		FinalWinAlpha->B.Expression = VerticalWallMask;
		Mat->GetExpressionCollection().AddExpression(FinalWinAlpha);

		UMaterialExpressionLinearInterpolate* BaseLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
		BaseLerp->A.Expression = WallExpr;
		BaseLerp->B.Expression = MaskExpr;
		BaseLerp->Alpha.Expression = FinalWinAlpha;
		Mat->GetExpressionCollection().AddExpression(BaseLerp);
		Mat->GetEditorOnlyData()->BaseColor.Expression = BaseLerp;

		UMaterialExpressionConstant* RoughExpr = NewObject<UMaterialExpressionConstant>(Mat);
		RoughExpr->R = Roughness;
		Mat->GetExpressionCollection().AddExpression(RoughExpr);
		Mat->GetEditorOnlyData()->Roughness.Expression = RoughExpr;

		if (MPC)
		{
			UMaterialExpressionCollectionParameter* NightExpr = NewObject<UMaterialExpressionCollectionParameter>(Mat);
			NightExpr->Collection = MPC;
			NightExpr->ParameterName = TEXT("NightGlow");
			NightExpr->ParameterId = NightGlowGuid;
			Mat->GetExpressionCollection().AddExpression(NightExpr);

			UMaterialExpressionLinearInterpolate* AmbientScaleLerp = NewObject<UMaterialExpressionLinearInterpolate>(Mat);
			AmbientScaleLerp->ConstA = 1.65f;
			AmbientScaleLerp->ConstB = 0.03f;
			AmbientScaleLerp->Alpha.Expression = NightExpr;
			Mat->GetExpressionCollection().AddExpression(AmbientScaleLerp);

			UMaterialExpressionMultiply* MulAmbient = NewObject<UMaterialExpressionMultiply>(Mat);
			MulAmbient->A.Expression = BaseLerp;
			MulAmbient->B.Expression = AmbientScaleLerp;
			Mat->GetExpressionCollection().AddExpression(MulAmbient);

			UMaterialExpressionConstant3Vector* WinGlowTint = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			WinGlowTint->Constant = FLinearColor(1.0f, 0.78f, 0.34f) * 6.5f;
			Mat->GetExpressionCollection().AddExpression(WinGlowTint);

			UMaterialExpressionMultiply* WinGlowNight = NewObject<UMaterialExpressionMultiply>(Mat);
			WinGlowNight->A.Expression = WinGlowTint;
			WinGlowNight->B.Expression = NightExpr;
			Mat->GetExpressionCollection().AddExpression(WinGlowNight);

			UMaterialExpressionMultiply* WinGlowMasked = NewObject<UMaterialExpressionMultiply>(Mat);
			WinGlowMasked->A.Expression = WinGlowNight;
			WinGlowMasked->B.Expression = FinalWinAlpha;
			Mat->GetExpressionCollection().AddExpression(WinGlowMasked);

			UMaterialExpressionAdd* SumEmit = NewObject<UMaterialExpressionAdd>(Mat);
			SumEmit->A.Expression = MulAmbient;
			SumEmit->B.Expression = WinGlowMasked;
			Mat->GetExpressionCollection().AddExpression(SumEmit);
			Mat->GetEditorOnlyData()->EmissiveColor.Expression = SumEmit;
		}

		Mat->bUsedWithInstancedStaticMeshes = true;
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SavePackageToDisk(Pkg, Mat);
		return Mat;
	}

	static UMaterial* CreateSimpleColorMaterial(const FString& PackagePath, const FString& AssetName, const FLinearColor& Color, float Roughness, float EmitStrength = 0.0f, bool bTintableParam = false, bool bUnlit = false, bool bTwoSided = false)
	{
		const FString PkgName = PackagePath / AssetName;
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UMaterial* Mat = FindObject<UMaterial>(Pkg, *AssetName);
		if (!Mat)
		{
			Mat = NewObject<UMaterial>(Pkg, *AssetName, RF_Public | RF_Standalone);
		}
		Mat->GetExpressionCollection().Empty();

		if (bUnlit)
		{
			Mat->SetShadingModel(MSM_Unlit);
			UMaterialExpressionConstant3Vector* EmitExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			EmitExpr->Constant = Color * FMath::Max(EmitStrength, 1.0f);
			Mat->GetExpressionCollection().AddExpression(EmitExpr);
			Mat->GetEditorOnlyData()->EmissiveColor.Expression = EmitExpr;
		}
		else
		{
			if (bTintableParam)
			{
				UMaterialExpressionVectorParameter* ParamExpr = NewObject<UMaterialExpressionVectorParameter>(Mat);
				ParamExpr->ParameterName = TEXT("BlockTint");
				ParamExpr->DefaultValue = Color;
				Mat->GetExpressionCollection().AddExpression(ParamExpr);
				Mat->GetEditorOnlyData()->BaseColor.Expression = ParamExpr;
			}
			else
			{
				UMaterialExpressionConstant3Vector* ColExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
				ColExpr->Constant = Color;
				Mat->GetExpressionCollection().AddExpression(ColExpr);
				Mat->GetEditorOnlyData()->BaseColor.Expression = ColExpr;
			}

			UMaterialExpressionConstant* RoughExpr = NewObject<UMaterialExpressionConstant>(Mat);
			RoughExpr->R = Roughness;
			Mat->GetExpressionCollection().AddExpression(RoughExpr);
			Mat->GetEditorOnlyData()->Roughness.Expression = RoughExpr;

			if (EmitStrength > 0.0f)
			{
				UMaterialExpressionConstant3Vector* EmitExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
				EmitExpr->Constant = Color * EmitStrength;
				Mat->GetExpressionCollection().AddExpression(EmitExpr);
				Mat->GetEditorOnlyData()->EmissiveColor.Expression = EmitExpr;
			}
		}

		Mat->TwoSided = bTwoSided;
		Mat->bUsedWithInstancedStaticMeshes = true;
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SavePackageToDisk(Pkg, Mat);
		return Mat;
	}
}
#endif

int32 UHGCityBuilderCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	UE_LOG(LogHG, Log, TEXT("=== HGCityBuilderCommandlet starting VOXEL asset build ==="));

	const FString VoxelTexRoot = TEXT("/Game/City/Voxel/Textures");
	const FString VoxelMatRoot = TEXT("/Game/City/Voxel/Materials");
	const FString VoxelMeshRoot = TEXT("/Game/City/Voxel");
	const FString SrcTexDir = FPaths::ProjectDir() / TEXT("Data/VoxelTextures");

	// 1. Create MaterialParameterCollection for NightGlow lighting across the whole voxel city
	FGuid NightGlowGuid;
	UMaterialParameterCollection* MPC = HGCityBuilderImpl::CreateOrUpdateVoxelMPC(VoxelMeshRoot, NightGlowGuid);

	UTexture2D* MacroWindowMaskTex = HGCityBuilderImpl::CreatePixelTextureFromPng(
		VoxelTexRoot, TEXT("T_Voxel_MacroWindowMask"), SrcTexDir / TEXT("T_Voxel_MacroWindowMask.png"), true);

	// 2. Import all 24 original 16x16 pixel-art textures & generate HISM-compatible PBR materials
	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		const EHGVoxelBlock Block = static_cast<EHGVoxelBlock>(i);
		const FString Suffix = HGVoxelInfo::GetBlockAssetSuffix(Block);
		const FString PngPath = SrcTexDir / FString::Printf(TEXT("T_Voxel_%s.png"), *Suffix);
		UTexture2D* Tex = HGCityBuilderImpl::CreatePixelTextureFromPng(VoxelTexRoot, FString::Printf(TEXT("T_Voxel_%s"), *Suffix), PngPath);
		if (!Tex) continue;

		float Roughness = 0.86f;
		FLinearColor NightTint = FLinearColor::Black;
		float NightStrength = 0.0f;
		float DayAmbientLift = 0.55f;

		if (Block == EHGVoxelBlock::Asphalt)
		{
			Roughness = 0.44f; // Subtle realistic sheen under streetlights & sunlit glints
		}
		else if (Block == EHGVoxelBlock::Water)
		{
			Roughness = 0.10f;
			DayAmbientLift = 0.20f;
		}
		else if (Block == EHGVoxelBlock::GlassWindow)
		{
			Roughness = 0.22f;
			NightTint = FLinearColor(1.0f, 0.78f, 0.34f); // Warm sunlit interior glow at night
			NightStrength = 12.0f;
		}
		else if (Block == EHGVoxelBlock::StreetlightLamp)
		{
			Roughness = 0.18f;
			NightTint = FLinearColor(1.0f, 0.88f, 0.46f); // Vivid sodium/amber streetlamp glow
			NightStrength = 28.0f;
		}
		else if (Block == EHGVoxelBlock::Signboard)
		{
			Roughness = 0.42f;
			NightTint = FLinearColor(0.98f, 0.72f, 0.28f); // Glowing bazaar shopfront signage
			NightStrength = 4.2f;
			DayAmbientLift = 1.85f;
		}
		else if (Block == EHGVoxelBlock::ShopShutter)
		{
			Roughness = 0.46f;
			DayAmbientLift = 1.85f;
		}
		else if (Block == EHGVoxelBlock::Brick ||
			(Block >= EHGVoxelBlock::PlasterCream && Block <= EHGVoxelBlock::PlasterWhite) ||
			Block == EHGVoxelBlock::RoofSlab || Block == EHGVoxelBlock::WoodDoor ||
			Block == EHGVoxelBlock::Concrete || Block == EHGVoxelBlock::FootpathStone ||
			Block == EHGVoxelBlock::TreeLog || Block == EHGVoxelBlock::AwningStriped)
		{
			DayAmbientLift = 1.85f;
		}

		HGCityBuilderImpl::CreateVoxelBlockMaterial(
			VoxelMatRoot,
			FString::Printf(TEXT("MV_%s"), *Suffix),
			Tex,
			Roughness,
			MPC,
			NightGlowGuid,
			NightTint,
			NightStrength,
			DayAmbientLift);

		const bool bMacroWall = (Block == EHGVoxelBlock::Brick ||
			(Block >= EHGVoxelBlock::PlasterCream && Block <= EHGVoxelBlock::PlasterWhite));
		if (bMacroWall && MacroWindowMaskTex)
		{
			HGCityBuilderImpl::CreateVoxelMacroWallMaterial(
				VoxelMatRoot,
				FString::Printf(TEXT("MV_Macro_%s"), *Suffix),
				Tex,
				MacroWindowMaskTex,
				Roughness,
				MPC,
				NightGlowGuid);
		}
	}

	// Bright white matte block material for blocky sky clouds + tintable character cube + unlit night sky moon/stars
	UMaterial* CloudMat = HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_VoxelCloud"), FLinearColor(0.96f, 0.98f, 1.0f), 0.95f, 0.32f, false);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_CharacterBlock"), FLinearColor(0.20f, 0.45f, 0.80f), 0.85f, 0.0f, true);

	// v1.1 "Hazaribagh 2172" neon set: UNLIT emissive so strips/signs glow (bloom) day & night without
	// costing any dynamic lights. Used by AHGCityLoader::AddNeonDetailsForSector() and the story beacon.
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_NeonCyan"),    FLinearColor(0.10f, 0.90f, 1.00f), 0.5f, 9.0f, false, true);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_NeonMagenta"), FLinearColor(1.00f, 0.12f, 0.75f), 0.5f, 9.0f, false, true);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_NeonAmber"),   FLinearColor(1.00f, 0.62f, 0.12f), 0.5f, 8.0f, false, true);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_NeonLime"),    FLinearColor(0.45f, 1.00f, 0.25f), 0.5f, 7.0f, false, true);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_NeonBeacon"),  FLinearColor(1.00f, 0.15f, 0.80f), 0.5f, 6.0f, false, true);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_NightSkyDome"), FLinearColor(0.65f, 1.15f, 3.60f), 1.0f, 1.0f, false, true, true);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_VoxelMoon"), FLinearColor(1.0f, 0.96f, 0.84f), 1.0f, 14.0f, false, true, false);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_VoxelStar"), FLinearColor(0.84f, 0.90f, 1.0f), 1.0f, 7.5f, false, true, false);

	// 3. Build 100x100x100 UU Voxel Unit Cube with upright per-face UVs & fast simple FKBoxElem collision
	{
		HGCityBuilderImpl::FVoxelCubeMeshHelper CubeHelper;
		CubeHelper.BuildUnitVoxelCube(50.0f);

		const FString MeshName = TEXT("SM_VoxelCube");
		const FString PkgName = VoxelMeshRoot / MeshName;
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UStaticMesh* Mesh = FindObject<UStaticMesh>(Pkg, *MeshName);
		if (!Mesh)
		{
			Mesh = NewObject<UStaticMesh>(Pkg, *MeshName, RF_Public | RF_Standalone);
		}
		Mesh->InitResources();
		Mesh->SetNumSourceModels(1);

		FMeshDescription* DstDesc = Mesh->CreateMeshDescription(0);
		*DstDesc = MoveTemp(CubeHelper.Desc);
		Mesh->CommitMeshDescription(0);

		Mesh->GetStaticMaterials().Reset();
		if (CloudMat)
		{
			FStaticMaterial SM(CloudMat);
			SM.MaterialSlotName = TEXT("VoxelMat");
			Mesh->GetStaticMaterials().Add(SM);
		}

		FMeshNaniteSettings NaniteCfg = Mesh->GetNaniteSettings();
		NaniteCfg.bEnabled = false;
		Mesh->SetNaniteSettings(NaniteCfg);

		Mesh->Build(false);
		Mesh->CreateBodySetup();
		if (UBodySetup* Body = Mesh->GetBodySetup())
		{
			Body->CollisionTraceFlag = CTF_UseDefault;
			Body->AggGeom.BoxElems.Reset();
			FKBoxElem Box(100.0f, 100.0f, 100.0f);
			Body->AggGeom.BoxElems.Add(Box);
			Body->InvalidatePhysicsData();
			Body->CreatePhysicsMeshes();
		}
		Mesh->PostEditChange();
		HGCityBuilderImpl::SavePackageToDisk(Pkg, Mesh);
		UE_LOG(LogHG, Log, TEXT("Saved SM_VoxelCube (100x100x100 UU simple box collision)"));
	}

	// 4. Import 5 newly regenerated blocky Voxel Chaos Vehicle glTFs into /Game/Vehicles/
	const TCHAR* VehNames[] = { TEXT("SK_AutoRickshaw"), TEXT("SK_Bike"), TEXT("SK_DamodarSUV"), TEXT("SK_PoliceCruiser"), TEXT("SK_JheelBus") };
	for (const TCHAR* VN : VehNames)
	{
		const FString FullPath = FPaths::ProjectDir() / TEXT("Data/Vehicles") / (FString(VN) + TEXT(".gltf"));
		if (!FPaths::FileExists(FullPath)) continue;

		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->bReplaceExisting = true;
		ImportData->DestinationPath = FString::Printf(TEXT("/Game/Vehicles/%s"), VN);
		ImportData->Filenames = { FullPath };
		TArray<UObject*> Imported = FAssetToolsModule::GetModule().Get().ImportAssetsAutomated(ImportData);

		for (UObject* Obj : Imported)
		{
			if (!Obj) continue;
			if (USkeletalMesh* Skel = Cast<USkeletalMesh>(Obj))
			{
				UPhysicsAsset* PhysAsset = Skel->GetPhysicsAsset();
				if (!PhysAsset)
				{
					const FString PhysName = FString(VN) + TEXT("_PhysicsAsset");
					const FString PhysPkgName = FString::Printf(TEXT("/Game/Vehicles/%s/%s"), VN, *PhysName);
					UPackage* PhysPkg = CreatePackage(*PhysPkgName);
					PhysAsset = NewObject<UPhysicsAsset>(PhysPkg, *PhysName, RF_Public | RF_Standalone);
					FPhysAssetCreateParams PhysParams;
					PhysParams.GeomType = EFG_Box;
					FText Err;
					FPhysicsAssetUtils::CreateFromSkeletalMesh(PhysAsset, Skel, PhysParams, Err);
					Skel->SetPhysicsAsset(PhysAsset);
				}

				// Clean PhysicsAsset: ONLY Chassis gets one flat-bottom FKBoxElem well above ground; Root & Wheel_* are kinematic/no-collision
				if (PhysAsset)
				{
					FVector BoxCenter(0.0f, 0.0f, 80.0f);
					FVector BoxSize(190.0f, 120.0f, 80.0f);
					const FString NameStr(VN);
					if (NameStr.Contains(TEXT("Bike")))
					{
						BoxCenter = FVector(0.0f, 0.0f, 75.0f);
						BoxSize = FVector(145.0f, 70.0f, 56.0f);
					}
					else if (NameStr.Contains(TEXT("SUV")) || NameStr.Contains(TEXT("Police")))
					{
						BoxCenter = FVector(0.0f, 0.0f, 96.0f);
						BoxSize = FVector(360.0f, 165.0f, 90.0f);
					}
					else if (NameStr.Contains(TEXT("Bus")))
					{
						BoxCenter = FVector(0.0f, 0.0f, 150.0f);
						BoxSize = FVector(760.0f, 210.0f, 160.0f);
					}

					// Remove Root bone from PhysicsAsset so Chassis is always Body 0 and simulated by Chaos Vehicle
					PhysAsset->SkeletalBodySetups.RemoveAll([](const USkeletalBodySetup* BS)
					{
						return !BS || BS->BoneName.ToString().Equals(TEXT("Root"), ESearchCase::IgnoreCase);
					});
					PhysAsset->ConstraintSetup.Empty();
					PhysAsset->CollisionDisableTable.Empty();
					PhysAsset->UpdateBodySetupIndexMap();
					PhysAsset->UpdateBoundsBodiesArray();

					const int32 NumBodies = PhysAsset->SkeletalBodySetups.Num();
					for (int32 a = 0; a < NumBodies; ++a)
					{
						if (USkeletalBodySetup* BS = PhysAsset->SkeletalBodySetups[a])
						{
							const FString BName = BS->BoneName.ToString();
							if (BName.StartsWith(TEXT("Wheel_")))
							{
								BS->PhysicsType = PhysType_Kinematic;
								BS->AggGeom.EmptyElements();
								BS->CollisionReponse = EBodyCollisionResponse::BodyCollision_Disabled;
							}
							else if (BName.Equals(TEXT("Chassis"), ESearchCase::IgnoreCase))
							{
								BS->PhysicsType = PhysType_Simulated;
								BS->CollisionReponse = EBodyCollisionResponse::BodyCollision_Enabled;
								BS->AggGeom.EmptyElements();
								FKBoxElem ChassisBox(BoxSize.X, BoxSize.Y, BoxSize.Z);
								ChassisBox.Center = BoxCenter;
								BS->AggGeom.BoxElems.Add(ChassisBox);
							}
						}
						for (int32 b = a + 1; b < NumBodies; ++b)
						{
							PhysAsset->DisableCollision(a, b);
						}
					}
					PhysAsset->UpdateBodySetupIndexMap();
					PhysAsset->UpdateBoundsBodiesArray();
					PhysAsset->PostEditChange();
					HGCityBuilderImpl::SavePackageToDisk(PhysAsset->GetOutermost(), PhysAsset);
				}
			}
			Obj->SetFlags(RF_Public | RF_Standalone);
			HGCityBuilderImpl::SavePackageToDisk(Obj->GetOutermost(), Obj);
		}
	}

	// 5. Ensure distant LiDAR Skyline exists (/Game/City/PC_HazaribaghSkyline)
	const FString LidarFile = FPaths::ProjectDir() / TEXT("Data/hazaribagh_skyline.xyz");
	if (!FPackageName::DoesPackageExist(TEXT("/Game/City/PC_HazaribaghSkyline")) && FPaths::FileExists(LidarFile))
	{
		UPackage* CloudPkg = CreatePackage(TEXT("/Game/City/PC_HazaribaghSkyline"));
		CloudPkg->FullyLoad();
		if (ULidarPointCloud* SkylineCloud = ULidarPointCloud::CreateFromFile(LidarFile, FLidarPointCloudAsyncParameters(false), nullptr, CloudPkg, TEXT("PC_HazaribaghSkyline"), RF_Public | RF_Standalone))
		{
			HGCityBuilderImpl::SavePackageToDisk(CloudPkg, SkylineCloud);
		}
	}

	// 6. Ensure /Game/Maps/HazaribaghCity exists
	if (!FPackageName::DoesPackageExist(TEXT("/Game/Maps/HazaribaghCity")))
	{
		UPackage* MapPkg = CreatePackage(TEXT("/Game/Maps/HazaribaghCity"));
		UWorld* CityWorld = UWorld::CreateWorld(EWorldType::Editor, false, TEXT("HazaribaghCity"), MapPkg);
		if (CityWorld)
		{
			CityWorld->SetFlags(RF_Public | RF_Standalone);
			UWorldPartition::CreateOrRepairWorldPartition(CityWorld->GetWorldSettings());
			CityWorld->SpawnActor<APlayerStart>(FVector(-35973.0f, 16832.0f, 120.0f), FRotator::ZeroRotator);
			const FString MapFile = FPackageName::LongPackageNameToFilename(TEXT("/Game/Maps/HazaribaghCity"), FPackageName::GetMapPackageExtension());
			FSavePackageArgs SaveArgs;
			SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
			UPackage::SavePackage(MapPkg, CityWorld, *MapFile, SaveArgs);
			CityWorld->DestroyWorld(false);
		}
	}

	UE_LOG(LogHG, Log, TEXT("=== HGCityBuilderCommandlet finished VOXEL build successfully ==="));
	return 0;
#else
	return 0;
#endif
}
