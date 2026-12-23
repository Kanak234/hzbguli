// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGRescueSubsystem.generated.h"

class AHGPedestrianNPC;
class AHGVehicleBase;
class AHGPlayerCharacter;

/**
 * Scripted story rescues for Roshan and Sachin (v2.0 §6A).
 * Why: Two loyal friends arrive by road when Rishi/Kishu are in real trouble during
 *      specific story missions (M12 ambush, M26 showdown). They are non-lethal, arrive
 *      from outside camera view at a spot with checked ground, help, and leave.
 * Flow: UHGStorySubsystem detects trouble -> calls TriggerScriptedRescue() ->
 *       Spawn Roshan (auto/jeep + fruit/health) and/or Sachin (bike + smoke/distraction) ->
 *       They drive in from off-screen road node, help, then drive away.
 * Reuses AHGPedestrianNPC and AHGVehicleBase; no new assets.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGRescueSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGRescueSubsystem, STATGROUP_Tickables); }

	/**
	 * Trigger a scripted rescue for the given mission.
	 * @param MissionId   "M12" (Roshan alone) or "M26" (Roshan + Sachin)
	 * @param bBoth       true for M26 (both arrive), false for M12 (Roshan only)
	 * @param PlayerLoc   Current player location to calculate arrival from off-screen
	 */
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Story|Rescue")
	void TriggerScriptedRescue(const FString& MissionId, bool bBoth, const FVector& PlayerLoc);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story|Rescue")
	bool IsRescueActive() const { return bRescueActive; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story|Rescue")
	FString GetActiveRescueMission() const { return ActiveRescueMission; }

private:
	enum class ERescuePhase : uint8
	{
		None,
		Spawning,
		DrivingIn,
		ArrivedHelping,
		DrivingAway,
		Complete
	};

	void SpawnRescuers(bool bBoth, const FVector& PlayerLoc);
	void UpdateRescuePhase(float DeltaTime);
	FVector FindSafeRoadSpawnPoint(const FVector& PlayerLoc, float MinDistCm = 8000.0f) const;
	void MakeRescuerDriveToPlayer(AHGPedestrianNPC* Rescuer, AHGVehicleBase* Vehicle, const FVector& PlayerLoc);
	void ApplyRescueHelp(AHGPedestrianNPC* Rescuer, const FString& RescuerName);
	void MakeRescuersLeave();

	ERescuePhase RescuePhase = ERescuePhase::None;
	FString ActiveRescueMission;
	bool bRescueActive = false;
	bool bRescueBoth = false;
	bool bSachinMessageShown = false;
	FVector TargetPlayerLocation = FVector::ZeroVector;

	TWeakObjectPtr<AHGPedestrianNPC> RoshanNPC;
	TWeakObjectPtr<AHGVehicleBase> RoshanVehicle;
	TWeakObjectPtr<AHGPedestrianNPC> SachinNPC;
	TWeakObjectPtr<AHGVehicleBase> SachinVehicle;

	float PhaseTimer = 0.0f;
	float DriveInTimeout = 30.0f; // Max time to reach player
	float HelpDuration = 8.0f;    // Time spent helping before leaving
	float LeaveTimeout = 20.0f;   // Max time to drive away

	// Rescue dialogue lines (fallback if not in missions.json)
	FString RoshanArrivalLine = TEXT("Rishi! Kishu! Auto roka, aam aur seb laaya hoon. Khao, health milegi!");
	FString RoshanHelpLine = TEXT("Roshan ke fruit se health wapas aayi. Ab tum maaro!");
	FString SachinArrivalLine = TEXT("Bike pe aaya hoon! Dhuan chhoda, dushman andhe hain. Ab tum maaro, main cover deta hoon.");
	FString SachinHelpLine = TEXT("Sachin ka smoke dushman ko andha karta hai. Chance hai, nippatao!");
	FString LeaveLine = TEXT("Kaam ho gaya. Milte hain baad me!");
};