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
		FPolygonGroupID PolyGroup;
		TVertexAttributesRef<FVector3f> VertexPositions;
		TVertexInstanceAttributesRef<FVector3f> Normals;
		TVertexInstanceAttributesRef<FVector2f> UVs;

		FMeshAppendHelper()
			: Attrs(Desc)
		{
			Attrs.Register();
			PolyGroup = Desc.CreatePolygonGroup();
			VertexPositions = Attrs.GetVertexPositions();
			Normals = Attrs.GetVertexInstanceNormals();
			UVs = Attrs.GetVertexInstanceUVs();
			UVs.SetNumChannels(1);
		}

		void AddQuad(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FVector& Nrm, float UVScale = 0.002f)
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

			Desc.CreateTriangle(PolyGroup, { I0, I1, I2 });
			Desc.CreateTriangle(PolyGroup, { I0, I2, I3 });
		}

		void AddTri(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& Nrm)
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

			Desc.CreateTriangle(PolyGroup, { MakeVI(V0, P0), MakeVI(V1, P1), MakeVI(V2, P2) });
		}

		void AddBox(const FVector& Center, const FVector& HalfExtents)
		{
			const FVector Min = Center - HalfExtents;
			const FVector Max = Center + HalfExtents;
			// Top (+Z)
			AddQuad(FVector(Min.X, Min.Y, Max.Z), FVector(Max.X, Min.Y, Max.Z), FVector(Max.X, Max.Y, Max.Z), FVector(Min.X, Max.Y, Max.Z), FVector::UpVector);
			// Bottom (-Z)
			AddQuad(FVector(Min.X, Max.Y, Min.Z), FVector(Max.X, Max.Y, Min.Z), FVector(Max.X, Min.Y, Min.Z), FVector(Min.X, Min.Y, Min.Z), FVector::DownVector);
			// +X
			AddQuad(FVector(Max.X, Min.Y, Min.Z), FVector(Max.X, Max.Y, Min.Z), FVector(Max.X, Max.Y, Max.Z), FVector(Max.X, Min.Y, Max.Z), FVector::ForwardVector);
			// -X
			AddQuad(FVector(Min.X, Max.Y, Min.Z), FVector(Min.X, Min.Y, Min.Z), FVector(Min.X, Min.Y, Max.Z), FVector(Min.X, Max.Y, Max.Z), FVector::BackwardVector);
			// +Y
			AddQuad(FVector(Max.X, Max.Y, Min.Z), FVector(Min.X, Max.Y, Min.Z), FVector(Min.X, Max.Y, Max.Z), FVector(Max.X, Max.Y, Max.Z), FVector::RightVector);
			// -Y
			AddQuad(FVector(Min.X, Min.Y, Min.Z), FVector(Max.X, Min.Y, Min.Z), FVector(Max.X, Min.Y, Max.Z), FVector(Min.X, Min.Y, Max.Z), FVector::LeftVector);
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
		if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *(PkgName + TEXT(".") + AssetName)))
		{
			return Existing;
		}
		UPackage* Pkg = CreatePackage(*PkgName);
		Pkg->FullyLoad();
		UMaterial* Mat = NewObject<UMaterial>(Pkg, *AssetName, RF_Public | RF_Standalone);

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

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SavePackageToDisk(Pkg, Mat);
		return Mat;
	}

	static UStaticMesh* SaveStaticMeshAsset(const FString& PackagePath, const FString& MeshName, FMeshAppendHelper& Helper, UMaterialInterface* Mat, bool bEnableNanite, bool bSolidCollision)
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

		FMeshDescription* DstDesc = Mesh->CreateMeshDescription(0);
		*DstDesc = MoveTemp(Helper.Desc);
		Mesh->CommitMeshDescription(0);

		if (Mat)
		{
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Mat));
		}

		FMeshNaniteSettings NaniteCfg = Mesh->GetNaniteSettings();
		NaniteCfg.bEnabled = bEnableNanite;
		Mesh->SetNaniteSettings(NaniteCfg);

		Mesh->CreateBodySetup();
		if (UBodySetup* Body = Mesh->GetBodySetup())
		{
			Body->CollisionTraceFlag = bSolidCollision ? CTF_UseComplexAsSimple : CTF_UseDefault;
		}

		Mesh->Build(false);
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

	// 1. Create clean PBR materials for Hazaribagh
	const FString MatPkg = TEXT("/Game/City/Materials");
	UMaterial* MatTerrain = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Terrain"), FLinearColor(0.26f, 0.23f, 0.16f), 0.92f);
	UMaterial* MatRoad    = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Road"),    FLinearColor(0.08f, 0.085f, 0.095f), 0.72f);
	UMaterial* MatBldg    = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Building"),FLinearColor(0.62f, 0.52f, 0.42f), 0.78f);
	UMaterial* MatWater   = HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_JheelWater"), FLinearColor(0.05f, 0.28f, 0.42f), 0.08f, 0.15f);
	UMaterial* MatLandmark= HGCityBuilderImpl::CreateSimpleMaterial(MatPkg, TEXT("M_Landmark"),FLinearColor(0.85f, 0.48f, 0.18f), 0.55f);

	const FString MeshPkg = TEXT("/Game/City/Meshes");

	// 2. Terrain Mesh (4.8km x 4.8km grid with Canary Hill elevation)
	HGCityBuilderImpl::FMeshAppendHelper TerrainHelper;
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
	UStaticMesh* SM_Terrain = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghTerrain"), TerrainHelper, MatTerrain, true, true);

	// 3. OSM Drivable Road Ribbons Mesh (all 1,857 real Hazaribagh roads)
	HGCityBuilderImpl::FMeshAppendHelper RoadHelper;
	if (const TArray<TSharedPtr<FJsonValue>>* RoadsArr = nullptr; Root->TryGetArrayField(TEXT("roads"), RoadsArr))
	{
		for (const TSharedPtr<FJsonValue>& RV : *RoadsArr)
		{
			const TSharedPtr<FJsonObject>& RO = RV->AsObject();
			if (!RO.IsValid()) continue;
			const float HalfW = FMath::Max(180.0f, static_cast<float>(RO->GetNumberField(TEXT("width_cm"))) * 0.5f);
			const TArray<TSharedPtr<FJsonValue>>& Pts = RO->GetArrayField(TEXT("points"));
			for (int32 i = 0; i < Pts.Num() - 1; ++i)
			{
				const auto& A = Pts[i]->AsArray();
				const auto& B = Pts[i + 1]->AsArray();
				if (A.Num() < 3 || B.Num() < 3) continue;
				const FVector PA(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber() + 10.0);
				const FVector PB(B[0]->AsNumber(), B[1]->AsNumber(), B[2]->AsNumber() + 10.0);
				const FVector Dir = (PB - PA).GetSafeNormal2D();
				if (Dir.IsNearlyZero()) continue;
				const FVector Side(-Dir.Y * HalfW, Dir.X * HalfW, 0.0f);
				RoadHelper.AddQuad(PA - Side, PA + Side, PB + Side, PB - Side, FVector::UpVector);
			}
		}
	}
	UStaticMesh* SM_Roads = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghRoads"), RoadHelper, MatRoad, true, true);

	// 4. OSM Buildings Mesh (extruded footprints + solid collision)
	HGCityBuilderImpl::FMeshAppendHelper BldgHelper;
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
				BldgHelper.AddQuad(B0, B1, T1, T0, OutNrm);
				// Roof fan triangle
				BldgHelper.AddTri(T0, T1, FVector(Centroid.X, Centroid.Y, TopZ), FVector::UpVector);
			}
		}
	}
	UStaticMesh* SM_Buildings = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghBuildings"), BldgHelper, MatBldg, true, true);

	// 5. Hazaribagh Jheel Water Mesh
	HGCityBuilderImpl::FMeshAppendHelper WaterHelper;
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
	UStaticMesh* SM_Water = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_HazaribaghJheel"), WaterHelper, MatWater, false, false);

	// 6. Hand-Placed Landmark Architectural Details (Canary Watchtower, Jheel Gazebo, Bara Bazar Arch, Jhanda Chowk Pillar)
	HGCityBuilderImpl::FMeshAppendHelper LandmarkHelper;
	{
		// Canary Hill Summit Watchtower
		const float CZ = HGCityBuilderImpl::EvalCanaryZ(CanaryXY.X, CanaryXY.Y, CanaryXY);
		LandmarkHelper.AddBox(FVector(CanaryXY.X, CanaryXY.Y, CZ + 450.0f), FVector(320.0f, 320.0f, 450.0f));
		LandmarkHelper.AddBox(FVector(CanaryXY.X, CanaryXY.Y, CZ + 960.0f), FVector(480.0f, 480.0f, 70.0f));
		LandmarkHelper.AddBox(FVector(CanaryXY.X, CanaryXY.Y, CZ + 1250.0f), FVector(220.0f, 220.0f, 240.0f));

		// Hazaribagh Jheel Promenade Gazebo & Embankment
		LandmarkHelper.AddBox(FVector(JheelXY.X - 3200.0f, JheelXY.Y, 120.0f), FVector(520.0f, 1600.0f, 120.0f));
		LandmarkHelper.AddBox(FVector(JheelXY.X - 3200.0f, JheelXY.Y, 440.0f), FVector(280.0f, 280.0f, 60.0f));

		// Jhanda Chowk Flag/Clock Monument (-33590, 14398)
		LandmarkHelper.AddBox(FVector(-33590.0f, 14398.0f, 160.0f), FVector(280.0f, 280.0f, 160.0f));
		LandmarkHelper.AddBox(FVector(-33590.0f, 14398.0f, 620.0f), FVector(95.0f, 95.0f, 460.0f));

		// Bara Bazar Galiyaan Market Stalls & Entry Arch (-58015, 5538)
		LandmarkHelper.AddBox(FVector(-58015.0f, 5200.0f, 210.0f), FVector(90.0f, 90.0f, 210.0f));
		LandmarkHelper.AddBox(FVector(-58015.0f, 5880.0f, 210.0f), FVector(90.0f, 90.0f, 210.0f));
		LandmarkHelper.AddBox(FVector(-58015.0f, 5540.0f, 440.0f), FVector(120.0f, 460.0f, 75.0f));
		for (int32 s = 0; s < 6; ++s)
		{
			LandmarkHelper.AddBox(FVector(-56500.0f + s * 650.0f, 5200.0f, 145.0f), FVector(220.0f, 160.0f, 145.0f));
		}
	}
	UStaticMesh* SM_Landmarks = HGCityBuilderImpl::SaveStaticMeshAsset(MeshPkg, TEXT("SM_LandmarkDetails"), LandmarkHelper, MatLandmark, true, true);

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

	// 9. Build & Save /Game/Maps/HazaribaghCity with World Partition + Lumen + LiDAR skyline
	UPackage* MapPkg = CreatePackage(TEXT("/Game/Maps/HazaribaghCity"));
	UWorld* CityWorld = UWorld::CreateWorld(EWorldType::Editor, false, TEXT("HazaribaghCity"), MapPkg);
	if (CityWorld)
	{
		CityWorld->SetFlags(RF_Public | RF_Standalone);
		// Enable World Partition on the city map
		UWorldPartition::CreateOrRepairWorldPartition(CityWorld->GetWorldSettings());

		auto SpawnMeshActor = [&](UStaticMesh* SM, const FString& Label, const FVector& Loc = FVector::ZeroVector)
		{
			if (!SM) return;
			AStaticMeshActor* Actor = CityWorld->SpawnActor<AStaticMeshActor>(Loc, FRotator::ZeroRotator);
			Actor->GetStaticMeshComponent()->SetStaticMesh(SM);
			Actor->SetActorLabel(Label);
		};

		SpawnMeshActor(SM_Terrain, TEXT("Hazaribagh_Terrain"));
		SpawnMeshActor(SM_Roads, TEXT("Hazaribagh_OSM_Roads"));
		SpawnMeshActor(SM_Buildings, TEXT("Hazaribagh_OSM_Buildings"));
		SpawnMeshActor(SM_Water, TEXT("Hazaribagh_Jheel_Water"));
		SpawnMeshActor(SM_Landmarks, TEXT("Hazaribagh_Landmarks"));

		// Background LiDAR Point Cloud (NoCollision, non-drivable distant skyline)
		if (SkylineCloud)
		{
			ALidarPointCloudActor* CloudActor = CityWorld->SpawnActor<ALidarPointCloudActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			CloudActor->SetPointCloud(SkylineCloud);
			CloudActor->SetActorEnableCollision(false);
			if (ULidarPointCloudComponent* Comp = CloudActor->GetPointCloudComponent())
			{
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			CloudActor->SetActorLabel(TEXT("Distant_Hazaribagh_LiDAR_Skyline"));
		}

		// Sunlight, SkyAtmosphere, SkyLight, HeightFog, PostProcess (Lumen)
		ADirectionalLight* Sun = CityWorld->SpawnActor<ADirectionalLight>(FVector(0, 0, 5000), FRotator(-42.0f, -45.0f, 0.0f));
		if (UDirectionalLightComponent* LC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			LC->SetMobility(EComponentMobility::Movable);
			LC->SetIntensity(7.5f);
			LC->SetAtmosphereSunLight(true);
		}
		CityWorld->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);
		ASkyLight* Sky = CityWorld->SpawnActor<ASkyLight>(FVector(0, 0, 5000), FRotator::ZeroRotator);
		if (Sky && Sky->GetLightComponent())
		{
			Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
			Sky->GetLightComponent()->bRealTimeCapture = true;
		}
		CityWorld->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 200), FRotator::ZeroRotator);

		APostProcessVolume* PPV = CityWorld->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator);
		PPV->bUnbound = true;

		// PlayerStart at Jhanda Chowk
		CityWorld->SpawnActor<APlayerStart>(FVector(-33590.0f, 14398.0f, 140.0f), FRotator::ZeroRotator);

		const FString MapFile = FPackageName::LongPackageNameToFilename(TEXT("/Game/Maps/HazaribaghCity"), FPackageName::GetMapPackageExtension());
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		UPackage::SavePackage(MapPkg, CityWorld, *MapFile, SaveArgs);
		UE_LOG(LogHG, Log, TEXT("Saved World Partition map: %s"), *MapFile);
		CityWorld->CleanupWorld();
		CityWorld->DestroyWorld(false);
	}

	UE_LOG(LogHG, Log, TEXT("=== HGCityBuilderCommandlet finished successfully ==="));
	return 0;
#else
	return 0;
#endif
}
