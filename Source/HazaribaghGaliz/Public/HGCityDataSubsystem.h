// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGCityDataSubsystem.generated.h"

/**
 * Loads normalized OpenStreetMap data for Hazaribagh city (roads, graph nodes,
 * directed edges, landmarks, Hazaribagh Jheel water polygons, and Canary Hill heightfield).
 * Why: Serves as the single source of truth for Traffic AI, Wanted AI A* routing,
 *      Mission landmarks, and the real-time OSM Vector Minimap.
 * Flow: Initialized when World starts -> queried by all gameplay/AI/HUD subsystems.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGCityDataSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Height query matching the Canary Hill + flat Hazaribagh basin elevation formula
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|City")
	float GetTerrainZAt(float XCm, float YCm) const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|City")
	FVector GetLandmarkLocation(const FString& LandmarkName, bool& bOutFound) const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|City")
	FString GetNearestDistrictName(const FVector& WorldLocation) const;

	// Nearest graph node index on the OSM road network
	int32 FindNearestRoadNode(const FVector& WorldLocation) const;

	// A* shortest-path routing across the OSM road graph (returns ordered node indices)
	bool FindRoadPathAStar(int32 StartNodeIdx, int32 GoalNodeIdx, TArray<int32>& OutNodePath) const;

	// Road graph & geometry accessors for Traffic AI, Police AI, and Minimap HUD
	const TArray<FHGRoadNode>& GetRoadNodes() const { return RoadNodes; }
	const TArray<FHGRoadEdge>& GetRoadEdges() const { return RoadEdges; }
	const TArray<FHGLandmark>& GetLandmarks() const { return Landmarks; }
	const TArray<FHGWaterPolygon>& GetWaterPolygons() const { return WaterPolygons; }
	const TArray<FHGWaterPolygon>& GetForestPolygons() const { return ForestPolygons; }
	const TArray<TArray<FVector2D>>& GetMinimapRoads() const { return MinimapRoads; }
	const TArray<FBox2D>& GetMinimapRoadBounds() const { return MinimapRoadBounds; }
	const TArray<TArray<FVector2D>>& GetMinimapRivers() const { return MinimapRivers; }

	bool IsCityDataLoaded() const { return bDataLoaded; }

	// Step 5: Parse the 68 MB OSM JSON ONCE and share the DOM with AHGCityLoader,
	// then call ReleaseCachedOsmRoot() right after city generation to free RAM immediately.
	TSharedPtr<class FJsonObject> GetCachedOsmRoot() const { return CachedOsmRoot; }
	void ReleaseCachedOsmRoot();

private:
	void LoadCityJson();

	bool bDataLoaded = false;
	TSharedPtr<class FJsonObject> CachedOsmRoot;
	FVector2D CanaryHillXY = FVector2D(213720.0, -7753.0);

	TArray<FHGRoadNode> RoadNodes;
	TArray<FHGRoadEdge> RoadEdges;
	TMap<int64, int32> OsmIdToNodeIndex;
	TMap<FIntPoint, TArray<int32>> RoadNodeGrid;
	TArray<FHGLandmark> Landmarks;
	TArray<FHGWaterPolygon> WaterPolygons;
	TArray<FHGWaterPolygon> ForestPolygons;
	TArray<TArray<FVector2D>> MinimapRoads;
	TArray<FBox2D> MinimapRoadBounds;
	TArray<TArray<FVector2D>> MinimapRivers;
};
