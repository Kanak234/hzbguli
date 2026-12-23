// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/SaveGame.h"
#include "HGTypes.h"
#include "HGGameInstance.generated.h"

class UTexture2D;

/**
 * Serializable SaveGame payload for Hazaribagh Galiz.
 * Why: Persists story chapter/mission progress, INR cash, player transform, and user settings in 3 slots.
 * Flow: Written/read by UHGGameInstance via UGameplayStatics::SaveGameToSlot / LoadGameFromSlot.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, Category = "Save")
	FString SaveTimestamp;

	// v2.0 §6A: Versioned save format (1 = legacy single-hero, 2 = dual-hero Rishi & Kishu)
	UPROPERTY(VisibleAnywhere, Category = "Save")
	int32 SaveVersion = 2;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	EHGHeroId ActiveHeroId = EHGHeroId::Rishi;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	FHGHeroSaveData RishiState;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	FHGHeroSaveData KishuState;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	int32 CurrentMissionIndex = 0;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	int32 CurrentStageIndex = 0;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	TArray<FString> CompletedMissionIds;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	int32 PlayerCashINR = 2500;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	FVector PlayerLocation = FVector(-17300.0f, 66450.0f, 160.0f);

	UPROPERTY(VisibleAnywhere, Category = "Save")
	FRotator PlayerRotation = FRotator::ZeroRotator;

	UPROPERTY(VisibleAnywhere, Category = "Save")
	FHGUserSettingsData Settings;
};

/**
 * Central GameInstance surviving map transitions and holding persistent game state,
 * loaded PNG watermark/splash textures, and Save/Load slot management.
 * Why: Keeps campaign progression, settings, and branding textures accessible from UI and gameplay subsystems.
 * Flow: Initialized at engine boot -> accessed by AHGPlayerController, UHGStorySubsystem, and UI widgets.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Save")
	bool SaveGameToSlotIndex(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Save")
	bool LoadGameFromSlotIndex(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Save")
	bool DoesSaveSlotExist(int32 SlotIndex) const;

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Save")
	FString GetSaveSlotSummary(int32 SlotIndex) const;

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Settings")
	void ApplyAndSaveSettings(const FHGUserSettingsData& NewSettings);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Branding")
	UTexture2D* GetKPLogoTexture() const { return KPLogoTexture; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Branding")
	UTexture2D* GetSplashTexture() const { return SplashTexture; }

	// Active session state synced with StorySubsystem & PlayerCharacter
	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	int32 PendingMissionIndex = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	int32 PendingStageIndex = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	TArray<FString> CompletedMissionIds;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	int32 PlayerCashINR = 2500;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	bool bHasPendingLoadTransform = false;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	FVector PendingLoadLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	FRotator PendingLoadRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	bool bHasStartedGame = false;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Session")
	EHGPlayMode CurrentPlayMode = EHGPlayMode::FreeRoam;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Settings")
	FHGUserSettingsData UserSettings;

private:
	FString GetSlotName(int32 SlotIndex) const;
	UTexture2D* LoadPNGFromDataDir(const FString& RelativeFileName);

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> KPLogoTexture = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> SplashTexture = nullptr;
};
