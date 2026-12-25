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
 *      Chaos Vehicle or returning to Rishi works cleanly with zero stale bindings.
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
	void SetCachedHeroPawn(AHGPlayerCharacter* HeroPawn) { CachedPlayerChar = HeroPawn; }
	AHGPlayerCharacter* GetPlayerCharacterRef() const { return CachedPlayerChar.Get(); }
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Party")
	void OnSwitchHero();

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

	// Step 3: Full interactive World Map ([M]) with pan, zoom, GPS waypoint, and landmark fast travel.
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Map")
	void ToggleWorldMap();
	bool IsWorldMapOpen() const { return bWorldMapOpen; }
	FVector2D GetWorldMapCenterCm() const { return WorldMapCenterCm; }
	float GetWorldMapZoom() const { return WorldMapZoom; }
	void SetCustomGpsTarget(const FVector& WorldLoc, const FString& Label);
	void ClearCustomGpsTarget();
	bool GetCustomGpsTarget(FVector& OutLoc, FString& OutLabel) const;
	bool TryFastTravelToLandmark(const FString& LandmarkName, const FVector& WorldLoc);

	// Step 4: Offline Hinglish NPC dialogue session with 4 reply choices ([1]..[4]).
	void StartNPCDialogue(const FString& NpcId, const FString& NpcName, const FString& NpcRole);
	void ChooseNPCDialogueOption(int32 ChoiceIdx);
	bool IsNPCDialogueChoicesActive() const { return bDialogueChoicesActive; }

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

	// Step 1 automated in-game vehicle driving acceptance harness (-Step1DriveTest)
	void StartStep1DriveTest();
	void TickStep1DriveTest(float DeltaTime);
	void BeginStep1Vehicle(int32 VehIdx);
	void FinishStep1DriveTest();
	void OnStep1ScreenshotCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap);

	// Review 2 real-road Jhanda Chowk drive test (-JhandaDriveTest) & 20s PNG video recorder (-RecordP1Video)
	void StartJhandaDriveTest();
	void TickJhandaDriveTest(float DeltaTime);
	void FinishJhandaDriveTest();
	void StartP1VideoCapture();
	void TickP1VideoCapture(float DeltaTime);
	void OnVideoFrameCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap);
	bool VerifyFrameHasActor(AActor* Actor, const TCHAR* Label, FString& OutDiag) const;

	virtual void PlayerTick(float DeltaTime) override;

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
	void OnToggleWorldMap();   // v1.2 [M] full interactive Hazaribagh map
	void OnMapZoomIn();
	void OnMapZoomOut();
	void OnMapClick();
	void OnMapFastTravel();
	void OnDialogueChoice1();
	void OnDialogueChoice2();
	void OnDialogueChoice3();
	void OnDialogueChoice4();

	// v1.1: Pitch limits per mode so the camera can never swing under the car / through the ground.
	void ApplyCameraPitchLimits(bool bInVehicle, bool bFirstPerson);

	// v1.1: Remembered camera preference per mode (TPP default for both)
	bool bPreferVehicleFPP = false;
	bool bPreferFootFPP = false;
	float CurrentVehicleThrottle = 0.0f; // v1.2: W (+1) / S (-1) routed through AHGVehicleBase drive state machine
	float CurrentVehicleSteer = 0.0f;
	bool bVehicleHandbrakeHeld = false; // v1.1.1: Space held? Throttle input must not override it

	TWeakObjectPtr<AHGPlayerCharacter> CachedPlayerChar;
	TWeakObjectPtr<AHGVehicleBase> CachedVehicle;

	bool bIsInGameplay = false;
	bool bIsPaused = false;
	bool bDemoPanelOpen = false;
	bool bWorldMapOpen = false;
	bool bSettingsOpenedFromPause = false;
	int32 NextFreeRoamActivityIdx = 0;

	// Step 3: World map pan/zoom/custom GPS state
	FVector2D WorldMapCenterCm = FVector2D(-35973.0, 16832.0);
	float WorldMapZoom = 1.0f; // 0.15x .. 6.0x
	bool bMapDragging = false;
	FVector2D LastMapMousePos = FVector2D::ZeroVector;
	bool bHasCustomGpsTarget = false;
	FVector CustomGpsTargetLoc = FVector::ZeroVector;
	FString CustomGpsTargetLabel;

	// Step 4: Active NPC conversation target for [1]..[4] choices
	bool bDialogueChoicesActive = false;
	FString ActiveNpcId, ActiveNpcName, ActiveNpcRole;

	FString ToastMessage;
	float ToastExpireWorldTime = -1.0f;

	FString LastDialogueSpeaker;
	FString LastDialogueLine;
	bool bLastDialogueOllama = false;
	float DialogueExpireWorldTime = -1.0f;

	// Automated 4-shot voxel visual test state machine
	int32 VoxelTestStepIndex = 0;
	bool bRunVoxelVisualTest = false;
	bool bPhase1FrameCheckFailed = false;
	TWeakObjectPtr<AHGVehicleBase> P1ShowcaseAuto;
	FString PendingScreenshotFilename = TEXT("shipping_visual_test.png");
	TArray<FString> VoxelTestTelemetryLines;

	// Review 2 real-road Jhanda Chowk drive test state (-JhandaDriveTest)
	bool bRunJhandaDriveTest = false;
	int32 JhandaPhase = 0;
	float JhandaTimer = 0.0f;
	float JhandaMaxSpeedKmh = 0.0f;
	float JhandaMaxPitchDeg = 0.0f;
	float JhandaMaxRollDeg = 0.0f;
	float JhandaMinUpZ = 1.0f;
	float JhandaDistM = 0.0f;
	float JhandaStartYaw = 0.0f;
	float JhandaLeftYaw = 0.0f;
	float JhandaRightYaw = 0.0f;
	float JhandaBrakeSpeed = 0.0f;
	float JhandaRevDispM = 0.0f;
	float JhandaRevSpeed = 0.0f;
	int32 JhandaWheelContacts = 0;
	int32 JhandaTrafficWheelContacts = 0;
	float JhandaTrafficMaxPitch = 0.0f;
	float JhandaTrafficMaxRoll = 0.0f;
	FVector JhandaStartLoc = FVector::ZeroVector;
	FVector JhandaFwdDir = FVector::ForwardVector;
	UPROPERTY(Transient) TObjectPtr<AHGVehicleBase> JhandaAuto;
	UPROPERTY(Transient) TObjectPtr<AHGVehicleBase> JhandaTrafficAuto;
	TArray<FString> JhandaLogLines;

	// Review 2 20-second video capture state (-RecordP1Video -> Blender FFmpeg MP4)
	bool bRunP1Video = false;
	int32 P1VideoFrameIdx = 0;
	int32 P1VideoMaxFrames = 200; // 20s @ 10fps
	float P1VideoElapsed = 0.0f;
	float P1VideoNextFrameAt = 0.0f;
	bool P1VideoShotPending = false;
	bool P1VideoEnteredAuto = false;
	UPROPERTY(Transient) TObjectPtr<AHGVehicleBase> P1VideoAuto;

	// Step (D) Dual-hero showcase, 200-switch stress test & switching video (-HeroSwitchTest)
	void StartHeroSwitchTest();
	void TickHeroSwitchTest(float DeltaTime);
	void OnHeroSwitchFrameCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap);
	bool bRunHeroSwitchTest = false;
	int32 HeroSwitchStep = 0;
	float HeroSwitchTimer = 0.0f;
	int32 SwitchVidFrame = 0;
	bool bSwitchVidPending = false;
	FString PendingHeroShot;

	// v2.0 Release Gate: 8-place city screenshot & 3-place FPS harness (-City8Test)
	void StartCity8Test();
	void TickCity8Test(float DeltaTime);
	bool bRunCity8Test = false;
	int32 City8Idx = 0;
	float City8Timer = 0.0f;
	int32 City8FpsFrames = 0;
	float City8FpsAccum = 0.0f;
	bool bCity8ShotPending = false;
	FString PendingCity8Shot;
	TArray<FString> City8FpsLines;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> City8Cam;

	// v2.0 FINAL_FIX: REAL rule-following autopilot for M01, M12, M22, M26 (-PlaythroughTest)
	// NO ForceCompleteActiveMission, NO stage index jump, NO direct rescue call, NO teleport to objective!
	void StartPlaythroughTest();
	void TickPlaythroughTest(float DeltaTime);
	bool bRunPlaythroughTest = false;
	int32 PlayMissionIdx = 0; // 0=M01, 1=M12, 2=M22, 3=M26
	int32 PlayPhase = 0;      // 0=init mission, 1=playing stages naturally, 2=wait end card
	int32 PlayLastStage = -1;
	float PlayTimer = 0.0f;
	float PlayStageElapsed = 0.0f;
	float PlayStuckTimer = 0.0f;
	float PlayRecoverTimer = 0.0f;
	float PlayActionCooldown = 0.0f;
	int32 PlayRecoverSide = 1;
	float PlayWalkCheckTimer = 0.0f;
	FVector PlayLastCheckPos = FVector::ZeroVector;
	bool bPlayNightShotTaken = false;
	bool bPlayStartShotTaken = false;
	bool bPlayMidShotTaken = false;
	bool bPlaySawRescue = false;
	bool bPlayShotPending = false;
	int32 PlayRouteStage = -1;
	int32 PlayRouteMission = -1;
	int32 PlayRouteWpIdx = 0;
	TArray<FVector> PlayRoutePts;
	FString PendingPlayShot;
	TArray<FString> PlayLogLines;
	TArray<FString> PlayMissionList;
	int32 PlayPassCount = 0;
	int32 PlayFailCount = 0;

	// v2.1-characters close-up verification harness (-CharOnlyCloseups)
	void StartCharOnlyCloseups();
	void TickCharOnlyCloseups(float DeltaTime);
	bool bRunCharOnlyCloseups = false;
	int32 CloseupsStep = 0;
	float CloseupsTimer = 0.0f;
	bool bCloseupsShotPending = false;
	FString PendingCloseupShot;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> CloseupsCam;
	UPROPERTY(Transient) TObjectPtr<AHGVehicleBase> CloseupsBike;
	UPROPERTY(Transient) TObjectPtr<AHGVehicleBase> CloseupsAuto;
	UPROPERTY(Transient) TObjectPtr<class AHGPedestrianNPC> CloseupsWoman;
	UPROPERTY(Transient) TObjectPtr<class AHGPedestrianNPC> CloseupsMan;

	// Step 1 live vehicle driving test harness state (-Step1DriveTest, optional -Step1Vehicle=0..4)
	bool bRunStep1DriveTest = false;
	int32 Step1VehIdx = 0;
	int32 Step1OnlyVehIdx = -1;
	int32 Step1Phase = 0;
	float Step1PhaseTimer = 0.0f;
	float Step1PrevYaw = 0.0f;
	float Step1AccumYaw = 0.0f;
	float Step1MinUpZ = 1.0f;
	FVector Step1StartPos = FVector::ZeroVector;
	FVector Step1StartFwd = FVector::ForwardVector;
	float Step1FwdDistM = 0.0f, Step1FwdSpeed = 0.0f;
	float Step1RightYaw = 0.0f, Step1LeftYaw = 0.0f, Step1CircleYaw = 0.0f;
	float Step1BrakeSec = 0.0f, Step1BrakeSpeed = 0.0f;
	float Step1RevDispM = 0.0f, Step1RevSpeed = 0.0f, Step1RevTurnYaw = 0.0f;
	float Step1HoldDriftM = 0.0f, Step1HoldSpeed = 0.0f;
	bool Step1PoliceCleared = true;
	int32 Step1EnterExitOk = 0;
	int32 Step1CfgCount = 0;
	bool Step1AllPassed = true;
	bool Step1ShotPending = false;
	FString Step1PendingShotPath;
	UPROPERTY(Transient) TObjectPtr<AActor> Step1PadActor;
	UPROPERTY(Transient) TObjectPtr<AHGVehicleBase> Step1ActiveVeh;
	TArray<FString> Step1JsonLines;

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
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_SwitchHero; // v2.0 [Tab] Rishi <-> Kishu
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_ReplayCall; // v1.1 [T]
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_WorldMap;   // v1.2 [M]
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MapZoomIn;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MapZoomOut;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MapClick;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_MapFastTravel;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Dlg1;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Dlg2;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Dlg3;
	UPROPERTY(Transient) TObjectPtr<UInputAction> IA_Dlg4;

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
