// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPlayerController.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "HGGameInstance.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPlayerCharacter.h"
#include "HGRadioSubsystem.h"
#include "HGStorySubsystem.h"
#include "HGUISystem.h"
#include "HGVehicleBase.h"
#include "ChaosVehicleMovementComponent.h"
#include "HGWantedDirectorSubsystem.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameViewportClient.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

AHGPlayerController::AHGPlayerController()
{
}

void AHGPlayerController::BeginPlay()
{
	Super::BeginPlay();

	CachedPlayerChar = Cast<AHGPlayerCharacter>(GetPawn());

	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		if (UHGOllamaDialogueSubsystem* Ollama = GI->GetSubsystem<UHGOllamaDialogueSubsystem>())
		{
			Ollama->OnNPCDialogueReply.AddDynamic(this, &AHGPlayerController::HandleOllamaReply);
		}
	}

	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Sub->AddMappingContext(IMC_Global, 10);
		Sub->AddMappingContext(IMC_OnFoot, 0);
	}

	// Create HUD overlay widget (holds bottom-right KP Orbit Watermark)
	OverlayWidget = CreateWidget<UHGInGameOverlayWidget>(this, UHGInGameOverlayWidget::StaticClass());
	if (OverlayWidget)
	{
		OverlayWidget->AddToViewport(5);
		OverlayWidget->SetVisibility(ESlateVisibility::Collapsed);
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("VisualTestScreenshot")))
	{
		StartFreeRoamSimulator();
		SetControlRotation(FRotator(-8.0f, 32.0f, 0.0f));
		FTimerHandle ShotTimer;
		GetWorldTimerManager().SetTimer(ShotTimer, this, &AHGPlayerController::TriggerVisualTestScreenshot, 10.0f, false);
	}
	else
	{
		ShowSplashScreen();
	}
}

void AHGPlayerController::TriggerVisualTestScreenshot()
{
	const FVector PawnLoc = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
	const FVector CamLoc = PlayerCameraManager ? PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const FRotator CamRot = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;
	UE_LOG(LogHG, Log, TEXT("VisualTest at t=10s: Pawn=%s Loc=%s CamLoc=%s CamRot=%s"),
		*GetNameSafe(GetPawn()), *PawnLoc.ToString(), *CamLoc.ToString(), *CamRot.ToString());

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnVisualScreenshotCaptured);
		FScreenshotRequest::RequestScreenshot(TEXT("visual_test_frame"), true, false);
	}
}

void AHGPlayerController::OnVisualScreenshotCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap)
{
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
	}
	TArray64<uint8> PngBytes;
	FImageUtils::PNGCompressImageArray(Width, Height, Bitmap, PngBytes);
	const FString OutPath = FPaths::Combine(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots"), TEXT("shipping_visual_test.png"));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutPath), true);
	FFileHelper::SaveArrayToFile(PngBytes, *OutPath);

	FTimerHandle ExitTimer;
	GetWorldTimerManager().SetTimer(ExitTimer, this, &AHGPlayerController::FinishVisualTest, 0.6f, false);
}

void AHGPlayerController::FinishVisualTest()
{
	FPlatformMisc::RequestExit(false);
}

void AHGPlayerController::BuildRuntimeEnhancedInput()
{
	if (IMC_Global) return;

	IMC_Global = NewObject<UInputMappingContext>(this);
	IMC_OnFoot = NewObject<UInputMappingContext>(this);
	IMC_Vehicle = NewObject<UInputMappingContext>(this);

	auto MakeAction = [this](EInputActionValueType Type)
	{
		UInputAction* Act = NewObject<UInputAction>(this);
		Act->ValueType = Type;
		return Act;
	};

	IA_Move = MakeAction(EInputActionValueType::Axis2D);
	IA_Look = MakeAction(EInputActionValueType::Axis2D);
	IA_Jump = MakeAction(EInputActionValueType::Boolean);
	IA_Sprint = MakeAction(EInputActionValueType::Boolean);
	IA_Attack = MakeAction(EInputActionValueType::Boolean);
	IA_SwapWeapon = MakeAction(EInputActionValueType::Boolean);
	IA_Interact = MakeAction(EInputActionValueType::Boolean);
	IA_VehicleToggle = MakeAction(EInputActionValueType::Boolean);
	IA_VehThrottle = MakeAction(EInputActionValueType::Axis1D);
	IA_VehSteer = MakeAction(EInputActionValueType::Axis1D);
	IA_VehHandbrake = MakeAction(EInputActionValueType::Boolean);
	IA_Horn = MakeAction(EInputActionValueType::Boolean);
	IA_Radio = MakeAction(EInputActionValueType::Boolean);
	IA_FreeRoamJob = MakeAction(EInputActionValueType::Boolean);
	IA_QuickSave = MakeAction(EInputActionValueType::Boolean);
	IA_Pause = MakeAction(EInputActionValueType::Boolean);
	IA_DemoPanel = MakeAction(EInputActionValueType::Boolean);

	// On-Foot WASD (Swizzle Y for Forward/Backward, Negate for Back/Left)
	{
		FEnhancedActionKeyMapping& W = IMC_OnFoot->MapKey(IA_Move, EKeys::W);
		W.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));

		FEnhancedActionKeyMapping& S = IMC_OnFoot->MapKey(IA_Move, EKeys::S);
		S.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		S.Modifiers.Add(NewObject<UInputModifierNegate>(this));

		IMC_OnFoot->MapKey(IA_Move, EKeys::D);
		FEnhancedActionKeyMapping& A = IMC_OnFoot->MapKey(IA_Move, EKeys::A);
		A.Modifiers.Add(NewObject<UInputModifierNegate>(this));

		FEnhancedActionKeyMapping& MouseLook = IMC_OnFoot->MapKey(IA_Look, EKeys::Mouse2D);
		UInputModifierNegate* InvY = NewObject<UInputModifierNegate>(this);
		InvY->bX = false;
		InvY->bY = true;
		InvY->bZ = false;
		MouseLook.Modifiers.Add(InvY);

		IMC_OnFoot->MapKey(IA_Jump, EKeys::SpaceBar);
		IMC_OnFoot->MapKey(IA_Sprint, EKeys::LeftShift);
		IMC_OnFoot->MapKey(IA_Attack, EKeys::LeftMouseButton);
		IMC_OnFoot->MapKey(IA_SwapWeapon, EKeys::Q);
		IMC_OnFoot->MapKey(IA_Interact, EKeys::E);
		IMC_OnFoot->MapKey(IA_VehicleToggle, EKeys::F);
	}

	// Vehicle Drive Mappings
	{
		IMC_Vehicle->MapKey(IA_VehThrottle, EKeys::W);
		FEnhancedActionKeyMapping& Rev = IMC_Vehicle->MapKey(IA_VehThrottle, EKeys::S);
		Rev.Modifiers.Add(NewObject<UInputModifierNegate>(this));

		IMC_Vehicle->MapKey(IA_VehSteer, EKeys::D);
		FEnhancedActionKeyMapping& Left = IMC_Vehicle->MapKey(IA_VehSteer, EKeys::A);
		Left.Modifiers.Add(NewObject<UInputModifierNegate>(this));

		FEnhancedActionKeyMapping& MouseLook = IMC_Vehicle->MapKey(IA_Look, EKeys::Mouse2D);
		UInputModifierNegate* InvY = NewObject<UInputModifierNegate>(this);
		InvY->bX = false; InvY->bY = true; InvY->bZ = false;
		MouseLook.Modifiers.Add(InvY);

		IMC_Vehicle->MapKey(IA_VehHandbrake, EKeys::SpaceBar);
		IMC_Vehicle->MapKey(IA_Horn, EKeys::H);
		IMC_Vehicle->MapKey(IA_Radio, EKeys::R);
		IMC_Vehicle->MapKey(IA_VehicleToggle, EKeys::F);
	}

	// Global Shortcuts
	IMC_Global->MapKey(IA_FreeRoamJob, EKeys::J);
	IMC_Global->MapKey(IA_QuickSave, EKeys::F5);
	IMC_Global->MapKey(IA_Pause, EKeys::Escape);
	IMC_Global->MapKey(IA_DemoPanel, EKeys::F8);
}

void AHGPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildRuntimeEnhancedInput();

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EIC->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AHGPlayerController::OnMove);
		EIC->BindAction(IA_Look, ETriggerEvent::Triggered, this, &AHGPlayerController::OnLook);
		EIC->BindAction(IA_Jump, ETriggerEvent::Started, this, &AHGPlayerController::OnJumpPressed);
		EIC->BindAction(IA_Jump, ETriggerEvent::Completed, this, &AHGPlayerController::OnJumpReleased);
		EIC->BindAction(IA_Sprint, ETriggerEvent::Started, this, &AHGPlayerController::OnSprintPressed);
		EIC->BindAction(IA_Sprint, ETriggerEvent::Completed, this, &AHGPlayerController::OnSprintReleased);
		EIC->BindAction(IA_Attack, ETriggerEvent::Started, this, &AHGPlayerController::OnPrimaryAttack);
		EIC->BindAction(IA_SwapWeapon, ETriggerEvent::Started, this, &AHGPlayerController::OnSwapWeapon);
		EIC->BindAction(IA_Interact, ETriggerEvent::Started, this, &AHGPlayerController::OnInteract);
		EIC->BindAction(IA_VehicleToggle, ETriggerEvent::Started, this, &AHGPlayerController::OnEnterExitVehicle);

		EIC->BindAction(IA_VehThrottle, ETriggerEvent::Triggered, this, &AHGPlayerController::OnVehicleThrottle);
		EIC->BindAction(IA_VehThrottle, ETriggerEvent::Completed, this, &AHGPlayerController::OnVehicleThrottle);
		EIC->BindAction(IA_VehSteer, ETriggerEvent::Triggered, this, &AHGPlayerController::OnVehicleSteer);
		EIC->BindAction(IA_VehSteer, ETriggerEvent::Completed, this, &AHGPlayerController::OnVehicleSteer);
		EIC->BindAction(IA_VehHandbrake, ETriggerEvent::Started, this, &AHGPlayerController::OnVehicleHandbrakePressed);
		EIC->BindAction(IA_VehHandbrake, ETriggerEvent::Completed, this, &AHGPlayerController::OnVehicleHandbrakeReleased);
		EIC->BindAction(IA_Horn, ETriggerEvent::Started, this, &AHGPlayerController::OnHornPressed);
		EIC->BindAction(IA_Radio, ETriggerEvent::Started, this, &AHGPlayerController::OnRadioCycle);

		EIC->BindAction(IA_FreeRoamJob, ETriggerEvent::Started, this, &AHGPlayerController::OnFreeRoamJobCycle);
		EIC->BindAction(IA_QuickSave, ETriggerEvent::Started, this, &AHGPlayerController::OnQuickSave);
		EIC->BindAction(IA_Pause, ETriggerEvent::Started, this, &AHGPlayerController::OnPausePressed);
		EIC->BindAction(IA_DemoPanel, ETriggerEvent::Started, this, &AHGPlayerController::OnDemoPanelToggle);
	}
}

void AHGPlayerController::PossessVehicle(AHGVehicleBase* Vehicle)
{
	if (!Vehicle) return;
	CachedVehicle = Vehicle;
	Possess(Vehicle);

	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Sub->RemoveMappingContext(IMC_OnFoot);
		Sub->AddMappingContext(IMC_Vehicle, 1);
	}
	ShowToastBanner(FString::Printf(TEXT("Entered %s — [R] Radio | [H] Horn | [F] Exit"), *Vehicle->GetVehicleDisplayName()));
}

void AHGPlayerController::PossessPlayerCharacter(AHGPlayerCharacter* PlayerChar)
{
	if (!PlayerChar) return;
	CachedVehicle.Reset();
	CachedPlayerChar = PlayerChar;
	Possess(PlayerChar);

	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Sub->RemoveMappingContext(IMC_Vehicle);
		Sub->AddMappingContext(IMC_OnFoot, 0);
	}
}

void AHGPlayerController::HideAllMenus()
{
	auto HideW = [](UUserWidget* W) { if (W) W->SetVisibility(ESlateVisibility::Collapsed); };
	HideW(SplashWidget);
	HideW(MainMenuWidget);
	HideW(PauseWidget);
	HideW(SettingsWidget);
	HideW(MissionSelectWidget);
	HideW(CreditsWidget);
	HideW(DemoPanelWidget);
}

void AHGPlayerController::ApplyMenuInputMode(bool bMenuOpen)
{
	SetShowMouseCursor(bMenuOpen);
	if (bMenuOpen)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}
	else
	{
		FInputModeGameOnly Mode;
		SetInputMode(Mode);
	}
}

void AHGPlayerController::ShowSplashScreen()
{
	bIsInGameplay = false;
	HideAllMenus();
	if (OverlayWidget) OverlayWidget->SetVisibility(ESlateVisibility::Collapsed);

	if (!SplashWidget)
	{
		SplashWidget = CreateWidget<UHGSplashWidget>(this, UHGSplashWidget::StaticClass());
		if (SplashWidget) SplashWidget->AddToViewport(20);
	}
	if (SplashWidget) SplashWidget->SetVisibility(ESlateVisibility::Visible);
	ApplyMenuInputMode(true);

	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, this, &AHGPlayerController::ShowMainMenu, 2.2f, false);
}

void AHGPlayerController::ShowMainMenu()
{
	bIsInGameplay = false;
	bIsPaused = false;
	SetPause(false);
	HideAllMenus();
	if (OverlayWidget) OverlayWidget->SetVisibility(ESlateVisibility::Collapsed);

	if (!MainMenuWidget)
	{
		MainMenuWidget = CreateWidget<UHGMainMenuWidget>(this, UHGMainMenuWidget::StaticClass());
		if (MainMenuWidget) MainMenuWidget->AddToViewport(20);
	}
	if (MainMenuWidget)
	{
		MainMenuWidget->RefreshMenuState();
		MainMenuWidget->SetVisibility(ESlateVisibility::Visible);
	}
	ApplyMenuInputMode(true);
}

void AHGPlayerController::StartFreeRoamSimulator()
{
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		GI->CurrentPlayMode = EHGPlayMode::FreeRoam;
		GI->bHasStartedGame = true;
	}
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		Story->StopActiveMission();
	}

	bIsInGameplay = true;
	bIsPaused = false;
	SetPause(false);
	HideAllMenus();
	if (OverlayWidget) OverlayWidget->SetVisibility(ESlateVisibility::Visible);
	ApplyMenuInputMode(false);
	ShowToastBanner(TEXT("Simulator Free Roam — Press [J] for Auto-Taxi/Delivery/Race | [F8] Demo Panel"));
}

void AHGPlayerController::StartStoryMode(int32 MissionIndex)
{
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		GI->CurrentPlayMode = EHGPlayMode::Story;
		GI->bHasStartedGame = true;
	}
	if (UHGFreeRoamActivitySubsystem* Act = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>())
	{
		Act->CancelActiveActivity();
	}
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		Story->StartMissionByIndex(MissionIndex, 0);
	}

	bIsInGameplay = true;
	bIsPaused = false;
	SetPause(false);
	HideAllMenus();
	if (OverlayWidget) OverlayWidget->SetVisibility(ESlateVisibility::Visible);
	ApplyMenuInputMode(false);
}

void AHGPlayerController::TogglePauseMenu()
{
	if (!bIsInGameplay) return;

	bIsPaused = !bIsPaused;
	SetPause(bIsPaused);
	HideAllMenus();

	if (bIsPaused)
	{
		if (!PauseWidget)
		{
			PauseWidget = CreateWidget<UHGPauseWidget>(this, UHGPauseWidget::StaticClass());
			if (PauseWidget) PauseWidget->AddToViewport(25);
		}
		if (PauseWidget) PauseWidget->SetVisibility(ESlateVisibility::Visible);
		ApplyMenuInputMode(true);
	}
	else
	{
		ApplyMenuInputMode(bDemoPanelOpen);
	}
}

void AHGPlayerController::ToggleDemoPanel()
{
	if (!bIsInGameplay || bIsPaused) return;

	bDemoPanelOpen = !bDemoPanelOpen;
	if (!DemoPanelWidget)
	{
		DemoPanelWidget = CreateWidget<UHGDemoPanelWidget>(this, UHGDemoPanelWidget::StaticClass());
		if (DemoPanelWidget) DemoPanelWidget->AddToViewport(22);
	}
	if (DemoPanelWidget)
	{
		DemoPanelWidget->RefreshDemoState();
		DemoPanelWidget->SetVisibility(bDemoPanelOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	ApplyMenuInputMode(bDemoPanelOpen);
}

void AHGPlayerController::OpenSettingsMenu(bool bFromPause)
{
	bSettingsOpenedFromPause = bFromPause;
	HideAllMenus();
	if (!SettingsWidget)
	{
		SettingsWidget = CreateWidget<UHGSettingsWidget>(this, UHGSettingsWidget::StaticClass());
		if (SettingsWidget) SettingsWidget->AddToViewport(26);
	}
	if (SettingsWidget)
	{
		SettingsWidget->LoadFromGameInstance(bFromPause);
		SettingsWidget->SetVisibility(ESlateVisibility::Visible);
	}
	ApplyMenuInputMode(true);
}

void AHGPlayerController::OpenMissionSelectMenu()
{
	HideAllMenus();
	if (!MissionSelectWidget)
	{
		MissionSelectWidget = CreateWidget<UHGMissionSelectWidget>(this, UHGMissionSelectWidget::StaticClass());
		if (MissionSelectWidget) MissionSelectWidget->AddToViewport(24);
	}
	if (MissionSelectWidget)
	{
		MissionSelectWidget->PopulateMissions();
		MissionSelectWidget->SetVisibility(ESlateVisibility::Visible);
	}
	ApplyMenuInputMode(true);
}

void AHGPlayerController::OpenCreditsMenu()
{
	HideAllMenus();
	if (!CreditsWidget)
	{
		CreditsWidget = CreateWidget<UHGCreditsWidget>(this, UHGCreditsWidget::StaticClass());
		if (CreditsWidget) CreditsWidget->AddToViewport(24);
	}
	if (CreditsWidget) CreditsWidget->SetVisibility(ESlateVisibility::Visible);
	ApplyMenuInputMode(true);
}

void AHGPlayerController::ShowToastBanner(const FString& Message)
{
	ToastMessage = Message;
	ToastExpireWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() + 4.5f : 4.5f;
}

FString AHGPlayerController::GetActiveToastBanner() const
{
	if (GetWorld() && GetWorld()->GetTimeSeconds() <= ToastExpireWorldTime)
	{
		return ToastMessage;
	}
	return FString();
}

void AHGPlayerController::HandleOllamaReply(const FString& NpcName, const FString& ReplyText, bool bUsedOllama)
{
	LastDialogueSpeaker = NpcName;
	LastDialogueLine = ReplyText;
	bLastDialogueOllama = bUsedOllama;
	DialogueExpireWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() + 7.5f : 7.5f;
}

void AHGPlayerController::OnMove(const FInputActionValue& Val)
{
	if (bIsInGameplay && CachedPlayerChar.IsValid())
	{
		CachedPlayerChar->MoveInput(Val.Get<FVector2D>());
	}
}

void AHGPlayerController::OnLook(const FInputActionValue& Val)
{
	if (!bIsInGameplay) return;
	const FVector2D Axis = Val.Get<FVector2D>();
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		AddYawInput(Axis.X);
		AddPitchInput(Axis.Y);
	}
	else if (CachedPlayerChar.IsValid())
	{
		CachedPlayerChar->LookInput(Axis);
	}
}

void AHGPlayerController::OnJumpPressed()
{
	if (bIsInGameplay && CachedPlayerChar.IsValid() && GetPawn() == CachedPlayerChar.Get())
	{
		CachedPlayerChar->Jump();
	}
}

void AHGPlayerController::OnJumpReleased()
{
	if (CachedPlayerChar.IsValid() && GetPawn() == CachedPlayerChar.Get())
	{
		CachedPlayerChar->StopJumping();
	}
}

void AHGPlayerController::OnSprintPressed()
{
	if (CachedPlayerChar.IsValid()) CachedPlayerChar->SetSprinting(true);
}

void AHGPlayerController::OnSprintReleased()
{
	if (CachedPlayerChar.IsValid()) CachedPlayerChar->SetSprinting(false);
}

void AHGPlayerController::OnPrimaryAttack()
{
	if (bIsInGameplay && !bDemoPanelOpen && CachedPlayerChar.IsValid() && GetPawn() == CachedPlayerChar.Get())
	{
		CachedPlayerChar->PerformPrimaryAttack();
	}
}

void AHGPlayerController::OnSwapWeapon()
{
	if (bIsInGameplay && CachedPlayerChar.IsValid() && GetPawn() == CachedPlayerChar.Get())
	{
		CachedPlayerChar->ToggleWeapon();
		ShowToastBanner(FString::Printf(TEXT("Weapon: %s"), *CachedPlayerChar->GetEquippedWeaponName()));
	}
}

void AHGPlayerController::OnInteract()
{
	if (bIsInGameplay && CachedPlayerChar.IsValid() && GetPawn() == CachedPlayerChar.Get())
	{
		CachedPlayerChar->TryInteractOrTalk();
	}
}

void AHGPlayerController::OnEnterExitVehicle()
{
	if (!bIsInGameplay) return;
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		CachedVehicle->ExitVehicle();
	}
	else if (CachedPlayerChar.IsValid())
	{
		CachedPlayerChar->TryEnterNearestVehicle();
	}
}

void AHGPlayerController::OnVehicleThrottle(const FInputActionValue& Val)
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		const float T = Val.Get<float>();
		const float Forward = (T >= 0.0f) ? T : 0.0f;
		const float Brake = (T < 0.0f) ? -T : 0.0f;
		// Reverse throttle when already stopped/slow
		const float FinalThrottle = (T < 0.0f && CachedVehicle->GetSpeedKmh() < 5.0f) ? T : Forward;
		const float FinalBrake = (T < 0.0f && CachedVehicle->GetSpeedKmh() >= 5.0f) ? Brake : 0.0f;
		CachedVehicle->SetDriveInputs(FinalThrottle, 0.0f, FinalBrake, false);
	}
}

void AHGPlayerController::OnVehicleSteer(const FInputActionValue& Val)
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		if (UChaosVehicleMovementComponent* M = CachedVehicle->GetVehicleMovementComponent())
		{
			M->SetSteeringInput(Val.Get<float>());
		}
	}
}

void AHGPlayerController::OnVehicleHandbrakePressed()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		if (UChaosVehicleMovementComponent* M = CachedVehicle->GetVehicleMovementComponent()) M->SetHandbrakeInput(true);
	}
}

void AHGPlayerController::OnVehicleHandbrakeReleased()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		if (UChaosVehicleMovementComponent* M = CachedVehicle->GetVehicleMovementComponent()) M->SetHandbrakeInput(false);
	}
}

void AHGPlayerController::OnHornPressed()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		CachedVehicle->SoundHorn();
	}
}

void AHGPlayerController::OnRadioCycle()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		if (UHGRadioSubsystem* Radio = GetGameInstance()->GetSubsystem<UHGRadioSubsystem>())
		{
			Radio->CycleStation(GetWorld());
			ShowToastBanner(FString::Printf(TEXT("Radio: %s — %s"), *Radio->GetCurrentStationTitle(), *Radio->GetCurrentTrackSubtitle()));
		}
	}
}

void AHGPlayerController::OnFreeRoamJobCycle()
{
	if (!bIsInGameplay) return;
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		if (Story->IsMissionActive())
		{
			ShowToastBanner(TEXT("Finish or exit Story Mission to start Free Roam jobs."));
			return;
		}
	}
	if (UHGFreeRoamActivitySubsystem* Act = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>())
	{
		NextFreeRoamActivityIdx = (NextFreeRoamActivityIdx + 1) % 3;
		if (NextFreeRoamActivityIdx == 0) Act->StartAutoTaxiJob();
		else if (NextFreeRoamActivityIdx == 1) Act->StartDeliveryJob();
		else Act->StartStreetRace();
		ShowToastBanner(Act->GetActivityPrompt());
	}
}

void AHGPlayerController::OnQuickSave()
{
	if (!bIsInGameplay) return;
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		const bool bOk = GI->SaveGameToSlotIndex(0);
		ShowToastBanner(bOk ? TEXT("Quick Saved to Slot 1!") : TEXT("Save failed."));
	}
}

void AHGPlayerController::OnPausePressed()
{
	TogglePauseMenu();
}

void AHGPlayerController::OnDemoPanelToggle()
{
	ToggleDemoPanel();
}
