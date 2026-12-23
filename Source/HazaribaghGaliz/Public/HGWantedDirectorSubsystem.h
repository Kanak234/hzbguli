// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGWantedDirectorSubsystem.generated.h"

class AHGVehicleBase;
class AHGPedestrianNPC;

/**
 * Pending witness crime report before dispatch receives it (gives player a brief
 * window to break sightlines or leave the block before stars escalate).
 */
USTRUCT()
struct FHGWitnessReport
{
	GENERATED_BODY()

	FString CrimeType;
	FVector Location = FVector::ZeroVector;
	int32 Severity = 1;
	float RemainingDelaySec = 3.0f; // v1.1: 1.4s -> 3.0s so the player gets a real chance to run
	TWeakObjectPtr<AHGPedestrianNPC> WitnessActor;
	TWeakObjectPtr<AActor> Suspect; // v1.1: report is dropped if the suspect escaped the witness's view
};

/**
 * v1.1: Cached A* route per police cruiser. Why: SteerPoliceCruisers() used to run a full A* over the
 * 193k-node district graph for EVERY cruiser on EVERY frame — a major cause of the "kabhi kabhi bahut
 * lag" spikes during chases. Now each cruiser re-plans at most every 1.5 s and follows the cached path.
 */
USTRUCT()
struct FHGCruiserNav
{
	GENERATED_BODY()

	TWeakObjectPtr<AHGVehicleBase> Cruiser;
	TArray<int32> Path;
	int32 PathCursor = 0;
	float ReplanTimerSec = 0.0f;
};

/**
 * Dynamic tactical roadblock placed on predicted OSM escape routes at Stars 3-5.
 */
USTRUCT()
struct FHGRoadblockNode
{
	GENERATED_BODY()

	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	TArray<TWeakObjectPtr<AActor>> SpawnedProps;
};

/**
 * Wanted Level AI Director (1-5 Stars).
 * Why: Core hackathon AI showcase—replaces scripted police spawns with a real tactical
 *      director tracking Witnesses, Last-Known Position (LKP), velocity-predicted search
 *      zones, OSM A* interceptor routing, dynamic roadblocks, and line-of-sight cooldown.
 * Flow: Crimes reported via ReportCrime() -> witness delay -> WantedStars escalate ->
 *       Tick() coordinates pursuit units & roadblocks -> losing LOS enters SearchingLKP -> Cooldown -> Clear.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGWantedDirectorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGWantedDirectorSubsystem, STATGROUP_Tickables); }

	// Reports an observed crime to nearby witnesses / dispatch
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Wanted")
	void ReportCrime(const FString& CrimeType, const FVector& CrimeLocation, AActor* Suspect, int32 Severity = 1);

	// Direct override used by Mission scripting and the Hackathon Demo Panel
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Wanted")
	void ForceWantedStars(int32 NewStars);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Wanted")
	void ClearWantedLevel();

	void SetWantedStarsForHeroSwitch(int32 NewStars) { WantedStars = FMath::Clamp(NewStars, 0, 5); if (WantedStars == 0) ClearWantedLevel(); else ForceWantedStars(WantedStars); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	int32 GetWantedStars() const { return WantedStars; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	EHGWantedState GetWantedState() const { return WantedState; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	FVector GetLastKnownPosition() const { return LastKnownPosition; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	float GetSearchRadiusCm() const { return SearchRadiusCm; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	float GetCooldownProgress01() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	int32 GetActivePoliceCount() const { return ActivePoliceCruisers.Num() + ActivePoliceOfficers.Num(); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	int32 GetActiveRoadblockCount() const { return ActiveRoadblocks.Num(); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	int32 GetPendingWitnessCount() const { return PendingReports.Num(); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Wanted")
	FString GetDirectorDecisionSummary() const { return LastDecisionSummary; }

	const TArray<TWeakObjectPtr<AHGVehicleBase>>& GetPoliceCruisers() const { return ActivePoliceCruisers; }
	const TArray<FHGRoadblockNode>& GetRoadblocks() const { return ActiveRoadblocks; }

private:
	void EscalateHeat(int32 AddedHeat, const FVector& SightLocation);
	void UpdateWitnessReports(float DeltaTime);
	void UpdateSightAndSearchState(float DeltaTime, APawn* PlayerPawn);
	void MaintainTacticalUnits(APawn* PlayerPawn);
	void UpdateRoadblocks(APawn* PlayerPawn);
	void SteerPoliceCruisers(float DeltaTime, APawn* PlayerPawn);
	void DespawnAllPolice();

	// v1.1 helpers
	static int32 StarsForHeat(int32 Heat);
	bool HasLineOfSight(const FVector& FromEye, const APawn* PlayerPawn, const AActor* Viewer) const;
	bool PickPoliceSpawnPoint(const APawn* PlayerPawn, float MinDistCm, float MaxDistCm, bool bVehicle, FVector& OutLoc) const;
	FHGCruiserNav& GetOrAddCruiserNav(AHGVehicleBase* Cruiser);

	int32 WantedStars = 0;
	int32 HeatScore = 0;
	EHGWantedState WantedState = EHGWantedState::Clear;

	FVector LastKnownPosition = FVector::ZeroVector;
	FVector PredictedVelocity = FVector::ZeroVector;
	float SearchRadiusCm = 5500.0f;
	float TimeSinceLastSightSec = 0.0f;
	float CooldownDurationSec = 18.0f;
	float UnitSpawnCheckTimer = 0.0f;
	float DecisionResetDelaySec = 0.0f;

	FString LastDecisionSummary = TEXT("City calm. No active alerts.");

	TArray<FHGWitnessReport> PendingReports;
	TArray<TWeakObjectPtr<AHGVehicleBase>> ActivePoliceCruisers;
	TArray<TWeakObjectPtr<AHGPedestrianNPC>> ActivePoliceOfficers;
	TArray<FHGRoadblockNode> ActiveRoadblocks;
	TArray<FHGCruiserNav> CruiserNavs;

	// v1.1 wanted-level pacing (fixes "goli chalte hi turant 3 star")
	float LastIncidentTimeSec = -100.0f;   // shots/assaults within 6 s merge into ONE incident
	int32 LastIncidentSeverity = 0;
	float LastStarRaiseTimeSec = -100.0f;  // at most +1 star per 10 s
	float HeatDecayAccum = 0.0f;
};
