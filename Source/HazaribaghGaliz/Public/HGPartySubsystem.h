// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGPartySubsystem.generated.h"

class AHGPlayerCharacter;
class AHGPartnerAIController;
class AHGPlayerController;
class ACameraActor;

/**
 * Owns both playable heroes (Rishi and Kishu), manages [Tab] switching on foot and in vehicles,
 * coordinates partner AI, shared money/story/garage, per-hero health/pos/wanted state,
 * and automatic knock-out switching.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGPartySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGPartySubsystem, STATGROUP_Tickables); }

	void EnsurePartyInitialized(AHGPlayerController* PC, AHGPlayerCharacter* InitialRishi);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Party")
	bool TrySwitchHero(AHGPlayerController* PC, FString& OutBlockedReason, bool bBypassDistanceCamera = false);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Party")
	EHGHeroId GetActiveHeroId() const { return ActiveHeroId; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Party")
	AHGPlayerCharacter* GetActiveHero() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Party")
	AHGPlayerCharacter* GetInactiveHero() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Party")
	AHGPlayerCharacter* GetHeroPawn(EHGHeroId HeroId) const;

	bool AreHeroesTogether() const;
	bool AreBothHeroesDown() const;
	void HandleHeroKnockedOut(AHGPlayerCharacter* DownHero, AHGPlayerController* PC);
	void SetScriptedSwitchBlocked(bool bBlocked, const FString& Reason = TEXT("Scripted moment active"));

	void SavePartyStateTo(EHGHeroId& OutActiveId, FHGHeroSaveData& OutRishi, FHGHeroSaveData& OutKishu) const;
	void ApplyPartyStateFrom(EHGHeroId InActiveId, const FHGHeroSaveData& InRishi, const FHGHeroSaveData& InKishu, AHGPlayerController* PC);

	int32 GetSwitchCount() const { return TotalSwitchCount; }
	bool IsSwitchingTransitionActive() const { return SwitchTransitionTimer > 0.0f; }

private:
	FVector FindSafeGroundNear(const FVector& Desired, AActor* IgnoreActor) const;

	EHGHeroId ActiveHeroId = EHGHeroId::Rishi;
	TWeakObjectPtr<AHGPlayerCharacter> RishiPawn;
	TWeakObjectPtr<AHGPlayerCharacter> KishuPawn;
	TWeakObjectPtr<AHGPartnerAIController> PartnerAI;

	bool bScriptedBlocked = false;
	FString ScriptedBlockReason;

	float SwitchTransitionTimer = 0.0f;
	float SwitchTransitionDuration = 0.0f;
	bool bFarCamArcActive = false;
	FVector FarCamStart = FVector::ZeroVector;
	FVector FarCamEnd = FVector::ZeroVector;
	FVector FarCamLookStart = FVector::ZeroVector;
	FVector FarCamLookEnd = FVector::ZeroVector;
	TWeakObjectPtr<ACameraActor> SwitchCamActor;
	TWeakObjectPtr<AHGPlayerController> SwitchCamPC;
	TWeakObjectPtr<AActor> SwitchCamFinalTarget;
	int32 TotalSwitchCount = 0;

	// Per-hero wanted stars saved when heroes operate apart (>= 60 m)
	int32 StoredRishiWanted = 0;
	int32 StoredKishuWanted = 0;

	// v2.0 FINAL_FIX: Retry state if ApplyPartyStateFrom runs before both hero pawns exist or TrySwitchHero fails
	bool bPendingLoadParty = false;
	EHGHeroId PendingLoadActiveId = EHGHeroId::Rishi;
	FHGHeroSaveData PendingLoadRishi;
	FHGHeroSaveData PendingLoadKishu;
	TWeakObjectPtr<AHGPlayerController> PendingLoadPC;
	int32 PendingLoadRetriesLeft = 0;
};
