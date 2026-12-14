// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGCityBuilderCommandlet.h"
#include "HazaribaghGaliz.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AutomatedAssetImportData.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/PlayerStart.h"
#include "IAssetTools.h"
#include "LidarPointCloud.h"
#include "LidarPointCloudActor.h"
#include "LidarPointCloudComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "MeshAttributes.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PhysicsAssetUtils.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshDescription.h"
#include "UObject/SavePackage.h"
#include "WorldPartition/WorldPartition.h"
#include "Atmosphere/AtmosphericFog.h"
#include "Components/SkyAtmosphereComponent.h"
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
	struct FMeshAppendHelper
	{
		FMeshDescription Desc;
		FStaticMeshAttributes Attrs;
		TArray<FPolygonGroupID> PolyGroups;
		TVertexAttributesRef<FVector3f> VertexPositions;
		TVertexInstanceAttributesRef<FVector3f> Normals;
		TVertexInstanceAttributesRef<FVector2f> UVs;

		FMeshAppendHelper(int32 NumSlots = 1)
			: Attrs(Desc)
		{
			Attrs.Register();
			for (int32 s = 0; s < FMath::Max(1, NumSlots); ++s)
			{
				PolyGroups.Add(Desc.CreatePolygonGroup());
			}
			VertexPositions = Attrs.GetVertexPositions();
			Normals = Attrs.GetVertexInstanceNormals();
			UVs = Attrs.GetVertexInstanceUVs();
			UVs.SetNumChannels(1);
		}

		void AddQuad(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FVector& Nrm, float UVScale = 0.002f, int32 SlotIdx = 0)
		{
			const FVertexID V0 = Desc.CreateVertex(); VertexPositions[V0] = FVector3f(P0);
			const FVertexID V1 = Desc.CreateVertex(); VertexPositions[V1] = FVector3f(P1);
			const FVertexID V2 = Desc.CreateVertex(); VertexPositions[V2] = FVector3f(P2);
			const FVertexID V3 = Desc.CreateVertex(); VertexPositions[V3] = FVector3f(P3);

			auto MakeVI = [&](FVertexID V, const FVector& P)
			{
				const FVertexInstanceID VI = Desc.CreateVertexInstance(V);
				Normals[VI] = FVector3f(Nrm);
				UVs.Set(VI, 0, FVector2f(P.X * UVScale, P.Y * UVScale));
				return VI;
			};

			const FVertexInstanceID I0 = MakeVI(V0, P0);
			const FVertexInstanceID I1 = MakeVI(V1, P1);
			const FVertexInstanceID I2 = MakeVI(V2, P2);
			const FVertexInstanceID I3 = MakeVI(V3, P3);

			const FPolygonGroupID PG = PolyGroups[FMath::Clamp(SlotIdx, 0, PolyGroups.Num() - 1)];
			// Counter-clockwise winding in UE left-handed coordinates produces outward normals
			Desc.CreateTriangle(PG, { I0, I2, I1 });
			Desc.CreateTriangle(PG, { I0, I3, I2 });
		}

		void AddTri(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& Nrm, int32 SlotIdx = 0)
		{
			const FVertexID V0 = Desc.CreateVertex(); VertexPositions[V0] = FVector3f(P0);
			const FVertexID V1 = Desc.CreateVertex(); VertexPositions[V1] = FVector3f(P1);
			const FVertexID V2 = Desc.CreateVertex(); VertexPositions[V2] = FVector3f(P2);

			auto MakeVI = [&](FVertexID V, const FVector& P)
			{
				const FVertexInstanceID VI = Desc.CreateVertexInstance(V);
				Normals[VI] = FVector3f(Nrm);
				UVs.Set(VI, 0, FVector2f(P.X * 0.002f, P.Y * 0.002f));
				return VI;
			};

			const FPolygonGroupID PG = PolyGroups[FMath::Clamp(SlotIdx, 0, PolyGroups.Num() - 1)];
			Desc.CreateTriangle(PG, { MakeVI(V0, P0), MakeVI(V2, P2), MakeVI(V1, P1) });
		}

		void AddBox(const FVector& Center, const FVector& HalfExtents, int32 SlotIdx = 0)
		{
			const FVector Min = Center - HalfExtents;
			const FVector Max = Center + HalfExtents;
			AddQuad(FVector(Min.X, Min.Y, Max.Z), FVector(Max.X, Min.Y, Max.Z), FVector(Max.X, Max.Y, Max.Z), FVector(Min.X, Max.Y, Max.Z), FVector::UpVector, 0.002f, SlotIdx);
			AddQuad(FVector(Min.X, Max.Y, Min.Z), FVector(Max.X, Max.Y, Min.Z), FVector(Max.X, Min.Y, Min.Z), FVector(Min.X, Min.Y, Min.Z), FVector::DownVector, 0.002f, SlotIdx);
			AddQuad(FVector(Max.X, Min.Y, Min.Z), FVector(Max.X, Max.Y, Min.Z), FVector(Max.X, Max.Y, Max.Z), FVector(Max.X, Min.Y, Max.Z), FVector::ForwardVector, 0.002f, SlotIdx);
			AddQuad(FVector(Min.X, Max.Y, Min.Z), FVector(Min.X, Min.Y, Min.Z), FVector(Min.X, Min.Y, Max.Z), FVector(Min.X, Max.Y, Max.Z), FVector::BackwardVector, 0.002f, SlotIdx);
			AddQuad(FVector(Max.X, Max.Y, Min.Z), FVector(Min.X, Max.Y, Min.Z), FVector(Min.X, Max.Y, Max.Z), FVector(Max.X, Max.Y, Max.Z), FVector::RightVector, 0.002f, SlotIdx);
			AddQuad(FVector(Min.X, Min.Y, Min.Z), FVector(Max.X, Min.Y, Min.Z), FVector(Max.X, Min.Y, Max.Z), FVector(Min.X, Min.Y, Max.Z), FVector::LeftVector, 0.002f, SlotIdx);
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

	static UMaterial* CreateSimpleMaterial(const FString& PackagePath, const FString& AssetName, const FLinearColor& Color, float Roughness, float Metallic = 0.0f)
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

		UMaterialExpressionConstant3Vector* ColExpr = NewObject<UMaterialExpressionConstant3Vector>(Mat);
		ColExpr->Constant = Color;
		Mat->GetExpressionCollection().AddExpression(ColExpr);
		Mat->GetEditorOnlyData()->BaseColor.Expression = ColExpr;

		UMaterialExpressionConstant* RoughExpr = NewObject<UMaterialExpressionConstant>(Mat);
		RoughExpr->R = Roughness;
		Mat->GetExpressionCollection().AddExpression(RoughExpr);
		Mat->GetEditorOnlyData()->Roughness.Expression = RoughExpr;

		if (Metallic > 0.0f)
		{
			UMaterialExpressionConstant* MetExpr = NewObject<UMaterialExpressionConstant>(Mat);
			MetExpr->R = Metallic;
			Mat->GetExpressionCollection().AddExpression(MetExpr);
			Mat->GetEditorOnlyData()->Metallic.Expression = MetExpr;
		}

		Mat->TwoSided = true; // Handles arbitrary OSM polygon winding cleanly
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SavePackageToDisk(Pkg, Mat);
		return Mat;
	}

	static UStaticMesh* SaveStaticMeshAsset(const FString& PackagePath, const FString& MeshName, FMeshAppendHelper& Helper, const TArray<UMaterialInterface*>& Mats, bool bEnableNanite, bool bSolidCollision)
	{
		const FString PkgName = PackagePath / MeshName;
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UStaticMesh* Mesh = FindObject<UStaticMesh>(Pkg, *MeshName);
		if (!Mesh)
		{
			Mesh = NewObject<UStaticMesh>(Pkg, *MeshName, RF_Public | RF_Standalone);
		}
		Mesh->InitResources();
		Mesh->SetNumSourceModels(1);
		Mesh->bAllowCPUAccess = true;

		FMeshDescription* DstDesc = Mesh->CreateMeshDescription(0);
		*DstDesc = MoveTemp(Helper.Desc);
		Mesh->CommitMeshDescription(0);

		Mesh->GetStaticMaterials().Reset();
		for (int32 i = 0; i < Mats.Num(); ++i)
		{
			if (Mats[i])
			{
				FStaticMaterial SM(Mats[i]);
				SM.MaterialSlotName = FName(*FString::Printf(TEXT("Slot_%d"), i));
				Mesh->GetStaticMaterials().Add(SM);
			}
		}

		FMeshNaniteSettings NaniteCfg = Mesh->GetNaniteSettings();
		NaniteCfg.bEnabled = bEnableNanite;
		Mesh->SetNaniteSettings(NaniteCfg);

		Mesh->Build(false);
		Mesh->CreateBodySetup();
		if (UBodySetup* Body = Mesh->GetBodySetup())
		{
			Body->CollisionTraceFlag = bSolidCollision ? CTF_UseComplexAsSimple : CTF_UseDefault;
			Body->bDoubleSidedGeometry = bSolidCollision;
			Body->InvalidatePhysicsData();
			Body->CreatePhysicsMeshes();
		}

		Mesh->PostEditChange();
		SavePackageToDisk(Pkg, Mesh);
		return Mesh;
	}

	static float EvalCanaryZ(double X, double Y, const FVector2D& CanaryXY)
	{
		const double Dx = (X - CanaryXY.X) / 100.0;
		const double Dy = (Y - CanaryXY.Y) / 100.0;
		const double H = 7800.0 * FMath::Exp(-(Dx * Dx + Dy * Dy) / (2.0 * 240.0 * 240.0));
		return (H < 30.0) ? 0.0f : static_cast<float>(H);
	}
}
#endif

int32 UHGCityBuilderCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	UE_LOG(LogHG, Log, TEXT("=== HGCityBuilderCommandlet starting Hazaribagh build ==="));

	const FString OsmPath = FPaths::ProjectDir() / TEXT("Data/hazaribagh_osm.json");
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *OsmPath))
	{
		UE_LOG(LogHG, Error, TEXT("Cannot read %s"), *OsmPath);
		return 1;
	}

	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogHG, Error, TEXT("Invalid OSM JSON in %s"), *OsmPath);
		return 1;
	}

	FVector2D CanaryXY(213720.0, -7753.0);
	FVector2D JheelXY(37660.0, -55375.0);
	if (const TSharedPtr<FJsonObject>* Meta = nullptr; Root->TryGetObjectField(TEXT("meta"), Meta))
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if ((*Meta)->TryGetArrayField(TEXT("canary_xy"), Arr) && Arr->Num() >= 2)
		{
			CanaryXY = FVector2D((*Arr)[0]->AsNumber(), (*Arr)[1]->AsNumber());
		}
		if ((*Meta)->TryGetArrayField(TEXT("jheel_xy"), Arr) && Arr->Num() >= 2)
		{
			JheelXY = FVector2D((*Arr)[0]->AsNumber(), (*Arr)[1]->AsNumber());
		}
	}

	// 1. Create rich PBR materials for Hazaribagh (saturated albedo calibrated for EV100 8-12)
	const FString MatPkg = TEXT("/Game/City/Materials");
	UMaterial* MatTerrain = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Terrain"), FLinearColor(0.06f, 0.13f, 0.04f), 0.92f);
	UMaterial* MatRoad    = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Road"),    FLinearColor(0.025f, 0.028f, 0.035f), 0.78f);
	UMaterial* MatBldg0   = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Bldg_Cream"),      FLinearColor(0.58f, 0.50f, 0.36f), 0.78f);
	UMaterial* MatBldg1   = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Bldg_Terracotta"), FLinearColor(0.42f, 0.17f, 0.10f), 0.75f);
	UMaterial* MatBldg2   = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Bldg_Ochre"),      FLinearColor(0.56f, 0.34f, 0.10f), 0.76f);
	UMaterial* MatBldg3   = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Bldg_Slate"),      FLinearColor(0.18f, 0.25f, 0.34f), 0.74f);
	UMaterial* MatWater   = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_JheelWater"),      FLinearColor(0.02f, 0.22f, 0.38f), 0.08f, 0.15f);
	UMaterial* MatLandmark= HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Landmark"),        FLinearColor(0.62f, 0.28f, 0.09f), 0.55f);

	const FString MeshPkg = TEXT("/Game/City/Meshes");

	// 2. Terrain Mesh (4.8km x 4.8km grid with Canary Hill elevation)
	HGCityBuilderImpl::FMeshAppendHelper TerrainHelper(1);
	{
		const int32 GridN = 72;
		const float HalfSize = 240000.0f;
		const float Step = (HalfSize * 2.0f) / GridN;
		for (int32 gx = 0; gx < GridN; ++gx)
		{
			for (int32 gy = 0; gy < GridN; ++gy)
			{
				const float X0 = -HalfSize + gx * Step;
				const float X1 = X0 + Step;
				const float Y0 = -HalfSize + gy * Step;
				const float Y1 = Y0 + Step;
				const FVector P0(X0, Y0, HGCityBuilderImpl::EvalCanaryZ(X0, Y0, CanaryXY));
				const FVector P1(X1, Y0, HGCityBuilderImpl::EvalCanaryZ(X1, Y0, CanaryXY));
				const FVector P2(X1, Y1, HGCityBuilderImpl::EvalCanaryZ(X1, Y1, CanaryXY));
				const FVector P3(X0, Y1, HGCityBuilderImpl::EvalCanaryZ(X0, Y1, CanaryXY));
				TerrainHelper.AddQuad(P0, P1, P2, P3, FVector::UpVector, 0.0005f);
			}
		}
	}
	UStaticMesh* SM_Terrain = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghTerrain"), TerrainHelper, { MatTerrain }, false, true);

	// 3. OSM Drivable Road Ribbons Mesh (all 1,857 real Hazaribagh roads)
	HGCityBuilderImpl::FMeshAppendHelper RoadHelper(1);
	if (const TArray<TSharedPtr<FJsonValue>>* RoadsArr = nullptr; Root->TryGetArrayField(TEXT("roads"), RoadsArr))
	{
		for (const TSharedPtr<FJsonValue>& RV : *RoadsArr)
		{
			const TSharedPtr<FJsonObject>& RO = RV->AsObject();
			if (!RO.IsValid()) continue;
			const float HalfW = FMath::Max(220.0f, static_cast<float>(RO->GetNumberField(TEXT("width_cm"))) * 0.5f);
			const TArray<TSharedPtr<FJsonValue>>& Pts = RO->GetArrayField(TEXT("points"));
			for (int32 i = 0; i < Pts.Num() - 1; ++i)
			{
				const auto& A = Pts[i]->AsArray();
				const auto& B = Pts[i + 1]->AsArray();
				if (A.Num() < 3 || B.Num() < 3) continue;
				const float AZ = HGCityBuilderImpl::EvalCanaryZ(A[0]->AsNumber(), A[1]->AsNumber(), CanaryXY);
				const float BZ = HGCityBuilderImpl::EvalCanaryZ(B[0]->AsNumber(), B[1]->AsNumber(), CanaryXY);
				const FVector PA(A[0]->AsNumber(), A[1]->AsNumber(), FMath::Max<double>(A[2]->AsNumber(), AZ) + 18.0);
				const FVector PB(B[0]->AsNumber(), B[1]->AsNumber(), FMath::Max<double>(B[2]->AsNumber(), BZ) + 18.0);
				const FVector Dir = (PB - PA).GetSafeNormal2D();
				if (Dir.IsNearlyZero()) continue;
				const FVector Side(-Dir.Y * HalfW, Dir.X * HalfW, 0.0f);
				// Order P0=PA+Side, P1=PA-Side, P2=PB-Side, P3=PB+Side so {I0,I2,I1} faces +Z upward in UE LH coords
				RoadHelper.AddQuad(PA + Side, PA - Side, PB - Side, PB + Side, FVector::UpVector);
			}
		}
	}
	UStaticMesh* SM_Roads = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghRoads"), RoadHelper, { MatRoad }, false, true);

	// 4. OSM Buildings Mesh (extruded footprints + Jhanda Chowk bazaar framing across 4 plaster colors)
	HGCityBuilderImpl::FMeshAppendHelper BldgHelper(4);
	int32 BldgColorIdx = 0;
	if (const TArray<TSharedPtr<FJsonValue>>* BldgsArr = nullptr; Root->TryGetArrayField(TEXT("buildings"), BldgsArr))
	{
		for (const TSharedPtr<FJsonValue>& BV : *BldgsArr)
		{
			const TSharedPtr<FJsonObject>& BO = BV->AsObject();
			if (!BO.IsValid()) continue;
			const float Height = static_cast<float>(BO->GetNumberField(TEXT("height_cm")));
			const float BaseZ = static_cast<float>(BO->GetNumberField(TEXT("z_base_cm")));
			const TArray<TSharedPtr<FJsonValue>>& Poly = BO->GetArrayField(TEXT("polygon"));
			if (Poly.Num() < 3) continue;

			TArray<FVector2D> Pts2D;
			FVector2D Centroid = FVector2D::ZeroVector;
			for (const TSharedPtr<FJsonValue>& PV : Poly)
			{
				const auto& XY = PV->AsArray();
				if (XY.Num() >= 2)
				{
					FVector2D P(XY[0]->AsNumber(), XY[1]->AsNumber());
					Pts2D.Add(P);
					Centroid += P;
				}
			}
			if (Pts2D.Num() < 3) continue;
			Centroid /= Pts2D.Num();

			const int32 Slot = (BldgColorIdx++) % 4;
			const float TopZ = BaseZ + Height;
			for (int32 i = 0; i < Pts2D.Num(); ++i)
			{
				const FVector2D& P0 = Pts2D[i];
				const FVector2D& P1 = Pts2D[(i + 1) % Pts2D.Num()];
				const FVector B0(P0.X, P0.Y, BaseZ);
				const FVector B1(P1.X, P1.Y, BaseZ);
				const FVector T1(P1.X, P1.Y, TopZ);
				const FVector T0(P0.X, P0.Y, TopZ);
				const FVector EdgeDir = (B1 - B0).GetSafeNormal2D();
				const FVector OutNrm(EdgeDir.Y, -EdgeDir.X, 0.0f);
				BldgHelper.AddQuad(B0, B1, T1, T0, OutNrm, 0.002f, Slot);
				BldgHelper.AddTri(T0, T1, FVector(Centroid.X, Centroid.Y, TopZ), FVector::UpVector, Slot);
			}
		}
	}
	// Add Jhanda Chowk & Bara Bazar streetfront shop buildings cleanly flanking Road 44 (never overlapping road nodes)
	{
		struct FBazaarBox { float X; float Y; float HX; float HY; float HZ; int32 Slot; };
		static const FBazaarBox Boxes[] = {
			// North side of Road 44
			{ -34800.0f, 19800.0f, 720.0f, 580.0f, 700.0f, 1 },
			{ -32200.0f, 20800.0f, 760.0f, 560.0f, 620.0f, 0 },
			{ -30400.0f, 21800.0f, 680.0f, 540.0f, 820.0f, 2 },
			// South side of Road 44
			{ -35200.0f, 14400.0f, 740.0f, 560.0f, 680.0f, 2 },
			{ -32400.0f, 15300.0f, 680.0f, 540.0f, 780.0f, 3 },
			{ -30400.0f, 16100.0f, 640.0f, 520.0f, 640.0f, 1 },
			// East across Node 217 intersection (skyline backdrop along Road 14)
			{ -27000.0f, 22400.0f, 720.0f, 580.0f, 860.0f, 0 },
			{ -26800.0f, 17800.0f, 750.0f, 560.0f, 720.0f, 3 }
		};
		for (const FBazaarBox& B : Boxes)
		{
			BldgHelper.AddBox(FVector(B.X, B.Y, B.HZ), FVector(B.HX, B.HY, B.HZ), B.Slot);
		}
	}
	UStaticMesh* SM_Buildings = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghBuildings"), BldgHelper, { MatBldg0, MatBldg1, MatBldg2, MatBldg3 }, false, true);

	// 5. Hazaribagh Jheel Water Mesh
	HGCityBuilderImpl::FMeshAppendHelper WaterHelper(1);
	if (const TArray<TSharedPtr<FJsonValue>>* WaterArr = nullptr; Root->TryGetArrayField(TEXT("water"), WaterArr))
	{
		for (const TSharedPtr<FJsonValue>& WV : *WaterArr)
		{
			const TSharedPtr<FJsonObject>& WO = WV->AsObject();
			if (!WO.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Poly = WO->GetArrayField(TEXT("polygon"));
			if (Poly.Num() < 3) continue;

			TArray<FVector2D> Pts;
			FVector2D Centroid = FVector2D::ZeroVector;
			for (const TSharedPtr<FJsonValue>& PV : Poly)
			{
				const auto& XY = PV->AsArray();
				if (XY.Num() >= 2)
				{
					FVector2D P(XY[0]->AsNumber(), XY[1]->AsNumber());
					Pts.Add(P);
					Centroid += P;
				}
			}
			if (Pts.Num() < 3) continue;
			Centroid /= Pts.Num();
			for (int32 i = 0; i < Pts.Num(); ++i)
			{
				const FVector2D& P0 = Pts[i];
				const FVector2D& P1 = Pts[(i + 1) % Pts.Num()];
				WaterHelper.AddTri(FVector(P0.X, P0.Y, 6.0f), FVector(P1.X, P1.Y, 6.0f), FVector(Centroid.X, Centroid.Y, 6.0f), FVector::UpVector);
			}
		}
	}
	UStaticMesh* SM_Water = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghJheel"), WaterHelper, { MatWater }, false, true);

	// 6. Hand-Placed Landmark Architectural Details (Canary Watchtower, Jheel Gazebo, Bara Bazar Arch, Jhanda Chowk Pillar)
	HGCityBuilderImpl::FMeshAppendHelper LandmarkHelper(1);
	{
		// Canary Hill Summit Watchtower
		const float CZ = HGCityBuilderImpl::EvalCanaryZ(CanaryXY.X, CanaryXY.Y, CanaryXY);
		LandmarkHelper.AddBox(FVector(CanaryXY.X, CanaryXY.Y, CZ + 450.0f), FVector(320.0f, 320.0f, 450.0f));
		LandmarkHelper.AddBox(FVector(CanaryXY.X, CanaryXY.Y, CZ + 960.0f), FVector(480.0f, 480.0f, 70.0f));
		LandmarkHelper.AddBox(FVector(CanaryXY.X, CanaryXY.Y, CZ + 1250.0f), FVector(220.0f, 220.0f, 240.0f));

		// Hazaribagh Jheel Promenade Gazebo & Embankment
		LandmarkHelper.AddBox(FVector(JheelXY.X - 3200.0f, JheelXY.Y, 120.0f), FVector(520.0f, 1600.0f, 120.0f));
		LandmarkHelper.AddBox(FVector(JheelXY.X - 3200.0f, JheelXY.Y, 440.0f), FVector(280.0f, 280.0f, 60.0f));

		// Jhanda Chowk Flag/Clock Monument (south shoulder of Road 44 plaza, framed cleanly ahead-right from spawn)
		LandmarkHelper.AddBox(FVector(-33500.0f, 16200.0f, 160.0f), FVector(260.0f, 260.0f, 160.0f));
		LandmarkHelper.AddBox(FVector(-33500.0f, 16200.0f, 620.0f), FVector(95.0f, 95.0f, 460.0f));

		// Bara Bazar Galiyaan Market Stalls & Entry Arch (-58015, 5538)
		LandmarkHelper.AddBox(FVector(-58015.0f, 5200.0f, 210.0f), FVector(90.0f, 90.0f, 210.0f));
		LandmarkHelper.AddBox(FVector(-58015.0f, 5880.0f, 210.0f), FVector(90.0f, 90.0f, 210.0f));
		LandmarkHelper.AddBox(FVector(-58015.0f, 5540.0f, 440.0f), FVector(120.0f, 460.0f, 75.0f));
		for (int32 s = 0; s < 6; ++s)
		{
			LandmarkHelper.AddBox(FVector(-56500.0f + s * 650.0f, 5200.0f, 145.0f), FVector(220.0f, 160.0f, 145.0f));
		}
	}
	UStaticMesh* SM_Landmarks = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_LandmarkDetails"), LandmarkHelper, { MatLandmark }, false, true);

	// 7. Import Distant LiDAR Skyline Point Cloud (background only, NoCollision)
	ULidarPointCloud* SkylineCloud = LoadObject<ULidarPointCloud>(nullptr, TEXT("/Game/City/PC_HazaribaghSkyline.PC_HazaribaghSkyline"));
	const FString LidarFile = FPaths::ProjectDir() / TEXT("Data/hazaribagh_skyline.xyz");
	if (!SkylineCloud && FPaths::FileExists(LidarFile))
	{
		UPackage* CloudPkg = CreatePackage(TEXT("/Game/City/PC_HazaribaghSkyline"));
		CloudPkg->FullyLoad();
		SkylineCloud = ULidarPointCloud::CreateFromFile(LidarFile, FLidarPointCloudAsyncParameters(false), nullptr, CloudPkg, TEXT("PC_HazaribaghSkyline"), RF_Public | RF_Standalone);
		if (SkylineCloud)
		{
			HGCityBuilderImpl::SavePackageToDisk(CloudPkg, SkylineCloud);
			UE_LOG(LogHG, Log, TEXT("Imported LiDAR Point Cloud skyline: %s"), *SkylineCloud->GetName());
		}
	}

	// 8. Import 5 Rigged Chaos Vehicle glTFs into /Game/Vehicles/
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
			UE_LOG(LogHG, Log, TEXT("Imported vehicle asset [%s]: %s"), *Obj->GetClass()->GetName(), *Obj->GetPathName());
			if (USkeletalMesh* Skel = Cast<USkeletalMesh>(Obj))
			{
				if (!Skel->GetPhysicsAsset())
				{
					const FString PhysName = FString(VN) + TEXT("_PhysicsAsset");
					const FString PhysPkgName = FString::Printf(TEXT("/Game/Vehicles/%s/%s"), VN, *PhysName);
					UPackage* PhysPkg = CreatePackage(*PhysPkgName);
					UPhysicsAsset* PhysAsset = NewObject<UPhysicsAsset>(PhysPkg, *PhysName, RF_Public | RF_Standalone);
					FPhysAssetCreateParams PhysParams;
					PhysParams.GeomType = EFG_Box;
					FText Err;
					FPhysicsAssetUtils::CreateFromSkeletalMesh(PhysAsset, Skel, PhysParams, Err);
					Skel->SetPhysicsAsset(PhysAsset);
					HGCityBuilderImpl::SavePackageToDisk(PhysPkg, PhysAsset);
				}
			}
			Obj->SetFlags(RF_Public | RF_Standalone);
			HGCityBuilderImpl::SavePackageToDisk(Obj->GetOutermost(), Obj);
		}
	}

	// 9. Build & Save /Game/Maps/HazaribaghCity if it does not already exist on disk
	if (!FPackageName::DoesPackageExist(TEXT("/Game/Maps/HazaribaghCity")))
	{
		UPackage* MapPkg = CreatePackage(TEXT("/Game/Maps/HazaribaghCity"));
		UWorld* CityWorld = UWorld::CreateWorld(EWorldType::Editor, false, TEXT("HazaribaghCity"), MapPkg);
		if (CityWorld)
		{
			CityWorld->SetFlags(RF_Public | RF_Standalone);
			UWorldPartition::CreateOrRepairWorldPartition(CityWorld->GetWorldSettings());
			CityWorld->SpawnActor<APlayerStart>(FVector(-33590.0f, 14398.0f, 140.0f), FRotator::ZeroRotator);

			const FString MapFile = FPackageName::LongPackageNameToFilename(TEXT("/Game/Maps/HazaribaghCity"), FPackageName::GetMapPackageExtension());
			FSavePackageArgs SaveArgs;
			SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
			UPackage::SavePackage(MapPkg, CityWorld, *MapFile, SaveArgs);
			UE_LOG(LogHG, Log, TEXT("Saved World Partition map: %s"), *MapFile);
			CityWorld->DestroyWorld(false);
		}
	}

	UE_LOG(LogHG, Log, TEXT("=== HGCityBuilderCommandlet finished successfully ==="));
	return 0;
#else
	return 0;
#endif
}
