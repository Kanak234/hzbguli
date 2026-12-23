// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGStorySubsystem.generated.h"

class AHGPedestrianNPC;
class AHGVehicleBase;
class AStaticMeshActor;
class UHGRescueSubsystem;

/**
 * Story Mode Campaign Subsystem (6 Chapters, 36 Missions, ~15.5 hours total).
 * Why: Runs independently on top of the finished Hazaribagh City Simulator only when
 *      Story Mode is active, keeping Free Roam Simulator cleanly separated.
 * Flow: Loads Content/Data/missions.json -> StartMissionByIndex() spawns stage targets/vehicles ->
 *       Tick() evaluates ReachLocation / EnterVehicle / TalkNPC / NeutralizeTargets / EvadeWanted.
 * v2.0 additions: Loads call_rishi, call_kishu, banter, passed lines; picks call by active hero;
 *                 shows banter during driving stages; prompts hero switch for rishi/kishu missions;
 *                 integrates with UHGRescueSubsystem for scripted Roshan/Sachin rescues; handles
 *                 Rahul Siyar appearances in M07/M09/M22.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGStorySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGStorySubsystem, STATGROUP_Tickables); }

	// bTeleportToStart: true when launched from the menu (jump to the start landmark); false when the
	// player physically walked into the mission marker (v1.1) — no teleport, the story just begins.
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Story")
	void StartMissionByIndex(int32 MissionIndex, int32 StageIndex = 0, bool bTeleportToStart = true);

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

	// ================= v1.1 STORY GUIDANCE (GTA-IV style) =================
	// WHY: Team feedback — "story kaise aage badhega, koi direction hi nahi milta". Root causes found:
	//  (1) the only objective marker was DrawDebugCylinder, which is COMPILED OUT of Shipping builds,
	//      so the packaged game showed no marker at all; (2) the briefing was a 5 s toast that any
	//      other toast overwrote; (3) Free Roam had no way to enter the story; (4) finishing a mission
	//      instantly teleported you into the next one with no explanation.
	// WHAT: contact PHONE CALLS that offer the next mission, a mission-start MARKER you drive to, a
	//       GPS route (drawn by AHGHUD), a real in-world BEACON, a mission card, and step counters.
	// FLOW: Tick() -> UpdateStoryDirector() when no mission is active -> phone call -> player reaches
	//       marker -> StartMissionByIndex(..., false) -> stages -> CompleteCurrentMission() -> next call.
	int32 GetNextAvailableMissionIndex() const;
	// v1.1: "New Campaign" wipes progress and lets the phone-call flow start M01 (no teleport surprise)
	void ResetCampaignProgress();
	bool GetMissionStartMarker(FVector& OutLoc, FString& OutLabel, FString& OutContact) const;
	bool HasGuidanceTarget(FVector& OutLoc) const; // marker OR active objective -> GPS target
	FString GetStageProgressText() const;
	void GetActiveEnemyLocations(TArray<FVector>& OutLocs) const;
	const TArray<TWeakObjectPtr<AHGPedestrianNPC>>& GetStageEnemies() const { return StageEnemies; }
	FString GetCurrentTalkTargetId() const;

	// v2.0 FINAL_FIX: Open-spot search (ground hit, zero capsule overlap, >=6m clear behind camera, road/plaza bias)
	static bool FindOpenSpotNear(UWorld* World, const FVector& Anchor, const FVector& FaceTarget, AActor* IgnoreActor, FVector& OutLoc, float& OutYawDeg, bool bPreferRoadSide = true);
	void AuditAllMissionStarts(TArray<FString>& OutReportLines, int32& OutFailCount) const;

	// Jugaad-Phone (incoming call overlay)
	bool IsPhoneCallActive() const;
	FString GetPhoneCaller() const { return PhoneCaller; }
	FString GetPhoneCurrentLine() const;
	void ReplayLastCall();

	// Big mission card shown for a few seconds at mission start / pass
	bool IsMissionCardVisible() const;
	FString GetMissionCardTitle() const { return MissionCardTitle; }
	FString GetMissionCardBody() const { return MissionCardBody; }

	// v2.0 §6A: Get hero-specific call lines and banter for UI
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	TArray<FString> GetCallLinesForActiveHero() const;
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	TArray<FHGStoryBanterEntry> GetBanterLines() const;
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	FHGStoryPassedLine GetPassedLine() const;
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	bool IsCurrentMissionHeroLocked() const; // true if mission hero is 'rishi' or 'kishu' (not 'both'/'any')
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Story")
	FString GetRequiredHeroName() const; // "Rishi" or "Kishu" for locked missions

	const TArray<FHGChapterDef>& GetChapters() const { return Chapters; }
	const TArray<FHGMissionDef>& GetMissions() const { return Missions; }
	const TArray<FString>& GetCompletedMissionIds() const { return CompletedMissionIds; }

private:
	void LoadMissionsJson();
	void SetupCurrentStage();
	void AdvanceStage();
	void CompleteCurrentMission();
	void CleanupStageActors();

	// v1.1 story director helpers
	void UpdateStoryDirector(float DeltaTime, APawn* PlayerPawn);
	void StartPhoneCall(const FString& Caller, const TArray<FString>& Lines);
	void ShowMissionCard(const FString& Title, const FString& Body, float Seconds);
	void UpdateObjectiveBeacon(bool bShow, const FVector& Loc);
	FVector GetMissionStartLocation(int32 MissionIdx, bool& bFound) const;
	void BuildDefaultCallForMission(int32 MissionIdx, FString& OutCaller, TArray<FString>& OutLines) const;

	// v2.0 §6A: Hero-specific call, banter, and passed line logic
	void PickCallLinesForActiveHero();
	void MaybeShowBanter();
	void MaybeTriggerRescue();
	void MaybeShowRahulSiyarLine();
	void MaybePromptHeroSwitch();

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

	// v1.1 story director state
	float DirectorIdleSec = 0.0f;        // time spent free-roaming with no mission active
	int32 LastCalledMissionIdx = INDEX_NONE;
	float MarkerDwellSec = 0.0f;         // how long the player has stood in the start marker
	FString PhoneCaller;
	TArray<FString> PhoneLines;
	float PhoneCallStartTime = -100.0f;
	float MissionCardExpireTime = -100.0f;
	FString MissionCardTitle;
	FString MissionCardBody;

	// v2.0: Current hero-specific call lines (populated when mission starts)
	TArray<FString> ActiveCallLines;
	TArray<FHGStoryBanterEntry> ActiveBanterLines;
	FHGStoryPassedLine ActivePassedLine;
	int32 BanterLineIndex = 0;
	float BanterTimer = 0.0f;
	bool bBanterPlaying = false;

	// v2.0: Rescue tracking (each rescue happens once per mission attempt; cleared on RetryCurrentCheckpoint)
	TSet<FString> CompletedRescueMissions;
	float CombatElapsedSec = 0.0f;
	// v2.0: Rahul Siyar line tracking
	TSet<FString> PlayedRahulSiyarMissions;
	// v2.0: Hero switch prompt tracking
	bool bHeroSwitchPromptShown = false;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> ObjectiveBeacon;

	// v2.0: Reference to RescueSubsystem for scripted arrivals
	UPROPERTY(Transient)
	TObjectPtr<UHGRescueSubsystem> RescueSubsystem;
};