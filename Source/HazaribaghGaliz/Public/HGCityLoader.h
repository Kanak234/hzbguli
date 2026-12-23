// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HGVoxelTypes.h"
#include "HGCityLoader.generated.h"

class UBoxComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UDirectionalLightComponent;
class UStaticMesh;

/**
 * Compact descriptor for one rasterized voxel building in Hazaribagh District.
 */
struct FHGVoxelBuildingDef
{
	int32 MinX = 0;
	int32 MinY = 0;
	int32 MaxX = 0;
	int32 MaxY = 0;
	int32 Floors = 2; // 2..5 floors (3 blocks tall per floor)
	uint8 WallBlock = static_cast<uint8>(EHGVoxelBlock::PlasterCream);
	uint8 DoorFace = 0; // 0:+X, 1:-X, 2:+Y, 3:-Y facing nearest street
	bool bHasShopShutter = false;
	bool bHasAwning = false;
	bool bHasWaterTank = true;
	bool bInMacroVisible = true;
};

/**
 * Custom extra voxel prop (lamp post, tree, chai stall, flag tower block) at 1m grid coord.
 */
struct FHGVoxelPropCell
{
	int32 X = 0;
	int32 Y = 0;
	int32 Z = 1;
	uint8 BlockType = static_cast<uint8>(EHGVoxelBlock::Concrete);
};

/**
 * 2D centerline segment (road or river) indexed per 64m streaming sector for O(1) on-demand rasterization across 50 km.
 */
struct FHGSectorSegment2D
{
	FVector2D A = FVector2D::ZeroVector;
	FVector2D B = FVector2D::ZeroVector;
	float HalfWidthM = 3.0f;
	bool bYellowDivider = false;
	bool bWhiteDashes = false;
	float CumDistStartM = 0.0f;
};

/**
 * 2D closed polygon (forest reserve, lake, park) indexed per 64m streaming sector.
 */
struct FHGSectorPolygon2D
{
	TArray<FVector2D> PtsM;
	FBox2D BoundsM = FBox2D(ForceInit);
};

/**
 * One streamed 64x64m region (4x4 grid of 16x16m voxel chunks) holding pooled HISM components & streetlamp positions.
 */
USTRUCT()
struct FHGVoxelRegionSlot
{
	GENERATED_BODY()

	FIntPoint RegionCoord = FIntPoint(INT32_MAX, INT32_MAX);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> BlockHISMs;

	TArray<FVector> StreetlampBulbs;
};

/**
 * Runtime Voxel District Generator & On-Demand 50 km Sector Streamer for Hazaribagh Galiz.
 * Covers +-25 km (Hazaribagh City, Sindur, Katkamsandi, Barkagaon, Ichak, Padma, Daru,
 * Churchu, Mandu, Chharwa Dam, real OSM rivers, forests, and villages) with zero giant grid overhead.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGCityLoader : public AActor
{
	GENERATED_BODY()

public:
	AHGCityLoader();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|VoxelCity")
	void BuildRuntimeCityWorld();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|VoxelCity")
	void ForceStreamAroundLocation(const FVector& WorldLoc, int32 OverrideRegionRadius = -1);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|VoxelCity")
	int32 GetTotalBuildingCount() const { return Buildings.Num(); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|VoxelCity")
	int32 GetActiveLoadedBuildingCount() const;

	bool IsWaterAt(float XCm, float YCm) const;
	bool IsAsphaltAt(float XCm, float YCm) const;

protected:
	void LoadVoxelAssets();
	// v2.0 Real3D vertical slice: loads bevelled Blender kit meshes, Poly Haven PBR MIs, Devanagari signs
	void LoadReal3DAssets();
	bool IsInPhase1Real3DZone(const FIntPoint& RegionCoord) const;
	void SpawnJhandaChowkHeroDressing();
	void PopulateReal3DRegionHISMs(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord);

	UPROPERTY(Transient)
	bool bReal3DAssetsLoaded = false;

	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_ShopOpen;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_ShopClosed;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_WallPlain;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_WallWindow;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_WallBalcony;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_Parapet;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_RoofSlab;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_WaterTank;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_ACUnit;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_SolarPanel;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_Signboard;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_NeonStrip;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_BladeSign;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_RoadSeg;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_FootpathTile;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_JhandaPillar;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_StreetLamp;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_ElectricPole;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_ChaiStall;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_ThelaCart;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_Bench;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_TreeNeem;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_TreePalm;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_BikeParked;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_Hoarding;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_WallAd;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_CableSag;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_Mumty;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> R3D_DishAntenna;

	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> R3D_WallPalettes; // softened dusty turquoise, coral, yellow, pink, cream, terracotta, brick
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> R3D_SignMIs;      // 6 Devanagari/English shop signs
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> R3D_NeonMIs;      // cyan, magenta, amber, lime
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> R3D_WallAdMIs;    // 2 weathered Hindi wall ads
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> R3D_HoardingMIs;  // 2 roadside 2172 hoardings
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> R3D_RoadMI;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> R3D_PaverMI;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> R3D_GrassMI;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> R3D_SoilMI;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> R3D_WaterMI;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> R3D_FarFacadeMI;
	bool bJhandaHeroSpawned = false;

	void GenerateCityLayoutFromOsm();
	void BuildStaticMacroAndCloudHISMs();
	void SpawnAtmosphereAndLighting();
	void UpdateStreamingRegions(const FVector& FocusLoc, int32 RegionRadius);
	void UpdateNightStreetlampLights(const FVector& FocusLoc);
	void PopulateRegionHISMs(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord);
	void RefreshMacroBuildingVisibility();

	// v1.1 smooth streaming (fixes "kabhi bahut lag, kabhi smooth"):
	// Old behaviour: crossing a 64 m sector edge built a whole ring of 5 sectors (dozens of collision
	// HISMs) in ONE frame AND cleared + re-added all ~6,800 far-LOD buildings -> 50-200 ms hitch every
	// few seconds while driving, plus 1-frame missing buildings (= flicker).
	// New: sectors queue up and build one per frame (nearest first); far buildings are built ONCE and
	// never touched again; a 1-sector hysteresis ring stops build/destroy thrash at sector borders.
	void ProcessStreamingQueue(int32 MaxSectorsThisFrame);
	void AddNeonDetailsForSector(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord);
	TArray<FIntPoint> PendingSectorQueue;

	// v1.2.1 flying traffic above the rooftops: scenery only (instanced boxes, no physics, no collision).
	// FLOW: Tick() -> UpdateSkyTraffic() moves 28 cars on straight sky lanes that wrap around the camera.
	void UpdateSkyTraffic(float DeltaTime, const FVector& FocusLoc);
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SkyCarParts; // body, underglow, tail light, head light
	float SkyTrafficTime = 0.0f;
	float LampUpdateAccumSec = 0.0f;
	bool bMacroBuildingsBuilt = false;

	// v1.1 cyberpunk 2172 neon (unlit emissive) — generated by HGCityBuilderCommandlet, StreetlightLamp fallback
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> NeonMaterials;

	// Core dense 4.8km city raster buffer + full 50km (+-25km) on-demand sector world limits
	static constexpr int32 GridHalfM = 2400; // Central dense infill core (4.8km x 4.8km)
	static constexpr int32 GridSizeM = GridHalfM * 2;
	static constexpr int32 WorldHalfM = 25000; // Full playable district (+-25km = 50km x 50km)
	static constexpr int32 SectorChunks = 4;
	static constexpr int32 SectorSizeM = HGVoxelInfo::ChunkSizeBlocks * SectorChunks; // 64m

	FORCEINLINE bool InGrid(int32 X, int32 Y) const
	{
		return X >= -GridHalfM && X < GridHalfM && Y >= -GridHalfM && Y < GridHalfM;
	}
	FORCEINLINE bool InWorldBounds(int32 X, int32 Y) const
	{
		return X >= -WorldHalfM && X < WorldHalfM && Y >= -WorldHalfM && Y < WorldHalfM;
	}
	FORCEINLINE int32 GridIdx(int32 X, int32 Y) const
	{
		return (Y + GridHalfM) * GridSizeM + (X + GridHalfM);
	}

	bool bBuilt = false;

	UPROPERTY(VisibleAnywhere, Category = "Hazaribagh|VoxelCity")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, Category = "Hazaribagh|VoxelCity")
	TObjectPtr<UBoxComponent> FlatGroundCollider;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> VoxelCubeMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> BlockMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> MacroBuildingMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> CloudMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> NightSkyDomeMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> MoonMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> StarMaterial;

	// Central 4.8km grid for core city queries & procedural galiyaan infill
	TArray<uint8> GroundGrid;
	TArray<uint8> OccGrid;

	// All buildings across central Hazaribagh + district towns & villages (7,000+)
	TArray<FHGVoxelBuildingDef> Buildings;

	// All water/forest polygons stored ONCE (avoids copying multi-hundred-vertex polygons into
	// thousands of 64m sectors, which previously blew RAM to ~22 GB on load).
	TArray<FHGSectorPolygon2D> WaterPolys;
	TArray<FHGSectorPolygon2D> ForestPolys;

	// Full 50km spatial sector maps keyed by FIntPoint(SX, SY)
	TMap<FIntPoint, TArray<int32>> SectorToBuildings;
	TMap<FIntPoint, TArray<FHGVoxelPropCell>> SectorToProps;
	TMap<FIntPoint, TArray<FHGSectorSegment2D>> SectorToRoads;
	TMap<FIntPoint, TArray<FHGSectorSegment2D>> SectorToRivers;
	TMap<FIntPoint, TArray<int32>> SectorToWaterPolys;
	TMap<FIntPoint, TArray<int32>> SectorToForestPolys;

	// Stored road & river segments across all 25 km for clean continuous macro horizon ribbons
	TArray<FHGSectorSegment2D> MacroRoadSegments;
	TArray<FHGSectorSegment2D> MacroRiverSegments;

	// Active streamed 64m sectors around camera
	TMap<FIntPoint, FHGVoxelRegionSlot> ActiveRegions;
	FIntPoint LastCenterSector = FIntPoint(INT32_MAX, INT32_MAX);
	int32 ActiveRegionRadius = 2; // 5x5 sectors = 320m x 320m ultra-crisp detailed blocks

	// Macro LOD HISMs spanning the full 50 km district horizon
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> MacroBuildingHISMs;

	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> MacroRoofHISM;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> MacroGroundHISMs;

	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> SkyCloudHISM;

	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> NightSkyDomeHISM;

	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> NightMoonHISM;

	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> NightStarHISM;

	// v1.2.1: shadowless fill lights so the shadow side of buildings is never pure black
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDirectionalLightComponent>> ShadowFillLights;

	// Pooled warm amber streetlamp PointLights dynamically snapped to nearest active lamps at night
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> StreetlampLightPool;
};
