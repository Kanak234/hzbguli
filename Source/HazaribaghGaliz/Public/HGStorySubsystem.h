// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGStorySubsystem.generated.h"

class AHGPedestrianNPC;
class AHGVehicleBase;

/**
 * Story Mode Campaign Subsystem (5 Chapters, 28 Missions, ~11.5 hours total).
 * Why: Runs independently on top of the finished Hazaribagh City Simulator only when
 *      Story Mode is active, keeping Free Roam Simulator cleanly separated.
 * Flow: Loads Content/Data/missions.json -> StartMissionByIndex() spawns stage targets/vehicles ->
 *       Tick() evaluates ReachLocation / EnterVehicle / TalkNPC / NeutralizeTargets / EvadeWanted.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGStorySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGStorySubsystem, STATGROUP_Tickables); }

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Story")
	void StartMissionByIndex(int32 MissionIndex, int32 StageIndex = 0);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Story")
	void StopActiveMission();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Story")
	void RetryCurrentCheckpoint();

	void NotifyTalkedToNPC(const FString& NpcId);
	void NotifyPlayerKnockedOut();

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	bool IsMissionActive() const { return bMissionActive; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	int32 GetCurrentMissionIndex() const { return CurrentMissionIdx; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	int32 GetCurrentStageIndex() const { return CurrentStageIdx; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	FString GetCurrentMissionHeader() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	FString GetCurrentObjectivePrompt() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	FVector GetActiveObjectiveLocation() const { return ActiveObjectiveLocation; }

	const TArray<FHGChapterDef>& GetChapters() const { return Chapters; }
	const TArray<FHGMissionDef>& GetMissions() const { return Missions; }
	const TArray<FString>& GetCompletedMissionIds() const { return CompletedMissionIds; }

private:
	void LoadMissionsJson();
	void SetupCurrentStage();
	void AdvanceStage();
	void CompleteCurrentMission();
	void CleanupStageActors();

	TArray<FHGChapterDef> Chapters;
	TArray<FHGMissionDef> Missions;
	TArray<FString> CompletedMissionIds;

	bool bMissionsLoaded = false;
	bool bMissionActive = false;
	int32 CurrentMissionIdx = 0;
	int32 CurrentStageIdx = 0;
	FVector ActiveObjectiveLocation = FVector::ZeroVector;
	bool bWaitingForWantedClear = false;

	TArray<TWeakObjectPtr<AHGPedestrianNPC>> StageEnemies;
	TWeakObjectPtr<AHGVehicleBase> StageVehicle;
};
