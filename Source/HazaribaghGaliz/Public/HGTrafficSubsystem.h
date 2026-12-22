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
	// v1.2 Step 2: multi-segment look-ahead lane path (solves ~20% of OSM segments being < 6 m).
	TArray<int32> LookAheadNodes;
	TArray<FVector> PathPoints;
	float CurSpeedKmh = 0.0f;
	float StopTimerSec = 0.0f;
	float DesiredSpeedKmh = 35.0f;
	bool bIsFixedRouteBus = false;
	int32 BusStopCursor = 0;
	float StuckTimerSec = 0.0f;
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
	void EnsureLookAheadPath(FHGTrafficAgent& Agent);

private:
	void MaintainTrafficPool();
	void StepTrafficAgent(FHGTrafficAgent& Agent, float DeltaTime, const FVector& PlayerLoc);
	void PickNextEdgeForAgent(FHGTrafficAgent& Agent);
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
