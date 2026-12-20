// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPlayerController.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGCityLoader.h"
#include "HGEnvironmentSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "HGGameInstance.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPedestrianNPC.h"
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
	ApplyCameraPitchLimits(false, false); // v1.1: safe on-foot pitch range from the very first frame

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

	if (FParse::Param(FCommandLine::Get(), TEXT("VoxelVisualTest")))
	{
		bRunVoxelVisualTest = true;
		VoxelTestStepIndex = 0;
		StartFreeRoamSimulator();
		FTimerHandle ShotTimer;
		GetWorldTimerManager().SetTimer(ShotTimer, this, &AHGPlayerController::AdvanceVoxelVisualTestStep, 4.0f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("VisualTestScreenshot")))
	{
		PendingScreenshotFilename = TEXT("shipping_visual_test.png");
		StartFreeRoamSimulator();
		SetControlRotation(FRotator(-8.0f, 21.3f, 0.0f));
		FTimerHandle ShotTimer;
		GetWorldTimerManager().SetTimer(ShotTimer, this, &AHGPlayerController::TriggerVisualTestScreenshot, 10.0f, false);
	}
	else
	{
		ShowSplashScreen();
	}
}

void AHGPlayerController::AdvanceVoxelVisualTestStep()
{
	UWorld* World = GetWorld();
	AHGCityLoader* Loader = World ? Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(World, AHGCityLoader::StaticClass())) : nullptr;
	UHGEnvironmentSubsystem* Env = World ? World->GetSubsystem<UHGEnvironmentSubsystem>() : nullptr;
	APawn* P = GetPawn();

	// Stage 0: Street level at Jhanda Chowk (09:45 Morning, close starter vehicles + NPCs + Rana Verma)
	// Stage 1: Night Visibility Check at Jhanda Chowk (23:30 Midnight, moonlight + EV100 night exposure + streetlamps + glowing windows)
	// Stage 2: Bara Bazar Market Street (11:30 Morning)
	// Stage 3: Hazaribagh Jheel Promenade at Sunset (17:39)
	// Stage 4: High Aerial View of entire 5,500-building city (13:00 Bright sun)
	FVector TargetLoc(-35973.0f, 16832.0f, 95.0f);
	FRotator CamRot(-6.0f, 21.3f, 0.0f);
	float TestHour = 9.75f;
	float SettleDelay = 2.0f;

	if (VoxelTestStepIndex == 0)
	{
		PendingScreenshotFilename = TEXT("voxel_jhanda_chowk.png");
		if (P) TargetLoc = P->GetActorLocation();
		CamRot = FRotator(-6.0f, 21.3f, 0.0f);
		TestHour = 9.75f;
		SettleDelay = 4.0f;
	}
	else if (VoxelTestStepIndex == 1)
	{
		PendingScreenshotFilename = TEXT("voxel_jhanda_night.png");
		if (P) TargetLoc = P->GetActorLocation();
		CamRot = FRotator(-6.0f, 21.3f, 0.0f);
		TestHour = 23.5f; // 23:30 Deep night check
		SettleDelay = 2.2f;
	}
	else if (VoxelTestStepIndex == 2)
	{
		PendingScreenshotFilename = TEXT("voxel_bara_bazar.png");
		TargetLoc = FVector(-59400.0f, 5538.0f, 95.0f);
		CamRot = FRotator(-6.0f, 0.0f, 0.0f);
		TestHour = 11.50f;
	}
	else if (VoxelTestStepIndex == 3)
	{
		PendingScreenshotFilename = TEXT("voxel_jheel_sunset.png");
		TargetLoc = FVector(-8400.0f, -173600.0f, 95.0f);
		CamRot = FRotator(-6.0f, 8.0f, 0.0f);
		TestHour = 17.65f;
	}
	else if (VoxelTestStepIndex == 4)
	{
		PendingScreenshotFilename = TEXT("voxel_district_sindur.png");
		// District check north toward Sindur / VBU highway, forest belt & river crossing
		TargetLoc = FVector(194000.0f, -385000.0f, 3800.0f);
		CamRot = FRotator(-24.0f, 115.0f, 0.0f);
		TestHour = 10.5f;
	}
	else
	{
		PendingScreenshotFilename = TEXT("voxel_aerial_city.png");
		TargetLoc = FVector(-68000.0f, 5000.0f, 34000.0f);
		CamRot = FRotator(-40.0f, 8.0f, 0.0f);
		TestHour = 13.0f;
	}

	if (Env)
	{
		Env->SetTimePaused(true);
		Env->SetWeather(EHGWeatherType::Clear);
		Env->SetTimeOfDay(TestHour);
	}

	if (P)
	{
		if (VoxelTestStepIndex >= 4)
		{
			P->SetActorHiddenInGame(true);
			if (AHGPlayerCharacter* PCChar = Cast<AHGPlayerCharacter>(P))
			{
				if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(PCChar->GetRootComponent()))
				{
					RootPrim->SetEnableGravity(false);
				}
				PCChar->SetActorEnableCollision(false);
			}
		}
		else
		{
			P->SetActorHiddenInGame(false);
		}
		P->SetActorLocationAndRotation(TargetLoc, FRotator(0.0f, CamRot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	SetControlRotation(CamRot);

	if (Loader)
	{
		Loader->ForceStreamAroundLocation(TargetLoc);
	}

	FTimerHandle CaptureTimer;
	GetWorldTimerManager().SetTimer(CaptureTimer, this, &AHGPlayerController::CaptureNextVoxelShot, SettleDelay, false);
}

void AHGPlayerController::CaptureNextVoxelShot()
{
	UWorld* World = GetWorld();
	AHGCityLoader* Loader = World ? Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(World, AHGCityLoader::StaticClass())) : nullptr;

	static int32 BestMovingAi = 0;
	static int32 WorstNonUpright = 0;
	static int32 LastTotalVeh = 0;
	static TArray<FString> WorstBadVehNotes;

	if ((VoxelTestStepIndex == 0 || VoxelTestStepIndex == 1) && World)
	{
		int32 TotalVeh = 0, NonUprightVeh = 0, MovingAiVeh = 0;
		TArray<FString> BadVehNotes;
		TArray<AActor*> Vehs;
		UGameplayStatics::GetAllActorsOfClass(World, AHGVehicleBase::StaticClass(), Vehs);
		for (AActor* A : Vehs)
		{
			TotalVeh++;
			const float UpZ = A->GetActorUpVector().Z;
			const float ZLoc = A->GetActorLocation().Z;
			if (UpZ < 0.85f || ZLoc < -20.0f || ZLoc > 65.0f)
			{
				NonUprightVeh++;
				const FRotator VR = A->GetActorRotation();
				const AHGVehicleBase* VPtr = Cast<AHGVehicleBase>(A);
				BadVehNotes.Add(FString::Printf(TEXT("\"%s(UpZ=%.2f,Z=%.1f,R=%.1f,P=%.1f)\""),
					VPtr ? *VPtr->GetVehicleDisplayName() : TEXT("Veh"), UpZ, ZLoc, VR.Roll, VR.Pitch));
			}
			if (AHGVehicleBase* V = Cast<AHGVehicleBase>(A))
			{
				const float FwdKmh = V->GetSpeedKmh();
				const float VelKmh = V->GetVelocity().Size2D() * 0.036f;
				if (V->bIsTrafficAI && FMath::Max(FwdKmh, VelKmh) > 2.0f)
				{
					MovingAiVeh++;
				}
			}
		}
		if (VoxelTestStepIndex == 0)
		{
			BestMovingAi = MovingAiVeh;
			WorstNonUpright = NonUprightVeh;
			LastTotalVeh = TotalVeh;
			WorstBadVehNotes = BadVehNotes;
		}
		else
		{
			BestMovingAi = FMath::Max(BestMovingAi, MovingAiVeh);
			if (NonUprightVeh > WorstNonUpright)
			{
				WorstNonUpright = NonUprightVeh;
				WorstBadVehNotes = BadVehNotes;
			}
			LastTotalVeh = FMath::Max(LastTotalVeh, TotalVeh);

			int32 MaleNpcs = 0, FemaleNpcs = 0;
			TArray<AActor*> Npcs;
			UGameplayStatics::GetAllActorsOfClass(World, AHGPedestrianNPC::StaticClass(), Npcs);
			for (AActor* A : Npcs)
			{
				if (AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A))
				{
					if (Ped->IsFemaleCharacter()) FemaleNpcs++;
					else MaleNpcs++;
				}
			}
			const bool bBlockyPlayer = CachedPlayerChar.IsValid() && CachedPlayerChar->IsUsingBlockyHumanoidRig();
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"player_blocky_humanoid\": %s,"), bBlockyPlayer ? TEXT("true") : TEXT("false")));
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"total_vehicles\": %d,"), LastTotalVeh));
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"moving_ai_vehicles\": %d,"), BestMovingAi));
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"non_upright_vehicles\": %d,"), WorstNonUpright));
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"non_upright_details\": [%s],"), *FString::Join(WorstBadVehNotes, TEXT(", "))));
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"total_npcs\": %d,"), Npcs.Num()));
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"male_npcs\": %d,"), MaleNpcs));
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"female_npcs\": %d,"), FemaleNpcs));
		}
	}
	if (VoxelTestStepIndex == 5 && Loader)
	{
		VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"total_city_buildings\": %d,"), Loader->GetTotalBuildingCount()));
		VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"detailed_buildings_loaded\": %d"), Loader->GetActiveLoadedBuildingCount()));
	}

	TriggerVisualTestScreenshot();
}

void AHGPlayerController::TriggerVisualTestScreenshot()
{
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
	const FString OutPath = FPaths::Combine(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots"), PendingScreenshotFilename);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutPath), true);
	FFileHelper::SaveArrayToFile(PngBytes, *OutPath);

	if (bRunVoxelVisualTest && VoxelTestStepIndex < 5)
	{
		VoxelTestStepIndex++;
		FTimerHandle NextTimer;
		GetWorldTimerManager().SetTimer(NextTimer, this, &AHGPlayerController::AdvanceVoxelVisualTestStep, 0.4f, false);
		return;
	}

	if (bRunVoxelVisualTest)
	{
		const FString JsonReport = FString::Printf(TEXT("{\n%s\n}\n"), *FString::Join(VoxelTestTelemetryLines, TEXT("\n")));
		FFileHelper::SaveStringToFile(JsonReport, TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots/voxel_test_report.json"));
	}

	FTimerHandle ExitTimer;
	GetWorldTimerManager().SetTimer(ExitTimer, this, &AHGPlayerController::FinishVisualTest, 0.5f, false);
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
	IA_CameraView = MakeAction(EInputActionValueType::Boolean);
	IA_ReplayCall = MakeAction(EInputActionValueType::Boolean);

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
		IMC_OnFoot->MapKey(IA_SwapWeapon, EKeys::G); // v1.1: alternate holster key (Q or G)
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
	IMC_Global->MapKey(IA_CameraView, EKeys::V); // v1.1: FPP / TPP toggle works on foot AND in vehicles
	IMC_Global->MapKey(IA_ReplayCall, EKeys::T); // v1.1: replay last phone call / briefing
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
		EIC->BindAction(IA_CameraView, ETriggerEvent::Started, this, &AHGPlayerController::OnToggleCameraView);
		EIC->BindAction(IA_ReplayCall, ETriggerEvent::Started, this, &AHGPlayerController::OnReplayCall);
	}
}

void AHGPlayerController::PossessVehicle(AHGVehicleBase* Vehicle)
{
	if (!Vehicle) return;
	CachedVehicle = Vehicle;
	CurrentVehicleSteer = 0.0f;
	bVehicleHandbrakeHeld = false;
	Possess(Vehicle);

	// v1.1.1 FIX ("W se gaadi aage nahi jaati, apni jagah gol ghoomti hai"): parked / AI / just-recovered
	// cars carry handbrake = ON and brake = 1 (see ResetPhysicsUprightZeroVelocity, ExitVehicle, traffic
	// stops). Release everything the moment the player takes the wheel.
	Vehicle->SetDriveInputs(0.0f, 0.0f, 0.0f, false);

	// v1.1 FIX: start every drive with the camera BEHIND and slightly ABOVE the car (never inheriting
	// whatever on-foot pitch the player had), in the remembered FPP/TPP mode, with safe pitch limits.
	Vehicle->SetFirstPersonView(bPreferVehicleFPP);
	Vehicle->SnapChaseCameraBehind(this);
	ApplyCameraPitchLimits(true, bPreferVehicleFPP);

	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Sub->RemoveMappingContext(IMC_OnFoot);
		Sub->AddMappingContext(IMC_Vehicle, 1);
	}
	ShowToastBanner(FString::Printf(TEXT("Entered %s — [V] FPP/TPP | [R] Radio | [H] Horn | [F] Exit"), *Vehicle->GetVehicleDisplayName()));
}

void AHGPlayerController::PossessPlayerCharacter(AHGPlayerCharacter* PlayerChar)
{
	if (!PlayerChar) return;
	CachedVehicle.Reset();
	CachedPlayerChar = PlayerChar;
	Possess(PlayerChar);
	PlayerChar->SetFirstPersonView(bPreferFootFPP);
	ApplyCameraPitchLimits(false, bPreferFootFPP);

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
	ToastExpireWorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() + 5.0f : 5.0f;
}

FString AHGPlayerController::GetActiveToastBanner() const
{
	if (ToastExpireWorldTime > 0.0f && GetWorld() && GetWorld()->GetTimeSeconds() <= ToastExpireWorldTime)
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
		float Sens = 1.0f;
		if (const UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
		{
			Sens = GI->UserSettings.MouseSensitivity;
		}
		if (CachedVehicle->IsFirstPersonView())
		{
			// FPP: look around inside the cabin (offset from the car's heading)
			CachedVehicle->AddCockpitLook(Axis.X * Sens, -Axis.Y * Sens);
		}
		else
		{
			// TPP: orbit the chase camera; pitch is clamped by ApplyCameraPitchLimits()
			CachedVehicle->NotifyPlayerLookInput();
			AddYawInput(Axis.X * Sens);
			AddPitchInput(Axis.Y * Sens);
		}
	}
	else if (CachedPlayerChar.IsValid())
	{
		CachedPlayerChar->LookInput(Axis);
	}
}

void AHGPlayerController::ApplyCameraPitchLimits(bool bInVehicle, bool bFirstPerson)
{
	if (!PlayerCameraManager) return;
	if (bInVehicle && !bFirstPerson)
	{
		// Chase cam: -50 (look down) .. +8 (barely above horizon). The camera can't drop below the car.
		PlayerCameraManager->ViewPitchMin = -50.0f;
		PlayerCameraManager->ViewPitchMax = 8.0f;
	}
	else if (bFirstPerson)
	{
		PlayerCameraManager->ViewPitchMin = -80.0f;
		PlayerCameraManager->ViewPitchMax = 80.0f;
	}
	else
	{
		// On-foot over-shoulder: allow looking up at buildings, but not flipping under the ground.
		PlayerCameraManager->ViewPitchMin = -70.0f;
		PlayerCameraManager->ViewPitchMax = 45.0f;
	}
}

void AHGPlayerController::OnReplayCall()
{
	if (!bIsInGameplay || bIsPaused) return;
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		Story->ReplayLastCall();
	}
}

void AHGPlayerController::OnToggleCameraView()
{
	if (!bIsInGameplay || bIsPaused) return;
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		bPreferVehicleFPP = !bPreferVehicleFPP;
		CachedVehicle->SetFirstPersonView(bPreferVehicleFPP);
		if (!bPreferVehicleFPP) CachedVehicle->SnapChaseCameraBehind(this);
		ApplyCameraPitchLimits(true, bPreferVehicleFPP);
		ShowToastBanner(bPreferVehicleFPP ? TEXT("Camera: FPP (driver seat)") : TEXT("Camera: TPP (chase)"));
	}
	else if (CachedPlayerChar.IsValid() && GetPawn() == CachedPlayerChar.Get())
	{
		bPreferFootFPP = !bPreferFootFPP;
		CachedPlayerChar->SetFirstPersonView(bPreferFootFPP);
		ApplyCameraPitchLimits(false, bPreferFootFPP);
		ShowToastBanner(bPreferFootFPP ? TEXT("Camera: FPP") : TEXT("Camera: TPP"));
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
		ShowToastBanner(CachedPlayerChar->IsWeaponDrawn()
			? TEXT("Bijli EMP Pistol nikali — careful, gunshots alert witnesses. [Q] chhupao")
			: TEXT("Gun holstered (chhupa di). Ab haath se ladoge. [Q] nikalo"));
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
		// v1.1 FIX: pass the CURRENT steering value. The old code passed 0 here, so every frame W was held
		// the steering got reset to straight -> car twitched / refused to turn while accelerating.
		if (UChaosVehicleMovementComponent* M = CachedVehicle->GetVehicleMovementComponent())
		{
			M->SetThrottleInput(FMath::Clamp(FinalThrottle, -1.0f, 1.0f));
			M->SetBrakeInput(FMath::Clamp(FinalBrake, 0.0f, 1.0f));
			M->SetSteeringInput(CurrentVehicleSteer);
			// v1.1.1 FIX: handbrake follows ONLY the Space key. Without this line a car that was parked with
			// the handbrake on never released it -> rear wheels locked, W did nothing, car pivoted in place.
			M->SetHandbrakeInput(bVehicleHandbrakeHeld);
			if (FMath::Abs(FinalThrottle) > 0.02f) M->SetSleeping(false);
		}
	}
}

void AHGPlayerController::OnVehicleSteer(const FInputActionValue& Val)
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		CurrentVehicleSteer = FMath::Clamp(Val.Get<float>(), -1.0f, 1.0f);
		if (UChaosVehicleMovementComponent* M = CachedVehicle->GetVehicleMovementComponent())
		{
			M->SetSteeringInput(CurrentVehicleSteer);
		}
	}
}

void AHGPlayerController::OnVehicleHandbrakePressed()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		bVehicleHandbrakeHeld = true;
		if (UChaosVehicleMovementComponent* M = CachedVehicle->GetVehicleMovementComponent()) M->SetHandbrakeInput(true);
	}
}

void AHGPlayerController::OnVehicleHandbrakeReleased()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		bVehicleHandbrakeHeld = false;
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
