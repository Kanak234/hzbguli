// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGCityLoader.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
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
	// Deterministic fast integer hash for procedural city infill variation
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
}

AHGCityLoader::AHGCityLoader()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.2f; // Stream chunks smoothly 5 times per second

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	// Continuous flat Z=0 collider across 4.8km x 4.8km so distant AI traffic never drops out of loaded chunks
	FlatGroundCollider = CreateDefaultSubobject<UBoxComponent>(TEXT("FlatGroundCollider"));
	FlatGroundCollider->SetupAttachment(RootScene);
	FlatGroundCollider->SetBoxExtent(FVector(240000.0f, 240000.0f, 50.0f));
	FlatGroundCollider->SetRelativeLocation(FVector(0.0f, 0.0f, -50.0f));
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

	// Track active camera or player pawn for chunk streaming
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
	UpdateNightStreetlampLights(FocusLoc);
}

void AHGCityLoader::BuildRuntimeCityWorld()
{
	if (bBuilt || !GetWorld())
	{
		return;
	}
	bBuilt = true;

	// 0. Remove any leftover legacy static mesh actors from older non-voxel map saves
	{
		TArray<AActor*> OldStaticActors;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AStaticMeshActor::StaticClass(), OldStaticActors);
		for (AActor* A : OldStaticActors)
		{
			if (A && A != this) A->Destroy();
		}
	}

	// 1. Load SM_VoxelCube and all 24 MV_* textures/materials created by HGCityBuilderCommandlet
	LoadVoxelAssets();

	// 2. Rasterize OSM roads, water, 465 OSM buildings + ~2,850 procedural infill buildings + landmarks into flat grid
	GenerateCityLayoutFromOsm();

	// 3. Build Macro LOD buildings, macro ground tiles, and blocky sky clouds
	BuildStaticMacroAndCloudHISMs();

	// 4. Spawn Lumen-lit SkyAtmosphere, Sun, RealTime SkyLight, Fog, and EV100 8-12 PostProcessVolume
	SpawnAtmosphereAndLighting();

	// 5. Spawn distant LiDAR Skyline Point Cloud (NoCollision background ring)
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

	// 6. Link lighting actors and NightGlow MPC driver into HGEnvironmentSubsystem
	if (UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->RefreshSceneActors();
	}

	// 7. Stream initial Jhanda Chowk chunks immediately before player pawn spawns/settles
	ForceStreamAroundLocation(FVector(-33561.0f, 16832.0f, 0.0f));

	UE_LOG(LogHG, Log, TEXT("AHGCityLoader built flat Voxel Hazaribagh: %d total buildings (%d streaming sectors populated)."),
		Buildings.Num(), SectorToBuildings.Num());
}

void AHGCityLoader::LoadVoxelAssets()
{
	VoxelCubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/City/Voxel/SM_VoxelCube.SM_VoxelCube"));
	if (!VoxelCubeMesh)
	{
		VoxelCubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UE_LOG(LogHG, Warning, TEXT("SM_VoxelCube missing; falling back to BasicShapes Cube."));
	}

	BlockMaterials.SetNum(HGVoxelInfo::BlockCount);
	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		const FString Suffix = HGVoxelInfo::GetBlockAssetSuffix(static_cast<EHGVoxelBlock>(i));
		const FString MatPath = FString::Printf(TEXT("/Game/City/Voxel/Materials/MV_%s.MV_%s"), *Suffix, *Suffix);
		BlockMaterials[i] = LoadObject<UMaterialInterface>(nullptr, *MatPath);
	}

	CloudMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_VoxelCloud.MV_VoxelCloud"));
}

void AHGCityLoader::GenerateCityLayoutFromOsm()
{
	GroundGrid.Init(static_cast<uint8>(EHGVoxelBlock::Grass), GridSizeM * GridSizeM);
	OccGrid.Init(0, GridSizeM * GridSizeM);

	// Sprinkle subtle natural dirt patches across rural grass perimeter before laying roads/buildings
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
		if (!InGrid(X, Y)) return;
		const int32 SX = FMath::FloorToInt(static_cast<float>(X) / SectorSizeM);
		const int32 SY = FMath::FloorToInt(static_cast<float>(Y) / SectorSizeM);
		SectorToProps.FindOrAdd(SectorKey(SX, SY)).Add({ X, Y, Z, static_cast<uint8>(Block) });
		if (Block == EHGVoxelBlock::StreetlightLamp)
		{
			StreetlampLocations.Emplace(X * 100.0f + 50.0f, Y * 100.0f + 50.0f, FMath::Max(180.0f, (Z - 1) * 100.0f));
		}
	};

	auto RegisterBuilding = [this](const FHGVoxelBuildingDef& B) -> int32
	{
		const int32 Idx = Buildings.Add(B);
		const int32 SX0 = FMath::FloorToInt(static_cast<float>(B.MinX) / SectorSizeM);
		const int32 SX1 = FMath::FloorToInt(static_cast<float>(B.MaxX) / SectorSizeM);
		const int32 SY0 = FMath::FloorToInt(static_cast<float>(B.MinY) / SectorSizeM);
		const int32 SY1 = FMath::FloorToInt(static_cast<float>(B.MaxY) / SectorSizeM);
		for (int32 sy = SY0; sy <= SY1; ++sy)
		{
			for (int32 sx = SX0; sx <= SX1; ++sx)
			{
				SectorToBuildings.FindOrAdd(SectorKey(sx, sy)).Add(Idx);
			}
		}
		return Idx;
	};

	// Helper checking whether a candidate box [MinX..MaxX]x[MinY..MaxY] plus optional margin is unoccupied
	auto IsFootprintFree = [this](int32 MinX, int32 MinY, int32 MaxX, int32 MaxY, int32 Margin) -> bool
	{
		for (int32 y = MinY - Margin; y <= MaxY + Margin; ++y)
		{
			for (int32 x = MinX - Margin; x <= MaxX + Margin; ++x)
			{
				if (!InGrid(x, y) || OccGrid[GridIdx(x, y)] != 0)
				{
					return false;
				}
			}
		}
		return true;
	};

	// Scan outward in 4 directions up to 24m to pick which facade faces a street
	auto DetectRoadFacingDirection = [this](int32 MinX, int32 MinY, int32 MaxX, int32 MaxY) -> uint8
	{
		const int32 CX = (MinX + MaxX) / 2;
		const int32 CY = (MinY + MaxY) / 2;
		for (int32 Step = 1; Step <= 24; ++Step)
		{
			if (InGrid(MaxX + Step, CY) && GroundGrid[GridIdx(MaxX + Step, CY)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 0; // +X
			if (InGrid(MinX - Step, CY) && GroundGrid[GridIdx(MinX - Step, CY)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 1; // -X
			if (InGrid(CX, MaxY + Step) && GroundGrid[GridIdx(CX, MaxY + Step)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 2; // +Y
			if (InGrid(CX, MinY - Step) && GroundGrid[GridIdx(CX, MinY - Step)] == static_cast<uint8>(EHGVoxelBlock::Asphalt)) return 3; // -Y
		}
		return static_cast<uint8>(HGVoxelCityHelper::Hash2D(CX, CY, 33) % 4);
	};

	FString JsonText;
	for (const FString& Candidate : {
		FPaths::ProjectContentDir() / TEXT("Data/hazaribagh_osm.json"),
		FPaths::ProjectDir() / TEXT("Data/hazaribagh_osm.json") })
	{
		if (FFileHelper::LoadFileToString(JsonText, *Candidate))
		{
			UE_LOG(LogHG, Log, TEXT("AHGCityLoader reading voxel city OSM layout from: %s"), *Candidate);
			break;
		}
	}
	TSharedPtr<FJsonObject> Root;
	if (!JsonText.IsEmpty())
	{
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		FJsonSerializer::Deserialize(Reader, Root);
	}
	if (!Root.IsValid())
	{
		UE_LOG(LogHG, Error, TEXT("AHGCityLoader failed to load hazaribagh_osm.json!"));
	}

	if (Root.IsValid())
	{
		// A. Rasterize Hazaribagh Jheel & ponds (Water polygons + stone promenade rim)
		if (const TArray<TSharedPtr<FJsonValue>>* WaterArr = nullptr; Root->TryGetArrayField(TEXT("water"), WaterArr))
		{
			for (const TSharedPtr<FJsonValue>& WV : *WaterArr)
			{
				const TSharedPtr<FJsonObject>& WO = WV->AsObject();
				if (!WO.IsValid()) continue;
				const TArray<TSharedPtr<FJsonValue>>& Poly = WO->GetArrayField(TEXT("polygon"));
				if (Poly.Num() < 3) continue;

				TArray<FVector2D> PtsM;
				int32 MinX = GridHalfM, MaxX = -GridHalfM, MinY = GridHalfM, MaxY = -GridHalfM;
				for (const TSharedPtr<FJsonValue>& PV : Poly)
				{
					const auto& XY = PV->AsArray();
					if (XY.Num() < 2) continue;
					const double XM = XY[0]->AsNumber() / 100.0;
					const double YM = XY[1]->AsNumber() / 100.0;
					PtsM.Emplace(XM, YM);
					MinX = FMath::Min(MinX, FMath::FloorToInt(XM));
					MaxX = FMath::Max(MaxX, FMath::CeilToInt(XM));
					MinY = FMath::Min(MinY, FMath::FloorToInt(YM));
					MaxY = FMath::Max(MaxY, FMath::CeilToInt(YM));
				}

				MinX = FMath::Clamp(MinX, -GridHalfM, GridHalfM - 1);
				MaxX = FMath::Clamp(MaxX, -GridHalfM, GridHalfM - 1);
				MinY = FMath::Clamp(MinY, -GridHalfM, GridHalfM - 1);
				MaxY = FMath::Clamp(MaxY, -GridHalfM, GridHalfM - 1);

				// Point-in-polygon fill
				for (int32 y = MinY; y <= MaxY; ++y)
				{
					for (int32 x = MinX; x <= MaxX; ++x)
					{
						bool bInside = false;
						const double Px = x + 0.5, Py = y + 0.5;
						for (int32 i = 0, j = PtsM.Num() - 1; i < PtsM.Num(); j = i++)
						{
							const bool CondY = (PtsM[i].Y > Py) != (PtsM[j].Y > Py);
							if (CondY)
							{
								const double XInt = (PtsM[j].X - PtsM[i].X) * (Py - PtsM[i].Y) / (PtsM[j].Y - PtsM[i].Y + 1e-6) + PtsM[i].X;
								if (Px < XInt) bInside = !bInside;
							}
						}
						if (bInside && InGrid(x, y))
						{
							GroundGrid[GridIdx(x, y)] = static_cast<uint8>(EHGVoxelBlock::Water);
							OccGrid[GridIdx(x, y)] = 1;
						}
					}
				}
			}

			// Paint a continuous 2-block FootpathStone promenade around water boundaries & add shoreline streetlamps/trees
			TArray<FIntPoint> EdgeWater;
			for (int32 y = -GridHalfM + 3; y < GridHalfM - 3; ++y)
			{
				for (int32 x = -GridHalfM + 3; x < GridHalfM - 3; ++x)
				{
					if (GroundGrid[GridIdx(x, y)] != static_cast<uint8>(EHGVoxelBlock::Water)) continue;
					for (int32 dy = -2; dy <= 2; ++dy)
					{
						for (int32 dx = -2; dx <= 2; ++dx)
						{
							const int32 NX = x + dx, NY = y + dy;
							if (GroundGrid[GridIdx(NX, NY)] == static_cast<uint8>(EHGVoxelBlock::Grass) ||
								GroundGrid[GridIdx(NX, NY)] == static_cast<uint8>(EHGVoxelBlock::Dirt))
							{
								GroundGrid[GridIdx(NX, NY)] = static_cast<uint8>(EHGVoxelBlock::FootpathStone);
								OccGrid[GridIdx(NX, NY)] = 1;
								if (FMath::Abs(dx) == 2 && FMath::Abs(dy) == 0 && (NY % 22 == 0))
								{
									EdgeWater.Emplace(NX, NY);
								}
							}
						}
					}
				}
			}
			for (const FIntPoint& P : EdgeWater)
			{
				AddProp(P.X, P.Y, 1, EHGVoxelBlock::Concrete);
				AddProp(P.X, P.Y, 2, EHGVoxelBlock::Concrete);
				AddProp(P.X, P.Y, 3, EHGVoxelBlock::Concrete);
				AddProp(P.X, P.Y, 4, EHGVoxelBlock::StreetlightLamp);
			}
		}

		// B. Rasterize all 1,857 OSM roads with footpaths, asphalt, white dashes, and yellow center lines
		if (const TArray<TSharedPtr<FJsonValue>>* RoadsArr = nullptr; Root->TryGetArrayField(TEXT("roads"), RoadsArr))
		{
			// Pass 1: Paint stone footpaths along road corridors first so asphalt cleanly carves over intersections
			for (const TSharedPtr<FJsonValue>& RV : *RoadsArr)
			{
				const TSharedPtr<FJsonObject>& RO = RV->AsObject();
				if (!RO.IsValid()) continue;
				const float WidthCm = static_cast<float>(RO->GetNumberField(TEXT("width_cm")));
				const int32 HalfRoad = FMath::Clamp(FMath::CeilToInt(WidthCm / 200.0f), 2, 6);
				const int32 OuterFootpath = HalfRoad + (WidthCm >= 700.0f ? 2 : 1);
				const TArray<TSharedPtr<FJsonValue>>& Pts = RO->GetArrayField(TEXT("points"));

				for (int32 i = 0; i < Pts.Num() - 1; ++i)
				{
					const auto& A = Pts[i]->AsArray();
					const auto& B = Pts[i + 1]->AsArray();
					if (A.Num() < 2 || B.Num() < 2) continue;
					const FVector2D P0(A[0]->AsNumber() / 100.0, A[1]->AsNumber() / 100.0);
					const FVector2D P1(B[0]->AsNumber() / 100.0, B[1]->AsNumber() / 100.0);
					const float SegLen = FVector2D::Distance(P0, P1);
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(SegLen * 1.5f));
					for (int32 s = 0; s <= Steps; ++s)
					{
						const FVector2D Pt = FMath::Lerp(P0, P1, static_cast<float>(s) / Steps);
						const int32 CX = FMath::RoundToInt(Pt.X);
						const int32 CY = FMath::RoundToInt(Pt.Y);
						for (int32 dy = -OuterFootpath; dy <= OuterFootpath; ++dy)
						{
							for (int32 dx = -OuterFootpath; dx <= OuterFootpath; ++dx)
							{
								if (dx * dx + dy * dy <= OuterFootpath * OuterFootpath)
								{
									const int32 GX = CX + dx, GY = CY + dy;
									if (InGrid(GX, GY) && GroundGrid[GridIdx(GX, GY)] != static_cast<uint8>(EHGVoxelBlock::Water))
									{
										GroundGrid[GridIdx(GX, GY)] = static_cast<uint8>(EHGVoxelBlock::FootpathStone);
										OccGrid[GridIdx(GX, GY)] = 1;
									}
								}
							}
						}
					}
				}
			}

			// Pass 2: Paint asphalt road beds & white/yellow lane center markings
			for (const TSharedPtr<FJsonValue>& RV : *RoadsArr)
			{
				const TSharedPtr<FJsonObject>& RO = RV->AsObject();
				if (!RO.IsValid()) continue;
				const float WidthCm = static_cast<float>(RO->GetNumberField(TEXT("width_cm")));
				const int32 HalfRoad = FMath::Clamp(FMath::CeilToInt(WidthCm / 200.0f), 2, 6);
				const bool bYellowDivider = (WidthCm >= 1000.0f);
				const bool bWhiteDashes = (!bYellowDivider && WidthCm >= 640.0f);
				const TArray<TSharedPtr<FJsonValue>>& Pts = RO->GetArrayField(TEXT("points"));

				int32 StreetLampStep = 0;
				for (int32 i = 0; i < Pts.Num() - 1; ++i)
				{
					const auto& A = Pts[i]->AsArray();
					const auto& B = Pts[i + 1]->AsArray();
					if (A.Num() < 2 || B.Num() < 2) continue;
					const FVector2D P0(A[0]->AsNumber() / 100.0, A[1]->AsNumber() / 100.0);
					const FVector2D P1(B[0]->AsNumber() / 100.0, B[1]->AsNumber() / 100.0);
					const FVector2D Dir = (P1 - P0).GetSafeNormal();
					const FVector2D Perp(-Dir.Y, Dir.X);
					const float SegLen = FVector2D::Distance(P0, P1);
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(SegLen * 1.5f));

					for (int32 s = 0; s <= Steps; ++s)
					{
						const FVector2D Pt = FMath::Lerp(P0, P1, static_cast<float>(s) / Steps);
						const int32 CX = FMath::RoundToInt(Pt.X);
						const int32 CY = FMath::RoundToInt(Pt.Y);
						for (int32 dy = -HalfRoad; dy <= HalfRoad; ++dy)
						{
							for (int32 dx = -HalfRoad; dx <= HalfRoad; ++dx)
							{
								if (dx * dx + dy * dy <= HalfRoad * HalfRoad)
								{
									const int32 GX = CX + dx, GY = CY + dy;
									if (InGrid(GX, GY))
									{
										uint8& Cell = GroundGrid[GridIdx(GX, GY)];
										if (Cell != static_cast<uint8>(EHGVoxelBlock::RoadMarkYellow) &&
											Cell != static_cast<uint8>(EHGVoxelBlock::RoadMarkWhite))
										{
											Cell = static_cast<uint8>(EHGVoxelBlock::Asphalt);
										}
										OccGrid[GridIdx(GX, GY)] = 1;
									}
								}
							}
						}

						// Center marking line along the exact road axis
						if (InGrid(CX, CY))
						{
							if (bYellowDivider)
							{
								GroundGrid[GridIdx(CX, CY)] = static_cast<uint8>(EHGVoxelBlock::RoadMarkYellow);
							}
							else if (bWhiteDashes && ((StreetLampStep % 6) < 3))
							{
								GroundGrid[GridIdx(CX, CY)] = static_cast<uint8>(EHGVoxelBlock::RoadMarkWhite);
							}
						}

						// Place streetlamps cleanly on the footpath shoulder every ~26 steps (~18m)
						if ((StreetLampStep % 28) == 5 && WidthCm >= 640.0f)
						{
							const int32 LX = FMath::RoundToInt(Pt.X + Perp.X * (HalfRoad + 1.5f));
							const int32 LY = FMath::RoundToInt(Pt.Y + Perp.Y * (HalfRoad + 1.5f));
							if (InGrid(LX, LY) && GroundGrid[GridIdx(LX, LY)] == static_cast<uint8>(EHGVoxelBlock::FootpathStone))
							{
								AddProp(LX, LY, 1, EHGVoxelBlock::Concrete);
								AddProp(LX, LY, 2, EHGVoxelBlock::Concrete);
								AddProp(LX, LY, 3, EHGVoxelBlock::Concrete);
								AddProp(LX, LY, 4, EHGVoxelBlock::Concrete);
								const int32 ArmX = LX - FMath::RoundToInt(Perp.X);
								const int32 ArmY = LY - FMath::RoundToInt(Perp.Y);
								AddProp(ArmX, ArmY, 4, EHGVoxelBlock::StreetlightLamp);
							}
						}
						StreetLampStep++;
					}
				}
			}
		}

		// C. Stamp Landmark Plazas before building placement so roads/buildings respect them
		// 1. Jhanda Chowk Flag Plaza (-336, 152)m south shoulder of Road 44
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
			// Stepped clock/flag pedestal + tricolor flag blocks
			for (int32 dy = -1; dy <= 1; ++dy)
			{
				for (int32 dx = -1; dx <= 1; ++dx)
				{
					AddProp(PX + dx, PY + dy, 1, EHGVoxelBlock::Brick);
				}
			}
			AddProp(PX, PY, 2, EHGVoxelBlock::Concrete);
			for (int32 z = 3; z <= 12; ++z) AddProp(PX, PY, z, EHGVoxelBlock::Concrete);
			AddProp(PX + 1, PY, 12, EHGVoxelBlock::PlasterYellow); // Saffron tier
			AddProp(PX + 2, PY, 12, EHGVoxelBlock::PlasterYellow);
			AddProp(PX + 1, PY, 11, EHGVoxelBlock::PlasterWhite);  // White tier
			AddProp(PX + 2, PY, 11, EHGVoxelBlock::PlasterWhite);
			AddProp(PX + 1, PY, 10, EHGVoxelBlock::PlasterMint);   // Green tier
			AddProp(PX + 2, PY, 10, EHGVoxelBlock::PlasterMint);
			// Chai corner awning & signboard next to Jhanda Chowk
			AddProp(PX - 4, PY - 3, 1, EHGVoxelBlock::TreeLog);
			AddProp(PX - 4, PY - 1, 1, EHGVoxelBlock::TreeLog);
			AddProp(PX - 4, PY - 2, 1, EHGVoxelBlock::Signboard);
			AddProp(PX - 4, PY - 3, 2, EHGVoxelBlock::AwningStriped);
			AddProp(PX - 4, PY - 2, 2, EHGVoxelBlock::AwningStriped);
			AddProp(PX - 4, PY - 1, 2, EHGVoxelBlock::AwningStriped);
		}

		// 2. Bara Bazar Market Plaza (-580, 55)m with bustling stalls, awnings & streetlamps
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
			// Row of colorful striped market stalls & carts clear of central road
			for (int32 StallIdx = -2; StallIdx <= 2; ++StallIdx)
			{
				const int32 SX = BX + StallIdx * 5;
				const int32 SY = BY - 10;
				if (InGrid(SX, SY) && GroundGrid[GridIdx(SX, SY)] == static_cast<uint8>(EHGVoxelBlock::FootpathStone))
				{
					AddProp(SX - 1, SY, 1, EHGVoxelBlock::WoodDoor);
					AddProp(SX,     SY, 1, EHGVoxelBlock::Signboard);
					AddProp(SX + 1, SY, 1, EHGVoxelBlock::ShopShutter);
					AddProp(SX - 1, SY, 2, EHGVoxelBlock::AwningStriped);
					AddProp(SX,     SY, 2, EHGVoxelBlock::AwningStriped);
					AddProp(SX + 1, SY, 2, EHGVoxelBlock::AwningStriped);
					AddProp(SX - 1, SY + 1, 2, EHGVoxelBlock::AwningStriped);
					AddProp(SX,     SY + 1, 2, EHGVoxelBlock::AwningStriped);
					AddProp(SX + 1, SY + 1, 2, EHGVoxelBlock::AwningStriped);
				}
			}
			// Market Entry Arch & Lamp
			AddProp(BX - 12, BY - 3, 1, EHGVoxelBlock::Brick);
			AddProp(BX - 12, BY - 3, 2, EHGVoxelBlock::Brick);
			AddProp(BX - 12, BY - 3, 3, EHGVoxelBlock::Brick);
			AddProp(BX - 12, BY + 3, 1, EHGVoxelBlock::Brick);
			AddProp(BX - 12, BY + 3, 2, EHGVoxelBlock::Brick);
			AddProp(BX - 12, BY + 3, 3, EHGVoxelBlock::Brick);
			for (int32 yArch = BY - 3; yArch <= BY + 3; ++yArch)
			{
				AddProp(BX - 12, yArch, 4, EHGVoxelBlock::Signboard);
			}
			AddProp(BX - 12, BY, 5, EHGVoxelBlock::StreetlightLamp);
		}

		// 3. Canary Hill Flat Voxel Park (+2136, -78)m -> lush flat park, voxel trees & 18m Brick Watchtower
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
							if (FMath::Abs(dx) <= 1 || FMath::Abs(dy) <= 1)
							{
								GroundGrid[GridIdx(GX, GY)] = static_cast<uint8>(EHGVoxelBlock::Dirt);
							}
						}
					}
				}
			}
			// Watchtower (4x4 base, 16 blocks tall with viewing windows and beacon lantern)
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

		// C2. Reserve real OSM Parks, Playgrounds & College Grounds (Wales Ground, Columba's Ground, etc.) as verdant Grass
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
				const int32 X0 = FMath::Clamp(FMath::RoundToInt(MinXM), -GridHalfM, GridHalfM - 1);
				const int32 X1 = FMath::Clamp(FMath::RoundToInt(MaxXM), -GridHalfM, GridHalfM - 1);
				const int32 Y0 = FMath::Clamp(FMath::RoundToInt(MinYM), -GridHalfM, GridHalfM - 1);
				const int32 Y1 = FMath::Clamp(FMath::RoundToInt(MaxYM), -GridHalfM, GridHalfM - 1);
				for (int32 y = Y0; y <= Y1; ++y)
				{
					for (int32 x = X0; x <= X1; ++x)
					{
						if (InGrid(x, y) && OccGrid[GridIdx(x, y)] == 0)
						{
							GroundGrid[GridIdx(x, y)] = static_cast<uint8>(EHGVoxelBlock::Grass);
							OccGrid[GridIdx(x, y)] = 1;
						}
					}
				}
			}
		}

		// D. Rasterize all OSM buildings from JSON using building:levels, building type, amenity, & category tags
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

				if (!IsFootprintFree(X0, Y0, X1, Y1, 0)) continue;

				for (int32 y = Y0; y <= Y1; ++y)
				{
					for (int32 x = X0; x <= X1; ++x)
					{
						OccGrid[GridIdx(x, y)] = 2;
					}
				}

				const uint32 Seed = HGVoxelCityHelper::Hash2D(X0, Y0, 91);
				int32 Floors = 2 + static_cast<int32>(Seed % 4);
				if (BO->HasField(TEXT("levels")))
				{
					Floors = FMath::Clamp(static_cast<int32>(BO->GetNumberField(TEXT("levels"))), 2, 5);
				}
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

				// Sacred spires/domes on OSM places of worship (Hindus, Christians, Muslims in Hazaribagh)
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

		// D2. Place categorized OSM POIs (named shops, temples, schools, Sadar Hospital, bus stands) on nearby free lots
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

				// Find compact free 7x7 lot around the exact OSM POI coordinate
				int32 PlacedX = INT32_MAX, PlacedY = INT32_MAX;
				for (int32 rad = 0; rad <= 14 && PlacedX == INT32_MAX; rad += 3)
				{
					for (int32 dy = -rad; dy <= rad && PlacedX == INT32_MAX; dy += 3)
					{
						for (int32 dx = -rad; dx <= rad && PlacedX == INT32_MAX; dx += 3)
						{
							const int32 X0 = PX + dx - 3, Y0 = PY + dy - 3;
							if (IsFootprintFree(X0, Y0, X0 + 6, Y0 + 6, 1))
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

				const int32 CX = PlacedX + 3, CY = PlacedY + 3, TopZ = B.Floors * 3 + 1;
				if (Cat.Equals(TEXT("temple")))
				{
					AddProp(CX, CY, TopZ + 1, EHGVoxelBlock::PlasterYellow);
					AddProp(CX, CY, TopZ + 2, EHGVoxelBlock::Brick);
				}
				else if (Cat.Equals(TEXT("church")))
				{
					AddProp(CX, CY, TopZ + 1, EHGVoxelBlock::PlasterWhite);
					AddProp(CX, CY, TopZ + 2, EHGVoxelBlock::StreetlightLamp);
				}
			}
		}
	}

	// E. Procedurally populate dense Hazaribagh galiyaan infill buildings radiating outward from Jhanda Chowk / Bara Bazar core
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
		if (Buildings.Num() >= 5500) break;
		const int32 x = Lot.X, y = Lot.Y;
		if (!InGrid(x, y) || OccGrid[GridIdx(x, y)] != 0) continue;

		const uint32 Seed = HGVoxelCityHelper::Hash2D(x, y, 777);
		const int32 W = 5 + static_cast<int32>(Seed % 6);       // 6..11m width
		const int32 D = 5 + static_cast<int32>((Seed >> 4) % 6); // 6..11m depth
		const int32 X1 = x + W;
		const int32 Y1 = y + D;

		// Require 1m alley clearance around lot so narrow walkable galiyaan form between buildings
		if (!IsFootprintFree(x, y, X1, Y1, 1)) continue;

		for (int32 yy = y; yy <= Y1; ++yy)
		{
			for (int32 xx = x; xx <= X1; ++xx)
			{
				OccGrid[GridIdx(xx, yy)] = 2;
			}
		}

		const bool bCoreCommercial = (FMath::Abs(x + 380) < 750 && FMath::Abs(y - 100) < 650);
		FHGVoxelBuildingDef B;
		B.MinX = x; B.MinY = y; B.MaxX = X1; B.MaxY = Y1;
		B.Floors = 2 + static_cast<int32>((Seed >> 8) % (bCoreCommercial ? 4 : 3)); // 2..5 floors
		B.WallBlock = static_cast<uint8>(HGVoxelCityHelper::PickBuildingWallMaterial(Seed, bCoreCommercial));
		B.DoorFace = DetectRoadFacingDirection(x, y, X1, Y1);
		B.bHasShopShutter = bCoreCommercial || ((Seed % 4) == 0);
		B.bHasAwning = bCoreCommercial && ((Seed % 3) == 0);
		B.bHasWaterTank = ((Seed % 3) != 0);
		RegisterBuilding(B);
	}

	// F. Populate lush voxel trees across free grass lots, parks, and avenues
	for (int32 y = -1650; y <= 2200; y += 14)
	{
		for (int32 x = -1650; x <= 2250; x += 14)
		{
			if (!InGrid(x, y)) continue;
			if (GroundGrid[GridIdx(x, y)] != static_cast<uint8>(EHGVoxelBlock::Grass)) continue;
			if (OccGrid[GridIdx(x, y)] == 2) continue;

			const uint32 Seed = HGVoxelCityHelper::Hash2D(x, y, 999);
			const bool bInCanaryPark = (FVector2D::Distance(FVector2D(x, y), FVector2D(2136.0, -78.0)) < 32.0);
			if (!bInCanaryPark && (Seed % 7) != 0) continue;
			if (bInCanaryPark && (Seed % 2) != 0) continue;

			// 3-4 block TreeLog trunk + 3x3x2 dense Leaves canopy crown
			const int32 TrunkH = 3 + static_cast<int32>(Seed % 2);
			for (int32 z = 1; z <= TrunkH; ++z)
			{
				AddProp(x, y, z, EHGVoxelBlock::TreeLog);
			}
			for (int32 dz = 0; dz <= 1; ++dz)
			{
				for (int32 dy = -1; dy <= 1; ++dy)
				{
					for (int32 dx = -1; dx <= 1; ++dx)
					{
						if (dz == 1 && FMath::Abs(dx) == 1 && FMath::Abs(dy) == 1) continue; // Taper top corners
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

	// Macro Building HISMs indexed matching EHGVoxelBlock (sparse creation for wall blocks + roof)
	MacroBuildingHISMs.SetNum(HGVoxelInfo::BlockCount);
	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		if (i == static_cast<int32>(EHGVoxelBlock::Brick) ||
			(i >= static_cast<int32>(EHGVoxelBlock::PlasterCream) && i <= static_cast<int32>(EHGVoxelBlock::PlasterWhite)))
		{
			MacroBuildingHISMs[i] = MakeHISM(BlockMaterials[i], false, 360000.0f);
		}
	}
	MacroRoofHISM = MakeHISM(BlockMaterials[static_cast<int32>(EHGVoxelBlock::RoofSlab)], false, 360000.0f);

	// Coarse 32m Grass + 8m Road/Water macro tiles for far horizon & full-city aerial view
	MacroGroundHISMs.SetNum(HGVoxelInfo::BlockCount);
	MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Grass)] = MakeHISM(BlockMaterials[static_cast<int32>(EHGVoxelBlock::Grass)], false, 280000.0f);
	MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Asphalt)] = MakeHISM(BlockMaterials[static_cast<int32>(EHGVoxelBlock::Asphalt)], false, 260000.0f);
	MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Water)] = MakeHISM(BlockMaterials[static_cast<int32>(EHGVoxelBlock::Water)], false, 260000.0f);
	MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::FootpathStone)] = MakeHISM(BlockMaterials[static_cast<int32>(EHGVoxelBlock::FootpathStone)], false, 240000.0f);

	TArray<FTransform> GrassTiles, AsphaltTiles, WaterTiles, StoneTiles;
	// 32m coarse grass base tiles across [-1920..+1920]m (Z=-105 -> top -55cm, strictly below Water & detailed ground)
	for (int32 y = -1920; y < 1920; y += 32)
	{
		for (int32 x = -1920; x < 1920; x += 32)
		{
			GrassTiles.Emplace(FRotator::ZeroRotator, FVector((x + 16) * 100.0f, (y + 16) * 100.0f, -105.0f), FVector(32.0f, 32.0f, 1.0f));
		}
	}
	// 8m road/water/plaza macro overlay tiles across [-1800..+1800]m
	for (int32 y = -1800; y < 1800; y += 8)
	{
		for (int32 x = -1800; x < 1800; x += 8)
		{
			const uint8 Sample = GroundGrid[GridIdx(x + 4, y + 4)];
			const FTransform T(FRotator::ZeroRotator, FVector((x + 4) * 100.0f, (y + 4) * 100.0f, (Sample == static_cast<uint8>(EHGVoxelBlock::Water)) ? -95.0f : -85.0f), FVector(8.0f, 8.0f, 1.0f));
			if (Sample == static_cast<uint8>(EHGVoxelBlock::Water)) WaterTiles.Add(T);
			else if (Sample == static_cast<uint8>(EHGVoxelBlock::Asphalt) ||
					 Sample == static_cast<uint8>(EHGVoxelBlock::RoadMarkWhite) ||
					 Sample == static_cast<uint8>(EHGVoxelBlock::RoadMarkYellow)) AsphaltTiles.Add(T);
			else if (Sample == static_cast<uint8>(EHGVoxelBlock::FootpathStone)) StoneTiles.Add(T);
		}
	}
	if (MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Grass)]) MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Grass)]->AddInstances(GrassTiles, false);
	if (MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Asphalt)]) MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Asphalt)]->AddInstances(AsphaltTiles, false);
	if (MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Water)]) MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::Water)]->AddInstances(WaterTiles, false);
	if (MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::FootpathStone)]) MacroGroundHISMs[static_cast<int32>(EHGVoxelBlock::FootpathStone)]->AddInstances(StoneTiles, false);

	// Blocky white voxel clouds in the blue sky (~48 crisp multi-block cloud formations at Z = 95m..135m)
	SkyCloudHISM = MakeHISM(CloudMaterial ? CloudMaterial : BlockMaterials[static_cast<int32>(EHGVoxelBlock::PlasterWhite)], false, 350000.0f);
	TArray<FTransform> CloudTransforms;
	for (int32 c = 0; c < 48; ++c)
	{
		const uint32 S = HGVoxelCityHelper::Hash2D(c * 31, c * 17, 505);
		const float CX = -180000.0f + static_cast<float>(S % 3600) * 100.0f;
		const float CY = -180000.0f + static_cast<float>((S >> 10) % 3600) * 100.0f;
		const float CZ = 9500.0f + static_cast<float>((S >> 20) % 4000);
		CloudTransforms.Emplace(FRotator::ZeroRotator, FVector(CX, CY, CZ), FVector(46.0f, 28.0f, 6.5f));
		CloudTransforms.Emplace(FRotator::ZeroRotator, FVector(CX + 1600.0f, CY + 900.0f, CZ + 400.0f), FVector(28.0f, 22.0f, 5.5f));
		CloudTransforms.Emplace(FRotator::ZeroRotator, FVector(CX - 1500.0f, CY - 600.0f, CZ + 250.0f), FVector(24.0f, 24.0f, 5.0f));
	}
	SkyCloudHISM->AddInstances(CloudTransforms, false);
}

void AHGCityLoader::ForceStreamAroundLocation(const FVector& WorldLoc, int32 OverrideRegionRadius)
{
	if (OverrideRegionRadius > 0)
	{
		ActiveRegionRadius = OverrideRegionRadius;
	}
	LastCenterSector = FIntPoint(INT32_MAX, INT32_MAX);
	UpdateStreamingRegions(WorldLoc, ActiveRegionRadius);
	UpdateNightStreetlampLights(WorldLoc);
}

void AHGCityLoader::UpdateNightStreetlampLights(const FVector& FocusLoc)
{
	if (StreetlampLightPool.Num() == 0 || StreetlampLocations.Num() == 0) return;

	float NightFactor = 0.0f;
	if (const UHGEnvironmentSubsystem* Env = GetWorld() ? GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>() : nullptr)
	{
		const float H = Env->GetTimeOfDay();
		if (H >= 18.25f || H <= 5.5f) NightFactor = 1.0f;
		else if (H > 17.0f && H < 18.25f) NightFactor = (H - 17.0f) / 1.25f;
		else if (H > 5.5f && H < 6.5f) NightFactor = 1.0f - (H - 5.5f);
	}

	if (NightFactor <= 0.05f)
	{
		for (UPointLightComponent* PL : StreetlampLightPool)
		{
			if (PL) PL->SetIntensity(0.0f);
		}
		return;
	}

	// Pick up to 10 closest streetlamp bulbs within 110m of camera to cast warm pools on streets & vehicles
	TArray<TPair<float, int32>> Closest;
	Closest.Reserve(64);
	constexpr float MaxDistSq = 11000.0f * 11000.0f;
	for (int32 i = 0; i < StreetlampLocations.Num(); ++i)
	{
		const float D2 = FVector::DistSquared2D(StreetlampLocations[i], FocusLoc);
		if (D2 < MaxDistSq) Closest.Emplace(D2, i);
	}
	Closest.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });

	for (int32 k = 0; k < StreetlampLightPool.Num(); ++k)
	{
		UPointLightComponent* PL = StreetlampLightPool[k];
		if (!PL) continue;
		if (k < Closest.Num())
		{
			PL->SetWorldLocation(StreetlampLocations[Closest[k].Value]);
			PL->SetIntensity(36.0f * NightFactor);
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

	if (NewCenter == LastCenterSector) return;
	LastCenterSector = NewCenter;

	TSet<int32> WantedKeys;
	for (int32 dy = -RegionRadius; dy <= RegionRadius; ++dy)
	{
		for (int32 dx = -RegionRadius; dx <= RegionRadius; ++dx)
		{
			WantedKeys.Add(SectorKey(NewCenter.X + dx, NewCenter.Y + dy));
		}
	}

	// Unload out-of-range sectors cleanly
	for (auto It = ActiveRegions.CreateIterator(); It; ++It)
	{
		if (!WantedKeys.Contains(It->Key))
		{
			for (UHierarchicalInstancedStaticMeshComponent* Comp : It->Value.BlockHISMs)
			{
				if (Comp) Comp->DestroyComponent();
			}
			It.RemoveCurrent();
		}
	}

	// Stream newly entered 64m sectors (comprised of 4x4 16m voxel chunks)
	for (int32 dy = -RegionRadius; dy <= RegionRadius; ++dy)
	{
		for (int32 dx = -RegionRadius; dx <= RegionRadius; ++dx)
		{
			const FIntPoint RC(NewCenter.X + dx, NewCenter.Y + dy);
			const int32 Key = SectorKey(RC.X, RC.Y);
			if (!ActiveRegions.Contains(Key))
			{
				FHGVoxelRegionSlot& Slot = ActiveRegions.Add(Key);
				PopulateRegionHISMs(Slot, RC);
			}
		}
	}

	// Update Macro LOD buildings so distant horizon & aerial shots show 3,000+ buildings without Z-fighting detailed ones
	RefreshMacroBuildingVisibility();
}

void AHGCityLoader::PopulateRegionHISMs(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord)
{
	Slot.RegionCoord = RegionCoord;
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

	// 1. Ground blocks (16x16 chunk subdivisions across this 64x64m sector)
	for (int32 gy = YStart; gy <= YEnd; ++gy)
	{
		for (int32 gx = XStart; gx <= XEnd; ++gx)
		{
			if (!InGrid(gx, gy)) continue;
			EmitBlock(gx, gy, 0, GroundGrid[GridIdx(gx, gy)]);
		}
	}

	// 2. Detailed hollow voxel buildings intersecting this sector (windows every 2 blocks, doors, shutters, awnings, parapet & water tank)
	const int32 Key = SectorKey(RegionCoord.X, RegionCoord.Y);
	if (const TArray<int32>* BldgIndices = SectorToBuildings.Find(Key))
	{
		for (int32 BIdx : *BldgIndices)
		{
			const FHGVoxelBuildingDef& B = Buildings[BIdx];
			const int32 TotalFloorsH = B.Floors * 3; // 3 blocks per floor (6..15 blocks high)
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
								if (bAlignedDoorCenter)
								{
									Mat = static_cast<uint8>(EHGVoxelBlock::WoodDoor);
								}
								else if (B.bHasShopShutter && (EdgePos % 2 == 1))
								{
									Mat = static_cast<uint8>(EHGVoxelBlock::ShopShutter);
								}
							}
							else if (z >= 4 && !bIsCorner && LocalZ == 1 && (EdgePos % 2 == 1))
							{
								// Crisp 1x1 glass window every 2 blocks per floor (glows warmly at night!)
								Mat = static_cast<uint8>(EHGVoxelBlock::GlassWindow);
							}
							EmitBlock(x, y, z, Mat);
						}

						// Ground-floor awning & painted signboard projecting 1 block outward from street-facing facade
						if (B.bHasAwning && bIsDoorWall && !bIsCorner && (EdgePos % 2 == 1))
						{
							const int32 AX = x + (B.DoorFace == 0 ? 1 : (B.DoorFace == 1 ? -1 : 0));
							const int32 AY = y + (B.DoorFace == 2 ? 1 : (B.DoorFace == 3 ? -1 : 0));
							EmitBlock(AX, AY, 3, static_cast<uint8>(bAlignedDoorCenter ? EHGVoxelBlock::Signboard : EHGVoxelBlock::AwningStriped));
						}

						// Rooftop parapet rim (+1 block)
						EmitBlock(x, y, TotalFloorsH + 1, static_cast<uint8>(EHGVoxelBlock::Concrete));
					}

					// Flat terrace roof slab inside & across footprint
					EmitBlock(x, y, TotalFloorsH, static_cast<uint8>(EHGVoxelBlock::RoofSlab));
				}
			}

			// Rooftop water tank cube cluster on one roof corner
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

	// 3. Sector props (trees, streetlights, market stalls, Canary Watchtower, Jhanda flagpole)
	if (const TArray<FHGVoxelPropCell>* Props = SectorToProps.Find(Key))
	{
		for (const FHGVoxelPropCell& P : *Props)
		{
			EmitBlock(P.X, P.Y, P.Z, P.BlockType);
		}
	}

	// Spawn compact HISM batch per non-empty block type inside this 64m sector
	Slot.BlockHISMs.Reserve(16);
	for (int32 b = 0; b < HGVoxelInfo::BlockCount; ++b)
	{
		if (PerBlockTransforms[b].Num() == 0) continue;

		UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		Comp->SetupAttachment(RootScene);
		Comp->SetStaticMesh(VoxelCubeMesh);
		if (BlockMaterials[b]) Comp->SetMaterial(0, BlockMaterials[b]);

		// Ground tiles use FlatGroundCollider cleanly; vertical structures use solid box collision
		const bool bSolidStructure = (b >= static_cast<int32>(EHGVoxelBlock::Brick)) && (b != static_cast<int32>(EHGVoxelBlock::Leaves));
		Comp->SetCollisionEnabled(bSolidStructure ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bSolidStructure)
		{
			Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		}
		Comp->SetCastShadow(b != static_cast<int32>(EHGVoxelBlock::Grass) && b != static_cast<int32>(EHGVoxelBlock::Asphalt) &&
			b != static_cast<int32>(EHGVoxelBlock::RoadMarkWhite) && b != static_cast<int32>(EHGVoxelBlock::RoadMarkYellow) &&
			b != static_cast<int32>(EHGVoxelBlock::FootpathStone) && b != static_cast<int32>(EHGVoxelBlock::Water));
		Comp->RegisterComponent();
		Comp->AddInstances(PerBlockTransforms[b], false);
		Slot.BlockHISMs.Add(Comp);
	}
}

void AHGCityLoader::RefreshMacroBuildingVisibility()
{
	const int32 MinLoadedSX = LastCenterSector.X - ActiveRegionRadius;
	const int32 MaxLoadedSX = LastCenterSector.X + ActiveRegionRadius;
	const int32 MinLoadedSY = LastCenterSector.Y - ActiveRegionRadius;
	const int32 MaxLoadedSY = LastCenterSector.Y + ActiveRegionRadius;

	TArray<TArray<FTransform>> WallTransforms;
	WallTransforms.SetNum(HGVoxelInfo::BlockCount);
	TArray<FTransform> RoofTransforms;

	for (const FHGVoxelBuildingDef& B : Buildings)
	{
		const int32 CSX = FMath::FloorToInt(static_cast<float>((B.MinX + B.MaxX) * 0.5f) / SectorSizeM);
		const int32 CSY = FMath::FloorToInt(static_cast<float>((B.MinY + B.MaxY) * 0.5f) / SectorSizeM);
		// Skip buildings already streamed with full block-by-block detail to eliminate any Z-fighting
		if (CSX >= MinLoadedSX && CSX <= MaxLoadedSX && CSY >= MinLoadedSY && CSY <= MaxLoadedSY)
		{
			continue;
		}

		const float W = static_cast<float>(B.MaxX - B.MinX + 1);
		const float D = static_cast<float>(B.MaxY - B.MinY + 1);
		const float H = static_cast<float>(B.Floors * 3);
		const float CX = (B.MinX + B.MaxX + 1) * 50.0f;
		const float CY = (B.MinY + B.MaxY + 1) * 50.0f;

		WallTransforms[B.WallBlock].Emplace(FRotator::ZeroRotator, FVector(CX, CY, H * 50.0f), FVector(W, D, H));
		RoofTransforms.Emplace(FRotator::ZeroRotator, FVector(CX, CY, H * 100.0f + 15.0f), FVector(W + 0.1f, D + 0.1f, 0.3f));
	}

	for (int32 i = 0; i < HGVoxelInfo::BlockCount; ++i)
	{
		if (MacroBuildingHISMs[i])
		{
			MacroBuildingHISMs[i]->ClearInstances();
			if (WallTransforms[i].Num() > 0)
			{
				MacroBuildingHISMs[i]->AddInstances(WallTransforms[i], false);
			}
		}
	}
	if (MacroRoofHISM)
	{
		MacroRoofHISM->ClearInstances();
		if (RoofTransforms.Num() > 0)
		{
			MacroRoofHISM->AddInstances(RoofTransforms, false);
		}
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

	// Sun Directional Light (soft shadows matched cleanly to EV100 8-12)
	TArray<AActor*> Existing;
	UGameplayStatics::GetAllActorsOfClass(World, ADirectionalLight::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 8000), FRotator(-42.0f, -45.0f, 0.0f), Params))
		{
			if (UDirectionalLightComponent* LC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				LC->SetMobility(EComponentMobility::Movable);
				LC->SetIntensity(32000.0f);
				LC->SetLightColor(FLinearColor(1.0f, 0.96f, 0.88f));
				LC->SetAtmosphereSunLight(true);
				LC->LightSourceAngle = 1.8f; // Soft voxel shadows
			}
		}
	}

	// Blue SkyAtmosphere
	UGameplayStatics::GetAllActorsOfClass(World, ASkyAtmosphere::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	// Real-Time Capture SkyLight
	UGameplayStatics::GetAllActorsOfClass(World, ASkyLight::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 5000), FRotator::ZeroRotator, Params))
		{
			if (USkyLightComponent* SC = Sky->GetLightComponent())
			{
				SC->SetMobility(EComponentMobility::Movable);
				SC->bRealTimeCapture = true;
				SC->bLowerHemisphereIsBlack = false; // Allow bounced sky/moon light cleanly at night
				SC->SetIntensity(1.85f);
				SC->RecaptureSky();
			}
		}
	}

	// Light Distance Fog (kept gentle so distant city buildings & blocky clouds stay crisp)
	UGameplayStatics::GetAllActorsOfClass(World, AExponentialHeightFog::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 200), FRotator::ZeroRotator, Params))
		{
			if (UExponentialHeightFogComponent* FC = Fog->GetComponent())
			{
				FC->SetFogDensity(0.0028f);
				FC->SetFogHeightFalloff(0.22f);
			}
		}
	}

	// Unbound PostProcessVolume: Lumen GI + Reflections, Crisp AO, Slight Bloom, Auto Exposure EV100 8-12
	UGameplayStatics::GetAllActorsOfClass(World, APostProcessVolume::StaticClass(), Existing);
	APostProcessVolume* PPV = Existing.Num() > 0
		? Cast<APostProcessVolume>(Existing[0])
		: World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (PPV)
	{
		PPV->bUnbound = true;
		PPV->Settings.bOverride_DynamicGlobalIlluminationMethod = true;
		PPV->Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
		PPV->Settings.bOverride_ReflectionMethod = true;
		PPV->Settings.ReflectionMethod = EReflectionMethod::Lumen;
		PPV->Settings.bOverride_AutoExposureMethod = true;
		PPV->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
		PPV->Settings.bOverride_AutoExposureMinBrightness = true;
		PPV->Settings.AutoExposureMinBrightness = 8.0f;
		PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
		PPV->Settings.AutoExposureMaxBrightness = 12.0f;
		PPV->Settings.bOverride_BloomIntensity = true;
		PPV->Settings.BloomIntensity = 0.45f;
		PPV->Settings.bOverride_AmbientOcclusionIntensity = true;
		PPV->Settings.AmbientOcclusionIntensity = 0.55f;
		PPV->Settings.bOverride_AmbientOcclusionRadius = true;
		PPV->Settings.AmbientOcclusionRadius = 120.0f;
	}

	// Create 10 pooled warm amber streetlamp PointLights used automatically at dusk/night
	if (StreetlampLightPool.Num() == 0)
	{
		for (int32 i = 0; i < 10; ++i)
		{
			UPointLightComponent* PL = NewObject<UPointLightComponent>(this);
			PL->SetupAttachment(RootScene);
			PL->SetLightColor(FColor(255, 206, 120));
			PL->SetAttenuationRadius(2800.0f);
			PL->bUseInverseSquaredFalloff = false;
			PL->LightFalloffExponent = 1.6f;
			PL->SetCastShadows(false);
			PL->SetIntensity(0.0f);
			PL->RegisterComponent();
			StreetlampLightPool.Add(PL);
		}
	}
}
