// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTrafficSubsystem.generated.h"

class AHGVehicleBase;
class AActor;

USTRUCT()
struct FHGTrafficAgent
{
	GENERATED_BODY()

	TWeakObjectPtr<AHGVehicleBase> Vehicle;
	int32 CurrentNodeIdx = INDEX_NONE;
	int32 NextNodeIdx = INDEX_NONE;
	// v1.2.1 RAIL FOLLOWER: the car is placed ON this lane polyline at distance RouteS, like a train on a
	// track. WHY: the old "steer toward a point 12 m ahead" logic orbited forever at dead ends and hairpins,
	// because there the aim point folded back onto the car itself.
	TArray<FVector> RoutePts;    // smoothed left-lane points, append-only at the end, consumed at the front
	float RouteS = 0.0f;         // cm from RoutePts[0] to the middle of the car
	float WheelBaseCm = 250.0f;  // front/rear axle distance; heading = rear point -> front point
	TArray<int32> RecentNodes;   // last 24 nodes, so cars don't circle one small block or roundabout
	TArray<int32> BusPlan;       // remaining A* nodes to the next bus stop (planned once per stop)
	float BlockedSec = 0.0f;     // how long something has been in the way
	float PassSec = 0.0f;        // > 0 while driving around something parked in our lane
	float SideOffsetCm = 0.0f;   // current sideways shift to the right (0 = in lane, 270 = passing)
	float IgnoreBlockSec = 0.0f; // jam breaker: creep on for a moment after a long AI-vs-AI block
	// Real spin detector: net turn >= 360 deg while staying inside a 12 m circle
	float AccumYaw = 0.0f;
	float SpinSampleTimer = 0.0f;
	TArray<FVector> SpinSamples; // X, Y, AccumYaw every 0.5 s
	float CurSpeedKmh = 0.0f;
	float StopTimerSec = 0.0f;
	float DesiredSpeedKmh = 35.0f;
	bool bIsFixedRouteBus = false;
	int32 BusStopCursor = 0;
	float TotalRouteDistM = 0.0f;
};

/**
 * Kinematic Lane-Following Traffic Subsystem for Hazaribagh Galiz.
 * Why: Normal traffic cars do NOT use Chaos physics steering (zero spins, zero flips, zero wasted CPU).
 *      They follow multi-segment smooth left-hand lane paths, slow for bends, stop for obstacles, and
 *      switch cleanly to full Chaos physics only once the player enters via TryEnterVehicle().
 * Flow: Spawns/recycles vehicles around the player -> builds multi-segment lane path -> steps smoothly in Tick().
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGTrafficSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGTrafficSubsystem, STATGROUP_Tickables); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Traffic")
	int32 GetActiveTrafficCount() const { return Agents.Num(); }

	// Registers an already-spawned starter or mission AI vehicle into active lane-following traffic
	void AdoptTrafficVehicle(AHGVehicleBase* Veh, int32 StartNodeIdx, int32 NextNodeIdx, bool bAsFixedBus = false);

	// Telemetry for Step 2 route-distance verification (not instantaneous speed).
	float GetTotalRouteDistanceM() const { return TotalDistanceAllAgentsM; }
	int32 GetSpinEventCount() const { return SpinEventCount; }
	int32 GetFlipEventCount() const { return FlipEventCount; }
	int32 GetBuildingBlockCount() const { return BuildingBlockCount; }
	void ResetTelemetry() { TotalDistanceAllAgentsM = 0.0f; SpinEventCount = 0; FlipEventCount = 0; BuildingBlockCount = 0; }

	// Exposed for Step 2 deterministic 30-car 10-minute acceptance test.
	void StepAllAgents(float DeltaTime, const FVector& PlayerLoc);

private:
	void MaintainTrafficPool();
	void StepTrafficAgent(FHGTrafficAgent& Agent, float DeltaTime, const FVector& PlayerLoc);
	// Rail follower helpers: InitRoute -> ExtendRoute (PickNextNode + EmitCorner) -> SampleRoute
	void InitRoute(FHGTrafficAgent& Agent);
	void ExtendRoute(FHGTrafficAgent& Agent);
	int32 PickNextNode(FHGTrafficAgent& Agent);
	void EmitCorner(FHGTrafficAgent& Agent, const FVector& A, const FVector& B, const FVector& C);
	static FVector SampleRoute(const FHGTrafficAgent& Agent, float S);
	static float RouteLength(const FHGTrafficAgent& Agent);
	void TrackSpin(FHGTrafficAgent& Agent, const FVector& Loc, float YawDelta, float Dt);
	void EnsureBusRouteNodes();

	TArray<FHGTrafficAgent> Agents;

	// Shared per-frame vehicle list for O(1) forward obstacle checks.
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> FrameVehicleCache;
	TArray<int32> FixedBusRouteNodes;
	float PoolRefreshTimer = 0.8f;

	float TotalDistanceAllAgentsM = 0.0f;
	int32 SpinEventCount = 0;
	int32 FlipEventCount = 0;
	int32 BuildingBlockCount = 0;
};
