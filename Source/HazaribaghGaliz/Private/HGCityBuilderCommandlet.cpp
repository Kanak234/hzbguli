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
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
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
	static UTexture2D* CreatePixelTextureFromPng(const FString& PackagePath, const FString& AssetName, const FString& PngFilePath)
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
		Tex->Filter = TF_Nearest;
		Tex->MipGenSettings = TMGS_NoMipmaps;
		Tex->CompressionNone = true;
		Tex->CompressionSettings = TC_Default;
		Tex->NeverStream = true;
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;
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
		const FLinearColor& NightEmitTint, float NightEmitStrength)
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

		if (NightEmitStrength > 0.0f && MPC)
		{
			UMaterialExpressionCollectionParameter* NightExpr = NewObject<UMaterialExpressionCollectionParameter>(Mat);
			NightExpr->Collection = MPC;
			NightExpr->ParameterName = TEXT("NightGlow");
			NightExpr->ParameterId = NightGlowGuid;
			Mat->GetExpressionCollection().AddExpression(NightExpr);

			UMaterialExpressionConstant3Vector* TintExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
			TintExpr->Constant = NightEmitTint * NightEmitStrength;
			Mat->GetExpressionCollection().AddExpression(TintExpr);

			UMaterialExpressionMultiply* MulNight = NewObject<UMaterialExpressionMultiply>(Mat);
			MulNight->A.Expression = TintExpr;
			MulNight->B.Expression = NightExpr;
			Mat->GetExpressionCollection().AddExpression(MulNight);

			Mat->GetEditorOnlyData()->EmissiveColor.Expression = MulNight;
		}

		// Essential for HISM rendering in packaged Shipping builds
		Mat->bUsedWithInstancedStaticMeshes = true;
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SavePackageToDisk(Pkg, Mat);
		return Mat;
	}

	static UMaterial* CreateSimpleColorMaterial(const FString& PackagePath, const FString& AssetName, const FLinearColor& Color, float Roughness, float EmitStrength = 0.0f, bool bTintableParam = false)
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

	// 2. Import all 24 original 16x16 pixel-art textures & generate HISM-compatible PBR materials
	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		const EHGVoxelBlock Block = static_cast<EHGVoxelBlock>(i);
		const FString Suffix = HGVoxelInfo::GetBlockAssetSuffix(Block);
		const FString PngPath = SrcTexDir / FString::Printf(TEXT("T_Voxel_%s.png"), *Suffix);
		UTexture2D* Tex = HGCityBuilderImpl::CreatePixelTextureFromPng(VoxelTexRoot, FString::Printf(TEXT("T_Voxel_%s"), *Suffix), PngPath);
		if (!Tex) continue;

		float Roughness = 0.88f;
		FLinearColor NightTint = FLinearColor::Black;
		float NightStrength = 0.0f;

		if (Block == EHGVoxelBlock::Water)
		{
			Roughness = 0.14f;
		}
		else if (Block == EHGVoxelBlock::GlassWindow)
		{
			Roughness = 0.25f;
			NightTint = FLinearColor(1.0f, 0.78f, 0.34f); // Cozy indoor amber glow at night
			NightStrength = 3.4f;
		}
		else if (Block == EHGVoxelBlock::StreetlightLamp)
		{
			Roughness = 0.20f;
			NightTint = FLinearColor(1.0f, 0.88f, 0.48f); // Bright streetlamp glow at night
			NightStrength = 8.0f;
		}
		else if (Block == EHGVoxelBlock::Signboard)
		{
			Roughness = 0.45f;
			NightTint = FLinearColor(0.95f, 0.72f, 0.30f); // Illuminated bazaar sign glow
			NightStrength = 1.6f;
		}
		else if (Block == EHGVoxelBlock::ShopShutter)
		{
			Roughness = 0.48f;
		}

		HGCityBuilderImpl::CreateVoxelBlockMaterial(
			VoxelMatRoot,
			FString::Printf(TEXT("MV_%s"), *Suffix),
			Tex,
			Roughness,
			MPC,
			NightGlowGuid,
			NightTint,
			NightStrength);
	}

	// Bright white matte block material for blocky sky clouds + tintable character cube material
	UMaterial* CloudMat = HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_VoxelCloud"), FLinearColor(0.96f, 0.98f, 1.0f), 0.95f, 0.32f, false);
	HGCityBuilderImpl::CreateSimpleColorMaterial(VoxelMatRoot, TEXT("MV_CharacterBlock"), FLinearColor(0.20f, 0.45f, 0.80f), 0.85f, 0.0f, true);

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

				// Prevent wheel bodies from generating solid box contacts against the road (Chaos wheels use ray/sphere suspension)
				if (PhysAsset)
				{
					const int32 NumBodies = PhysAsset->SkeletalBodySetups.Num();
					for (int32 a = 0; a < NumBodies; ++a)
					{
						if (USkeletalBodySetup* BS = PhysAsset->SkeletalBodySetups[a])
						{
							if (BS->BoneName.ToString().StartsWith(TEXT("Wheel_")))
							{
								BS->PhysicsType = PhysType_Kinematic;
								BS->AggGeom.EmptyElements();
								BS->CollisionReponse = EBodyCollisionResponse::BodyCollision_Disabled;
							}
						}
						for (int32 b = a + 1; b < NumBodies; ++b)
						{
							PhysAsset->DisableCollision(a, b);
						}
					}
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
