// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "HGTypes.h"
#include "HGPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class AHGPlayerCharacter;
class AHGVehicleBase;
class UHGSplashWidget;
class UHGMainMenuWidget;
class UHGPauseWidget;
class UHGSettingsWidget;
class UHGMissionSelectWidget;
class UHGCreditsWidget;
class UHGInGameOverlayWidget;
class UHGDemoPanelWidget;
struct FInputActionValue;

/**
 * Central PlayerController managing Enhanced Input (On-Foot & In-Vehicle),
 * UI state transitions (Splash -> MainMenu -> FreeRoam/Story -> Pause -> DemoPanel),
 * and Ollama dialogue toast delivery.
 * Why: Keeps input mapping and menu ownership decoupled from Pawns so possessing a
 *      Chaos Vehicle or returning to Rana Verma works cleanly with zero stale bindings.
 * Flow: BeginPlay() builds runtime InputActions & shows Splash/MainMenu -> StartPlayMode()
 *       transitions into FreeRoam or Story gameplay.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AHGPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	void PossessVehicle(AHGVehicleBase* Vehicle);
	void PossessPlayerCharacter(AHGPlayerCharacter* PlayerChar);
	AHGPlayerCharacter* GetPlayerCharacterRef() const { return CachedPlayerChar.Get(); }

	// UI Screen Navigation
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void ShowSplashScreen();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void ShowMainMenu();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void StartFreeRoamSimulator();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void StartStoryMode(int32 MissionIndex = 0);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void TogglePauseMenu();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void ToggleDemoPanel();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void OpenSettingsMenu(bool bFromPause);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void OpenMissionSelectMenu();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void OpenCreditsMenu();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|UI")
	void ShowToastBanner(const FString& Message);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|UI")
	bool IsInGameplay() const { return bIsInGameplay; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|UI")
	bool IsDemoPanelOpen() const { return bDemoPanelOpen; }

	FString GetActiveToastBanner() const;
	FString GetDialogueSpeaker() const { return LastDialogueSpeaker; }
	FString GetDialogueLine() const { return LastDialogueLine; }
	bool WasDialogueFromOllama() const { return bLastDialogueOllama; }
	float GetDialogueExpireTime() const { return DialogueExpireWorldTime; }

protected:
	void BuildRuntimeEnhancedInput();
	void HideAllMenus();
	void ApplyMenuInputMode(bool bMenuOpen);

	UFUNCTION()
	void HandleOllamaReply(const FString& NpcName, const FString& ReplyText, bool bUsedOllama);

	void TriggerVisualTestScreenshot();
	void OnVisualScreenshotCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap);
	void AdvanceVoxelVisualTestStep();
	void CaptureNextVoxelShot();
	void FinishVisualTest();

	// Input Handlers
	void OnMove(const FInputActionValue& Val);
	void OnLook(const FInputActionValue& Val);
	void OnJumpPressed();
	void OnJumpReleased();
	void OnSprintPressed();
	void OnSprintReleased();
	void OnPrimaryAttack();
	void OnSwapWeapon();
	void OnInteract();
	void OnEnterExitVehicle();
	void OnVehicleThrottle(const FInputActionValue& Val);
	void OnVehicleSteer(const FInputActionValue& Val);
	void OnVehicleHandbrakePressed();
	void OnVehicleHandbrakeReleased();
	void OnHornPressed();
	void OnRadioCycle();
	void OnFreeRoamJobCycle();
	void OnQuickSave();
	void OnPausePressed();
	void OnDemoPanelToggle();
	void OnToggleCameraView(); // v1.1 [V] FPP <-> TPP (on foot and in vehicles)
	void OnReplayCall();       // v1.1 [T] replay the contact's phone call / mission briefing

	// v1.1: Pitch limits per mode so the camera can never swing under the car / through the ground.
	void ApplyCameraPitchLimits(bool bInVehicle, bool bFirstPerson);

	// v1.1: Remembered camera preference per mode (TPP default for both)
	bool bPreferVehicleFPP = false;
	bool bPreferFootFPP = false;
	float CurrentVehicleSteer = 0.0f;
	bool bVehicleHandbrakeHeld = false; // v1.1.1: Space held? Throttle input must not override it

	TWeakObjectPtr<AHGPlayerCharacter> CachedPlayerChar;
	TWeakObjectPtr<AHGVehicleBase> CachedVehicle;

	bool bIsInGameplay = false;
	bool bIsPaused = false;
	bool bDemoPanelOpen = false;
	bool bSettingsOpenedFromPause = false;
	int32 NextFreeRoamActivityIdx = 0;

	FString ToastMessage;
	float ToastExpireWorldTime = -1.0f;

	FString LastDialogueSpeaker;
	FString LastDialogueLine;
	bool bLastDialogueOllama = false;
	float DialogueExpireWorldTime = -1.0f;

	// Automated 4-shot voxel visual test state machine
	int32 VoxelTestStepIndex = 0;
	bool bRunVoxelVisualTest = false;
	FString PendingScreenshotFilename = TEXT("shipping_visual_test.png");
	TArray<FString> VoxelTestTelemetryLines;

	// Runtime Input Assets
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_OnFoot;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_Vehicle;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> IMC_Global;

	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Move;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Look;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Jump;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Sprint;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Attack;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_SwapWeapon;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Interact;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_VehicleToggle;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_VehThrottle;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_VehSteer;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_VehHandbrake;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Horn;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Radio;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_FreeRoamJob;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_QuickSave;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Pause;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_DemoPanel;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_CameraView; // v1.1 [V]
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_ReplayCall; // v1.1 [T]

	// UI Widget instances
	UPROPERTY(Transient) TObjectPtr<UHGSplashWidget> SplashWidget;
	UPROPERTY(Transient) TObjectPtr<UHGMainMenuWidget> MainMenuWidget;
	UPROPERTY(Transient) TObjectPtr<UHGPauseWidget> PauseWidget;
	UPROPERTY(Transient) TObjectPtr<UHGSettingsWidget> SettingsWidget;
	UPROPERTY(Transient) TObjectPtr<UHGMissionSelectWidget> MissionSelectWidget;
	UPROPERTY(Transient) TObjectPtr<UHGCreditsWidget> CreditsWidget;
	UPROPERTY(Transient) TObjectPtr<UHGInGameOverlayWidget> OverlayWidget;
	UPROPERTY(Transient) TObjectPtr<UHGDemoPanelWidget> DemoPanelWidget;
};
