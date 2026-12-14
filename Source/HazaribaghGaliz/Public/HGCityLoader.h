// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HGVoxelTypes.h"
#include "HGCityLoader.generated.h"

class UBoxComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;

/**
 * Compact descriptor for one rasterized voxel building in Hazaribagh (OSM or procedural infill).
 * Why: Allows instant macro LOD rendering at city scale (3,000+ buildings) and fast
 *      on-demand 16x16 block facade generation (doors, shutters, windows, awnings, water tanks).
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
 * Custom extra voxel prop (lamp post, tree, chai stall, flag tower block) placed at a specific 1m block coordinate.
 */
struct FHGVoxelPropCell
{
	int32 X = 0;
	int32 Y = 0;
	int32 Z = 1; // Block Z layer (1 = 0..100cm, 2 = 100..200cm, etc.)
	uint8 BlockType = static_cast<uint8>(EHGVoxelBlock::Concrete);
};

/**
 * One streamed 64x64m region (4x4 grid of 16x16m voxel chunks) holding its own pooled HISM components.
 */
USTRUCT()
struct FHGVoxelRegionSlot
{
	GENERATED_BODY()

	FIntPoint RegionCoord = FIntPoint(INT32_MAX, INT32_MAX);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> BlockHISMs;
};

/**
 * Runtime Voxel City Generator & Chunked HISM Streamer for Hazaribagh Galiz.
 * Why: Populates the entire flat voxel city from Data/hazaribagh_osm.json at runtime
 *      (3,000+ dense buildings, OSM roads, markings, footpaths, Hazaribagh Jheel lake,
 *      Bara Bazar market stalls, Jhanda Chowk plaza, Canary Voxel Park, blocky clouds,
 *      and Lumen/EV100-clamped sky lighting) without relying on saved level actors.
 * Flow: Spawned by AHGGameMode::BeginPlay -> generates 4.8km flat voxel layout once ->
 *       streams 16x16m detailed block chunks around the active camera & renders distant
 *       buildings + ground cleanly at 60+ FPS via Macro LOD HISMs.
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

	/**
	 * Immediately centers detailed chunk streaming around WorldLoc (used after teleports / visual test shots).
	 */
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|VoxelCity")
	void ForceStreamAroundLocation(const FVector& WorldLoc, int32 OverrideRegionRadius = -1);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|VoxelCity")
	int32 GetTotalBuildingCount() const { return Buildings.Num(); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|VoxelCity")
	int32 GetActiveLoadedBuildingCount() const;

	// Helper returning true if world position (X, Y) lies on water or inside a solid building footprint
	bool IsWaterAt(float XCm, float YCm) const;
	bool IsAsphaltAt(float XCm, float YCm) const;

protected:
	void LoadVoxelAssets();
	void GenerateCityLayoutFromOsm();
	void BuildStaticMacroAndCloudHISMs();
	void SpawnAtmosphereAndLighting();
	void UpdateStreamingRegions(const FVector& FocusLoc, int32 RegionRadius);
	void UpdateNightStreetlampLights(const FVector& FocusLoc);
	void PopulateRegionHISMs(FHGVoxelRegionSlot& Slot, const FIntPoint& RegionCoord);
	void RefreshMacroBuildingVisibility();

	// Grid indexing helpers (grid covers X, Y in [-GridHalfM .. GridHalfM-1])
	static constexpr int32 GridHalfM = 2400; // 4800m x 4800m flat world
	static constexpr int32 GridSizeM = GridHalfM * 2;
	static constexpr int32 SectorChunks = 4; // 4x4 chunks = 64m x 64m streaming sector
	static constexpr int32 SectorSizeM = HGVoxelInfo::ChunkSizeBlocks * SectorChunks; // 64m

	FORCEINLINE bool InGrid(int32 X, int32 Y) const
	{
		return X >= -GridHalfM && X < GridHalfM && Y >= -GridHalfM && Y < GridHalfM;
	}
	FORCEINLINE int32 GridIdx(int32 X, int32 Y) const
	{
		return (Y + GridHalfM) * GridSizeM + (X + GridHalfM);
	}
	FORCEINLINE int32 SectorKey(int32 SX, int32 SY) const
	{
		return (SY + 200) * 512 + (SX + 200);
	}

	bool bBuilt = false;

	UPROPERTY(VisibleAnywhere, Category = "Hazaribagh|VoxelCity")
	TObjectPtr<USceneComponent> RootScene;

	// Solid continuous ground collider at Z=0 so distant AI traffic never falls past unloaded detail chunks
	UPROPERTY(VisibleAnywhere, Category = "Hazaribagh|VoxelCity")
	TObjectPtr<UBoxComponent> FlatGroundCollider;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> VoxelCubeMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> BlockMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> CloudMaterial;

	// Flat ground material per 1m cell (4800x4800 = 23 MB)
	TArray<uint8> GroundGrid;

	// Occupancy grid: 0=free, 1=road/water/plaza buffer, 2=building footprint
	TArray<uint8> OccGrid;

	// All 3,000+ city buildings (OSM + dense procedural Hazaribagh infill)
	TArray<FHGVoxelBuildingDef> Buildings;

	// Spatial hash from 64m sector key -> intersecting building indices
	TMap<int32, TArray<int32>> SectorToBuildings;

	// Spatial hash from 64m sector key -> custom props (trees, streetlamps, market stalls, towers)
	TMap<int32, TArray<FHGVoxelPropCell>> SectorToProps;

	// Active streamed 64m sectors around camera
	TMap<int32, FHGVoxelRegionSlot> ActiveRegions;
	FIntPoint LastCenterSector = FIntPoint(INT32_MAX, INT32_MAX);
	int32 ActiveRegionRadius = 2; // 5x5 sectors (20x20 of 16x16 chunks = 320m x 320m detailed block window)

	// Macro LOD HISMs (cover distant buildings & ground chunks beyond detailed window for horizon & aerial shots)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> MacroBuildingHISMs;

	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> MacroRoofHISM;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> MacroGroundHISMs;

	// Blocky voxel clouds floating overhead in the blue sky
	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> SkyCloudHISM;

	// Pooled warm amber streetlamp PointLights snapped to nearest streetlamps around camera at night
	TArray<FVector> StreetlampLocations;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> StreetlampLightPool;
};
