// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGCityLoader.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "LidarPointCloud.h"
#include "LidarPointCloudActor.h"
#include "LidarPointCloudComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace HGVoxelCityHelper
{
	static uint32 Hash2D(int32 X, int32 Y, uint32 Salt = 0)
	{
		uint32 H = static_cast<uint32>(X * 73856093) ^ static_cast<uint32>(Y * 19349663) ^ (Salt * 83492791u);
		H ^= H >> 16;
		H *= 0x7feb352du;
		H ^= H >> 15;
		H *= 0x846ca68bu;
		H ^= H >> 16;
		return H;
	}

	static EHGVoxelBlock PickBuildingWallMaterial(uint32 Seed, bool bMarket)
	{
		static const EHGVoxelBlock MarketPalette[6] = {
			EHGVoxelBlock::PlasterCream,
			EHGVoxelBlock::PlasterYellow,
			EHGVoxelBlock::PlasterPink,
			EHGVoxelBlock::Brick,
			EHGVoxelBlock::PlasterBlue,
			EHGVoxelBlock::PlasterWhite
		};
		static const EHGVoxelBlock UrbanPalette[7] = {
			EHGVoxelBlock::PlasterCream,
			EHGVoxelBlock::PlasterPink,
			EHGVoxelBlock::PlasterBlue,
			EHGVoxelBlock::PlasterMint,
			EHGVoxelBlock::PlasterYellow,
			EHGVoxelBlock::PlasterWhite,
			EHGVoxelBlock::Brick
		};
		return bMarket ? MarketPalette[Seed % 6] : UrbanPalette[Seed % 7];
	}

	static float DistSqPointToSeg2D(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const float LenSq = AB.SizeSquared();
		if (LenSq < 1e-4f) return FVector2D::DistSquared(P, A);
		const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / LenSq, 0.0f, 1.0f);
		return FVector2D::DistSquared(P, A + AB * T);
	}

	static bool PointInPoly2D(const FVector2D& Pt, const TArray<FVector2D>& Poly)
	{
		bool bInside = false;
		const int32 N = Poly.Num();
		for (int32 i = 0, j = N - 1; i < N; j = i++)
		{
			const bool CondY = (Poly[i].Y > Pt.Y) != (Poly[j].Y > Pt.Y);
			if (CondY)
			{
				const double XInt = (Poly[j].X - Poly[i].X) * (Pt.Y - Poly[i].Y) / (Poly[j].Y - Poly[i].Y + 1e-6) + Poly[i].X;
				if (Pt.X < XInt) bInside = !bInside;
			}
		}
		return bInside;
	}
}

AHGCityLoader::AHGCityLoader()
{
	PrimaryActorTick.bCanEverTick = true;
	// v1.1: tick every frame so the streaming queue can build ONE sector per frame (smooth), instead of
	// a 0.2 s tick that built a whole ring at once. The lamp update stays throttled to 0.2 s below.
	PrimaryActorTick.TickInterval = 0.0f;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	// Solid thick flat Z=0 collider spanning full +-26 km district so highway drives & AI never tunnel
	FlatGroundCollider = CreateDefaultSubobject<UBoxComponent>(TEXT("FlatGroundCollider"));
	FlatGroundCollider->SetupAttachment(RootScene);
	FlatGroundCollider->SetBoxExtent(FVector(2600000.0f, 2600000.0f, 2000.0f));
	FlatGroundCollider->SetRelativeLocation(FVector(0.0f, 0.0f, -2000.0f));
	FlatGroundCollider->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	FlatGroundCollider->SetHiddenInGame(true);
}

void AHGCityLoader::BeginPlay()
{
	Super::BeginPlay();
	BuildRuntimeCityWorld();
}

void AHGCityLoader::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bBuilt) return;

	FVector FocusLoc = FVector(-35973.0f, 16832.0f, 0.0f);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		if (PC->PlayerCameraManager && !PC->PlayerCameraManager->GetCameraLocation().IsNearlyZero())
		{
			FocusLoc = PC->PlayerCameraManager->GetCameraLocation();
		}
		else if (APawn* P = PC->GetPawn())
		{
			FocusLoc = P->GetActorLocation();
		}
	}

	UpdateStreamingRegions(FocusLoc, ActiveRegionRadius);
	ProcessStreamingQueue(1);
	UpdateSkyTraffic(DeltaTime, FocusLoc);

	LampUpdateAccumSec += DeltaTime;
	if (LampUpdateAccumSec >= 0.2f)
	{
		LampUpdateAccumSec = 0.0f;
		UpdateNightStreetlampLights(FocusLoc);
	}
}

void AHGCityLoader::UpdateSkyTraffic(float DeltaTime, const FVector& FocusLoc)
{
	constexpr int32 NumCars = 28;
	if (!VoxelCubeMesh || NeonMaterials.Num() < 3) return;

	if (SkyCarParts.Num() == 0)
	{
		UMaterialInterface* BodyMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_CharacterBlock.MV_CharacterBlock"));
		UMaterialInterface* Mats[4] = { BodyMat, NeonMaterials[0], NeonMaterials[1], NeonMaterials[2] };
		for (int32 Part = 0; Part < 4; ++Part)
		{
			UInstancedStaticMeshComponent* Comp = NewObject<UInstancedStaticMeshComponent>(this);
			Comp->SetupAttachment(RootScene);
			Comp->SetStaticMesh(VoxelCubeMesh);
			if (Mats[Part]) Comp->SetMaterial(0, Mats[Part]);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetCastShadow(false);
			for (int32 i = 0; i < NumCars; ++i) Comp->AddInstance(FTransform::Identity);
			Comp->RegisterComponent();
			SkyCarParts.Add(Comp);
		}
		if (BodyMat)
		{
			if (UMaterialInstanceDynamic* Dyn = SkyCarParts[0]->CreateAndSetMaterialInstanceDynamicFromMaterial(0, BodyMat))
			{
				Dyn->SetVectorParameterValue(TEXT("BlockTint"), FLinearColor(0.05f, 0.05f, 0.12f));
			}
		}
	}

	SkyTrafficTime += DeltaTime;
	// Keeps a coordinate within half a range of the camera; the jump happens ~500 m away, out of notice
	auto WrapNear = [](double Value, double Center, double Range)
	{
		return Value + FMath::RoundToDouble((Center - Value) / Range) * Range;
	};

	for (int32 i = 0; i < NumCars; ++i)
	{
		const uint32 H = HGVoxelCityHelper::Hash2D(i, 71, 2172);
		const bool bAlongX = (i % 2) == 0;
		const double Dir = ((i / 2) % 2 == 0) ? 1.0 : -1.0;
		const double Speed = 1700.0 + (H % 900u);                                   // 61-94 km/h
		const double Lane = ((i / 4) - 3) * 14000.0 + Dir * 700.0;                  // sky lanes 140 m apart
		const double Along = (H % 110000u) + Dir * Speed * SkyTrafficTime;
		const double Alt = 4200.0 + (i % 5) * 850.0 + 60.0 * FMath::Sin(SkyTrafficTime * 0.7 + i); // 42-76 m, gentle bob
		const FVector Loc = bAlongX
			? FVector(WrapNear(Along, FocusLoc.X, 110000.0), WrapNear(Lane, FocusLoc.Y, 98000.0), Alt)
			: FVector(WrapNear(Lane, FocusLoc.X, 98000.0), WrapNear(Along, FocusLoc.Y, 110000.0), Alt);
		const FVector Fwd = bAlongX ? FVector(Dir, 0.0, 0.0) : FVector(0.0, Dir, 0.0);
		const FRotator Rot = Fwd.Rotation();
		const bool bLast = (i == NumCars - 1);
		SkyCarParts[0]->UpdateInstanceTransform(i, FTransform(Rot, Loc, FVector(4.4, 1.9, 0.9)), true, bLast, true);
		SkyCarParts[1]->UpdateInstanceTransform(i, FTransform(Rot, Loc - FVector(0, 0, 55), FVector(3.6, 1.5, 0.14)), true, bLast, true);
		SkyCarParts[2]->UpdateInstanceTransform(i, FTransform(Rot, Loc - Fwd * 225.0, FVector(0.14, 1.7, 0.25)), true, bLast, true);
		SkyCarParts[3]->UpdateInstanceTransform(i, FTransform(Rot, Loc + Fwd * 225.0, FVector(0.14, 1.5, 0.20)), true, bLast, true);
	}
}

void AHGCityLoader::BuildRuntimeCityWorld()
{
	if (bBuilt || !GetWorld()) return;
	bBuilt = true;

	// Remove any leftover non-voxel static mesh actors from older map saves
	{
		TArray<AActor*> OldStaticActors;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AStaticMeshActor::StaticClass(), OldStaticActors);
		for (AActor* A : OldStaticActors)
		{
			if (A && A != this) A->Destroy();
		}
	}

	LoadVoxelAssets();
	LoadReal3DAssets();
	GenerateCityLayoutFromOsm();
	if (UHGCityDataSubsystem* SharedCity = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
	{
		SharedCity->ReleaseCachedOsmRoot();
	}
	BuildStaticMacroAndCloudHISMs();
	SpawnAtmosphereAndLighting();

	if (ULidarPointCloud* Cloud = LoadObject<ULidarPointCloud>(nullptr, TEXT("/Game/City/PC_HazaribaghSkyline.PC_HazaribaghSkyline")))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ALidarPointCloudActor* CloudActor = GetWorld()->SpawnActor<ALidarPointCloudActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			CloudActor->SetPointCloud(Cloud);
			CloudActor->SetActorEnableCollision(false);
			if (ULidarPointCloudComponent* Comp = CloudActor->GetPointCloudComponent())
			{
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
	}

	if (UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->RefreshSceneActors();
	}

	ForceStreamAroundLocation(FVector(-33561.0f, 16832.0f, 0.0f));

	UE_LOG(LogHG, Log, TEXT("AHGCityLoader built 50km Voxel Hazaribagh District: %d buildings across %d sectors (%d road segs, %d river segs)."),
		Buildings.Num(), SectorToBuildings.Num(), MacroRoadSegments.Num(), MacroRiverSegments.Num());
}

void AHGCityLoader::LoadVoxelAssets()
{
	VoxelCubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/City/Voxel/SM_VoxelCube.SM_VoxelCube"));
	if (!VoxelCubeMesh)
	{
		VoxelCubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}

	BlockMaterials.SetNum(HGVoxelInfo::BlockCount);
	MacroBuildingMaterials.SetNum(HGVoxelInfo::BlockCount);
	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		const FString Suffix = HGVoxelInfo::GetBlockAssetSuffix(static_cast<EHGVoxelBlock>(i));
		const FString MatPath = FString::Printf(TEXT("/Game/City/Voxel/Materials/MV_%s.MV_%s"), *Suffix, *Suffix);
		BlockMaterials[i] = LoadObject<UMaterialInterface>(nullptr, *MatPath);

		const bool bMacroWall = (i == static_cast<int32>(EHGVoxelBlock::Brick) ||
			(i >= static_cast<int32>(EHGVoxelBlock::PlasterCream) && i <= static_cast<int32>(EHGVoxelBlock::PlasterWhite)));
		if (bMacroWall)
		{
			const FString MacroPath = FString::Printf(TEXT("/Game/City/Voxel/Materials/MV_Macro_%s.MV_Macro_%s"), *Suffix, *Suffix);
			MacroBuildingMaterials[i] = LoadObject<UMaterialInterface>(nullptr, *MacroPath);
		}
	}

	CloudMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_VoxelCloud.MV_VoxelCloud"));
	NightSkyDomeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_NightSkyDome.MV_NightSkyDome"));
	MoonMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_VoxelMoon.MV_VoxelMoon"));
	StarMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_VoxelStar.MV_VoxelStar"));

	// v1.1 neon palette (cyan, magenta, amber, lime). Generated by HGCityBuilderCommandlet; if the
	// commandlet hasn't been re-run yet, fall back to the existing emissive streetlight material.
	static const TCHAR* NeonNames[] = { TEXT("MV_NeonCyan"), TEXT("MV_NeonMagenta"), TEXT("MV_NeonAmber"), TEXT("MV_NeonLime") };
	NeonMaterials.Reset();
	for (const TCHAR* Name : NeonNames)
	{
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/City/Voxel/Materials/%s.%s"), Name, Name));
		if (!M) M = BlockMaterials[static_cast<int32>(EHGVoxelBlock::StreetlightLamp)];
		if (M) NeonMaterials.Add(M);
	}
}

void AHGCityLoader::GenerateCityLayoutFromOsm()
{
	GroundGrid.Init(static_cast<uint8>(EHGVoxelBlock::Grass), GridSizeM * GridSizeM);
	OccGrid.Init(0, GridSizeM * GridSizeM);

	for (int32 y = -GridHalfM; y < GridHalfM; y += 2)
	{
		for (int32 x = -GridHalfM; x < GridHalfM; x += 2)
		{
			if ((HGVoxelCityHelper::Hash2D(x, y, 17) % 13) == 0)
			{
				GroundGrid[GridIdx(x, y)] = static_cast<uint8>(EHGVoxelBlock::Dirt);
			}
		}
	}

	auto AddProp = [this](int32 X, int32 Y, int32 Z, EHGVoxelBlock Block)
	{
		if (!InWorldBounds(X, Y)) return;
		const int32 SX = FMath::FloorToInt(static_cast<float>(X) / SectorSizeM);
		const int32 SY = FMath::FloorToInt(static_cast<float>(Y) / SectorSizeM);
		SectorToProps.FindOrAdd(FIntPoint(SX, SY)).Add({ X, Y, Z, static_cast<uint8>(Block) });
	};

	auto IndexSegmentToSectors = [this](TMap<FIntPoint, TArray<FHGSectorSegment2D>>& DestMap, const FHGSectorSegment2D& Seg, float PadM)
	{
		const int32 MinX = FMath::FloorToInt(FMath::Min(Seg.A.X, Seg.B.X) - PadM);
		const int32 MaxX = FMath::CeilToInt(FMath::Max(Seg.A.X, Seg.B.X) + PadM);
		const int32 MinY = FMath::FloorToInt(FMath::Min(Seg.A.Y, Seg.B.Y) - PadM);
		const int32 MaxY = FMath::CeilToInt(FMath::Max(Seg.A.Y, Seg.B.Y) + PadM);
		const int32 SX0 = FMath::FloorToInt(static_cast<float>(MinX) / SectorSizeM);
		const int32 SX1 = FMath::FloorToInt(static_cast<float>(MaxX) / SectorSizeM);
		const int32 SY0 = FMath::FloorToInt(static_cast<float>(MinY) / SectorSizeM);
		const int32 SY1 = FMath::FloorToInt(static_cast<float>(MaxY) / SectorSizeM);
		for (int32 sy = SY0; sy <= SY1; ++sy)
		{
			for (int32 sx = SX0; sx <= SX1; ++sx)
			{
				DestMap.FindOrAdd(FIntPoint(sx, sy)).Add(Seg);
			}
		}
	};

	auto IndexPolygonToSectors = [this](TMap<FIntPoint, TArray<int32>>& DestMap, TArray<FHGSectorPolygon2D>& Storage, FHGSectorPolygon2D&& Poly, float PadM) -> int32
	{
		const int32 SX0 = FMath::FloorToInt(static_cast<float>(Poly.BoundsM.Min.X - PadM) / SectorSizeM);
		const int32 SX1 = FMath::FloorToInt(static_cast<float>(Poly.BoundsM.Max.X + PadM) / SectorSizeM);
		const int32 SY0 = FMath::FloorToInt(static_cast<float>(Poly.BoundsM.Min.Y - PadM) / SectorSizeM);
		const int32 SY1 = FMath::FloorToInt(static_cast<float>(Poly.BoundsM.Max.Y + PadM) / SectorSizeM);
		const int32 PolyIdx = Storage.Add(MoveTemp(Poly));
		for (int32 sy = SY0; sy <= SY1; ++sy)
		{
			for (int32 sx = SX0; sx <= SX1; ++sx)
			{
				DestMap.FindOrAdd(FIntPoint(sx, sy)).Add(PolyIdx);
			}
		}
		return PolyIdx;
	};

	// v2.0 RELEASE BLOCKER FIX: Keep EVERY building (OSM, POI, synthesized core, macro far shell)
	// at least 25 m clear of ALL 21 landmarks, mission starts, markers & vehicle spawns!
	TArray<FVector2D> LandmarkKeepClearM;
	if (UHGCityDataSubsystem* KeepCD = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr)
	{
		LandmarkKeepClearM.Reserve(KeepCD->GetLandmarks().Num() + 4);
		for (const FHGLandmark& LM : KeepCD->GetLandmarks())
		{
			LandmarkKeepClearM.Emplace(LM.Location.X / 100.0, LM.Location.Y / 100.0);
		}
	}
	LandmarkKeepClearM.Emplace(-335.61, 143.98);  // Jhanda Chowk
	LandmarkKeepClearM.Emplace(-172.89, 664.50);  // Hazaribagh Bus Stand (M01)
	LandmarkKeepClearM.Emplace( 201.00, -838.00); // Jheel Shoreline Pavilion
	LandmarkKeepClearM.Emplace(-579.70, 55.38);   // Bara Bazar Gate

	auto RegisterBuilding = [this, &LandmarkKeepClearM](const FHGVoxelBuildingDef& B) -> int32
	{
		for (const FVector2D& KC : LandmarkKeepClearM)
		{
			const float DX = FMath::Max3(static_cast<float>(B.MinX) - static_cast<float>(KC.X), 0.0f, static_cast<float>(KC.X) - static_cast<float>(B.MaxX + 1));
			const float DY = FMath::Max3(static_cast<float>(B.MinY) - static_cast<float>(KC.Y), 0.0f, static_cast<float>(KC.Y) - static_cast<float>(B.MaxY + 1));
			if (DX * DX + DY * DY < 25.0f * 25.0f)
			{
				return INDEX_NONE;
			}
		}
		const int32 Idx = Buildings.Add(B);
		const int32 SX0 = FMath::FloorToInt(static_cast<float>(B.MinX) / SectorSizeM);
		const int32 SX1 = FMath::FloorToInt(static_cast<float>(B.MaxX) / SectorSizeM);
		const int32 SY0 = FMath::FloorToInt(static_cast<float>(B.MinY) / SectorSizeM);
		const int32 SY1 = FMath::FloorToInt(static_cast<float>(B.MaxY) / SectorSizeM);
		for (int32 sy = SY0; sy <= SY1; ++sy)
		{
			for (int32 sx = SX0; sx <= SX1; ++sx)
			{
				SectorToBuildings.FindOrAdd(FIntPoint(sx, sy)).Add(Idx);
			}
		}
		return Idx;
	};

	auto IsCoreFootprintFree = [this](int32 MinX, int32 MinY, int32 MaxX, int32 MaxY, int32 Margin) -> bool
	{
		for (int32 y = MinY - Margin; y <= MaxY + Margin; ++y)
		{
			for (int32 x = MinX - Margin; x <= MaxX + Margin; ++x)
			{
				if (InGrid(x, y) && OccGrid[GridIdx(x, y)] != 0)
				{
					return false;
				}
			}
		}
		return true;
	};

	auto DetectRoadFacingDirection = [this](int32 MinX, int32 MinY, int32 MaxX, int32 MaxY) -> uint8
	{
		const int32 CX = (MinX + MaxX) / 2;
		const int32 CY = (MinY + MaxY) / 2;
		for (int32 Step = 1; Step <= 24; ++Step)
		{
			if (InGrid(MaxX + Step, CY) && GroundGrid[GridIdx(MaxX + Step, CY)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 0;
			if (InGrid(MinX - Step, CY) && GroundGrid[GridIdx(MinX - Step, CY)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 1;
			if (InGrid(CX, MaxY + Step) && GroundGrid[GridIdx(CX, MaxY + Step)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 2;
			if (InGrid(CX, MinY - Step) && GroundGrid[GridIdx(CX, MinY - Step)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 3;
		}
		return static_cast<uint8>(HGVoxelCityHelper::Hash2D(CX, CY, 33) % 4);
	};

	// Step 5: Reuse the already-parsed 68 MB OSM DOM from UHGCityDataSubsystem (parse once, not twice!).
	TSharedPtr<FJsonObject> Root;
	UHGCityDataSubsystem* SharedCity = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (SharedCity && SharedCity->GetCachedOsmRoot().IsValid())
	{
		Root = SharedCity->GetCachedOsmRoot();
		UE_LOG(LogHG, Log, TEXT("AHGCityLoader reusing shared OSM JSON DOM from UHGCityDataSubsystem (zero duplicate parse)."));
	}
	else
	{
		FString JsonText;
		for (const FString& Candidate : {
			FPaths::ProjectContentDir() / TEXT("Data/hazaribagh_osm.json"),
			FPaths::ProjectDir() / TEXT("Data/hazaribagh_osm.json") })
		{
			if (FFileHelper::LoadFileToString(JsonText, *Candidate))
			{
				UE_LOG(LogHG, Log, TEXT("AHGCityLoader fallback read OSM layout from: %s"), *Candidate);
				break;
			}
		}
		if (!JsonText.IsEmpty())
		{
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
			FJsonSerializer::Deserialize(Reader, Root);
		}
	}
	if (!Root.IsValid())
	{
		UE_LOG(LogHG, Error, TEXT("AHGCityLoader failed to load hazaribagh_osm.json!"));
		return;
	}

	// A. Water polygons (Hazaribagh Jheel, Chharwa Dam, district ponds)
	if (const TArray<TSharedPtr<FJsonValue>>* WaterArr = nullptr; Root->TryGetArrayField(TEXT("water"), WaterArr))
	{
		for (const TSharedPtr<FJsonValue>& WV : *WaterArr)
		{
			const TSharedPtr<FJsonObject>& WO = WV->AsObject();
			if (!WO.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Poly = WO->GetArrayField(TEXT("polygon"));
			if (Poly.Num() < 3) continue;

			FHGSectorPolygon2D SecPoly;
			for (const TSharedPtr<FJsonValue>& PV : Poly)
			{
				const auto& XY = PV->AsArray();
				if (XY.Num() < 2) continue;
				const FVector2D PtM(XY[0]->AsNumber() / 100.0, XY[1]->AsNumber() / 100.0);
				SecPoly.PtsM.Add(PtM);
				SecPoly.BoundsM += PtM;
			}
			if (SecPoly.PtsM.Num() < 3) continue;
			const int32 WaterIdx = IndexPolygonToSectors(SectorToWaterPolys, WaterPolys, MoveTemp(SecPoly), 3.0f);
			const FHGSectorPolygon2D& StoredWater = WaterPolys[WaterIdx];

			const int32 MinX = FMath::Clamp(FMath::FloorToInt(StoredWater.BoundsM.Min.X), -GridHalfM, GridHalfM - 1);
			const int32 MaxX = FMath::Clamp(FMath::CeilToInt(StoredWater.BoundsM.Max.X), -GridHalfM, GridHalfM - 1);
			const int32 MinY = FMath::Clamp(FMath::FloorToInt(StoredWater.BoundsM.Min.Y), -GridHalfM, GridHalfM - 1);
			const int32 MaxY = FMath::Clamp(FMath::CeilToInt(StoredWater.BoundsM.Max.Y), -GridHalfM, GridHalfM - 1);
			if (MinX <= MaxX && MinY <= MaxY)
			{
				for (int32 y = MinY; y <= MaxY; ++y)
				{
					for (int32 x = MinX; x <= MaxX; ++x)
					{
						if (HGVoxelCityHelper::PointInPoly2D(FVector2D(x + 0.5, y + 0.5), StoredWater.PtsM))
						{
							GroundGrid[GridIdx(x, y)] = static_cast<uint8>(EHGVoxelBlock::Water);
							OccGrid[GridIdx(x, y)] = 1;
						}
					}
				}
			}
		}
	}

	// B1. Rivers & Streams across +-25 km (Barakar River, Mohana, Kewta Nadi, Konar tributaries)
	if (const TArray<TSharedPtr<FJsonValue>>* RiversArr = nullptr; Root->TryGetArrayField(TEXT("rivers"), RiversArr))
	{
		for (const TSharedPtr<FJsonValue>& RV : *RiversArr)
		{
			const TSharedPtr<FJsonObject>& RO = RV->AsObject();
			if (!RO.IsValid()) continue;
			const float WidthCm = RO->HasField(TEXT("width_cm")) ? static_cast<float>(RO->GetNumberField(TEXT("width_cm"))) : 1200.0f;
			const float HalfWidthM = FMath::Clamp(WidthCm / 200.0f, 2.5f, 11.0f);
			const TArray<TSharedPtr<FJsonValue>>& Pts = RO->GetArrayField(TEXT("points"));

			for (int32 i = 0; i < Pts.Num() - 1; ++i)
			{
				const auto& A = Pts[i]->AsArray();
				const auto& B = Pts[i + 1]->AsArray();
				if (A.Num() < 2 || B.Num() < 2) continue;

				FHGSectorSegment2D Seg;
				Seg.A = FVector2D(A[0]->AsNumber() / 100.0, A[1]->AsNumber() / 100.0);
				Seg.B = FVector2D(B[0]->AsNumber() / 100.0, B[1]->AsNumber() / 100.0);
				Seg.HalfWidthM = HalfWidthM;
				IndexSegmentToSectors(SectorToRivers, Seg, HalfWidthM + 3.0f);
				MacroRiverSegments.Add(Seg);
			}
		}
	}

	// B2. Reserve Forests & Wildlife Sanctuary across +-25 km (Hazaribag WLS, Canary Woods, etc.)
	if (const TArray<TSharedPtr<FJsonValue>>* ForestsArr = nullptr; Root->TryGetArrayField(TEXT("forests"), ForestsArr))
	{
		for (const TSharedPtr<FJsonValue>& FV : *ForestsArr)
		{
			const TSharedPtr<FJsonObject>& FO = FV->AsObject();
			if (!FO.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Poly = FO->GetArrayField(TEXT("polygon"));
			if (Poly.Num() < 3) continue;

			FHGSectorPolygon2D SecPoly;
			for (const TSharedPtr<FJsonValue>& PV : Poly)
			{
				const auto& XY = PV->AsArray();
				if (XY.Num() < 2) continue;
				const FVector2D PtM(XY[0]->AsNumber() / 100.0, XY[1]->AsNumber() / 100.0);
				SecPoly.PtsM.Add(PtM);
				SecPoly.BoundsM += PtM;
			}
			if (SecPoly.PtsM.Num() >= 3)
			{
				IndexPolygonToSectors(SectorToForestPolys, ForestPolys, MoveTemp(SecPoly), 4.0f);
			}
		}
	}

	// B3. Connected OSM Road Network across +-25 km -> per-sector index + core urban raster
	if (const TArray<TSharedPtr<FJsonValue>>* RoadsArr = nullptr; Root->TryGetArrayField(TEXT("roads"), RoadsArr))
	{
		for (const TSharedPtr<FJsonValue>& RV : *RoadsArr)
		{
			const TSharedPtr<FJsonObject>& RO = RV->AsObject();
			if (!RO.IsValid()) continue;
			const float WidthCm = static_cast<float>(RO->GetNumberField(TEXT("width_cm")));
			const int32 HalfRoad = FMath::Clamp(FMath::CeilToInt(WidthCm / 200.0f), 2, 6);
			const bool bYellowDivider = (WidthCm >= 1000.0f);
			const bool bWhiteDashes = (!bYellowDivider && WidthCm >= 560.0f);
			const TArray<TSharedPtr<FJsonValue>>& Pts = RO->GetArrayField(TEXT("points"));

			float CumDistM = 0.0f;
			for (int32 i = 0; i < Pts.Num() - 1; ++i)
			{
				const auto& A = Pts[i]->AsArray();
				const auto& B = Pts[i + 1]->AsArray();
				if (A.Num() < 2 || B.Num() < 2) continue;

				FHGSectorSegment2D Seg;
				Seg.A = FVector2D(A[0]->AsNumber() / 100.0, A[1]->AsNumber() / 100.0);
				Seg.B = FVector2D(B[0]->AsNumber() / 100.0, B[1]->AsNumber() / 100.0);
				Seg.HalfWidthM = static_cast<float>(HalfRoad);
				Seg.bYellowDivider = bYellowDivider;
				Seg.bWhiteDashes = bWhiteDashes;
				Seg.CumDistStartM = CumDistM;
				CumDistM += static_cast<float>(FVector2D::Distance(Seg.A, Seg.B));

				IndexSegmentToSectors(SectorToRoads, Seg, Seg.HalfWidthM + 4.0f);
				if (FVector2D::DistSquared(Seg.A, Seg.B) >= 4.0f)
				{
					MacroRoadSegments.Add(Seg);
				}

				// Stamp core city roads into GroundGrid/OccGrid so procedural infill never covers streets
				const int32 Pad = HalfRoad + 2;
				const int32 SMinX = FMath::FloorToInt(FMath::Min(Seg.A.X, Seg.B.X)) - Pad;
				const int32 SMaxX = FMath::CeilToInt(FMath::Max(Seg.A.X, Seg.B.X)) + Pad;
				const int32 SMinY = FMath::FloorToInt(FMath::Min(Seg.A.Y, Seg.B.Y)) - Pad;
				const int32 SMaxY = FMath::CeilToInt(FMath::Max(Seg.A.Y, Seg.B.Y)) + Pad;
				if (SMaxX >= -GridHalfM && SMinX < GridHalfM && SMaxY >= -GridHalfM && SMinY < GridHalfM)
				{
					const float SegLen = FVector2D::Distance(Seg.A, Seg.B);
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(SegLen * 1.3f));
					const int32 Curb = HalfRoad + 2;
					for (int32 s = 0; s <= Steps; ++s)
					{
						const FVector2D Pt = FMath::Lerp(Seg.A, Seg.B, static_cast<float>(s) / Steps);
						const int32 CX = FMath::RoundToInt(Pt.X);
						const int32 CY = FMath::RoundToInt(Pt.Y);
						for (int32 dy = -Curb; dy <= Curb; ++dy)
						{
							for (int32 dx = -Curb; dx <= Curb; ++dx)
							{
								const int32 D2 = dx * dx + dy * dy;
								const int32 GX = CX + dx, GY = CY + dy;
								if (!InGrid(GX, GY)) continue;
								if (D2 <= HalfRoad * HalfRoad)
								{
									uint8& Cell = GroundGrid[GridIdx(GX, GY)];
									if (Cell != static_cast<uint8>(EHGVoxelBlock::RoadMarkYellow) &&
										Cell != static_cast<uint8>(EHGVoxelBlock::RoadMarkWhite))
									{
										Cell = static_cast<uint8>(EHGVoxelBlock::Asphalt);
									}
									OccGrid[GridIdx(GX, GY)] = 1;
								}
								else if (D2 <= Curb * Curb)
								{
									uint8& Cell = GroundGrid[GridIdx(GX, GY)];
									if (Cell == static_cast<uint8>(EHGVoxelBlock::Grass) || Cell == static_cast<uint8>(EHGVoxelBlock::Dirt))
									{
										Cell = static_cast<uint8>(EHGVoxelBlock::FootpathStone);
										OccGrid[GridIdx(GX, GY)] = 1;
									}
								}
							}
						}
						if (InGrid(CX, CY))
						{
							if (bYellowDivider) GroundGrid[GridIdx(CX, CY)] = static_cast<uint8>(EHGVoxelBlock::RoadMarkYellow);
							else if (bWhiteDashes && (s % 6 < 3)) GroundGrid[GridIdx(CX, CY)] = static_cast<uint8>(EHGVoxelBlock::RoadMarkWhite);
						}
					}
				}
			}
		}
	}

	// C. Core Landmark Plazas (Jhanda Chowk, Bara Bazar, Canary Hill Watchtower)
	{
		const int32 PX = -336, PY = 152;
		for (int32 dy = -6; dy <= 6; ++dy)
		{
			for (int32 dx = -6; dx <= 6; ++dx)
			{
				const int32 GX = PX + dx, GY = PY + dy;
				if (InGrid(GX, GY) && GroundGrid[GridIdx(GX, GY)] != static_cast<uint8>(EHGVoxelBlock::Asphalt))
				{
					GroundGrid[GridIdx(GX, GY)] = static_cast<uint8>(EHGVoxelBlock::FootpathStone);
					OccGrid[GridIdx(GX, GY)] = 1;
				}
			}
		}
		for (int32 dy = -1; dy <= 1; ++dy)
			for (int32 dx = -1; dx <= 1; ++dx)
				AddProp(PX + dx, PY + dy, 1, EHGVoxelBlock::Brick);
		for (int32 z = 2; z <= 12; ++z) AddProp(PX, PY, z, EHGVoxelBlock::Concrete);
		AddProp(PX + 1, PY, 12, EHGVoxelBlock::PlasterYellow);
		AddProp(PX + 2, PY, 12, EHGVoxelBlock::PlasterYellow);
		AddProp(PX + 1, PY, 11, EHGVoxelBlock::PlasterWhite);
		AddProp(PX + 2, PY, 11, EHGVoxelBlock::PlasterWhite);
		AddProp(PX + 1, PY, 10, EHGVoxelBlock::PlasterMint);
		AddProp(PX + 2, PY, 10, EHGVoxelBlock::PlasterMint);
		AddProp(PX - 4, PY - 3, 1, EHGVoxelBlock::TreeLog);
		AddProp(PX - 4, PY - 1, 1, EHGVoxelBlock::TreeLog);
		AddProp(PX - 4, PY - 2, 1, EHGVoxelBlock::Signboard);
		AddProp(PX - 4, PY - 3, 2, EHGVoxelBlock::AwningStriped);
		AddProp(PX - 4, PY - 2, 2, EHGVoxelBlock::AwningStriped);
		AddProp(PX - 4, PY - 1, 2, EHGVoxelBlock::AwningStriped);
	}
	{
		const int32 BX = -580, BY = 55;
		for (int32 dy = -14; dy <= 14; ++dy)
		{
			for (int32 dx = -14; dx <= 14; ++dx)
			{
				const int32 GX = BX + dx, GY = BY + dy;
				if (InGrid(GX, GY) && GroundGrid[GridIdx(GX, GY)] != static_cast<uint8>(EHGVoxelBlock::Asphalt) &&
					GroundGrid[GridIdx(GX, GY)] != static_cast<uint8>(EHGVoxelBlock::RoadMarkWhite) &&
					GroundGrid[GridIdx(GX, GY)] != static_cast<uint8>(EHGVoxelBlock::RoadMarkYellow))
				{
					GroundGrid[GridIdx(GX, GY)] = static_cast<uint8>(EHGVoxelBlock::FootpathStone);
					OccGrid[GridIdx(GX, GY)] = 1;
				}
			}
		}
		for (int32 StallIdx = -2; StallIdx <= 2; ++StallIdx)
		{
			const int32 SX = BX + StallIdx * 5, SY = BY - 10;
			AddProp(SX - 1, SY, 1, EHGVoxelBlock::WoodDoor);
			AddProp(SX, SY, 1, EHGVoxelBlock::Signboard);
			AddProp(SX + 1, SY, 1, EHGVoxelBlock::ShopShutter);
			for (int32 dy = 0; dy <= 1; ++dy)
				for (int32 dx = -1; dx <= 1; ++dx)
					AddProp(SX + dx, SY + dy, 2, EHGVoxelBlock::AwningStriped);
		}
		for (int32 z = 1; z <= 3; ++z)
		{
			AddProp(BX - 12, BY - 3, z, EHGVoxelBlock::Brick);
			AddProp(BX - 12, BY + 3, z, EHGVoxelBlock::Brick);
		}
		for (int32 yArch = BY - 3; yArch <= BY + 3; ++yArch) AddProp(BX - 12, yArch, 4, EHGVoxelBlock::Signboard);
		AddProp(BX - 12, BY, 5, EHGVoxelBlock::StreetlightLamp);
	}
	{
		const int32 KX = 2136, KY = -78;
		for (int32 dy = -34; dy <= 34; ++dy)
		{
			for (int32 dx = -34; dx <= 34; ++dx)
			{
				if (dx * dx + dy * dy <= 34 * 34)
				{
					const int32 GX = KX + dx, GY = KY + dy;
					if (InGrid(GX, GY) && GroundGrid[GridIdx(GX, GY)] != static_cast<uint8>(EHGVoxelBlock::Asphalt))
					{
						OccGrid[GridIdx(GX, GY)] = 1;
						if (FMath::Abs(dx) <= 1 || FMath::Abs(dy) <= 1) GroundGrid[GridIdx(GX, GY)] = static_cast<uint8>(EHGVoxelBlock::Dirt);
					}
				}
			}
		}
		for (int32 z = 1; z <= 14; ++z)
		{
			for (int32 dy = -1; dy <= 2; ++dy)
			{
				for (int32 dx = -1; dx <= 2; ++dx)
				{
					const bool bEdge = (dx == -1 || dx == 2 || dy == -1 || dy == 2);
					if (!bEdge && z < 14) continue;
					const bool bWin = ((z == 11 || z == 12) && (dx == 0 || dx == 1 || dy == 0 || dy == 1));
					AddProp(KX + dx, KY + dy, z, bWin ? EHGVoxelBlock::GlassWindow : EHGVoxelBlock::Brick);
				}
			}
		}
		AddProp(KX, KY, 15, EHGVoxelBlock::Concrete);
		AddProp(KX, KY, 16, EHGVoxelBlock::StreetlightLamp);
	}

	// Parks reserve grass cleanly
	if (const TArray<TSharedPtr<FJsonValue>>* ParksArr = nullptr; Root->TryGetArrayField(TEXT("parks"), ParksArr))
	{
		for (const TSharedPtr<FJsonValue>& PV : *ParksArr)
		{
			const TSharedPtr<FJsonObject>& PO = PV->AsObject();
			if (!PO.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Poly = PO->GetArrayField(TEXT("polygon"));
			if (Poly.Num() < 3) continue;
			double MinXM = 1e9, MaxXM = -1e9, MinYM = 1e9, MaxYM = -1e9;
			for (const TSharedPtr<FJsonValue>& PtV : Poly)
			{
				const auto& XY = PtV->AsArray();
				if (XY.Num() < 2) continue;
				MinXM = FMath::Min(MinXM, XY[0]->AsNumber() / 100.0);
				MaxXM = FMath::Max(MaxXM, XY[0]->AsNumber() / 100.0);
				MinYM = FMath::Min(MinYM, XY[1]->AsNumber() / 100.0);
				MaxYM = FMath::Max(MaxYM, XY[1]->AsNumber() / 100.0);
			}
			for (int32 y = FMath::Clamp(FMath::RoundToInt(MinYM), -GridHalfM, GridHalfM - 1); y <= FMath::Clamp(FMath::RoundToInt(MaxYM), -GridHalfM, GridHalfM - 1); ++y)
			{
				for (int32 x = FMath::Clamp(FMath::RoundToInt(MinXM), -GridHalfM, GridHalfM - 1); x <= FMath::Clamp(FMath::RoundToInt(MaxXM), -GridHalfM, GridHalfM - 1); ++x)
				{
					if (OccGrid[GridIdx(x, y)] == 0)
					{
						GroundGrid[GridIdx(x, y)] = static_cast<uint8>(EHGVoxelBlock::Grass);
						OccGrid[GridIdx(x, y)] = 1;
					}
				}
			}
		}
	}

	// D. Buildings across ALL +-25 km (OSM urban buildings + district town/village buildings)
	auto IsDistrictFootprintClearOfRoads = [this](int32 X0, int32 Y0, int32 X1, int32 Y1) -> bool
	{
		const FVector2D Center((X0 + X1) * 0.5f, (Y0 + Y1) * 0.5f);
		const float HalfDiag = FMath::Max(FMath::Abs(X1 - X0), FMath::Abs(Y1 - Y0)) * 0.5f + 2.5f;
		const FIntPoint SC(FMath::FloorToInt(Center.X / SectorSizeM), FMath::FloorToInt(Center.Y / SectorSizeM));
		if (const TArray<FHGSectorSegment2D>* Segs = SectorToRoads.Find(SC))
		{
			for (const FHGSectorSegment2D& S : *Segs)
			{
				const float ClearR = S.HalfWidthM + HalfDiag;
				if (HGVoxelCityHelper::DistSqPointToSeg2D(Center, S.A, S.B) < ClearR * ClearR)
				{
					return false;
				}
			}
		}
		return true;
	};

	if (const TArray<TSharedPtr<FJsonValue>>* BldgsArr = nullptr; Root->TryGetArrayField(TEXT("buildings"), BldgsArr))
	{
		for (const TSharedPtr<FJsonValue>& BV : *BldgsArr)
		{
			const TSharedPtr<FJsonObject>& BO = BV->AsObject();
			if (!BO.IsValid()) continue;
			const TArray<TSharedPtr<FJsonValue>>& Poly = BO->GetArrayField(TEXT("polygon"));
			if (Poly.Num() < 3) continue;

			double MinXM = 1e9, MaxXM = -1e9, MinYM = 1e9, MaxYM = -1e9;
			for (const TSharedPtr<FJsonValue>& PV : Poly)
			{
				const auto& XY = PV->AsArray();
				if (XY.Num() < 2) continue;
				const double X = XY[0]->AsNumber() / 100.0;
				const double Y = XY[1]->AsNumber() / 100.0;
				MinXM = FMath::Min(MinXM, X); MaxXM = FMath::Max(MaxXM, X);
				MinYM = FMath::Min(MinYM, Y); MaxYM = FMath::Max(MaxYM, Y);
			}

			int32 X0 = FMath::RoundToInt(MinXM);
			int32 Y0 = FMath::RoundToInt(MinYM);
			int32 X1 = FMath::Max(X0 + 4, FMath::Min(X0 + 22, FMath::RoundToInt(MaxXM)));
			int32 Y1 = FMath::Max(Y0 + 4, FMath::Min(Y0 + 22, FMath::RoundToInt(MaxYM)));
			if (!InWorldBounds(X0, Y0) || !InWorldBounds(X1, Y1)) continue;

			const bool bInsideCore = InGrid(X0, Y0) && InGrid(X1, Y1);
			if (bInsideCore)
			{
				if (!IsCoreFootprintFree(X0, Y0, X1, Y1, 0)) continue;
				for (int32 y = Y0; y <= Y1; ++y)
					for (int32 x = X0; x <= X1; ++x)
						OccGrid[GridIdx(x, y)] = 2;
			}
			else if (!IsDistrictFootprintClearOfRoads(X0, Y0, X1, Y1))
			{
				continue;
			}

			const uint32 Seed = HGVoxelCityHelper::Hash2D(X0, Y0, 91);
			int32 Floors = 2 + static_cast<int32>(Seed % 4);
			if (BO->HasField(TEXT("levels"))) Floors = FMath::Clamp(static_cast<int32>(BO->GetNumberField(TEXT("levels"))), 2, 5);
			const FString Cat = BO->HasField(TEXT("category")) ? BO->GetStringField(TEXT("category")) : TEXT("residential");
			const bool bMarket = BO->GetStringField(TEXT("type")).Equals(TEXT("market")) || Cat.Equals(TEXT("commercial"));

			uint8 WallMat = static_cast<uint8>(HGVoxelCityHelper::PickBuildingWallMaterial(Seed, bMarket));
			if (Cat.Equals(TEXT("hospital"))) WallMat = static_cast<uint8>(EHGVoxelBlock::PlasterWhite);
			else if (Cat.Equals(TEXT("university")) || Cat.Equals(TEXT("school"))) WallMat = static_cast<uint8>(EHGVoxelBlock::Brick);
			else if (Cat.Equals(TEXT("temple"))) WallMat = static_cast<uint8>(EHGVoxelBlock::PlasterYellow);
			else if (Cat.Equals(TEXT("church"))) WallMat = static_cast<uint8>(EHGVoxelBlock::PlasterWhite);
			else if (Cat.Equals(TEXT("mosque"))) WallMat = static_cast<uint8>(EHGVoxelBlock::PlasterMint);

			FHGVoxelBuildingDef B;
			B.MinX = X0; B.MinY = Y0; B.MaxX = X1; B.MaxY = Y1;
			B.Floors = Floors;
			B.WallBlock = WallMat;
			B.DoorFace = DetectRoadFacingDirection(X0, Y0, X1, Y1);
			B.bHasShopShutter = bMarket || Cat.Equals(TEXT("hospital")) || ((Seed % 3) == 0);
			B.bHasAwning = bMarket || Cat.Equals(TEXT("hospital"));
			B.bHasWaterTank = (!Cat.Equals(TEXT("temple")) && !Cat.Equals(TEXT("church")) && !Cat.Equals(TEXT("mosque"))) && ((Seed % 5) != 0);
			RegisterBuilding(B);

			const int32 CX = (X0 + X1) / 2, CY = (Y0 + Y1) / 2, RoofZ = Floors * 3 + 1;
			if (Cat.Equals(TEXT("temple")))
			{
				AddProp(CX, CY, RoofZ + 1, EHGVoxelBlock::PlasterYellow);
				AddProp(CX, CY, RoofZ + 2, EHGVoxelBlock::PlasterYellow);
				AddProp(CX, CY, RoofZ + 3, EHGVoxelBlock::Brick);
			}
			else if (Cat.Equals(TEXT("church")))
			{
				AddProp(CX, CY, RoofZ + 1, EHGVoxelBlock::Brick);
				AddProp(CX, CY, RoofZ + 2, EHGVoxelBlock::Brick);
				AddProp(CX, CY, RoofZ + 3, EHGVoxelBlock::PlasterWhite);
				AddProp(CX, CY, RoofZ + 4, EHGVoxelBlock::StreetlightLamp);
			}
			else if (Cat.Equals(TEXT("mosque")))
			{
				AddProp(CX, CY, RoofZ + 1, EHGVoxelBlock::PlasterMint);
				AddProp(CX, CY, RoofZ + 2, EHGVoxelBlock::PlasterWhite);
			}
		}
	}

	// D2. Tagged POIs inside core
	if (const TArray<TSharedPtr<FJsonValue>>* PoisArr = nullptr; Root->TryGetArrayField(TEXT("pois"), PoisArr))
	{
		for (const TSharedPtr<FJsonValue>& PV : *PoisArr)
		{
			const TSharedPtr<FJsonObject>& PO = PV->AsObject();
			if (!PO.IsValid()) continue;
			const FString Cat = PO->GetStringField(TEXT("category"));
			const int32 PX = FMath::RoundToInt(PO->GetNumberField(TEXT("x")) / 100.0);
			const int32 PY = FMath::RoundToInt(PO->GetNumberField(TEXT("y")) / 100.0);
			if (!InGrid(PX, PY)) continue;

			int32 PlacedX = INT32_MAX, PlacedY = INT32_MAX;
			for (int32 rad = 0; rad <= 14 && PlacedX == INT32_MAX; rad += 3)
			{
				for (int32 dy = -rad; dy <= rad && PlacedX == INT32_MAX; dy += 3)
				{
					for (int32 dx = -rad; dx <= rad && PlacedX == INT32_MAX; dx += 3)
					{
						const int32 X0 = PX + dx - 3, Y0 = PY + dy - 3;
						if (InGrid(X0, Y0) && InGrid(X0 + 6, Y0 + 6) && IsCoreFootprintFree(X0, Y0, X0 + 6, Y0 + 6, 1))
						{
							PlacedX = X0; PlacedY = Y0;
						}
					}
				}
			}
			if (PlacedX == INT32_MAX) continue;

			for (int32 y = PlacedY; y <= PlacedY + 6; ++y)
				for (int32 x = PlacedX; x <= PlacedX + 6; ++x)
					OccGrid[GridIdx(x, y)] = 2;

			FHGVoxelBuildingDef B;
			B.MinX = PlacedX; B.MinY = PlacedY; B.MaxX = PlacedX + 6; B.MaxY = PlacedY + 6;
			B.Floors = Cat.Equals(TEXT("hospital")) || Cat.Equals(TEXT("university")) ? 3 : 2;
			B.DoorFace = DetectRoadFacingDirection(PlacedX, PlacedY, PlacedX + 6, PlacedY + 6);
			B.bHasShopShutter = Cat.Equals(TEXT("commercial")) || Cat.Equals(TEXT("hospital"));
			B.bHasAwning = true;
			B.bHasWaterTank = false;
			if (Cat.Equals(TEXT("hospital"))) B.WallBlock = static_cast<uint8>(EHGVoxelBlock::PlasterWhite);
			else if (Cat.Equals(TEXT("school")) || Cat.Equals(TEXT("university"))) B.WallBlock = static_cast<uint8>(EHGVoxelBlock::Brick);
			else if (Cat.Equals(TEXT("temple"))) B.WallBlock = static_cast<uint8>(EHGVoxelBlock::PlasterYellow);
			else if (Cat.Equals(TEXT("church"))) B.WallBlock = static_cast<uint8>(EHGVoxelBlock::PlasterWhite);
			else if (Cat.Equals(TEXT("mosque"))) B.WallBlock = static_cast<uint8>(EHGVoxelBlock::PlasterMint);
			else if (Cat.Equals(TEXT("bus_station"))) B.WallBlock = static_cast<uint8>(EHGVoxelBlock::Concrete);
			else B.WallBlock = static_cast<uint8>(EHGVoxelBlock::PlasterBlue);
			RegisterBuilding(B);
		}
	}

	// E. Dense Core Urban Infill Buildings radiating around Jhanda Chowk & Bara Bazar (up to 6,800 total city+district buildings)
	struct FCandidateLot { int64 DistSq; int32 X; int32 Y; };
	TArray<FCandidateLot> RoadsideLots;
	RoadsideLots.Reserve(42000);
	const int32 CoreX = -350, CoreY = 50;
	for (int32 y = -1550; y <= 1550; y += 6)
	{
		for (int32 x = -1550; x <= 1550; x += 6)
		{
			if (!InGrid(x, y) || OccGrid[GridIdx(x, y)] != 0) continue;
			bool bNearRoad = false;
			for (int32 Probe = 4; Probe <= 46 && !bNearRoad; Probe += 6)
			{
				if ((InGrid(x + Probe, y) && GroundGrid[GridIdx(x + Probe, y)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) ||
					(InGrid(x - Probe, y) && GroundGrid[GridIdx(x - Probe, y)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) ||
					(InGrid(x, y + Probe) && GroundGrid[GridIdx(x, y + Probe)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) ||
					(InGrid(x, y - Probe) && GroundGrid[GridIdx(x, y - Probe)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)))
				{
					bNearRoad = true;
				}
			}
			if (bNearRoad)
			{
				const int64 Dx = x - CoreX, Dy = y - CoreY;
				RoadsideLots.Add({ Dx * Dx + Dy * Dy, x, y });
			}
		}
	}
	RoadsideLots.Sort([](const FCandidateLot& A, const FCandidateLot& B) { return A.DistSq < B.DistSq; });

	for (const FCandidateLot& Lot : RoadsideLots)
	{
		if (Buildings.Num() >= 6800) break;
		const int32 x = Lot.X, y = Lot.Y;
		if (!InGrid(x, y) || OccGrid[GridIdx(x, y)] != 0) continue;

		const uint32 Seed = HGVoxelCityHelper::Hash2D(x, y, 777);
		const int32 W = 5 + static_cast<int32>(Seed % 6);
		const int32 D = 5 + static_cast<int32>((Seed >> 4) % 6);
		const int32 X1 = x + W, Y1 = y + D;
		if (!InGrid(X1, Y1) || !IsCoreFootprintFree(x, y, X1, Y1, 1)) continue;

		for (int32 yy = y; yy <= Y1; ++yy)
			for (int32 xx = x; xx <= X1; ++xx)
				OccGrid[GridIdx(xx, yy)] = 2;

		const bool bCoreCommercial = (FMath::Abs(x + 380) < 750 && FMath::Abs(y - 100) < 650);
		FHGVoxelBuildingDef B;
		B.MinX = x; B.MinY = y; B.MaxX = X1; B.MaxY = Y1;
		B.Floors = 2 + static_cast<int32>((Seed >> 8) % (bCoreCommercial ? 4 : 3));
		B.WallBlock = static_cast<uint8>(HGVoxelCityHelper::PickBuildingWallMaterial(Seed, bCoreCommercial));
		B.DoorFace = DetectRoadFacingDirection(x, y, X1, Y1);
		B.bHasShopShutter = bCoreCommercial || ((Seed % 4) == 0);
		B.bHasAwning = bCoreCommercial && ((Seed % 3) == 0);
		B.bHasWaterTank = ((Seed % 3) != 0);
		RegisterBuilding(B);
	}

	// F. Core trees in parks & open grass blocks
	for (int32 y = -2300; y <= 2300; y += 13)
	{
		for (int32 x = -2300; x <= 2300; x += 13)
		{
			if (!InGrid(x, y) || GroundGrid[GridIdx(x, y)] != static_cast<uint8>(EHGVoxelBlock::Grass)) continue;
			if (OccGrid[GridIdx(x, y)] == 2) continue;

			const uint32 Seed = HGVoxelCityHelper::Hash2D(x, y, 999);
			const bool bInCanaryPark = (FVector2D::Distance(FVector2D(x, y), FVector2D(2136.0, -78.0)) < 32.0);
			if (!bInCanaryPark && (Seed % 6) != 0) continue;
			if (bInCanaryPark && (Seed % 2) != 0) continue;

			const int32 TrunkH = 3 + static_cast<int32>(Seed % 2);
			for (int32 z = 1; z <= TrunkH; ++z) AddProp(x, y, z, EHGVoxelBlock::TreeLog);
			for (int32 dz = 0; dz <= 1; ++dz)
			{
				for (int32 dy = -1; dy <= 1; ++dy)
				{
					for (int32 dx = -1; dx <= 1; ++dx)
					{
						if (dz == 1 && FMath::Abs(dx) == 1 && FMath::Abs(dy) == 1) continue;
						AddProp(x + dx, y + dy, TrunkH + 1 + dz, EHGVoxelBlock::Leaves);
					}
				}
			}
			AddProp(x, y, TrunkH + 3, EHGVoxelBlock::Leaves);
		}
	}
}

void AHGCityLoader::BuildStaticMacroAndCloudHISMs()
{
	auto MakeHISM = [this](UMaterialInterface* Mat, bool bShadow, float CullEndDist) -> UHierarchicalInstancedStaticMeshComponent*
	{
		UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetStaticMesh(VoxelCubeMesh);
		if (Mat) Comp->SetMaterial(0, Mat);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(bShadow);
		if (CullEndDist > 0.0f)
		{
			Comp->SetCullDistances(CullEndDist * 0.85f, CullEndDist);
		}
		Comp->RegisterComponent();
		return Comp;
	};

	MacroBuildingHISMs.SetNum(HGVoxelInfo::BlockCount);
	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		if (i == static_cast<int32>(EHGVoxelBlock::Brick) ||
			(i >= static_cast<int32>(EHGVoxelBlock::PlasterCream) && i <= static_cast<int32>(EHGVoxelBlock::PlasterWhite)))
		{
			UMaterialInterface* MacroMat = MacroBuildingMaterials[i] ? MacroBuildingMaterials[i] : BlockMaterials[i];
			MacroBuildingHISMs[i] = MakeHISM(MacroMat, false, 900000.0f);
		}
	}
	MacroRoofHISM = MakeHISM(BlockMaterials[static_cast<int32>(EHGVoxelBlock::RoofSlab)], false, 900000.0f);

	// Full +-25 km Smooth Non-Voxel Floor (512m tiles), Continuous Road & River Horizon Ribbons
	MacroGroundHISMs.SetNum(HGVoxelInfo::BlockCount);
	UMaterialInterface* GrassMat   = R3D_GrassMI ? R3D_GrassMI.Get() : BlockMaterials[static_cast<int32>(EHGVoxelBlock::Grass)].Get();
	UMaterialInterface* AsphaltMat = R3D_RoadMI  ? R3D_RoadMI.Get()  : BlockMaterials[static_cast<int32>(EHGVoxelBlock::Asphalt)].Get();
	UMaterialInterface* WaterMat   = R3D_WaterMI ? R3D_WaterMI.Get() : BlockMaterials[static_cast<int32>(EHGVoxelBlock::Water)].Get();
	MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Grass)]   = MakeHISM(GrassMat, false, 2000000.0f);
	MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Asphalt)] = MakeHISM(AsphaltMat, false, 1400000.0f);
	MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Water)]   = MakeHISM(WaterMat, false, 1400000.0f);

	TArray<FTransform> GrassTiles, AsphaltRibbons, WaterRibbons;
	for (int32 y = -25088; y < 25088; y += 512)
	{
		for (int32 x = -25088; x < 25088; x += 512)
		{
			GrassTiles.Emplace(FRotator::ZeroRotator, FVector((x + 256) * 100.0f, (y + 256) * 100.0f, -120.0f), FVector(512.0f, 512.0f, 1.0f));
		}
	}

	// Continuous oriented Asphalt road ribbons across ALL 9,399 district roads (+-25km)
	AsphaltRibbons.Reserve(MacroRoadSegments.Num());
	for (const FHGSectorSegment2D& Seg : MacroRoadSegments)
	{
		const FVector2D Delta = Seg.B - Seg.A;
		const float LenM = Delta.Size();
		if (LenM < 2.0f) continue;
		const FVector2D MidM = (Seg.A + Seg.B) * 0.5f;
		const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		AsphaltRibbons.Emplace(
			FRotator(0.0f, YawDeg, 0.0f),
			FVector(MidM.X * 100.0f, MidM.Y * 100.0f, -88.0f),
			FVector(LenM + Seg.HalfWidthM, Seg.HalfWidthM * 2.0f, 1.0f));
	}

	// Continuous oriented Water river ribbons across ALL 104 district rivers/streams
	WaterRibbons.Reserve(MacroRiverSegments.Num() + 400);
	for (const FHGSectorSegment2D& Seg : MacroRiverSegments)
	{
		const FVector2D Delta = Seg.B - Seg.A;
		const float LenM = Delta.Size();
		if (LenM < 2.0f) continue;
		const FVector2D MidM = (Seg.A + Seg.B) * 0.5f;
		const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		WaterRibbons.Emplace(
			FRotator(0.0f, YawDeg, 0.0f),
			FVector(MidM.X * 100.0f, MidM.Y * 100.0f, -96.0f),
			FVector(LenM + Seg.HalfWidthM, Seg.HalfWidthM * 2.0f, 1.0f));
	}
	// Core Jheel coarse water tiles
	for (int32 y = -1600; y < 1600; y += 16)
	{
		for (int32 x = -1600; x < 1600; x += 16)
		{
			if (InGrid(x + 8, y + 8) && GroundGrid[GridIdx(x + 8, y + 8)] == static_cast<uint8>(EHGVoxelBlock::Water))
			{
				WaterRibbons.Emplace(FRotator::ZeroRotator, FVector((x + 8) * 100.0f, (y + 8) * 100.0f, -96.0f), FVector(16.0f, 16.0f, 1.0f));
			}
		}
	}

	if (MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Grass)]) MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Grass)]->AddInstances(GrassTiles, false);
	if (MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Asphalt)]) MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Asphalt)]->AddInstances(AsphaltRibbons, false);
	if (MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Water)]) MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Water)]->AddInstances(WaterRibbons, false);

	// v2.0 Real3D: No blocky voxel clouds in sky (smooth atmospheric sky dome only!)
	SkyCloudHISM = nullptr;
	TArray<FTransform> CloudTransforms;
	if (false) for (int32 c = 0; c < 0; ++c)
	{
		const uint32 S = HGVoxelCityHelper::Hash2D(c * 31, c * 17, 505);
		const float CX = -1500000.0f + static_cast<float>(S % 30000) * 100.0f;
		const float CY = -1500000.0f + static_cast<float>((S >> 10) % 30000) * 100.0f;
		const float CZ = 10500.0f + static_cast<float>((S >> 20) % 5000);
		CloudTransforms.Emplace(FRotator::ZeroRotator, FVector(CX, CY, CZ), FVector(52.0f, 32.0f, 7.0f));
		CloudTransforms.Emplace(FRotator::ZeroRotator, FVector(CX + 1800.0f, CY + 950.0f, CZ + 400.0f), FVector(32.0f, 24.0f, 5.5f));
		CloudTransforms.Emplace(FRotator::ZeroRotator, FVector(CX - 1600.0f, CY - 700.0f, CZ + 250.0f), FVector(28.0f, 24.0f, 5.0f));
	}
	if (SkyCloudHISM && CloudTransforms.Num() > 0) SkyCloudHISM->AddInstances(CloudTransforms, false);

	// Midnight dark-blue sky dome + glowing Voxel Moon & Star Field (visible strictly 19:30 - 05:00)
	NightSkyDomeHISM = MakeHISM(NightSkyDomeMaterial ? NightSkyDomeMaterial : CloudMaterial, false, 0.0f);
	NightSkyDomeHISM->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, 44000.0f), FVector(52000.0f, 52000.0f, 920.0f)), false);
	NightSkyDomeHISM->SetVisibility(false);

	NightMoonHISM = MakeHISM(MoonMaterial ? MoonMaterial : CloudMaterial, false, 0.0f);
	// Place crisp stepped voxel full moon visible above Jhanda Chowk / Road 44 skyline (Yaw ~21 deg, Pitch ~13 deg)
	const FVector MoonCenter(-35974.0f + 160000.0f, 16832.0f + 62000.0f, 42000.0f);
	const FRotator MoonFace(0.0f, 21.3f, 0.0f);
	NightMoonHISM->AddInstance(FTransform(MoonFace, MoonCenter, FVector(28.0f, 95.0f, 95.0f)), false);
	NightMoonHISM->AddInstance(FTransform(MoonFace, MoonCenter, FVector(26.0f, 118.0f, 68.0f)), false);
	NightMoonHISM->AddInstance(FTransform(MoonFace, MoonCenter, FVector(26.0f, 68.0f, 118.0f)), false);
	NightMoonHISM->SetVisibility(false);

	NightStarHISM = MakeHISM(StarMaterial ? StarMaterial : CloudMaterial, false, 0.0f);
	TArray<FTransform> StarTransforms;
	StarTransforms.Reserve(340);
	for (int32 s = 0; s < 300; ++s)
	{
		const uint32 H1 = HGVoxelCityHelper::Hash2D(s * 53, s * 29, 919);
		const float AngleRad = FMath::DegreesToRadians(static_cast<float>(H1 % 3600) * 0.1f);
		const float DistUU = 140000.0f + static_cast<float>((H1 >> 12) % 650000);
		const float SZ = 36000.0f + static_cast<float>((H1 >> 20) % 42000);
		const float StarScale = 12.0f + static_cast<float>((H1 >> 6) % 10);
		StarTransforms.Emplace(FRotator::ZeroRotator, FVector(FMath::Cos(AngleRad) * DistUU, FMath::Sin(AngleRad) * DistUU, SZ), FVector(StarScale));
	}
	// Guarantee crisp twinkling stars framing the Jhanda Chowk & Jheel night sky view corridor
	for (int32 s = 0; s < 36; ++s)
	{
		const uint32 H2 = HGVoxelCityHelper::Hash2D(s * 97, s * 41, 1337);
		const float YawRad = FMath::DegreesToRadians(6.0f + static_cast<float>(H2 % 340) * 0.1f);
		const float DistUU = 145000.0f + static_cast<float>((H2 >> 10) % 90000);
		const float SZ = 24000.0f + static_cast<float>((H2 >> 16) % 34000);
		const float StarScale = 10.0f + static_cast<float>((H2 >> 4) % 8);
		StarTransforms.Emplace(FRotator::ZeroRotator,
			FVector(-35974.0f + FMath::Cos(YawRad) * DistUU, 16832.0f + FMath::Sin(YawRad) * DistUU, SZ),
			FVector(StarScale));
	}
	// v2.0 Real3D: Hide legacy blocky voxel clouds/moon/stars (replaced by native UE Sky Atmosphere & Volumetric Clouds).
	if (SkyCloudHISM) SkyCloudHISM->SetVisibility(false);
	if (NightSkyDomeHISM) NightSkyDomeHISM->SetVisibility(false);
	if (NightMoonHISM) NightMoonHISM->SetVisibility(false);
	if (NightStarHISM) NightStarHISM->SetVisibility(false);
}

void AHGCityLoader::ForceStreamAroundLocation(const FVector& WorldLoc, int32 OverrideRegionRadius)
{
	if (OverrideRegionRadius > 0)
	{
		ActiveRegionRadius = OverrideRegionRadius;
	}
	LastCenterSector = FIntPoint(INT32_MAX, INT32_MAX);
	UpdateStreamingRegions(WorldLoc, ActiveRegionRadius);
	ProcessStreamingQueue(TNumericLimits<int32>::Max()); // forced (teleport / startup / visual test): build everything now
	UpdateNightStreetlampLights(WorldLoc);
}

void AHGCityLoader::UpdateNightStreetlampLights(const FVector& FocusLoc)
{
	if (StreetlampLightPool.Num() == 0) return;

	float NightFactor = 0.0f;
	bool bShowMoonAndStars = false;
	if (const UHGEnvironmentSubsystem* Env = GetWorld() ? GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>() : nullptr)
	{
		const float H = Env->GetTimeOfDay();
		if (H >= 18.25f || H <= 5.5f) NightFactor = 1.0f;
		else if (H > 17.0f && H < 18.25f) NightFactor = (H - 17.0f) / 1.25f;
		else if (H > 5.5f && H < 6.5f) NightFactor = 1.0f - (H - 5.5f);
		bShowMoonAndStars = (H >= 19.5f || H < 5.0f);
	}

	// v2.0 Real3D: Keep legacy blocky voxel sky dome/moon/stars/clouds permanently HIDDEN
	// so native UE 5.8 SkyAtmosphere + VolumetricCloud render crisp blue noon, pink-orange-violet sunset, and dark night skies!
	if (NightSkyDomeHISM) NightSkyDomeHISM->SetVisibility(false);
	if (NightMoonHISM) NightMoonHISM->SetVisibility(false);
	if (NightStarHISM) NightStarHISM->SetVisibility(false);
	if (SkyCloudHISM) SkyCloudHISM->SetVisibility(false);

	// v2.0 FIX: Disable legacy ShadowFillLights completely!
	// Why: (1) Two active directional fill lights with ForwardShadingPriority=0 caused the orange UE warning
	//          "Multiple directional lights are competing...", and (2) 300 lx fill washed out night walls!
	for (UDirectionalLightComponent* Fill : ShadowFillLights)
	{
		if (Fill)
		{
			Fill->SetIntensity(0.0f);
			Fill->SetVisibility(false);
		}
	}

	if (NightFactor <= 0.05f)
	{
		for (UPointLightComponent* PL : StreetlampLightPool)
		{
			if (PL) PL->SetIntensity(0.0f);
		}
		return;
	}

	// Collect active streetlamp bulbs directly from streamed sectors around camera
	TArray<TPair<float, FVector>> Closest;
	Closest.Reserve(96);
	constexpr float MaxDistSq = 13500.0f * 13500.0f;
	for (const auto& KV : ActiveRegions)
	{
		for (const FVector& Bulb : KV.Value.StreetlampBulbs)
		{
			const float D2 = FVector::DistSquared2D(Bulb, FocusLoc);
			if (D2 < MaxDistSq) Closest.Emplace(D2, Bulb);
		}
	}
	Closest.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key < B.Key; });

	for (int32 k = 0; k < StreetlampLightPool.Num(); ++k)
	{
		UPointLightComponent* PL = StreetlampLightPool[k];
		if (!PL) continue;
		if (k < Closest.Num())
		{
			PL->SetWorldLocation(Closest[k].Value);
			PL->SetIntensity(650.0f * NightFactor);
		}
		else
		{
			PL->SetIntensity(0.0f);
		}
	}
}

void AHGCityLoader::UpdateStreamingRegions(const FVector& FocusLoc, int32 RegionRadius)
{
	const int32 FocusBlockX = FMath::FloorToInt(FocusLoc.X / HGVoxelInfo::BlockSizeUU);
	const int32 FocusBlockY = FMath::FloorToInt(FocusLoc.Y / HGVoxelInfo::BlockSizeUU);
	const FIntPoint NewCenter(
		FMath::FloorToInt(static_cast<float>(FocusBlockX) / SectorSizeM),
		FMath::FloorToInt(static_cast<float>(FocusBlockY) / SectorSizeM));

	// Far-LOD buildings: built exactly once (v1.1), never rebuilt on sector changes.
	if (!bMacroBuildingsBuilt)
	{
		RefreshMacroBuildingVisibility();
	}

	if (NewCenter == LastCenterSector) return;
	LastCenterSector = NewCenter;

	// 1) Destroy only sectors beyond Radius+1 (hysteresis ring -> no thrash when driving along a border)
	const int32 KeepRadius = RegionRadius + 1;
	for (auto It = ActiveRegions.CreateIterator(); It; ++It)
	{
		const FIntPoint D = It->Key - NewCenter;
		if (FMath::Abs(D.X) > KeepRadius || FMath::Abs(D.Y) > KeepRadius)
		{
			for (UHierarchicalInstancedStaticMeshComponent* Comp : It->Value.BlockHISMs)
			{
				if (Comp) Comp->DestroyComponent();
			}
			It.RemoveCurrent();
		}
	}

	// 2) Queue missing sectors within Radius, nearest first. ProcessStreamingQueue() builds them.
	PendingSectorQueue.Reset();
	for (int32 dy = -RegionRadius; dy <= RegionRadius; ++dy)
	{
		for (int32 dx = -RegionRadius; dx <= RegionRadius; ++dx)
		{
			const FIntPoint RC(NewCenter.X + dx, NewCenter.Y + dy);
			if (!ActiveRegions.Contains(RC))
			{
				PendingSectorQueue.Add(RC);
			}
		}
	}
	PendingSectorQueue.Sort([NewCenter](const FIntPoint& A, const FIntPoint& B)
	{
		return (A - NewCenter).SizeSquared() < (B - NewCenter).SizeSquared();
	});
}

void AHGCityLoader::ProcessStreamingQueue(int32 MaxSectorsThisFrame)
{
	int32 Built = 0;
	while (PendingSectorQueue.Num() > 0 && Built < MaxSectorsThisFrame)
	{
		const FIntPoint RC = PendingSectorQueue[0];
		PendingSectorQueue.RemoveAt(0, 1, EAllowShrinking::No);
		if (ActiveRegions.Contains(RC)) continue;
		FHGVoxelRegionSlot& Slot = ActiveRegions.Add(RC);
		if (bReal3DAssetsLoaded && IsInPhase1Real3DZone(RC))
		{
			PopulateReal3DRegionHISMs(Slot, RC);
			// Hero dressing strictly at Jhanda Chowk (Sector -6,2) only!
			if (RC.X >= -7 && RC.X <= -5 && RC.Y >= 1 && RC.Y <= 3)
			{
				SpawnJhandaChowkHeroDressing();
			}
		}
		else
		{
			PopulateRegionHISMs(Slot, RC);
			AddNeonDetailsForSector(Slot, RC);
		}
		++Built;
	}
}

void AHGCityLoader::AddNeonDetailsForSector(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord)
{
	// v1.1 "Hazaribagh 2172" cyberpunk dressing on the SAME voxel buildings: thin neon strips over the
	// shop fronts, vertical blade signs on 3+ floor buildings, and holo billboards on tall roofs.
	// Unlit emissive (no extra lights) and no collision, culled at 250 m -> cheap.
	const TArray<int32>* BldgIndices = SectorToBuildings.Find(RegionCoord);
	if (!BldgIndices || NeonMaterials.Num() == 0 || !VoxelCubeMesh) return;

	TArray<TArray<FTransform>> PerColor;
	PerColor.SetNum(NeonMaterials.Num());

	for (int32 BIdx : *BldgIndices)
	{
		if (!Buildings.IsValidIndex(BIdx)) continue;
		const FHGVoxelBuildingDef& B = Buildings[BIdx];
		// Only the sector that owns the building's centre emits its neon (no duplicates across sectors)
		const FIntPoint OwnerSector(
			FMath::FloorToInt(static_cast<float>((B.MinX + B.MaxX) / 2) / SectorSizeM),
			FMath::FloorToInt(static_cast<float>((B.MinY + B.MaxY) / 2) / SectorSizeM));
		if (OwnerSector != RegionCoord) continue;

		const uint32 H = HGVoxelCityHelper::Hash2D(B.MinX, B.MinY, 2172);
		const int32 ColorIdx = static_cast<int32>(H % static_cast<uint32>(NeonMaterials.Num()));
		const float X0 = B.MinX * 100.0f, X1 = (B.MaxX + 1) * 100.0f;
		const float Y0 = B.MinY * 100.0f, Y1 = (B.MaxY + 1) * 100.0f;
		const float CX = (X0 + X1) * 0.5f, CY = (Y0 + Y1) * 0.5f;
		const float TopZ = B.Floors * 300.0f;

		// Door-facing wall: outward normal + wall length
		FVector N(1, 0, 0); float WallCenterA = CY; float WallLen = Y1 - Y0; float PlaneCoord = X1;
		switch (B.DoorFace)
		{
		case 1: N = FVector(-1, 0, 0); PlaneCoord = X0; break;
		case 2: N = FVector(0, 1, 0);  PlaneCoord = Y1; WallCenterA = CX; WallLen = X1 - X0; break;
		case 3: N = FVector(0, -1, 0); PlaneCoord = Y0; WallCenterA = CX; WallLen = X1 - X0; break;
		default: break;
		}
		const bool bAlongY = (FMath::Abs(N.X) > 0.5f);
		auto WallPoint = [&](float Along, float Out, float Z) -> FVector
		{
			return bAlongY ? FVector(PlaneCoord + N.X * Out, WallCenterA + Along, Z)
			               : FVector(WallCenterA + Along, PlaneCoord + N.Y * Out, Z);
		};
		auto WallScale = [&](float AlongLenM, float OutM, float HeightM) -> FVector
		{
			return bAlongY ? FVector(OutM, AlongLenM, HeightM) : FVector(AlongLenM, OutM, HeightM);
		};

		// (a) shop-front neon strip just above the ground floor (z ~3.2 m)
		PerColor[ColorIdx].Emplace(FRotator::ZeroRotator, WallPoint(0.0f, 12.0f, 320.0f), WallScale(WallLen / 100.0f - 0.4f, 0.12f, 0.12f));

		// (a2) Step 6 logo-matched thin neon roofline trim along all four roof edges
		// Why: Matches Store/Assets_HG/Wide310x150Logo.png (dark indigo buildings capped with thin orange/magenta/cyan bars).
		const float RoofRimZ = TopZ + 8.0f;
		const float SpanXM = FMath::Max(1.0f, (X1 - X0) / 100.0f);
		const float SpanYM = FMath::Max(1.0f, (Y1 - Y0) / 100.0f);
		const int32 RoofRimColor = (H + 1u) % static_cast<uint32>(NeonMaterials.Num());
		PerColor[RoofRimColor].Emplace(FRotator::ZeroRotator, FVector(CX, Y0 - 6.0f, RoofRimZ), FVector(SpanXM, 0.16f, 0.18f));
		PerColor[RoofRimColor].Emplace(FRotator::ZeroRotator, FVector(CX, Y1 + 6.0f, RoofRimZ), FVector(SpanXM, 0.16f, 0.18f));
		PerColor[RoofRimColor].Emplace(FRotator::ZeroRotator, FVector(X0 - 6.0f, CY, RoofRimZ), FVector(0.16f, SpanYM, 0.18f));
		PerColor[RoofRimColor].Emplace(FRotator::ZeroRotator, FVector(X1 + 6.0f, CY, RoofRimZ), FVector(0.16f, SpanYM, 0.18f));

		// (b) vertical blade sign near one end of the facade on 3+ floor buildings
		if (B.Floors >= 3)
		{
			const float BladeH = (TopZ - 400.0f) / 100.0f;
			const int32 BladeColor = (ColorIdx + 1) % NeonMaterials.Num();
			PerColor[BladeColor].Emplace(FRotator::ZeroRotator, WallPoint(WallLen * 0.35f, 55.0f, 400.0f + BladeH * 50.0f), WallScale(0.15f, 0.9f, BladeH));
		}

		// (c) holo billboard on every third tall roof
		if (B.Floors >= 4 && (H % 3u) == 0u)
		{
			const float BoardW = FMath::Min(8.0f, (X1 - X0) / 100.0f - 1.0f);
			const int32 BoardColor = (ColorIdx + 2) % NeonMaterials.Num();
			PerColor[BoardColor].Emplace(FRotator(0.0f, bAlongY ? 0.0f : 90.0f, 0.0f), FVector(CX, CY, TopZ + 320.0f), FVector(0.2f, FMath::Max(2.0f, BoardW), 2.6f));
		}
	}

	for (int32 c = 0; c < PerColor.Num(); ++c)
	{
		if (PerColor[c].Num() == 0 || !NeonMaterials[c]) continue;
		UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetStaticMesh(VoxelCubeMesh);
		Comp->SetMaterial(0, NeonMaterials[c]);
		// v1.2.1: signs stop the CAMERA only (it used to slide inside big neon boards and fill the screen).
		// Players and cars still pass, so nobody gets stuck on a sign.
		Comp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
		Comp->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		Comp->SetCastShadow(false);
		Comp->SetCullDistances(22000.0f, 25000.0f);
		Comp->AddInstances(PerColor[c], false); // added BEFORE register -> tree built once at registration
		Comp->RegisterComponent();
		Slot.BlockHISMs.Add(Comp);
	}
}

void AHGCityLoader::PopulateRegionHISMs(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord)
{
	Slot.RegionCoord = RegionCoord;
	Slot.StreetlampBulbs.Reset();

	const int32 XStart = RegionCoord.X * SectorSizeM;
	const int32 YStart = RegionCoord.Y * SectorSizeM;
	const int32 XEnd = XStart + SectorSizeM - 1;
	const int32 YEnd = YStart + SectorSizeM - 1;

	TArray<TArray<FTransform>> PerBlockTransforms;
	PerBlockTransforms.SetNum(HGVoxelInfo::BlockCount);

	auto EmitBlock = [&](int32 GX, int32 GY, int32 GZ, uint8 BlockType)
	{
		const float WX = GX * 100.0f + 50.0f;
		const float WY = GY * 100.0f + 50.0f;
		float WZ = 0.0f;
		if (GZ == 0)
		{
			WZ = (BlockType == static_cast<uint8>(EHGVoxelBlock::Water)) ? -75.0f : -50.0f;
		}
		else
		{
			WZ = (GZ - 1) * 100.0f + 50.0f;
		}
		PerBlockTransforms[BlockType].Emplace(FRotator::ZeroRotator, FVector(WX, WY, WZ), FVector::OneVector);
	};

	// Tiny 4 KB stack/local sector ground & forest masks for O(1) 50 km district rasterization
	uint8 LocalGround[SectorSizeM * SectorSizeM];
	uint8 LocalForest[SectorSizeM * SectorSizeM];
	FMemory::Memset(LocalForest, 0, sizeof(LocalForest));

	for (int32 ly = 0; ly < SectorSizeM; ++ly)
	{
		const int32 gy = YStart + ly;
		for (int32 lx = 0; lx < SectorSizeM; ++lx)
		{
			const int32 gx = XStart + lx;
			uint8 Cell = static_cast<uint8>(EHGVoxelBlock::Grass);
			if (InGrid(gx, gy))
			{
				Cell = GroundGrid[GridIdx(gx, gy)];
			}
			else if ((HGVoxelCityHelper::Hash2D(gx, gy, 17) % 13) == 0)
			{
				Cell = static_cast<uint8>(EHGVoxelBlock::Dirt);
			}
			LocalGround[ly * SectorSizeM + lx] = Cell;
		}
	}

	// Mark OSM forests inside this sector (indexed -> zero duplicate polygon copies in RAM!)
	if (const TArray<int32>* ForestIds = SectorToForestPolys.Find(RegionCoord))
	{
		for (int32 FIdx : *ForestIds)
		{
			if (!ForestPolys.IsValidIndex(FIdx)) continue;
			const FHGSectorPolygon2D& Poly = ForestPolys[FIdx];
			for (int32 ly = 0; ly < SectorSizeM; ++ly)
			{
				const int32 gy = YStart + ly;
				for (int32 lx = 0; lx < SectorSizeM; ++lx)
				{
					const int32 gx = XStart + lx;
					const FVector2D Pt(gx + 0.5f, gy + 0.5f);
					if (Poly.BoundsM.IsInside(Pt) && HGVoxelCityHelper::PointInPoly2D(Pt, Poly.PtsM))
					{
						LocalForest[ly * SectorSizeM + lx] = 1;
					}
				}
			}
		}
	}

	// Rasterize Water Polygons & OSM Rivers/Streams outside or overlapping this sector (rivers always punch water + stone banks)
	if (const TArray<int32>* WaterIds = SectorToWaterPolys.Find(RegionCoord))
	{
		for (int32 WIdx : *WaterIds)
		{
			if (!WaterPolys.IsValidIndex(WIdx)) continue;
			const FHGSectorPolygon2D& Poly = WaterPolys[WIdx];
			for (int32 ly = 0; ly < SectorSizeM; ++ly)
			{
				const int32 gy = YStart + ly;
				for (int32 lx = 0; lx < SectorSizeM; ++lx)
				{
					const int32 gx = XStart + lx;
					const FVector2D Pt(gx + 0.5f, gy + 0.5f);
					if (Poly.BoundsM.IsInside(Pt) && HGVoxelCityHelper::PointInPoly2D(Pt, Poly.PtsM))
					{
						LocalGround[ly * SectorSizeM + lx] = static_cast<uint8>(EHGVoxelBlock::Water);
					}
				}
			}
		}
	}

	if (const TArray<FHGSectorSegment2D>* Rivers = SectorToRivers.Find(RegionCoord))
	{
		for (const FHGSectorSegment2D& Seg : *Rivers)
		{
			const float W2 = Seg.HalfWidthM * Seg.HalfWidthM;
			const float BankW2 = (Seg.HalfWidthM + 2.0f) * (Seg.HalfWidthM + 2.0f);
			for (int32 ly = 0; ly < SectorSizeM; ++ly)
			{
				const int32 gy = YStart + ly;
				for (int32 lx = 0; lx < SectorSizeM; ++lx)
				{
					const int32 gx = XStart + lx;
					const float D2 = HGVoxelCityHelper::DistSqPointToSeg2D(FVector2D(gx + 0.5f, gy + 0.5f), Seg.A, Seg.B);
					if (D2 <= W2)
					{
						LocalGround[ly * SectorSizeM + lx] = static_cast<uint8>(EHGVoxelBlock::Water);
					}
					else if (D2 <= BankW2 && LocalGround[ly * SectorSizeM + lx] != static_cast<uint8>(EHGVoxelBlock::Asphalt))
					{
						LocalGround[ly * SectorSizeM + lx] = static_cast<uint8>(EHGVoxelBlock::FootpathStone);
					}
				}
			}
		}
	}

	// Rasterize roads & concrete bridge decks on demand (critical for full 50 km district outside GroundGrid)
	TArray<FHGVoxelPropCell> DynamicStreetProps;
	TArray<FHGVoxelPropCell> NonCollidingLampProps;
	if (const TArray<FHGSectorSegment2D>* Roads = SectorToRoads.Find(RegionCoord))
	{
		for (const FHGSectorSegment2D& Seg : *Roads)
		{
			const float SegLen = FVector2D::Distance(Seg.A, Seg.B);
			if (SegLen < 0.25f) continue;
			const FVector2D Dir = (Seg.B - Seg.A) / SegLen;
			const FVector2D Perp(-Dir.Y, Dir.X);
			const float RoadR2 = Seg.HalfWidthM * Seg.HalfWidthM;
			const float CurbR2 = (Seg.HalfWidthM + 2.0f) * (Seg.HalfWidthM + 2.0f);

			const int32 BMinX = FMath::Max(XStart, FMath::FloorToInt(FMath::Min(Seg.A.X, Seg.B.X) - Seg.HalfWidthM - 2.0f));
			const int32 BMaxX = FMath::Min(XEnd, FMath::CeilToInt(FMath::Max(Seg.A.X, Seg.B.X) + Seg.HalfWidthM + 2.0f));
			const int32 BMinY = FMath::Max(YStart, FMath::FloorToInt(FMath::Min(Seg.A.Y, Seg.B.Y) - Seg.HalfWidthM - 2.0f));
			const int32 BMaxY = FMath::Min(YEnd, FMath::CeilToInt(FMath::Max(Seg.A.Y, Seg.B.Y) + Seg.HalfWidthM + 2.0f));

			for (int32 gy = BMinY; gy <= BMaxY; ++gy)
			{
				const int32 ly = gy - YStart;
				for (int32 gx = BMinX; gx <= BMaxX; ++gx)
				{
					const int32 lx = gx - XStart;
					const FVector2D Pt(gx + 0.5f, gy + 0.5f);
					const float T = FMath::Clamp(FVector2D::DotProduct(Pt - Seg.A, Dir) / SegLen, 0.0f, 1.0f);
					const FVector2D Closest = Seg.A + Dir * (T * SegLen);
					const float D2 = FVector2D::DistSquared(Pt, Closest);
					uint8& Cell = LocalGround[ly * SectorSizeM + lx];
					const bool bWasWater = (Cell == static_cast<uint8>(EHGVoxelBlock::Water));

					if (D2 <= RoadR2)
					{
						// Step 3: Keep ground blocks pure asphalt; yellow dividers, white dashes,
						// and raised curbs are drawn below as smooth oriented ribbon strips (no zigzag!).
						Cell = static_cast<uint8>(EHGVoxelBlock::Asphalt);
					}
					else if (D2 <= CurbR2)
					{
						if (bWasWater)
						{
							// Concrete bridge side rail where a road spans over a river!
							Cell = static_cast<uint8>(EHGVoxelBlock::Concrete);
							DynamicStreetProps.Add({ gx, gy, 1, static_cast<uint8>(EHGVoxelBlock::Concrete) });
						}
						else if (Cell == static_cast<uint8>(EHGVoxelBlock::Grass) || Cell == static_cast<uint8>(EHGVoxelBlock::Dirt))
						{
							Cell = static_cast<uint8>(EHGVoxelBlock::FootpathStone);
						}
					}
				}
			}

			// Place streetlights along ALL drivable roads (every ~16m, alternating Left/Right sides)
			if (Seg.HalfWidthM >= 2.0f)
			{
				constexpr float LampStepM = 16.0f;
				const float FirstLamp = FMath::CeilToFloat((Seg.CumDistStartM + 1.0f) / LampStepM) * LampStepM;
				for (float Cum = FirstLamp; Cum <= Seg.CumDistStartM + SegLen; Cum += LampStepM)
				{
					const float LocalDist = Cum - Seg.CumDistStartM;
					const FVector2D RoadPt = Seg.A + Dir * LocalDist;
					const int32 LampIdx = FMath::RoundToInt(Cum / LampStepM);
					const float SideSign = ((LampIdx % 2) == 0) ? 1.0f : -1.0f;
					const int32 LX = FMath::RoundToInt(RoadPt.X + Perp.X * SideSign * (Seg.HalfWidthM + 2.2f));
					const int32 LY = FMath::RoundToInt(RoadPt.Y + Perp.Y * SideSign * (Seg.HalfWidthM + 2.2f));

					if (LX >= XStart && LX <= XEnd && LY >= YStart && LY <= YEnd)
					{
						const int32 CellIdx = (LY - YStart) * SectorSizeM + (LX - XStart);
						const uint8 Base = LocalGround[CellIdx];
						if (Base != static_cast<uint8>(EHGVoxelBlock::Water) &&
							Base != static_cast<uint8>(EHGVoxelBlock::Asphalt) &&
							(!InGrid(LX, LY) || OccGrid[GridIdx(LX, LY)] != 2))
						{
							NonCollidingLampProps.Add({ LX, LY, 1, static_cast<uint8>(EHGVoxelBlock::Concrete) });
							NonCollidingLampProps.Add({ LX, LY, 2, static_cast<uint8>(EHGVoxelBlock::Concrete) });
							NonCollidingLampProps.Add({ LX, LY, 3, static_cast<uint8>(EHGVoxelBlock::Concrete) });
							NonCollidingLampProps.Add({ LX, LY, 4, static_cast<uint8>(EHGVoxelBlock::Concrete) });
							const int32 ArmX = LX - FMath::RoundToInt(Perp.X * SideSign);
							const int32 ArmY = LY - FMath::RoundToInt(Perp.Y * SideSign);
							NonCollidingLampProps.Add({ ArmX, ArmY, 4, static_cast<uint8>(EHGVoxelBlock::StreetlightLamp) });
							Slot.StreetlampBulbs.Emplace(ArmX * 100.0f + 50.0f, ArmY * 100.0f + 50.0f, 320.0f);
						}
					}
				}
			}
		}
	}

	// Emit sector ground blocks
	for (int32 ly = 0; ly < SectorSizeM; ++ly)
	{
		const int32 gy = YStart + ly;
		for (int32 lx = 0; lx < SectorSizeM; ++lx)
		{
			const int32 gx = XStart + lx;
			if (!InWorldBounds(gx, gy)) continue;
			EmitBlock(gx, gy, 0, LocalGround[ly * SectorSizeM + lx]);
		}
	}

	// Emit detailed hollow voxel buildings in this sector
	if (const TArray<int32>* BldgIndices = SectorToBuildings.Find(RegionCoord))
	{
		for (int32 BIdx : *BldgIndices)
		{
			const FHGVoxelBuildingDef& B = Buildings[BIdx];
			const int32 TotalFloorsH = B.Floors * 3;
			const int32 MidX = (B.MinX + B.MaxX) / 2;
			const int32 MidY = (B.MinY + B.MaxY) / 2;

			for (int32 y = FMath::Max(B.MinY, YStart); y <= FMath::Min(B.MaxY, YEnd); ++y)
			{
				for (int32 x = FMath::Max(B.MinX, XStart); x <= FMath::Min(B.MaxX, XEnd); ++x)
				{
					const bool bFrontXMax = (x == B.MaxX);
					const bool bFrontXMin = (x == B.MinX);
					const bool bFrontYMax = (y == B.MaxY);
					const bool bFrontYMin = (y == B.MinY);
					const bool bIsWall = bFrontXMax || bFrontXMin || bFrontYMax || bFrontYMin;
					const bool bIsCorner = (bFrontXMax || bFrontXMin) && (bFrontYMax || bFrontYMin);

					if (bIsWall)
					{
						const bool bIsDoorWall =
							(B.DoorFace == 0 && bFrontXMax) || (B.DoorFace == 1 && bFrontXMin) ||
							(B.DoorFace == 2 && bFrontYMax) || (B.DoorFace == 3 && bFrontYMin);
						const bool bAlignedDoorCenter = (bFrontXMax || bFrontXMin) ? (y == MidY) : (x == MidX);
						const int32 EdgePos = (bFrontXMax || bFrontXMin) ? (y - B.MinY) : (x - B.MinX);

						for (int32 z = 1; z <= TotalFloorsH; ++z)
						{
							uint8 Mat = B.WallBlock;
							const int32 LocalZ = (z - 1) % 3;
							if (z <= 2 && bIsDoorWall && !bIsCorner)
							{
								if (bAlignedDoorCenter) Mat = static_cast<uint8>(EHGVoxelBlock::WoodDoor);
								else if (B.bHasShopShutter && (EdgePos % 2 == 1)) Mat = static_cast<uint8>(EHGVoxelBlock::ShopShutter);
							}
							else if (z >= 4 && !bIsCorner && LocalZ == 1 && (EdgePos % 2 == 1))
							{
								Mat = static_cast<uint8>(EHGVoxelBlock::GlassWindow);
							}
							EmitBlock(x, y, z, Mat);
						}

						if (B.bHasAwning && bIsDoorWall && !bIsCorner && (EdgePos % 2 == 1))
						{
							const int32 AX = x + (B.DoorFace == 0 ? 1 : (B.DoorFace == 1 ? -1 : 0));
							const int32 AY = y + (B.DoorFace == 2 ? 1 : (B.DoorFace == 3 ? -1 : 0));
							EmitBlock(AX, AY, 3, static_cast<uint8>(bAlignedDoorCenter ? EHGVoxelBlock::Signboard : EHGVoxelBlock::AwningStriped));
						}

						EmitBlock(x, y, TotalFloorsH + 1, static_cast<uint8>(EHGVoxelBlock::Concrete));
					}
					EmitBlock(x, y, TotalFloorsH, static_cast<uint8>(EHGVoxelBlock::RoofSlab));
				}
			}

			if (B.bHasWaterTank)
			{
				const int32 TX = B.MinX + 1, TY = B.MinY + 1;
				if (TX >= XStart && TX <= XEnd && TY >= YStart && TY <= YEnd)
				{
					EmitBlock(TX, TY, TotalFloorsH + 1, static_cast<uint8>(EHGVoxelBlock::PlasterBlue));
					EmitBlock(TX, TY, TotalFloorsH + 2, static_cast<uint8>(EHGVoxelBlock::PlasterBlue));
				}
			}
		}
	}

	// Emit dense forest trees & rural district trees on demand (strictly inside +-25 km world bounds!)
	for (int32 ly = 2; ly < SectorSizeM - 2; ly += 6)
	{
		for (int32 lx = 2; lx < SectorSizeM - 2; lx += 6)
		{
			const int32 CellIdx = ly * SectorSizeM + lx;
			if (LocalGround[CellIdx] != static_cast<uint8>(EHGVoxelBlock::Grass)) continue;
			const int32 gx = XStart + lx, gy = YStart + ly;
			if (!InWorldBounds(gx, gy) || InGrid(gx, gy)) continue; // Stay inside +-25km & skip core grid

			const bool bForest = (LocalForest[CellIdx] != 0);
			const uint32 Seed = HGVoxelCityHelper::Hash2D(gx, gy, 999);
			if (bForest && (Seed % 2 != 0)) continue;
			if (!bForest && (Seed % 9 != 0)) continue;

			const int32 TrunkH = 3 + static_cast<int32>(Seed % 2);
			for (int32 z = 1; z <= TrunkH; ++z) EmitBlock(gx, gy, z, static_cast<uint8>(EHGVoxelBlock::TreeLog));
			for (int32 dz = 0; dz <= 1; ++dz)
			{
				for (int32 dy = -1; dy <= 1; ++dy)
				{
					for (int32 dx = -1; dx <= 1; ++dx)
					{
						if (dz == 1 && FMath::Abs(dx) == 1 && FMath::Abs(dy) == 1) continue;
						EmitBlock(gx + dx, gy + dy, TrunkH + 1 + dz, static_cast<uint8>(EHGVoxelBlock::Leaves));
					}
				}
			}
			EmitBlock(gx, gy, TrunkH + 3, static_cast<uint8>(EHGVoxelBlock::Leaves));
		}
	}

	// Forest density inside OSM forests even inside GridHalfM core
	if (SectorToForestPolys.Contains(RegionCoord))
	{
		for (int32 ly = 2; ly < SectorSizeM - 2; ly += 7)
		{
			for (int32 lx = 2; lx < SectorSizeM - 2; lx += 7)
			{
				const int32 CellIdx = ly * SectorSizeM + lx;
				const int32 gx = XStart + lx, gy = YStart + ly;
				if (!InGrid(gx, gy) || LocalForest[CellIdx] == 0) continue;
				if (LocalGround[CellIdx] != static_cast<uint8>(EHGVoxelBlock::Grass) || OccGrid[GridIdx(gx, gy)] != 0) continue;
				const uint32 Seed = HGVoxelCityHelper::Hash2D(gx, gy, 404);
				if ((Seed % 2) != 0) continue;
				const int32 TrunkH = 3 + static_cast<int32>(Seed % 2);
				for (int32 z = 1; z <= TrunkH; ++z) EmitBlock(gx, gy, z, static_cast<uint8>(EHGVoxelBlock::TreeLog));
				for (int32 dz = 0; dz <= 1; ++dz)
					for (int32 dy = -1; dy <= 1; ++dy)
						for (int32 dx = -1; dx <= 1; ++dx)
							if (!(dz == 1 && FMath::Abs(dx) == 1 && FMath::Abs(dy) == 1))
								EmitBlock(gx + dx, gy + dy, TrunkH + 1 + dz, static_cast<uint8>(EHGVoxelBlock::Leaves));
				EmitBlock(gx, gy, TrunkH + 3, static_cast<uint8>(EHGVoxelBlock::Leaves));
			}
		}
	}

	for (const FHGVoxelPropCell& P : DynamicStreetProps)
	{
		EmitBlock(P.X, P.Y, P.Z, P.BlockType);
	}
	if (const TArray<FHGVoxelPropCell>* Props = SectorToProps.Find(RegionCoord))
	{
		for (const FHGVoxelPropCell& P : *Props)
		{
			EmitBlock(P.X, P.Y, P.Z, P.BlockType);
		}
	}

	// Smooth oriented road markings (yellow dividers, white dashes) & raised curbs — replaces 1m zigzag blocks.
	// Buildings remain pure voxel; road strips render crisply just above Z=0.
	if (const TArray<FHGSectorSegment2D>* RoadsForStrips = SectorToRoads.Find(RegionCoord))
	{
		TArray<FTransform> YellowStrips, WhiteDashStrips, CurbStrips;
		for (const FHGSectorSegment2D& Seg : *RoadsForStrips)
		{
			const float SegLen = FVector2D::Distance(Seg.A, Seg.B);
			if (SegLen < 0.5f) continue;
			const FVector2D MidM = (Seg.A + Seg.B) * 0.5f;
			// Emit each strip only from the sector owning its midpoint so borders never duplicate.
			const FIntPoint MidSector(
				FMath::FloorToInt(MidM.X / SectorSizeM),
				FMath::FloorToInt(MidM.Y / SectorSizeM));
			if (MidSector != RegionCoord) continue;

			const FVector2D Dir = (Seg.B - Seg.A) / SegLen;
			const FVector2D Perp(-Dir.Y, Dir.X);
			const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			const FRotator StripRot(0.0f, YawDeg, 0.0f);

			if (Seg.bYellowDivider)
			{
				YellowStrips.Emplace(StripRot, FVector(MidM.X * 100.0f, MidM.Y * 100.0f, 1.0f), FVector(SegLen, 0.18f, 0.02f));
			}
			else if (Seg.bWhiteDashes)
			{
				for (float d = 1.5f; d < SegLen - 1.0f; d += 6.0f)
				{
					const float DashLen = FMath::Min(2.8f, SegLen - d);
					if (DashLen < 0.5f) continue;
					const FVector2D DP = Seg.A + Dir * (d + DashLen * 0.5f);
					WhiteDashStrips.Emplace(StripRot, FVector(DP.X * 100.0f, DP.Y * 100.0f, 1.0f), FVector(DashLen, 0.16f, 0.02f));
				}
			}

			if (Seg.HalfWidthM >= 2.2f)
			{
				const float CurbOff = Seg.HalfWidthM + 0.12f;
				CurbStrips.Emplace(StripRot, FVector((MidM.X + Perp.X * CurbOff) * 100.0f, (MidM.Y + Perp.Y * CurbOff) * 100.0f, 6.0f), FVector(SegLen, 0.24f, 0.12f));
				CurbStrips.Emplace(StripRot, FVector((MidM.X - Perp.X * CurbOff) * 100.0f, (MidM.Y - Perp.Y * CurbOff) * 100.0f, 6.0f), FVector(SegLen, 0.24f, 0.12f));
			}
		}

		auto SpawnRibbonHISM = [&](EHGVoxelBlock BType, const TArray<FTransform>& Xfs)
		{
			if (Xfs.Num() == 0) return;
			UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Comp->SetupAttachment(RootScene);
			Comp->SetStaticMesh(VoxelCubeMesh);
			if (BlockMaterials[static_cast<int32>(BType)]) Comp->SetMaterial(0, BlockMaterials[static_cast<int32>(BType)]);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetCastShadow(false);
			Comp->AddInstances(Xfs, false); // Populate BEFORE register so nothing flashes empty
			Comp->RegisterComponent();
			Slot.BlockHISMs.Add(Comp);
		};
		SpawnRibbonHISM(EHGVoxelBlock::RoadMarkYellow, YellowStrips);
		SpawnRibbonHISM(EHGVoxelBlock::RoadMarkWhite, WhiteDashStrips);
		SpawnRibbonHISM(EHGVoxelBlock::Concrete, CurbStrips);
	}

	// Step 3: Streetlamp POLES get solid simple BlockAll collision so players & cameras never pass through them.
	// Lamp bulb heads overhead stay non-colliding.
	if (NonCollidingLampProps.Num() > 0)
	{
		TArray<FTransform> LampPoleXf, LampHeadXf;
		// v1.2.1: slim 25 cm poles with a flat lamp head (were 1 m thick pillars). Each lamp is stored as its
		// pole cells followed by its head cell, so the head can be pulled in to touch its own pole.
		FVector LastPole = FVector::ZeroVector;
		for (const FHGVoxelPropCell& P : NonCollidingLampProps)
		{
			const FVector Cell(P.X * 100.0f + 50.0f, P.Y * 100.0f + 50.0f, (P.Z - 1) * 100.0f + 50.0f);
			if (P.BlockType == static_cast<uint8>(EHGVoxelBlock::StreetlightLamp))
			{
				const FVector Head(FMath::Lerp(LastPole.X, Cell.X, 0.55), FMath::Lerp(LastPole.Y, Cell.Y, 0.55), 390.0);
				LampHeadXf.Emplace(FRotator::ZeroRotator, Head, FVector(0.95f, 0.95f, 0.22f));
			}
			else
			{
				LastPole = Cell;
				LampPoleXf.Emplace(FRotator::ZeroRotator, Cell, FVector(0.25f, 0.25f, 1.0f));
			}
		}
		auto SpawnLampHISM = [&](EHGVoxelBlock BType, const TArray<FTransform>& Xfs, bool bCollide)
		{
			if (Xfs.Num() == 0) return;
			UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Comp->SetupAttachment(RootScene);
			Comp->SetStaticMesh(VoxelCubeMesh);
			if (BlockMaterials[static_cast<int32>(BType)]) Comp->SetMaterial(0, BlockMaterials[static_cast<int32>(BType)]);
			Comp->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			if (bCollide)
			{
				Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
				Comp->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
			}
			Comp->SetCastShadow(false);
			Comp->AddInstances(Xfs, false); // Populate BEFORE register (prevents 1-frame flicker)
			Comp->RegisterComponent();
			Slot.BlockHISMs.Add(Comp);
		};
		SpawnLampHISM(EHGVoxelBlock::Concrete, LampPoleXf, true);
		SpawnLampHISM(EHGVoxelBlock::StreetlightLamp, LampHeadXf, false);
	}

	Slot.BlockHISMs.Reserve(16);
	for (int32 b = 0; b < HGVoxelInfo::BlockCount; ++b)
	{
		if (PerBlockTransforms[b].Num() == 0) continue;

		UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetStaticMesh(VoxelCubeMesh);
		if (BlockMaterials[b]) Comp->SetMaterial(0, BlockMaterials[b]);

		const bool bSolidStructure = (b >= static_cast<int32>(EHGVoxelBlock::Brick)) && (b != static_cast<int32>(EHGVoxelBlock::Leaves));
		Comp->SetCollisionEnabled(bSolidStructure ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bSolidStructure)
		{
			Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		}
		Comp->SetCastShadow(b != static_cast<int32>(EHGVoxelBlock::Grass) && b != static_cast<int32>(EHGVoxelBlock::Asphalt) &&
			b != static_cast<int32>(EHGVoxelBlock::RoadMarkWhite) && b != static_cast<int32>(EHGVoxelBlock::RoadMarkYellow) &&
			b != static_cast<int32>(EHGVoxelBlock::FootpathStone) && b != static_cast<int32>(EHGVoxelBlock::Water));
		Comp->AddInstances(PerBlockTransforms[b], false); // Populate BEFORE register (prevents empty-sector flash)
		Comp->RegisterComponent();
		Slot.BlockHISMs.Add(Comp);
	}
}

void AHGCityLoader::RefreshMacroBuildingVisibility()
{
	// v1.1: called ONCE. Every building always has a far-LOD box, shrunk 25 cm inside its walls and
	// 30 cm below its roof. Near the player the detailed hollow voxel building completely encloses
	// the box (walls are 1 m thick), so nothing pops, nothing z-fights, and nothing is ever rebuilt.
	//  - old: Clear+Add ~6,800 instances on every sector change => hitch + 1-frame flicker
	//  - old: box faces were exactly coplanar with detailed walls/roof at the stream edge => z-fighting
	if (bMacroBuildingsBuilt) return;
	bMacroBuildingsBuilt = true;

	TArray<TArray<FTransform>> WallTransforms;
	WallTransforms.SetNum(HGVoxelInfo::BlockCount);
	TArray<FTransform> RoofTransforms;

	for (const FHGVoxelBuildingDef& B : Buildings)
	{
		// v2.0 Real3D Whole City: Keep a cheap smooth far-view shell for EVERY building,
		// matching the EXACT floor count & palette of its near modular Real 3D facade so there is ZERO popping gap!
		const uint32 Seed = HGVoxelCityHelper::Hash2D(B.MinX, B.MinY, 2172);
		const int32 MatchedFloors = FMath::Clamp(B.Floors + static_cast<int32>((Seed % 3u) - 1u), 2, 6);
		const float W = static_cast<float>(B.MaxX - B.MinX + 1);
		const float D = static_cast<float>(B.MaxY - B.MinY + 1);
		const float TopCm = MatchedFloors * 300.0f - 85.0f;
		const float CX = (B.MinX + B.MaxX + 1) * 50.0f;
		const float CY = (B.MinY + B.MaxY + 1) * 50.0f;
		// Keep open Jhanda Chowk plaza clear in far shell too!
		if (FVector2D::Distance(FVector2D(CX, CY), FVector2D(-33561.0f, 14398.0f)) < 1400.0f) continue;
		const float SafeW = FMath::Max(1.0f, W - 0.9f);
		const float SafeD = FMath::Max(1.0f, D - 0.9f);

		WallTransforms[B.WallBlock].Emplace(FRotator::ZeroRotator, FVector(CX, CY, TopCm * 0.5f), FVector(SafeW, SafeD, FMath::Max(1.0f, TopCm / 100.0f)));
		RoofTransforms.Emplace(FRotator::ZeroRotator, FVector(CX, CY, TopCm), FVector(SafeW, SafeD, 0.2f));
	}

	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		if (MacroBuildingHISMs.IsValidIndex(i) && MacroBuildingHISMs[i])
		{
			MacroBuildingHISMs[i]->ClearInstances();
			if (WallTransforms[i].Num() > 0) MacroBuildingHISMs[i]->AddInstances(WallTransforms[i], false);
		}
		else if (WallTransforms[i].Num() > 0 && MacroBuildingHISMs.IsValidIndex(static_cast<int32>(EHGVoxelBlock::PlasterCream)) && MacroBuildingHISMs[static_cast<int32>(EHGVoxelBlock::PlasterCream)])
		{
			// wall block type without a dedicated macro HISM -> fall back to cream plaster so no building is missing far away
			MacroBuildingHISMs[static_cast<int32>(EHGVoxelBlock::PlasterCream)]->AddInstances(WallTransforms[i], false);
		}
	}
	if (MacroRoofHISM)
	{
		MacroRoofHISM->ClearInstances();
		if (RoofTransforms.Num() > 0) MacroRoofHISM->AddInstances(RoofTransforms, false);
	}
}

int32 AHGCityLoader::GetActiveLoadedBuildingCount() const
{
	TSet<int32> Unique;
	for (const auto& KV : ActiveRegions)
	{
		if (const TArray<int32>* List = SectorToBuildings.Find(KV.Key))
		{
			for (int32 Idx : *List) Unique.Add(Idx);
		}
	}
	return Unique.Num();
}

bool AHGCityLoader::IsWaterAt(float XCm, float YCm) const
{
	const int32 GX = FMath::FloorToInt(XCm / 100.0f);
	const int32 GY = FMath::FloorToInt(YCm / 100.0f);
	return InGrid(GX, GY) && GroundGrid[GridIdx(GX, GY)] == static_cast<uint8>(EHGVoxelBlock::Water);
}

bool AHGCityLoader::IsAsphaltAt(float XCm, float YCm) const
{
	const int32 GX = FMath::FloorToInt(XCm / 100.0f);
	const int32 GY = FMath::FloorToInt(YCm / 100.0f);
	if (!InGrid(GX, GY)) return false;
	const uint8 Cell = GroundGrid[GridIdx(GX, GY)];
	return Cell == static_cast<uint8>(EHGVoxelBlock::Asphalt) ||
		Cell == static_cast<uint8>(EHGVoxelBlock::RoadMarkWhite) ||
		Cell == static_cast<uint8>(EHGVoxelBlock::RoadMarkYellow);
}

void AHGCityLoader::SpawnAtmosphereAndLighting()
{
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	TArray<AActor*> Existing;
	UGameplayStatics::GetAllActorsOfClass(World, ADirectionalLight::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 8000), FRotator(-42.0f, -45.0f, 0.0f), Params))
		{
			if (UDirectionalLightComponent* LC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				LC->SetMobility(EComponentMobility::Movable);
				LC->SetIntensity(11500.0f);
				LC->SetLightColor(FLinearColor(1.0f, 0.96f, 0.88f));
				LC->SetAtmosphereSunLight(true);
				LC->SetForwardShadingPriority(2);
				LC->LightSourceAngle = 1.6f;
				LC->bEnableLightShaftOcclusion = true;
				LC->bEnableLightShaftBloom = true;
				LC->BloomScale = 0.20f;
				LC->BloomMaxBrightness = 3.8f;
			}
		}
	}

	UGameplayStatics::GetAllActorsOfClass(World, ASkyAtmosphere::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	// v2.0 Real3D: Native UE 5.8 Volumetric Clouds for sunny noon / pink-orange sunset / stormy night skies
	UGameplayStatics::GetAllActorsOfClass(World, AVolumetricCloud::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		World->SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	UGameplayStatics::GetAllActorsOfClass(World, ASkyLight::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 5000), FRotator::ZeroRotator, Params))
		{
			if (USkyLightComponent* SC = Sky->GetLightComponent())
			{
				SC->SetMobility(EComponentMobility::Movable);
				SC->bRealTimeCapture = true;
				SC->bLowerHemisphereIsBlack = false;
				SC->SetIntensity(4.20f);
				SC->RecaptureSky();
			}
		}
	}

	UGameplayStatics::GetAllActorsOfClass(World, AExponentialHeightFog::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 200), FRotator::ZeroRotator, Params))
		{
			if (UExponentialHeightFogComponent* FC = Fog->GetComponent())
			{
				FC->SetFogDensity(0.00018f);
				FC->SetStartDistance(42000.0f);
				FC->SetFogHeightFalloff(0.22f);
				const bool bVolFog = (!GEngine || !GEngine->GetGameUserSettings() || GEngine->GetGameUserSettings()->GetVisualEffectQuality() >= 2);
				FC->SetVolumetricFog(bVolFog);
				FC->SetVolumetricFogScatteringDistribution(0.65f);
				FC->SetVolumetricFogExtinctionScale(0.45f);
				FC->SetVolumetricFogDistance(18000.0f);
			}
		}
	}

	UGameplayStatics::GetAllActorsOfClass(World, APostProcessVolume::StaticClass(), Existing);
	APostProcessVolume* PPV = Existing.Num() > 0
		? Cast<APostProcessVolume>(Existing[0])
		: World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (PPV)
	{
		// Step 5: Respect Low preset (turn off Lumen & volumetric fog when GI quality == 0).
		int32 GiQuality = 2;
		if (GEngine && GEngine->GetGameUserSettings())
		{
			GiQuality = GEngine->GetGameUserSettings()->GetGlobalIlluminationQuality();
		}
		const bool bUseLumen = (GiQuality >= 1);
		PPV->bUnbound = true;
		PPV->Settings.bOverride_DynamicGlobalIlluminationMethod = true;
		PPV->Settings.DynamicGlobalIlluminationMethod = bUseLumen ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
		PPV->Settings.bOverride_ReflectionMethod = true;
		PPV->Settings.ReflectionMethod = bUseLumen ? EReflectionMethod::Lumen : EReflectionMethod::ScreenSpace;
		PPV->Settings.bOverride_AutoExposureMethod = true;
		PPV->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
		PPV->Settings.bOverride_AutoExposureMinBrightness = true;
		PPV->Settings.AutoExposureMinBrightness = 6.8f;
		PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
		PPV->Settings.AutoExposureMaxBrightness = 9.4f;
		PPV->Settings.bOverride_BloomIntensity = true;
		PPV->Settings.BloomIntensity = 0.48f;
		PPV->Settings.bOverride_AmbientOcclusionIntensity = true;
		PPV->Settings.AmbientOcclusionIntensity = 0.25f;
		PPV->Settings.bOverride_AmbientOcclusionRadius = true;
		PPV->Settings.AmbientOcclusionRadius = 110.0f;
		PPV->Settings.bOverride_ColorContrast = true;
		PPV->Settings.ColorContrast = FVector4(1.01f, 1.01f, 1.01f, 1.0f);
		PPV->Settings.bOverride_ColorSaturation = true;
		PPV->Settings.ColorSaturation = FVector4(1.02f, 1.02f, 1.02f, 1.0f);
	}

	// v2.0 Real3D: Legacy directional ShadowFillLights disabled (Lumen + SkyLight handle fill cleanly,
	// avoiding both washed-out night walls and the competing directional light warning).
	if (ShadowFillLights.Num() > 0)
	{
		for (UDirectionalLightComponent* Fill : ShadowFillLights)
		{
			if (Fill) { Fill->SetIntensity(0.0f); Fill->SetVisibility(false); }
		}
	}

	// 32 pooled warm sodium / cyan / magenta streetlamp PointLights snapped onto active sector bulbs at night
	if (StreetlampLightPool.Num() == 0)
	{
		for (int32 i = 0; i < 32; ++i)
		{
			UPointLightComponent* PL = NewObject<UPointLightComponent>(this);
			PL->SetupAttachment(RootScene);
			static const FColor Pal[4] = { FColor(255, 196, 118), FColor(60, 232, 255), FColor(255, 76, 198), FColor(255, 178, 92) };
			PL->SetLightColor(Pal[i % 4]);
			PL->SetAttenuationRadius(3800.0f);
			PL->bUseInverseSquaredFalloff = false;
			PL->LightFalloffExponent = 1.6f;
			PL->SetCastShadows(false);
			PL->SetIntensity(0.0f);
			PL->RegisterComponent();
			StreetlampLightPool.Add(PL);
		}
	}
}


// ============================================================================
// v2.0 REAL 3D VERTICAL SLICE — Jhanda Chowk (~200 m radius, ZERO voxels!)
// Why: Replaces every visible voxel block around Jhanda Chowk with real bevelled
//      Blender 5.3 modular kit pieces, Poly Haven 2K CC0 PBR materials, Devanagari
//      shop signboards, wettable asphalt roads, raised paver footpaths, organic
//      neem & palm trees, and the hero octagonal clock & flag tower.
// Flow: BuildRuntimeCityWorld() -> LoadReal3DAssets()
//       ProcessStreamingQueue() -> IsInPhase1Real3DZone() -> PopulateReal3DRegionHISMs()
//       Keeps GroundGrid, OccGrid, IsAsphaltAt, IsWaterAt, GetTotalBuildingCount intact.
// ============================================================================

void AHGCityLoader::LoadReal3DAssets()
{
	auto LoadSM = [](const TCHAR* Path) -> UStaticMesh*
	{
		return LoadObject<UStaticMesh>(nullptr, Path);
	};
	auto LoadMI = [](const TCHAR* Path) -> UMaterialInterface*
	{
		return LoadObject<UMaterialInterface>(nullptr, Path);
	};

	R3D_ShopOpen     = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Shopfront_Open.SM_Bldg_Shopfront_Open"));
	R3D_ShopClosed   = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Shopfront_Closed.SM_Bldg_Shopfront_Closed"));
	R3D_WallPlain    = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Wall_Plain.SM_Bldg_Wall_Plain"));
	R3D_WallWindow   = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Wall_Window.SM_Bldg_Wall_Window"));
	R3D_WallBalcony  = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Wall_Balcony.SM_Bldg_Wall_Balcony"));
	R3D_Parapet      = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Parapet.SM_Bldg_Parapet"));
	R3D_RoofSlab     = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_RoofSlab.SM_Bldg_RoofSlab"));
	R3D_WaterTank    = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_WaterTank.SM_Bldg_WaterTank"));
	R3D_ACUnit       = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_ACUnit.SM_Bldg_ACUnit"));
	R3D_SolarPanel   = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_SolarPanel.SM_Bldg_SolarPanel"));
	R3D_Signboard    = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Signboard.SM_Bldg_Signboard"));
	R3D_NeonStrip    = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_NeonStrip.SM_Bldg_NeonStrip"));
	R3D_BladeSign    = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_BladeSign.SM_Bldg_BladeSign"));
	R3D_RoadSeg      = LoadSM(TEXT("/Game/Real3D/Roads/SM_Road_Segment.SM_Road_Segment"));
	R3D_FootpathTile = LoadSM(TEXT("/Game/Real3D/Roads/SM_Footpath_Tile.SM_Footpath_Tile"));
	R3D_JhandaPillar = LoadSM(TEXT("/Game/Real3D/Landmarks/SM_JhandaChowkPillar.SM_JhandaChowkPillar"));
	R3D_StreetLamp   = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_StreetLamp.SM_Prop_StreetLamp"));
	R3D_ElectricPole = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_ElectricPole.SM_Prop_ElectricPole"));
	R3D_ChaiStall    = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_ChaiStall.SM_Prop_ChaiStall"));
	R3D_ThelaCart    = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_ThelaCart.SM_Prop_ThelaCart"));
	R3D_Bench        = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_Bench.SM_Prop_Bench"));
	R3D_TreeNeem     = LoadSM(TEXT("/Game/Real3D/Props/SM_Tree_Neem.SM_Tree_Neem"));
	R3D_TreePalm     = LoadSM(TEXT("/Game/Real3D/Props/SM_Tree_Palm.SM_Tree_Palm"));
	R3D_BikeParked   = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_BikeParked.SM_Prop_BikeParked"));
	R3D_Hoarding     = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_Hoarding.SM_Prop_Hoarding"));
	R3D_WallAd       = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_WallAd.SM_Prop_WallAd"));
	R3D_CableSag     = LoadSM(TEXT("/Game/Real3D/Props/SM_Prop_CableSag.SM_Prop_CableSag"));
	R3D_Mumty        = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_Mumty.SM_Bldg_Mumty"));
	R3D_DishAntenna  = LoadSM(TEXT("/Game/Real3D/Buildings/SM_Bldg_DishAntenna.SM_Bldg_DishAntenna"));

	R3D_WallPalettes.Reset();
	for (const TCHAR* Name : {
		TEXT("MI_Wall_Turquoise"), TEXT("MI_Wall_Coral"), TEXT("MI_Wall_Yellow"),
		TEXT("MI_Wall_Pink"), TEXT("MI_Wall_Cream"), TEXT("MI_Wall_Terracotta"), TEXT("MI_Wall_Brick") })
	{
		if (UMaterialInterface* M = LoadMI(*FString::Printf(TEXT("/Game/Real3D/Materials/%s.%s"), Name, Name)))
			R3D_WallPalettes.Add(M);
	}

	R3D_SignMIs.Reset();
	for (const TCHAR* Name : {
		TEXT("MI_T_Sign_BholaChai"), TEXT("MI_T_Sign_HzbTech"), TEXT("MI_T_Sign_JantaMed"),
		TEXT("MI_T_Sign_RanchiSilk"), TEXT("MI_T_Sign_CanarySweets"), TEXT("MI_T_Sign_DamodarHub") })
	{
		if (UMaterialInterface* M = LoadMI(*FString::Printf(TEXT("/Game/Real3D/Materials/%s.%s"), Name, Name)))
			R3D_SignMIs.Add(M);
	}

	R3D_NeonMIs.Reset();
	for (const TCHAR* Name : { TEXT("MI_Neon_Cyan"), TEXT("MI_Neon_Magenta"), TEXT("MI_Neon_Amber"), TEXT("MI_Neon_Lime") })
	{
		if (UMaterialInterface* M = LoadMI(*FString::Printf(TEXT("/Game/Real3D/Materials/%s.%s"), Name, Name)))
			R3D_NeonMIs.Add(M);
	}

	R3D_WallAdMIs.Reset();
	for (const TCHAR* Name : { TEXT("MI_WallAd_1"), TEXT("MI_WallAd_2") })
	{
		if (UMaterialInterface* M = LoadMI(*FString::Printf(TEXT("/Game/Real3D/Materials/%s.%s"), Name, Name)))
			R3D_WallAdMIs.Add(M);
	}

	R3D_HoardingMIs.Reset();
	for (const TCHAR* Name : { TEXT("MI_Hoarding_1"), TEXT("MI_Hoarding_2") })
	{
		if (UMaterialInterface* M = LoadMI(*FString::Printf(TEXT("/Game/Real3D/Materials/%s.%s"), Name, Name)))
			R3D_HoardingMIs.Add(M);
	}

		// Replace legacy voxel roofs with smooth weathered concrete slab
		if (UMaterialInterface* ConcreteMI = LoadMI(TEXT("/Game/Real3D/Materials/MI_Concrete.MI_Concrete")))
		{
			BlockMaterials[static_cast<int32>(EHGVoxelBlock::RoofSlab)] = ConcreteMI;
		}
	R3D_RoadMI      = LoadMI(TEXT("/Game/Real3D/Materials/MI_Road_Asphalt.MI_Road_Asphalt"));
	R3D_PaverMI     = LoadMI(TEXT("/Game/Real3D/Materials/MI_Footpath_Pavers.MI_Footpath_Pavers"));
	R3D_GrassMI     = LoadMI(TEXT("/Game/Real3D/Materials/M_R3D_GrassGround.M_R3D_GrassGround"));
	R3D_SoilMI      = LoadMI(TEXT("/Game/Real3D/Materials/M_R3D_SoilField.M_R3D_SoilField"));
	R3D_WaterMI     = LoadMI(TEXT("/Game/Real3D/Materials/M_R3D_WaterSmooth.M_R3D_WaterSmooth"));
	R3D_FarFacadeMI = LoadMI(TEXT("/Game/Real3D/Materials/M_R3D_FarFacade.M_R3D_FarFacade"));

	// Replace legacy pixel-window macro building materials with windowed far facade material (ZERO flat boxes!)
	if (R3D_FarFacadeMI)
	{
		for (int32 i = 0; i < MacroBuildingMaterials.Num(); ++i)
		{
			if (MacroBuildingMaterials[i])
			{
				MacroBuildingMaterials[i] = R3D_FarFacadeMI;
			}
		}
	}

	bReal3DAssetsLoaded = (R3D_WallPlain != nullptr && R3D_RoadSeg != nullptr && R3D_JhandaPillar != nullptr);
	UE_LOG(LogHG, Log, TEXT("LoadReal3DAssets: loaded=%d | WallPalettes=%d Signs=%d Neons=%d Grass=%d Soil=%d Water=%d"),
		bReal3DAssetsLoaded ? 1 : 0, R3D_WallPalettes.Num(), R3D_SignMIs.Num(), R3D_NeonMIs.Num(),
		R3D_GrassMI ? 1 : 0, R3D_SoilMI ? 1 : 0, R3D_WaterMI ? 1 : 0);
}

bool AHGCityLoader::IsInPhase1Real3DZone(const FIntPoint& RegionCoord) const
{
	// v2.0 RELEASE PUSH (Step 2): Real 3D covers the ENTIRE Hazaribagh city & district!
	return true;
}

void AHGCityLoader::SpawnJhandaChowkHeroDressing()
{
	if (bJhandaHeroSpawned || !GetWorld() || !bReal3DAssetsLoaded) return;
	bJhandaHeroSpawned = true;

	auto SpawnProp = [&](UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, bool bCollide, UMaterialInterface* MatOverride = nullptr, int32 MatSlot = 0)
	{
		if (!Mesh) return;
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetStaticMesh(Mesh);
		if (MatOverride) Comp->SetMaterial(MatSlot, MatOverride);
		Comp->SetWorldLocationAndRotation(Loc, Rot);
		Comp->SetWorldScale3D(Scale);
		Comp->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bCollide) Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Comp->SetCastShadow(true);
		Comp->RegisterComponent();
	};

	const FVector Chowk(-33561.0f, 14398.0f, 0.0f);
	// 1. Hero octagonal Jhanda Chowk clock & Indian tricolour flag tower
	SpawnProp(R3D_JhandaPillar, Chowk, FRotator::ZeroRotator, FVector::OneVector, true);

	// 2. Bhola Chacha's chai stall, thela carts, benches, parked bikes, hoardings & overhead wires framing the Chowk!
	SpawnProp(R3D_ChaiStall,  Chowk + FVector( 720.0f,  680.0f, 0.0f), FRotator(0.0f, 162.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_ThelaCart,  Chowk + FVector(-680.0f,  720.0f, 0.0f), FRotator(0.0f,  18.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_ThelaCart,  Chowk + FVector( 980.0f, -680.0f, 0.0f), FRotator(0.0f, -135.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_Bench,      Chowk + FVector( 490.0f,  420.0f, 0.0f), FRotator(0.0f, -140.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_Bench,      Chowk + FVector(-490.0f, -420.0f, 0.0f), FRotator(0.0f,   40.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_BikeParked, Chowk + FVector( 560.0f,  860.0f, 0.0f), FRotator(0.0f,  112.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_BikeParked, Chowk + FVector( 740.0f,  910.0f, 0.0f), FRotator(0.0f,  106.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_BikeParked, Chowk + FVector(-820.0f,  460.0f, 0.0f), FRotator(0.0f,  -20.0f, 0.0f), FVector::OneVector, true);
	SpawnProp(R3D_Hoarding,   Chowk + FVector(1220.0f, -180.0f, 0.0f), FRotator(0.0f,  175.0f, 0.0f), FVector::OneVector, true,
		R3D_HoardingMIs.IsValidIndex(0) ? R3D_HoardingMIs[0] : nullptr, 1);
	SpawnProp(R3D_Hoarding,   Chowk + FVector(-1180.0f, -720.0f, 0.0f), FRotator(0.0f,   20.0f, 0.0f), FVector::OneVector, true,
		R3D_HoardingMIs.IsValidIndex(1) ? R3D_HoardingMIs[1] : nullptr, 1);
	// Overhead catenary power wires crossing high above the street (never blocking eye-level camera!)
	SpawnProp(R3D_CableSag, Chowk + FVector(0.0f, 200.0f, 760.0f), FRotator(0.0f, 12.0f, 0.0f), FVector(1.05f, 1.0f, 1.0f), false);
	SpawnProp(R3D_CableSag, Chowk + FVector(250.0f, -650.0f, 820.0f), FRotator(0.0f, 96.0f, 0.0f), FVector(0.95f, 1.0f, 1.0f), false);

	// v2.0 Review-2: Place the neem tree strictly clear of the green building facade so its trunk & full crown read cleanly!
	SpawnProp(R3D_TreePalm, Chowk + FVector( 980.0f, -940.0f, 0.0f), FRotator(0.0f,  25.0f, 0.0f), FVector(1.08f), true);
	SpawnProp(R3D_TreePalm, Chowk + FVector(-1080.0f, 960.0f, 0.0f), FRotator(0.0f, 145.0f, 0.0f), FVector(0.98f), true);
	SpawnProp(R3D_TreeNeem, Chowk + FVector( 680.0f,  980.0f, 0.0f), FRotator(0.0f,  70.0f, 0.0f), FVector(0.95f), true);
	SpawnProp(R3D_TreeNeem, Chowk + FVector(-1420.0f,-920.0f, 0.0f), FRotator(0.0f, 195.0f, 0.0f), FVector(0.90f), true);
	SpawnProp(R3D_TreePalm, Chowk + FVector( 1680.0f, 450.0f, 0.0f), FRotator(0.0f, -60.0f, 0.0f), FVector(1.12f), true);
	SpawnProp(R3D_TreeNeem, Chowk + FVector(-1850.0f,1380.0f, 0.0f), FRotator(0.0f,  12.0f, 0.0f), FVector(0.92f), true);

	// v2.0 RELEASE PUSH (Step 4): Spawn all 6 recognizable Real-3D Hazaribagh landmarks at exact OSM coords!
	static bool bLandmarksSpawned = false;
	if (!bLandmarksSpawned)
	{
		bLandmarksSpawned = true;
		struct FLmSpec { const TCHAR* Path; FVector Loc; float Yaw; FVector Scale; };
		const FLmSpec Specs[] = {
			{ TEXT("/Game/Real3D/Landmarks/SM_Landmark_BusStand.SM_Landmark_BusStand"),          FVector(-17289.0f,  66450.0f, 0.0f),   0.0f, FVector::OneVector },
			// Place Jheel Pavilion right on the western shoreline facing East across the real Hazaribagh Jheel water polygon (20766..27654, -87501..-80163)!
			{ TEXT("/Game/Real3D/Landmarks/SM_Landmark_JheelPavilion.SM_Landmark_JheelPavilion"),FVector( 20100.0f, -83800.0f, 0.0f),   0.0f, FVector::OneVector },
			{ TEXT("/Game/Real3D/Landmarks/SM_Landmark_CanaryTower.SM_Landmark_CanaryTower"),    FVector(213572.0f,  -7752.0f, 0.0f),   0.0f, FVector::OneVector },
			{ TEXT("/Game/Real3D/Landmarks/SM_Landmark_BaraBazarGate.SM_Landmark_BaraBazarGate"),FVector(-57970.0f,   5538.0f, 0.0f),  90.0f, FVector::OneVector },
			{ TEXT("/Game/Real3D/Landmarks/SM_Landmark_Garage.SM_Landmark_Garage"),              FVector(-74242.0f,  33225.0f, 0.0f), 180.0f, FVector::OneVector },
			{ TEXT("/Game/Real3D/Landmarks/SM_Landmark_PoliceGate.SM_Landmark_PoliceGate"),      FVector(-116956.0f, 99675.0f, 0.0f),  45.0f, FVector::OneVector },
		};
		for (const FLmSpec& S : Specs)
		{
			if (UStaticMesh* LM = LoadObject<UStaticMesh>(nullptr, S.Path))
			{
				SpawnProp(LM, S.Loc, FRotator(0.0f, S.Yaw, 0.0f), S.Scale, true);
			}
		}
		UE_LOG(LogHG, Log, TEXT("Spawned 6 Real-3D Hazaribagh Landmarks (Bus Stand, Jheel, Canary Hill, Bara Bazar, Garage, Police Line)."));
	}

	UE_LOG(LogHG, Log, TEXT("SpawnJhandaChowkHeroDressing: Placed clock tower, chai stall, carts, bikes, hoardings, cables, leafy neem & palms."));
}

void AHGCityLoader::PopulateReal3DRegionHISMs(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord)
{
	Slot.RegionCoord = RegionCoord;
	Slot.StreetlampBulbs.Reset();

	const int32 XStart = RegionCoord.X * SectorSizeM;
	const int32 YStart = RegionCoord.Y * SectorSizeM;

	// Helper to register one HISM batch cleanly with optional material override & collision
	auto EmitBatch = [&](UStaticMesh* Mesh, UMaterialInterface* MatOverride, int32 MatSlotIdx,
		const TArray<FTransform>& Xfs, bool bCollide, bool bShadow, float CullEnd = 45000.0f)
	{
		if (!Mesh || Xfs.Num() == 0) return;
		UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetStaticMesh(Mesh);
		if (MatOverride) Comp->SetMaterial(MatSlotIdx, MatOverride);
		Comp->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bCollide)
		{
			Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		}
		Comp->SetCastShadow(bShadow);
		if (CullEnd > 0.0f) Comp->SetCullDistances(CullEnd * 0.85f, CullEnd);
		Comp->AddInstances(Xfs, false);
		Comp->RegisterComponent();
		Slot.BlockHISMs.Add(Comp);
	};

	// 1. Land-use aware smooth ground slab across the 64x64m sector (sits at Z=-15cm so roads at Z=0 sit proud).
	//    Dense urban sectors -> pavers; forest/park/open -> smooth grass; rural fields -> warm soil/earth!
	const TArray<int32>* BldgIndicesPre = SectorToBuildings.Find(RegionCoord);
	const int32 SectorBldgCount = BldgIndicesPre ? BldgIndicesPre->Num() : 0;
	const bool bHasForest = (SectorToForestPolys.Find(RegionCoord) != nullptr);
	const bool bIsDenseUrban = (SectorBldgCount >= 6) || (RegionCoord.X >= -8 && RegionCoord.X <= -4 && RegionCoord.Y >= 0 && RegionCoord.Y <= 4);
	{
		UMaterialInterface* GroundMat = bIsDenseUrban ? R3D_PaverMI.Get()
			: ((bHasForest || ((HGVoxelCityHelper::Hash2D(RegionCoord.X, RegionCoord.Y, 901) & 1u) == 0u))
				? (R3D_GrassMI ? R3D_GrassMI.Get() : R3D_PaverMI.Get())
				: (R3D_SoilMI ? R3D_SoilMI.Get() : R3D_GrassMI.Get()));
		TArray<FTransform> SectorGround;
		SectorGround.Emplace(FRotator::ZeroRotator, FVector((XStart + SectorSizeM * 0.5f) * 100.0f, (YStart + SectorSizeM * 0.5f) * 100.0f, -15.0f),
			FVector(static_cast<float>(SectorSizeM), static_cast<float>(SectorSizeM), 1.0f));
		EmitBatch(R3D_FootpathTile, GroundMat, 0, SectorGround, false, false, 65000.0f);
	}

	// 1B. Smooth water slabs for lakes/ponds (Hazaribagh Jheel, Chharwa Dam, streams!)
	if (const TArray<int32>* WaterIdxs = SectorToWaterPolys.Find(RegionCoord))
	{
		TArray<FTransform> WaterXfs;
		for (int32 gx = XStart; gx < XStart + SectorSizeM; gx += 8)
		{
			for (int32 gy = YStart; gy < YStart + SectorSizeM; gy += 8)
			{
				const FVector2D PtM(gx + 4.0, gy + 4.0);
				bool bInWater = false;
				for (int32 WI : *WaterIdxs)
				{
					if (WaterPolys.IsValidIndex(WI) && WaterPolys[WI].BoundsM.IsInside(PtM) && HGVoxelCityHelper::PointInPoly2D(PtM, WaterPolys[WI].PtsM))
					{
						bInWater = true;
						break;
					}
				}
				if (bInWater)
				{
					WaterXfs.Emplace(FRotator::ZeroRotator, FVector((gx + 4.0f) * 100.0f, (gy + 4.0f) * 100.0f, -2.0f), FVector(8.0f, 8.0f, 1.0f));
				}
			}
		}
		if (R3D_WaterMI) EmitBatch(R3D_FootpathTile, R3D_WaterMI, 0, WaterXfs, false, false, 90000.0f);
	}

	// 1C. Real 3D forest trees inside OSM forest polygons (Canary Hill, Hazaribag WLS, wooded fringes — no shadow on distant canopy for 60 fps!)
	if (const TArray<int32>* ForestIdxs = SectorToForestPolys.Find(RegionCoord))
	{
		TArray<FTransform> ForestNeemXfs, ForestPalmXfs;
		const int32 Step = bIsDenseUrban ? 24 : 16;
		for (int32 gx = XStart + 4; gx < XStart + SectorSizeM; gx += Step)
		{
			for (int32 gy = YStart + 4; gy < YStart + SectorSizeM; gy += Step)
			{
				const uint32 S = HGVoxelCityHelper::Hash2D(gx, gy, 773);
				const float PX = gx + static_cast<float>(S % 8u);
				const float PY = gy + static_cast<float>((S >> 4) % 8u);
				const FVector2D PtM(PX, PY);
				bool bInForest = false;
				for (int32 FI : *ForestIdxs)
				{
					if (ForestPolys.IsValidIndex(FI) && ForestPolys[FI].BoundsM.IsInside(PtM) && HGVoxelCityHelper::PointInPoly2D(PtM, ForestPolys[FI].PtsM))
					{
						bInForest = true;
						break;
					}
				}
				if (!bInForest) continue;
				const float Sc = 0.85f + static_cast<float>((S >> 8) % 45u) * 0.01f;
				const float Yaw = static_cast<float>(S % 360u);
				if ((S & 3u) == 0u) ForestPalmXfs.Emplace(FRotator(0.0f, Yaw, 0.0f), FVector(PX * 100.0f, PY * 100.0f, 0.0f), FVector(Sc));
				else ForestNeemXfs.Emplace(FRotator(0.0f, Yaw, 0.0f), FVector(PX * 100.0f, PY * 100.0f, 0.0f), FVector(Sc));
			}
		}
		EmitBatch(R3D_TreeNeem, nullptr, 0, ForestNeemXfs, false, false, 52000.0f);
		EmitBatch(R3D_TreePalm, nullptr, 0, ForestPalmXfs, false, false, 52000.0f);
	}

	// 2. Smooth rotated asphalt roads + raised paver footpaths + yellow/white lane markings (ZERO staircase voxels!)
	TArray<FTransform> RoadXfs, FootpathXfs, YellowMarkXfs, WhiteMarkXfs, LampXfs, PoleXfs, PalmXfs, NeemXfs;
	if (const TArray<FHGSectorSegment2D>* Roads = SectorToRoads.Find(RegionCoord))
	{
		for (const FHGSectorSegment2D& Seg : *Roads)
		{
			const float SegLen = FVector2D::Distance(Seg.A, Seg.B);
			if (SegLen < 0.25f) continue;
			const FVector2D MidM = (Seg.A + Seg.B) * 0.5f;
			const FIntPoint MidSector(FMath::FloorToInt(MidM.X / SectorSizeM), FMath::FloorToInt(MidM.Y / SectorSizeM));
			if (MidSector != RegionCoord) continue;

			const FVector2D Dir = (Seg.B - Seg.A) / SegLen;
			const FVector2D Perp(-Dir.Y, Dir.X);
			const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			const FRotator Rot(0.0f, YawDeg, 0.0f);

			// Exact Z=0.0 top surface (mesh top is at Z=0!) so Chaos vehicle physics stays unchanged!
			const float WidthM = Seg.HalfWidthM * 2.0f;
			RoadXfs.Emplace(Rot, FVector(MidM.X * 100.0f, MidM.Y * 100.0f, 0.0f), FVector(SegLen + 1.2f, WidthM, 1.0f));

			// Raised bevelled footpaths on both edges of the road (gentle 4cm kerb — cars never flip!)
			const float FootW = 2.4f;
			const float FootOff = Seg.HalfWidthM + FootW * 0.5f;
			FootpathXfs.Emplace(Rot, FVector((MidM.X + Perp.X * FootOff) * 100.0f, (MidM.Y + Perp.Y * FootOff) * 100.0f, -10.0f), FVector(SegLen + 1.0f, FootW, 1.0f));
			FootpathXfs.Emplace(Rot, FVector((MidM.X - Perp.X * FootOff) * 100.0f, (MidM.Y - Perp.Y * FootOff) * 100.0f, -10.0f), FVector(SegLen + 1.0f, FootW, 1.0f));

			// Smooth oriented lane lines (using wettable road ribbon scale cleanly flush at Z=+1cm)
			if (Seg.bYellowDivider)
			{
				YellowMarkXfs.Emplace(Rot, FVector(MidM.X * 100.0f, MidM.Y * 100.0f, 1.2f), FVector(SegLen, 0.16f, 0.08f));
			}
			else if (Seg.bWhiteDashes)
			{
				for (float d = 1.5f; d < SegLen - 1.0f; d += 6.0f)
				{
					const float DL = FMath::Min(2.8f, SegLen - d);
					if (DL < 0.5f) continue;
					const FVector2D DP = Seg.A + Dir * (d + DL * 0.5f);
					WhiteMarkXfs.Emplace(Rot, FVector(DP.X * 100.0f, DP.Y * 100.0f, 1.2f), FVector(DL, 0.14f, 0.08f));
				}
			}

			// Slim curved streetlamps & electric poles flanking main roads — clear of ALL lanes, junctions & GPS routes!
			auto ClearOfAllRoadsM = [&](const FVector2D& PtM, float MinPadM) -> bool
			{
				for (const FHGSectorSegment2D& OS : *Roads)
				{
					const FVector2D AB = OS.B - OS.A;
					const float L2 = AB.SizeSquared();
					if (L2 < 0.01f) continue;
					const float T = FMath::Clamp(FVector2D::DotProduct(PtM - OS.A, AB) / L2, 0.0f, 1.0f);
					if (FVector2D::Distance(PtM, OS.A + AB * T) < OS.HalfWidthM + MinPadM) return false;
				}
				return true;
			};
			if (Seg.HalfWidthM >= 2.2f && SegLen >= 16.0f)
			{
				constexpr float LampStepM = 24.0f;
				const float FirstLamp = FMath::CeilToFloat((Seg.CumDistStartM + 8.0f) / LampStepM) * LampStepM;
				for (float Cum = FirstLamp; Cum <= Seg.CumDistStartM + SegLen - 8.0f; Cum += LampStepM)
				{
					const FVector2D RP = Seg.A + Dir * (Cum - Seg.CumDistStartM);
					const int32 Idx = FMath::RoundToInt(Cum / LampStepM);
					const float Side = ((Idx % 2) == 0) ? 1.0f : -1.0f;
					const FVector2D LP = RP + Perp * Side * (Seg.HalfWidthM + 3.0f);
					if (ClearOfAllRoadsM(LP, 2.2f))
					{
						const float LampYaw = YawDeg + (Side > 0 ? -90.0f : 90.0f);
						LampXfs.Emplace(FRotator(0.0f, LampYaw, 0.0f), FVector(LP.X * 100.0f, LP.Y * 100.0f, 10.0f), FVector::OneVector);
						Slot.StreetlampBulbs.Emplace((LP.X - Perp.X * Side * 1.4f) * 100.0f, (LP.Y - Perp.Y * Side * 1.4f) * 100.0f, 610.0f);
					}

					if ((Idx % 3) == 1)
					{
						const FVector2D PP = RP - Perp * Side * (Seg.HalfWidthM + 3.4f);
						if (ClearOfAllRoadsM(PP, 2.2f))
						{
							PoleXfs.Emplace(FRotator(0.0f, YawDeg, 0.0f), FVector(PP.X * 100.0f, PP.Y * 100.0f, 10.0f), FVector::OneVector);
						}
					}
					else if ((Idx % 4) == 2 && Seg.HalfWidthM >= 4.0f)
					{
						const FVector2D TP = RP + Perp * Side * (Seg.HalfWidthM + 3.8f);
						if (ClearOfAllRoadsM(TP, 2.4f))
						{
							if ((Idx % 8) == 2) PalmXfs.Emplace(FRotator(0.0f, Idx * 47.0f, 0.0f), FVector(TP.X * 100.0f, TP.Y * 100.0f, 10.0f), FVector(0.95f));
							else NeemXfs.Emplace(FRotator(0.0f, Idx * 63.0f, 0.0f), FVector(TP.X * 100.0f, TP.Y * 100.0f, 10.0f), FVector(0.80f));
						}
					}
				}
			}
		}
	}

	EmitBatch(R3D_RoadSeg, R3D_RoadMI, 0, RoadXfs, false, false, 60000.0f);
	EmitBatch(R3D_FootpathTile, R3D_PaverMI, 0, FootpathXfs, true, false, 50000.0f);
	if (R3D_NeonMIs.IsValidIndex(2)) EmitBatch(R3D_RoadSeg, R3D_NeonMIs[2], 0, YellowMarkXfs, false, false, 35000.0f);
	if (BlockMaterials.IsValidIndex(static_cast<int32>(EHGVoxelBlock::RoadMarkWhite)))
		EmitBatch(R3D_RoadSeg, BlockMaterials[static_cast<int32>(EHGVoxelBlock::RoadMarkWhite)], 0, WhiteMarkXfs, false, false, 35000.0f);
	EmitBatch(R3D_StreetLamp, nullptr, 0, LampXfs, true, false, 36000.0f);
	EmitBatch(R3D_ElectricPole, nullptr, 0, PoleXfs, true, false, 36000.0f);
	EmitBatch(R3D_TreePalm, nullptr, 0, PalmXfs, true, false, 38000.0f);
	EmitBatch(R3D_TreeNeem, nullptr, 0, NeemXfs, true, false, 38000.0f);

	// 2B. v2.0 Seeded Roadside 3D Building Infill & Village Clusters (fills empty Matwari / Highway / village sectors using existing kit only!)
	{
		const int32 InfillNumPal = FMath::Max(1, R3D_WallPalettes.Num());
		TArray<TArray<FTransform>> InfShopPal, InfPlainPal, InfWinPal;
		InfShopPal.SetNum(InfillNumPal); InfPlainPal.SetNum(InfillNumPal); InfWinPal.SetNum(InfillNumPal);
		TArray<FTransform> InfRoofXfs, InfTankXfs, InfTreeNeemXfs, InfTreePalmXfs, InfStallXfs;

		TArray<FVector2D> KeepClearPts;
		if (UHGCityDataSubsystem* CD = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr)
		{
			for (const FHGLandmark& LM : CD->GetLandmarks())
			{
				KeepClearPts.Emplace(LM.Location.X / 100.0, LM.Location.Y / 100.0);
			}
		}
		KeepClearPts.Emplace(-335.61, 143.98);
		KeepClearPts.Emplace(-172.89, 664.50);
		KeepClearPts.Emplace(201.00, -838.00);
		KeepClearPts.Emplace(2135.72, -77.52);
		KeepClearPts.Emplace(-579.70, 55.38);
		KeepClearPts.Emplace(-742.42, 332.25);
		KeepClearPts.Emplace(-1169.56, 996.75);
		const float SectorDistFromTownM = FVector2D((XStart + 32.0), (YStart + 32.0)).Size();
		const bool bIsOuterVillage = (SectorDistFromTownM > 1400.0f) && (SectorBldgCount == 0);
		const float InfillPlotStepM = bIsOuterVillage ? 24.0f : 12.0f;

		if (const TArray<FHGSectorSegment2D>* InfRoads = SectorToRoads.Find(RegionCoord))
		{
			auto PointNearAnyRoad = [&](const FVector2D& PtM, float MinClearM) -> bool
			{
				for (const FHGSectorSegment2D& RS : *InfRoads)
				{
					const FVector2D AB = RS.B - RS.A;
					const float LenSq = AB.SizeSquared();
					if (LenSq < 0.01f) continue;
					const float T = FMath::Clamp(FVector2D::DotProduct(PtM - RS.A, AB) / LenSq, 0.0f, 1.0f);
					const FVector2D Closest = RS.A + AB * T;
					if (FVector2D::Distance(PtM, Closest) < RS.HalfWidthM + MinClearM) return true;
				}
				return false;
			};
			auto PointClearOfWaterAndLandmarks = [&](const FVector2D& PtM) -> bool
			{
				if (IsWaterAt(PtM.X * 100.0f, PtM.Y * 100.0f)) return false;
				for (const FVector2D& KC : KeepClearPts)
				{
					if (FVector2D::Distance(PtM, KC) < 28.0f) return false;
				}
				if (const TArray<int32>* WIdxs = SectorToWaterPolys.Find(RegionCoord))
				{
					for (int32 WI : *WIdxs)
					{
						if (WaterPolys.IsValidIndex(WI) && WaterPolys[WI].BoundsM.IsInside(PtM) && HGVoxelCityHelper::PointInPoly2D(PtM, WaterPolys[WI].PtsM))
							return false;
					}
				}
				if (BldgIndicesPre)
				{
					for (int32 BI : *BldgIndicesPre)
					{
						if (!Buildings.IsValidIndex(BI)) continue;
						const FHGVoxelBuildingDef& EB = Buildings[BI];
						if (PtM.X >= EB.MinX - 5.0f && PtM.X <= EB.MaxX + 6.0f && PtM.Y >= EB.MinY - 5.0f && PtM.Y <= EB.MaxY + 6.0f)
							return false;
					}
				}
				return true;
			};

			TArray<FVector2D> PlacedCenters;
			for (const FHGSectorSegment2D& Seg : *InfRoads)
			{
				const float SegLen = FVector2D::Distance(Seg.A, Seg.B);
				if (SegLen < 9.0f) continue;
				const FVector2D MidM = (Seg.A + Seg.B) * 0.5f;
				if (FIntPoint(FMath::FloorToInt(MidM.X / SectorSizeM), FMath::FloorToInt(MidM.Y / SectorSizeM)) != RegionCoord) continue;

				const FVector2D Dir = (Seg.B - Seg.A) / SegLen;
				const FVector2D Perp(-Dir.Y, Dir.X);
				const float RoadYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));

				for (float d = 5.0f; d < SegLen - 4.0f; d += InfillPlotStepM)
				{
					for (int32 SideIdx = 0; SideIdx < 2; ++SideIdx)
					{
						const float Side = (SideIdx == 0) ? 1.0f : -1.0f;
						const uint32 Seed = HGVoxelCityHelper::Hash2D(FMath::RoundToInt(Seg.A.X + d * Dir.X), FMath::RoundToInt(Seg.A.Y + d * Dir.Y), 4409 + SideIdx * 71);
						if (bIsOuterVillage && (Seed % 3u) == 0u) continue; // Loose village cluster!
						if (!bIsOuterVillage && (Seed % 7u) == 0u) continue; // Occasional alleyway / stall pocket!

						const float WidthM = 5.0f + static_cast<float>(Seed % 5u) * 1.3f;  // 5..10.2m plot
						const float DepthM = 5.0f + static_cast<float>((Seed >> 4) % 4u);  // 5..8m depth
						const float SetbackM = Seg.HalfWidthM + DepthM * 0.5f + (bIsOuterVillage ? 6.0f : 3.6f);
						const FVector2D CenterM = Seg.A + Dir * d + Perp * Side * SetbackM;

						if (CenterM.X < XStart + 2.0f || CenterM.X > XStart + SectorSizeM - 2.0f || CenterM.Y < YStart + 2.0f || CenterM.Y > YStart + SectorSizeM - 2.0f) continue;
						if (PointNearAnyRoad(CenterM, DepthM * 0.5f + 1.4f)) continue;
						if (!PointClearOfWaterAndLandmarks(CenterM)) continue;

						bool bOverlap = false;
						for (const FVector2D& PC : PlacedCenters)
						{
							if (FVector2D::Distance(CenterM, PC) < (WidthM * 0.85f + 1.5f)) { bOverlap = true; break; }
						}
						if (bOverlap) continue;
						PlacedCenters.Add(CenterM);

						const int32 PalIdx = static_cast<int32>(Seed % static_cast<uint32>(InfillNumPal));
						const int32 Floors = bIsOuterVillage ? (1 + static_cast<int32>((Seed >> 8) % 2u)) : (2 + static_cast<int32>((Seed >> 8) % 4u));
						const float FrontYaw = RoadYaw + (Side > 0 ? -90.0f : 90.0f);
						const FVector Pos(CenterM.X * 100.0f, CenterM.Y * 100.0f, 0.0f);
						const float SX = DepthM / 4.0f;
						const float SY = WidthM / 4.0f;

						// Build clean 4-sided compact building using existing 4m kit bays (ZERO voxel cubes!)
						for (int32 Face = 0; Face < 4; ++Face)
						{
							const bool bFront = (Face == 0);
							const float FYaw = FrontYaw + Face * 90.0f;
							const FRotator FRot(0.0f, FYaw, 0.0f);
							const float HalfOut = ((Face % 2) == 0 ? DepthM : WidthM) * 50.0f;
							const float FaceScaleY = ((Face % 2) == 0 ? SY : SX);
							const FVector FaceBase = Pos + FRot.Vector() * HalfOut;

							if (bFront && !bIsOuterVillage) InfShopPal[PalIdx].Emplace(FRot, FaceBase, FVector(1.0f, FaceScaleY, 1.0f));
							else InfPlainPal[PalIdx].Emplace(FRot, FaceBase, FVector(1.0f, FaceScaleY, 1.0f));

							for (int32 fl = 1; fl < Floors; ++fl)
							{
								const FVector FlBase = FaceBase + FVector(0.0f, 0.0f, fl * 300.0f);
								if (bFront || (Face == 2) || ((Seed + fl) % 2u == 0u)) InfWinPal[PalIdx].Emplace(FRot, FlBase, FVector(1.0f, FaceScaleY, 1.0f));
								else InfPlainPal[PalIdx].Emplace(FRot, FlBase, FVector(1.0f, FaceScaleY, 1.0f));
							}
						}
						InfRoofXfs.Emplace(FRotator(0.0f, FrontYaw, 0.0f), Pos + FVector(0.0f, 0.0f, Floors * 300.0f), FVector(SX, SY, 1.0f));
						if ((Seed % 2u) == 0u) InfTankXfs.Emplace(FRotator(0.0f, FrontYaw, 0.0f), Pos + FVector(0.0f, 0.0f, Floors * 300.0f), FVector::OneVector);

						// Roadside tree / chai stall accent — strictly clear of ALL lanes, junctions & shopfronts!
						const FVector2D FrontPtM = Seg.A + Dir * d + Perp * Side * (Seg.HalfWidthM + 4.2f);
						if (!PointNearAnyRoad(FrontPtM, 2.8f) && PointClearOfWaterAndLandmarks(FrontPtM))
						{
							if ((Seed % 5u) == 1u && !bIsOuterVillage && R3D_ChaiStall)
							{
								InfStallXfs.Emplace(FRotator(0.0f, FrontYaw, 0.0f), FVector(FrontPtM.X * 100.0f, FrontPtM.Y * 100.0f, 0.0f), FVector::OneVector);
							}
							else if ((Seed % 3u) == 0u)
							{
								if ((Seed & 1u) == 0u) InfTreeNeemXfs.Emplace(FRotator(0.0f, Seed % 360u, 0.0f), FVector(FrontPtM.X * 100.0f, FrontPtM.Y * 100.0f, 0.0f), FVector(0.82f));
								else InfTreePalmXfs.Emplace(FRotator(0.0f, Seed % 360u, 0.0f), FVector(FrontPtM.X * 100.0f, FrontPtM.Y * 100.0f, 0.0f), FVector(0.92f));
							}
						}
					}
				}
			}
		}

		for (int32 p = 0; p < InfillNumPal; ++p)
		{
			UMaterialInterface* PalMI = R3D_WallPalettes.IsValidIndex(p) ? R3D_WallPalettes[p] : nullptr;
			EmitBatch(R3D_ShopOpen,   PalMI, 0, InfShopPal[p],  true, false, 45000.0f);
			EmitBatch(R3D_WallPlain,  PalMI, 0, InfPlainPal[p], true, false, 45000.0f);
			EmitBatch(R3D_WallWindow, PalMI, 0, InfWinPal[p],   true, false, 45000.0f);
		}
		EmitBatch(R3D_RoofSlab,  nullptr, 0, InfRoofXfs,     true, false, 48000.0f);
		EmitBatch(R3D_WaterTank, nullptr, 0, InfTankXfs,     false, false, 38000.0f);
		EmitBatch(R3D_ChaiStall, nullptr, 0, InfStallXfs,    true, false, 32000.0f);
		EmitBatch(R3D_TreeNeem,  nullptr, 0, InfTreeNeemXfs, false, false, 42000.0f);
		EmitBatch(R3D_TreePalm,  nullptr, 0, InfTreePalmXfs, false, false, 42000.0f);
	}

	// 3. Modular 3m Bevelled Buildings in sunny crime-city palette (turquoise, coral, yellow, pink, cream, terracotta, brick!)
	//    + Hindi/English signboards + 2172 neon strips & blade signs + rooftop tanks, AC units, solar panels!
	const TArray<int32>* BldgIndices = SectorToBuildings.Find(RegionCoord);
	if (!BldgIndices) return;

	const int32 NumPal = FMath::Max(1, R3D_WallPalettes.Num());
	const int32 NumSigns = FMath::Max(1, R3D_SignMIs.Num());
	const int32 NumNeons = FMath::Max(1, R3D_NeonMIs.Num());

	TArray<TArray<FTransform>> ShopOpenByPal, ShopClosedByPal, WallPlainByPal, WallWinByPal, WallBalByPal, ParapetByPal;
	ShopOpenByPal.SetNum(NumPal); ShopClosedByPal.SetNum(NumPal);
	WallPlainByPal.SetNum(NumPal); WallWinByPal.SetNum(NumPal);
	WallBalByPal.SetNum(NumPal); ParapetByPal.SetNum(NumPal);

	TArray<TArray<FTransform>> SignByMI; SignByMI.SetNum(NumSigns);
	TArray<TArray<FTransform>> NeonByMI; NeonByMI.SetNum(NumNeons);
	TArray<TArray<FTransform>> BladeByMI; BladeByMI.SetNum(NumNeons);
	TArray<FTransform> RoofXfs, TankXfs, ACXfs, SolarXfs, MumtyXfs, DishXfs, WallAd0Xfs, WallAd1Xfs, CableXfs;

	for (int32 BIdx : *BldgIndices)
	{
		if (!Buildings.IsValidIndex(BIdx)) continue;
		const FHGVoxelBuildingDef& B = Buildings[BIdx];
		// Emit each building strictly once from the sector owning its center (zero duplicate buildings!)
		const FIntPoint OwnerSector(
			FMath::FloorToInt(static_cast<float>((B.MinX + B.MaxX) / 2) / SectorSizeM),
			FMath::FloorToInt(static_cast<float>((B.MinY + B.MaxY) / 2) / SectorSizeM));
		if (OwnerSector != RegionCoord) continue;

		const uint32 Seed = HGVoxelCityHelper::Hash2D(B.MinX, B.MinY, 2172);
		const int32 PalIdx = static_cast<int32>(Seed % static_cast<uint32>(NumPal));
		const int32 NeonIdx = static_cast<int32>((Seed >> 4) % static_cast<uint32>(NumNeons));
		// Vary heights naturally (2..6 floors) so skyline isn't a flat plateau!
		const int32 Floors = FMath::Clamp(B.Floors + static_cast<int32>((Seed % 3u) - 1u), 2, 6);
		const float X0 = B.MinX * 100.0f, X1 = (B.MaxX + 1) * 100.0f;
		const float Y0 = B.MinY * 100.0f, Y1 = (B.MaxY + 1) * 100.0f;
		const float CX = (X0 + X1) * 0.5f, CY = (Y0 + Y1) * 0.5f;
		const float SpanXM = FMath::Max(4.0f, (X1 - X0) / 100.0f);
		const float SpanYM = FMath::Max(4.0f, (Y1 - Y0) / 100.0f);
		const float TopZ = Floors * 300.0f;

		// Clear small open plaza around Jhanda Chowk pillar AND widen clearance for hero street vista
		if (FVector2D::Distance(FVector2D(CX, CY), FVector2D(-33561.0f, 14398.0f)) < 1400.0f)
		{
			continue;
		}

		// Roof slab + varied roof clutter (water tank, solar array, mumty stair room, DTH dish antennas!)
		RoofXfs.Emplace(FRotator::ZeroRotator, FVector(CX, CY, TopZ), FVector(SpanXM / 4.0f, SpanYM / 4.0f, 1.0f));
		if (B.bHasWaterTank || (Seed % 2u) == 1u)
		{
			TankXfs.Emplace(FRotator(0.0f, (Seed % 4) * 90.0f, 0.0f), FVector(X0 + 160.0f, Y0 + 160.0f, TopZ), FVector::OneVector);
		}
		if ((Seed % 2u) == 0u)
		{
			SolarXfs.Emplace(FRotator(0.0f, 180.0f, 0.0f), FVector(CX + 80.0f, CY, TopZ), FVector::OneVector);
		}
		if ((Seed % 3u) != 0u && SpanXM >= 6.0f && SpanYM >= 6.0f)
		{
			MumtyXfs.Emplace(FRotator(0.0f, ((Seed >> 2) % 4u) * 90.0f, 0.0f), FVector(X1 - 190.0f, Y1 - 190.0f, TopZ), FVector::OneVector);
		}
		if ((Seed % 2u) == 0u)
		{
			DishXfs.Emplace(FRotator(0.0f, (Seed * 37u) % 360u, 0.0f), FVector(X0 + 140.0f, Y1 - 140.0f, TopZ), FVector::OneVector);
		}

		// Build all 4 facades using 4m-wide modular kit bays (scaled slightly to fit exact footprint edge cleanly!)
		for (int32 Face = 0; Face < 4; ++Face)
		{
			const bool bFront = (Face == static_cast<int32>(B.DoorFace));
			const float LenM = (Face < 2) ? SpanYM : SpanXM;
			const int32 Bays = FMath::Max(1, FMath::RoundToInt(LenM / 4.0f));
			const float BayStepM = LenM / static_cast<float>(Bays);
			const float ScaleY = BayStepM / 4.0f;
			const float YawDeg = (Face == 0) ? 0.0f : (Face == 1 ? 180.0f : (Face == 2 ? 90.0f : -90.0f));
			const FRotator FRot(0.0f, YawDeg, 0.0f);
			const FVector Normal = FRot.Vector();

			for (int32 bi = 0; bi < Bays; ++bi)
			{
				const float AlongCm = (-LenM * 0.5f + (bi + 0.5f) * BayStepM) * 100.0f;
				FVector BasePos(CX, CY, 0.0f);
				if (Face == 0) BasePos = FVector(X1, CY + AlongCm, 0.0f);
				else if (Face == 1) BasePos = FVector(X0, CY + AlongCm, 0.0f);
				else if (Face == 2) BasePos = FVector(CX + AlongCm, Y1, 0.0f);
				else BasePos = FVector(CX + AlongCm, Y0, 0.0f);

				// Ground floor: shopfronts & signs on urban street-facing facades (keep rural village homes natural & clean!)
				if (bFront && bIsDenseUrban)
				{
					const bool bOpen = (((Seed + bi) % 3u) != 0u);
					(bOpen ? ShopOpenByPal : ShopClosedByPal)[PalIdx].Emplace(FRot, BasePos, FVector(1.0f, ScaleY, 1.0f));
					// Devanagari/English signboard above shopfront!
					const int32 SIdx = static_cast<int32>((Seed + bi * 3u) % static_cast<uint32>(NumSigns));
					SignByMI[SIdx].Emplace(FRot, BasePos + Normal * 34.0f + FVector(0, 0, 298.0f), FVector(1.0f, FMath::Min(1.0f, ScaleY), 1.0f));
					// Thin horizontal neon accent strip above awning
					NeonByMI[NeonIdx].Emplace(FRot, BasePos + Normal * 28.0f + FVector(0, 0, 355.0f), FVector(1.0f, ScaleY, 1.0f));
				}
				else
				{
					// v2.1 Wall life: add small ground-floor corner shops & frequent painted Hindi ads on flat side walls!
					const bool bSideShop = bIsDenseUrban && (bi == 0) && ((Seed % 4u) == 1u);
					if (bSideShop)
					{
						ShopOpenByPal[PalIdx].Emplace(FRot, BasePos, FVector(1.0f, ScaleY, 1.0f));
						const int32 SIdx = static_cast<int32>((Seed + bi * 5u + Face) % static_cast<uint32>(NumSigns));
						SignByMI[SIdx].Emplace(FRot, BasePos + Normal * 34.0f + FVector(0, 0, 298.0f), FVector(1.0f, FMath::Min(1.0f, ScaleY), 1.0f));
					}
					else
					{
						WallPlainByPal[PalIdx].Emplace(FRot, BasePos, FVector(1.0f, ScaleY, 1.0f));
						if (bIsDenseUrban && (((Seed + bi + Face) % 3u) != 0u))
						{
							(((Seed + Face) % 2u) == 0u ? WallAd0Xfs : WallAd1Xfs).Emplace(FRot, BasePos + Normal * 8.0f + FVector(0, 0, 195.0f), FVector::OneVector);
						}
					}
				}

				// Upper floors: far fewer empty squares — mix balconies, chhajja windows, painted ads & AC units!
				for (int32 fl = 1; fl < Floors; ++fl)
				{
					const FVector FlPos = BasePos + FVector(0.0f, 0.0f, fl * 300.0f);
					if ((bFront && ((bi + fl) % 2 == 0)) || (!bFront && bIsDenseUrban && ((Seed + bi + fl + Face) % 4u == 0u)))
					{
						WallBalByPal[PalIdx].Emplace(FRot, FlPos, FVector(1.0f, ScaleY, 1.0f));
					}
					else if ((bi % 2 == 0) || bFront || ((Seed + fl) % 2u == 0u))
					{
						WallWinByPal[PalIdx].Emplace(FRot, FlPos, FVector(1.0f, ScaleY, 1.0f));
						if ((Seed + bi + fl) % 3u == 0u)
						{
							ACXfs.Emplace(FRot, FlPos + Normal * 24.0f + FVector(0.0f, 0.0f, 42.0f), FVector::OneVector);
						}
					}
					else
					{
						WallPlainByPal[PalIdx].Emplace(FRot, FlPos, FVector(1.0f, ScaleY, 1.0f));
						if (bIsDenseUrban && fl == 1 && ((Seed + bi) % 2u == 0u))
						{
							(((Seed + fl) % 2u) == 0u ? WallAd0Xfs : WallAd1Xfs).Emplace(FRot, FlPos + Normal * 8.0f + FVector(0, 0, 155.0f), FVector(1.0f, 0.85f, 0.85f));
						}
					}
				}

				// Hanging sagging street cables along upper urban facades
				if (bFront && bIsDenseUrban && bi == 0 && (Seed % 3u == 0u) && Floors >= 2)
				{
					CableXfs.Emplace(FRotator(0.0f, YawDeg + 90.0f, 0.0f), BasePos + Normal * 46.0f + FVector(0.0f, 0.0f, 520.0f), FVector(0.75f, 0.75f, 0.85f));
				}

				// Parapet + glowing roofline neon trim (urban buildings only so villages feel authentic!)
				ParapetByPal[PalIdx].Emplace(FRot, BasePos + FVector(0.0f, 0.0f, TopZ), FVector(1.0f, ScaleY, 1.0f));
				if (bFront && bIsDenseUrban)
				{
					NeonByMI[(NeonIdx + 1) % NumNeons].Emplace(FRot, BasePos + Normal * 18.0f + FVector(0.0f, 0.0f, TopZ + 102.0f), FVector(1.0f, ScaleY, 1.0f));
				}
			}

			// Vertical cyberpunk blade sign on corners of taller urban buildings
			if (bFront && bIsDenseUrban && Floors >= 3)
			{
				const FVector BladePos = (Face == 0) ? FVector(X1 + 12.0f, Y1 - 80.0f, 520.0f)
					: (Face == 1) ? FVector(X0 - 12.0f, Y0 + 80.0f, 520.0f)
					: (Face == 2) ? FVector(X1 - 80.0f, Y1 + 12.0f, 520.0f)
					: FVector(X0 + 80.0f, Y0 - 12.0f, 520.0f);
				BladeByMI[(NeonIdx + 2) % NumNeons].Emplace(FRot, BladePos, FVector::OneVector);
			}
		}
	}

	// Emit all modular building batches!
	for (int32 p = 0; p < NumPal; ++p)
	{
		UMaterialInterface* WallMI = R3D_WallPalettes.IsValidIndex(p) ? R3D_WallPalettes[p] : nullptr;
		EmitBatch(R3D_ShopOpen,    WallMI, 0, ShopOpenByPal[p],   true, true, 50000.0f);
		EmitBatch(R3D_ShopClosed,  WallMI, 0, ShopClosedByPal[p], true, true, 50000.0f);
		EmitBatch(R3D_WallPlain,   WallMI, 0, WallPlainByPal[p],  true, true, 50000.0f);
		EmitBatch(R3D_WallWindow,  WallMI, 0, WallWinByPal[p],    true, true, 50000.0f);
		EmitBatch(R3D_WallBalcony, WallMI, 0, WallBalByPal[p],    true, true, 50000.0f);
		EmitBatch(R3D_Parapet,     WallMI, 0, ParapetByPal[p],    true, true, 50000.0f);
	}
	EmitBatch(R3D_RoofSlab,    nullptr, 0, RoofXfs,  true,  false, 52000.0f);
	EmitBatch(R3D_WaterTank,   nullptr, 0, TankXfs,  false, false, 32000.0f);
	EmitBatch(R3D_ACUnit,      nullptr, 0, ACXfs,    false, false, 24000.0f);
	EmitBatch(R3D_SolarPanel,  nullptr, 0, SolarXfs, false, false, 32000.0f);
	EmitBatch(R3D_Mumty,       nullptr, 0, MumtyXfs, false, false, 38000.0f);
	EmitBatch(R3D_DishAntenna, nullptr, 0, DishXfs,  false, false, 28000.0f);
	EmitBatch(R3D_WallAd, R3D_WallAdMIs.IsValidIndex(0) ? R3D_WallAdMIs[0] : nullptr, 0, WallAd0Xfs, false, false, 35000.0f);
	EmitBatch(R3D_WallAd, R3D_WallAdMIs.IsValidIndex(1) ? R3D_WallAdMIs[1] : nullptr, 0, WallAd1Xfs, false, false, 35000.0f);
	EmitBatch(R3D_CableSag, nullptr, 0, CableXfs, false, false, 24000.0f);

	for (int32 s = 0; s < NumSigns; ++s)
	{
		if (R3D_SignMIs.IsValidIndex(s)) EmitBatch(R3D_Signboard, R3D_SignMIs[s], 1, SignByMI[s], false, false, 35000.0f);
	}
	for (int32 n = 0; n < NumNeons; ++n)
	{
		if (R3D_NeonMIs.IsValidIndex(n))
		{
			EmitBatch(R3D_NeonStrip, R3D_NeonMIs[n], 0, NeonByMI[n], false, false, 38000.0f);
			EmitBatch(R3D_BladeSign, R3D_NeonMIs[n], 0, BladeByMI[n], false, false, 38000.0f);
		}
	}
}
