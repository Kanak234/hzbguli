// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGFreeRoamActivitySubsystem.generated.h"

/**
 * Free-Roam Simulator Activities Subsystem (Auto-Rickshaw Passenger Jobs,
 * Bara Bazar Parcel Deliveries, and Hazaribagh Street Races).
 * Why: Ensures the Hazaribagh Simulator / Free Roam mode is immediately fun and rewarding
 *      even without entering Story Mode.
 * Flow: Triggered by player pressing [J] or choosing an activity in the Demo/Pause menu ->
 *       tracks waypoints/timers in Tick() -> awards INR cash and chimes on completion.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGFreeRoamActivitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGFreeRoamActivitySubsystem, STATGROUP_Tickables); }

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Simulator|Activities")
	void StartAutoTaxiJob();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Simulator|Activities")
	void StartDeliveryJob();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Simulator|Activities")
	void StartStreetRace();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Simulator|Activities")
	void CancelActiveActivity();

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Simulator|Activities")
	EHGFreeRoamJobType GetActiveJobType() const { return ActiveJob; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Simulator|Activities")
	FString GetActivityPrompt() const { return CurrentPrompt; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Simulator|Activities")
	FVector GetActivityWaypoint() const { return TargetWaypoint; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Simulator|Activities")
	float GetRemainingTimerSec() const { return RemainingTimerSec; }

private:
	void CompleteActivity(int32 CashRewardINR, const FString& BannerMsg);
	// v1.2: Shipping-safe beacon pillar mesh (replaces DrawDebugCylinder which is compiled out of Shipping).
	void UpdateWaypointBeacon(bool bShow, const FVector& Location);

	UPROPERTY(Transient)
	TObjectPtr<AActor> WaypointBeaconActor = nullptr;

	EHGFreeRoamJobType ActiveJob = EHGFreeRoamJobType::None;
	int32 StageIndex = 0;
	FVector TargetWaypoint = FVector::ZeroVector;
	FString TargetName;
	FString CurrentPrompt;
	float RemainingTimerSec = 0.0f;
	TArray<FString> RaceCheckpoints;
};
