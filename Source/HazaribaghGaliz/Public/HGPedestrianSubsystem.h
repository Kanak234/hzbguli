// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGPedestrianSubsystem.generated.h"

class AHGPedestrianNPC;

/**
 * Populates Hazaribagh with StateTree-driven civilians, Bara Bazar shopkeepers,
 * Jheel visitors, and key named Ollama-interactive characters.
 * Why: Keeps the city vibrant with realistic crowd density adjusted by time-of-day.
 * Flow: Spawns named NPCs at landmarks + maintains ambient crowd pool around the player.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGPedestrianSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGPedestrianSubsystem, STATGROUP_Tickables); }

	// Alerts all nearby civilians within RadiusCm to flee a threat (gunfire, explosion, crash)
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Pedestrians")
	void BroadcastDangerPanic(const FVector& Location, float RadiusCm = 2400.0f);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Pedestrians")
	int32 GetActivePedestrianCount() const { return AmbientPeds.Num() + KeyNPCs.Num(); }

private:
	void SpawnNamedHazaribaghNPCs();
	void MaintainAmbientCrowds();

	TArray<TWeakObjectPtr<AHGPedestrianNPC>> KeyNPCs;
	TArray<TWeakObjectPtr<AHGPedestrianNPC>> AmbientPeds;
	float RefreshTimer = 0.0f;
	bool bKeyNPCsSpawned = false;
};
