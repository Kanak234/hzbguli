// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTrafficSubsystem.generated.h"

class AHGVehicleBase;

USTRUCT()
struct FHGTrafficAgent
{
	GENERATED_BODY()

	TWeakObjectPtr<AHGVehicleBase> Vehicle;
	int32 CurrentNodeIdx = INDEX_NONE;
	int32 NextNodeIdx = INDEX_NONE;
	float StopTimerSec = 0.0f;
	float DesiredSpeedKmh = 35.0f;
	bool bIsFixedRouteBus = false;
	int32 BusStopCursor = 0;
	float StuckTimerSec = 0.0f;
};

/**
 * AI Traffic Subsystem driving Chaos Vehicles on the Hazaribagh OSM road graph.
 * Why: Populates Hazaribagh with lane-following Autos, Bikes, Cars, and fixed-route
 *      Jheel Express Buses that pause at intersections, honk at obstructions, and scale
 *      with the day/night cycle and Demo Panel traffic density slider.
 * Flow: Spawns/recycles vehicles around the player -> steps edge navigation & obstacle checks in Tick().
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

private:
	void MaintainTrafficPool();
	void StepTrafficAgent(FHGTrafficAgent& Agent, float DeltaTime, const FVector& PlayerLoc);
	void PickNextEdgeForAgent(FHGTrafficAgent& Agent);
	void EnsureBusRouteNodes();

	TArray<FHGTrafficAgent> Agents;
	TArray<int32> FixedBusRouteNodes;
	float PoolRefreshTimer = 0.8f;
};
