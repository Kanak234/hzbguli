// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPlayerController.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGCityLoader.h"
#include "HGEnvironmentSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "HGGameInstance.h"
#include "HGPartySubsystem.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPedestrianNPC.h"
#include "HGPlayerCharacter.h"
#include "HGRadioSubsystem.h"
#include "HGReelDirector.h"
#include "HGStorySubsystem.h"
#include "HGRescueSubsystem.h"
#include "HGUISystem.h"
#include "HGVehicleBase.h"
#include "ChaosVehicleMovementComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "HGWantedDirectorSubsystem.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Blueprint/UserWidget.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"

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

	if (FParse::Param(FCommandLine::Get(), TEXT("Step1DriveTest")))
	{
		StartFreeRoamSimulator();
		FTimerHandle StartTimer;
		GetWorldTimerManager().SetTimer(StartTimer, this, &AHGPlayerController::StartStep1DriveTest, 3.0f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("JhandaDriveTest")))
	{
		StartFreeRoamSimulator();
		FTimerHandle StartTimer;
		GetWorldTimerManager().SetTimer(StartTimer, this, &AHGPlayerController::StartJhandaDriveTest, 4.0f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("RecordP1Video")))
	{
		StartFreeRoamSimulator();
		FTimerHandle StartTimer;
		GetWorldTimerManager().SetTimer(StartTimer, this, &AHGPlayerController::StartP1VideoCapture, 4.5f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("HeroSwitchTest")))
	{
		StartFreeRoamSimulator();
		FTimerHandle StartTimer;
		GetWorldTimerManager().SetTimer(StartTimer, this, &AHGPlayerController::StartHeroSwitchTest, 4.5f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("City8Test")))
	{
		StartFreeRoamSimulator();
		FTimerHandle StartTimer;
		GetWorldTimerManager().SetTimer(StartTimer, this, &AHGPlayerController::StartCity8Test, 4.5f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("CharOnlyCloseups")))
	{
		StartFreeRoamSimulator();
		FTimerHandle StartTimer;
		GetWorldTimerManager().SetTimer(StartTimer, this, &AHGPlayerController::StartCharOnlyCloseups, 4.5f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("PlaythroughTest")))
	{
		StartFreeRoamSimulator();
		FTimerHandle StartTimer;
		GetWorldTimerManager().SetTimer(StartTimer, this, &AHGPlayerController::StartPlaythroughTest, 4.5f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("VoxelVisualTest")) || FParse::Param(FCommandLine::Get(), TEXT("Phase1Real3DTest")))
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
	else if (FParse::Param(FCommandLine::Get(), TEXT("ReelShots")))
	{
		StartFreeRoamSimulator();
		GetWorld()->SpawnActor<AHGReelDirector>();   // dev tool: films trailer shots, then quits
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

	// Stage 0: Street level at Jhanda Chowk (09:45 Morning, close starter vehicles + NPCs + Rishi)
	// Stage 1: Night Visibility Check at Jhanda Chowk (23:30 Midnight, moonlight + EV100 night exposure + streetlamps + glowing windows)
	// Stage 2: Bara Bazar Market Street (11:30 Morning)
	// Stage 3: Hazaribagh Jheel Promenade at Sunset (17:39)
	// Stage 4: High Aerial View of entire 5,500-building city (13:00 Bright sun)
	FVector TargetLoc(-35973.0f, 16832.0f, 95.0f);
	FRotator CamRot(-6.0f, 21.3f, 0.0f);
	float TestHour = 9.75f;
	float SettleDelay = 2.0f;

	EHGWeatherType TestWeather = EHGWeatherType::Clear;
	const bool bPhase1Test = FParse::Param(FCommandLine::Get(), TEXT("Phase1Real3DTest"));
	if (bPhase1Test)
	{
		// Exact same CLEAR, UNOBSTRUCTED NORMAL THIRD-PERSON view from BEHIND the player!
		// Player stands at (-34580, 14160, 100) facing +12 deg toward the clock tower, tricolour flag,
		// auto-rickshaw (right foreground), spoked thela cart, iron bench, chai stall, neem & palm trees!
		const FVector SameStreetLoc(-34580.0f, 14160.0f, 100.0f);
		const FRotator SameStreetRot(-8.0f, 12.0f, 0.0f);
		const FVector Chowk(-33561.0f, 14398.0f, 0.0f);
		const FVector AutoShowcaseLoc = Chowk + FVector(-520.0f, -60.0f, 4.0f);

		// Guarantee a real AutoRickshaw exists on purpose for Phase 1 showcase (never rely on random traffic!)
		if (!P1ShowcaseAuto.IsValid())
		{
			TArray<AActor*> Vehs; UGameplayStatics::GetAllActorsOfClass(World, AHGVehicleBase::StaticClass(), Vehs);
			for (AActor* A : Vehs)
			{
				if (AHGVehicleBase* V = Cast<AHGVehicleBase>(A); V && V->GetVehicleKind() == EHGVehicleKind::AutoRickshaw)
				{
					P1ShowcaseAuto = V;
					break;
				}
			}
			if (!P1ShowcaseAuto.IsValid() && World)
			{
				P1ShowcaseAuto = AHGVehicleBase::SpawnConfiguredVehicle(
					World, FTransform(FRotator(0.0f, -135.0f, 0.0f), AutoShowcaseLoc), EHGVehicleKind::AutoRickshaw);
				UE_LOG(LogHG, Display, TEXT("[P1 CHECK] Explicitly spawned showcase AutoRickshaw: %s"),
					P1ShowcaseAuto.IsValid() ? TEXT("OK") : TEXT("FAILED"));
			}
		}
		if (P1ShowcaseAuto.IsValid())
		{
			P1ShowcaseAuto->bIsTrafficAI = false;
			P1ShowcaseAuto->ResetPhysicsUprightZeroVelocity(AutoShowcaseLoc, -135.0f);
		}
		if (AHGPlayerCharacter* PCChar = Cast<AHGPlayerCharacter>(P))
		{
			PCChar->SetFirstPersonView(false);
		}

		if (VoxelTestStepIndex == 0)
		{
			PendingScreenshotFilename = TEXT("p1_jhanda_noon.png");
			TargetLoc = SameStreetLoc; CamRot = SameStreetRot; TestHour = 12.5f; TestWeather = EHGWeatherType::Clear; SettleDelay = 4.5f;
		}
		else if (VoxelTestStepIndex == 1)
		{
			PendingScreenshotFilename = TEXT("p1_jhanda_sunset.png");
			TargetLoc = SameStreetLoc; CamRot = SameStreetRot; TestHour = 17.75f; TestWeather = EHGWeatherType::Clear; SettleDelay = 2.8f;
		}
		else if (VoxelTestStepIndex == 2)
		{
			PendingScreenshotFilename = TEXT("p1_jhanda_rainy_night.png");
			TargetLoc = SameStreetLoc; CamRot = SameStreetRot; TestHour = 22.5f; TestWeather = EHGWeatherType::Rain; SettleDelay = 3.2f;
		}
		else if (VoxelTestStepIndex == 3)
		{
			PendingScreenshotFilename = TEXT("p1_auto_closeup.png");
			TestHour = 13.0f; TestWeather = EHGWeatherType::Clear; SettleDelay = 2.4f;
			if (P1ShowcaseAuto.IsValid())
			{
				const FVector VPos = P1ShowcaseAuto->GetActorLocation();
				TargetLoc = VPos + P1ShowcaseAuto->GetActorForwardVector() * 460.0f - P1ShowcaseAuto->GetActorRightVector() * 280.0f + FVector(0, 0, 128);
				CamRot = (VPos + FVector(0, 0, 78) - TargetLoc).Rotation();
			}
			else
			{
				TargetLoc = SameStreetLoc; CamRot = SameStreetRot;
			}
		}
		else if (VoxelTestStepIndex == 4)
		{
			PendingScreenshotFilename = TEXT("p1_characters_closeup.png");
			// Direct behind-player view showing Rishi clearly in cobalt jacket + jeans + clock tower & chai stall!
			TargetLoc = FVector(-34320.0f, 14190.0f, 100.0f);
			CamRot = FRotator(-6.0f, 10.0f, 0.0f);
			TestHour = 12.75f; TestWeather = EHGWeatherType::Clear; SettleDelay = 2.5f;
		}
		else
		{
			PendingScreenshotFilename = TEXT("p1_aerial_jhanda.png");
			TargetLoc = FVector(-38500.0f, 19500.0f, 5200.0f); CamRot = FRotator(-42.0f, -45.0f, 0.0f); TestHour = 13.0f; TestWeather = EHGWeatherType::Clear; SettleDelay = 2.5f;
		}
	}
	else if (VoxelTestStepIndex == 0)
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
	else if (VoxelTestStepIndex == 5)
	{
		PendingScreenshotFilename = TEXT("voxel_aerial_city.png");
		TargetLoc = FVector(-68000.0f, 5000.0f, 34000.0f);
		CamRot = FRotator(-40.0f, 8.0f, 0.0f);
		TestHour = 13.0f;
	}
	else if (VoxelTestStepIndex == 6)
	{
		PendingScreenshotFilename = TEXT("voxel_map_full.png");
		TargetLoc = FVector(-35973.0f, 16832.0f, 95.0f);
		CamRot = FRotator(-6.0f, 21.3f, 0.0f);
		TestHour = 21.0f;
		if (!bWorldMapOpen) ToggleWorldMap();
		SettleDelay = 1.0f;
	}
	else
	{
		PendingScreenshotFilename = TEXT("voxel_dialogue_offline.png");
		if (bWorldMapOpen) ToggleWorldMap();
		TargetLoc = FVector(-35973.0f, 16832.0f, 95.0f);
		CamRot = FRotator(-6.0f, 21.3f, 0.0f);
		TestHour = 22.5f;
		StartNPCDialogue(TEXT("bhola_chacha"), TEXT("Bhola Chacha"), TEXT("Chaiwala"));
		ChooseNPCDialogueOption(2); // Directions (pins GPS landmark!)
		SettleDelay = 1.0f;
	}

	if (Env)
	{
		Env->SetTimePaused(true);
		Env->SetWeather(TestWeather);
		Env->SetTimeOfDay(TestHour);
	}

	if (P)
	{
		if (VoxelTestStepIndex == 3 || VoxelTestStepIndex == 5)
		{
			// Hide player strictly for auto closeup & aerial shots so we see the auto cleanly!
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
			if (AHGPlayerCharacter* PCChar = Cast<AHGPlayerCharacter>(P))
			{
				if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(PCChar->GetRootComponent()))
				{
					RootPrim->SetEnableGravity(true);
				}
				PCChar->SetActorEnableCollision(true);
			}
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
			const bool bRealRigPlayer = CachedPlayerChar.IsValid() && CachedPlayerChar->IsUsingRealSkeletalRig();
			VoxelTestTelemetryLines.Add(FString::Printf(TEXT("  \"player_real_skeletal_rig\": %s,"), bRealRigPlayer ? TEXT("true") : TEXT("false")));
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

	if (FParse::Param(FCommandLine::Get(), TEXT("Phase1Real3DTest")) && World)
	{
		FString PDiag, ADiag;
		const bool bWantPlayer = (VoxelTestStepIndex == 0 || VoxelTestStepIndex == 1 || VoxelTestStepIndex == 2 || VoxelTestStepIndex == 4);
		const bool bWantAuto   = (VoxelTestStepIndex == 3);
		const bool bPlayerOk = VerifyFrameHasActor(GetPawn(), TEXT("Player"), PDiag);
		const bool bAutoOk   = VerifyFrameHasActor(P1ShowcaseAuto.Get(), TEXT("AutoRickshaw"), ADiag);
		UE_LOG(LogHG, Display, TEXT("[P1 FRAME %s] Player=%d (%s) | Auto=%d (%s)"),
			*PendingScreenshotFilename, bPlayerOk ? 1 : 0, *PDiag, bAutoOk ? 1 : 0, *ADiag);
		if (APawn* P = GetPawn())
		{
			FVector CamLoc = FVector::ZeroVector; FRotator CamRot = FRotator::ZeroRotator;
			GetPlayerViewPoint(CamLoc, CamRot);
			UE_LOG(LogHG, Display, TEXT("[P1 CAM %s] ViewLoc=%s ViewRot=%s PawnLoc=%s Hidden=%d"),
				*PendingScreenshotFilename, *CamLoc.ToCompactString(), *CamRot.ToCompactString(), *P->GetActorLocation().ToCompactString(), P->IsHidden() ? 1 : 0);
			if (AHGPlayerCharacter* PCChar = Cast<AHGPlayerCharacter>(P))
			{
				if (USkeletalMeshComponent* Sk = PCChar->GetMesh())
				{
					UE_LOG(LogHG, Display, TEXT("[RANA VIS] Vis=%d HiddenInGame=%d OwnerNoSee=%d RenderMain=%d Reg=%d Scale=%s Asset=%s Pelvis=%s Head=%s FootL=%s BoundsOrigin=%s BoundsExt=%s RealRig=%d"),
						Sk->IsVisible() ? 1 : 0, Sk->bHiddenInGame ? 1 : 0, Sk->bOwnerNoSee ? 1 : 0,
						Sk->bRenderInMainPass ? 1 : 0, Sk->IsRegistered() ? 1 : 0,
						*Sk->GetComponentScale().ToCompactString(),
						Sk->GetSkeletalMeshAsset() ? *Sk->GetSkeletalMeshAsset()->GetName() : TEXT("NULL"),
						*Sk->GetBoneLocation(TEXT("pelvis")).ToCompactString(),
						*Sk->GetBoneLocation(TEXT("head")).ToCompactString(),
						*Sk->GetBoneLocation(TEXT("foot_l")).ToCompactString(),
						*Sk->Bounds.Origin.ToCompactString(), *Sk->Bounds.BoxExtent.ToCompactString(),
						PCChar->IsUsingRealSkeletalRig() ? 1 : 0);
					const float HeightCm = Sk->GetBoneLocation(TEXT("head")).Z - Sk->GetBoneLocation(TEXT("foot_l")).Z;
					if (bWantPlayer && HeightCm < 100.0f)
					{
						UE_LOG(LogHG, Error, TEXT("[P1 HEIGHT FAIL] %s player head-foot height=%.1f cm (<100 cm)!"), *PendingScreenshotFilename, HeightCm);
						bPhase1FrameCheckFailed = true;
					}
				}
			}
		}
		if ((bWantPlayer && !bPlayerOk) || (bWantAuto && !bAutoOk))
		{
			UE_LOG(LogHG, Error, TEXT("[P1 FRAME FAIL] %s missing required actor! WantPlayer=%d(Got=%d) WantAuto=%d(Got=%d)"),
				*PendingScreenshotFilename, bWantPlayer ? 1 : 0, bPlayerOk ? 1 : 0, bWantAuto ? 1 : 0, bAutoOk ? 1 : 0);
			bPhase1FrameCheckFailed = true;
		}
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

	const int32 MaxStep = FParse::Param(FCommandLine::Get(), TEXT("Phase1Real3DTest")) ? 5 : 7;
	if (bRunVoxelVisualTest && VoxelTestStepIndex < MaxStep)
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
	if (bPhase1FrameCheckFailed)
	{
		UE_LOG(LogHG, Error, TEXT("[P1 FRAME CHECK] FAILED — exiting with status 1."));
		FPlatformMisc::RequestExitWithStatus(false, 1);
		return;
	}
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
	IA_SwitchHero = MakeAction(EInputActionValueType::Boolean);
	IA_ReplayCall = MakeAction(EInputActionValueType::Boolean);
	IA_WorldMap = MakeAction(EInputActionValueType::Boolean);
	IA_MapZoomIn = MakeAction(EInputActionValueType::Boolean);
	IA_MapZoomOut = MakeAction(EInputActionValueType::Boolean);
	IA_MapClick = MakeAction(EInputActionValueType::Boolean);
	IA_MapFastTravel = MakeAction(EInputActionValueType::Boolean);
	IA_Dlg1 = MakeAction(EInputActionValueType::Boolean);
	IA_Dlg2 = MakeAction(EInputActionValueType::Boolean);
	IA_Dlg3 = MakeAction(EInputActionValueType::Boolean);
	IA_Dlg4 = MakeAction(EInputActionValueType::Boolean);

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
	IMC_Global->MapKey(IA_SwitchHero, EKeys::Tab); // v2.0 §6A: switch Rishi <-> Kishu
	IMC_Global->MapKey(IA_ReplayCall, EKeys::T); // v1.1: replay last phone call / briefing
	IMC_Global->MapKey(IA_WorldMap, EKeys::M);   // v1.2: full interactive Hazaribagh map
	IMC_Global->MapKey(IA_MapZoomIn, EKeys::MouseScrollUp);
	IMC_Global->MapKey(IA_MapZoomIn, EKeys::Equals);
	IMC_Global->MapKey(IA_MapZoomOut, EKeys::MouseScrollDown);
	IMC_Global->MapKey(IA_MapZoomOut, EKeys::Hyphen);
	IMC_Global->MapKey(IA_MapClick, EKeys::LeftMouseButton);
	IMC_Global->MapKey(IA_MapFastTravel, EKeys::Enter);
	IMC_Global->MapKey(IA_Dlg1, EKeys::One);
	IMC_Global->MapKey(IA_Dlg2, EKeys::Two);
	IMC_Global->MapKey(IA_Dlg3, EKeys::Three);
	IMC_Global->MapKey(IA_Dlg4, EKeys::Four);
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
		EIC->BindAction(IA_SwitchHero, ETriggerEvent::Started, this, &AHGPlayerController::OnSwitchHero);
		EIC->BindAction(IA_ReplayCall, ETriggerEvent::Started, this, &AHGPlayerController::OnReplayCall);
		EIC->BindAction(IA_WorldMap, ETriggerEvent::Started, this, &AHGPlayerController::OnToggleWorldMap);
		EIC->BindAction(IA_MapZoomIn, ETriggerEvent::Started, this, &AHGPlayerController::OnMapZoomIn);
		EIC->BindAction(IA_MapZoomOut, ETriggerEvent::Started, this, &AHGPlayerController::OnMapZoomOut);
		EIC->BindAction(IA_MapClick, ETriggerEvent::Started, this, &AHGPlayerController::OnMapClick);
		EIC->BindAction(IA_MapFastTravel, ETriggerEvent::Started, this, &AHGPlayerController::OnMapFastTravel);
		EIC->BindAction(IA_Dlg1, ETriggerEvent::Started, this, &AHGPlayerController::OnDialogueChoice1);
		EIC->BindAction(IA_Dlg2, ETriggerEvent::Started, this, &AHGPlayerController::OnDialogueChoice2);
		EIC->BindAction(IA_Dlg3, ETriggerEvent::Started, this, &AHGPlayerController::OnDialogueChoice3);
		EIC->BindAction(IA_Dlg4, ETriggerEvent::Started, this, &AHGPlayerController::OnDialogueChoice4);
	}
}

void AHGPlayerController::PossessVehicle(AHGVehicleBase* Vehicle)
{
	if (!Vehicle) return;
	CachedVehicle = Vehicle;
	CurrentVehicleThrottle = 0.0f;
	CurrentVehicleSteer = 0.0f;
	bVehicleHandbrakeHeld = false;
	Possess(Vehicle);

	// Release parked handbrake & reset drive state machine cleanly when the player takes the wheel.
	Vehicle->SetPlayerControls(0.0f, 0.0f, false);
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
	if (UHGPartySubsystem* Party = GetWorld() ? GetWorld()->GetSubsystem<UHGPartySubsystem>() : nullptr)
	{
		Party->EnsurePartyInitialized(this, CachedPlayerChar.Get());
	}
	// v2.0 FINAL_FIX: Ensure NEW GAME spawn spot is open, grounded, and has >=6 m clear camera sightline!
	if (CachedPlayerChar.IsValid() && GetWorld())
	{
		FVector OpenLoc = CachedPlayerChar->GetActorLocation();
		float OpenYaw = CachedPlayerChar->GetActorRotation().Yaw;
		if (UHGStorySubsystem::FindOpenSpotNear(GetWorld(), OpenLoc, OpenLoc + CachedPlayerChar->GetActorForwardVector() * 1000.0f, CachedPlayerChar.Get(), OpenLoc, OpenYaw, true))
		{
			CachedPlayerChar->SetActorLocationAndRotation(OpenLoc, FRotator(0.0f, OpenYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			SetControlRotation(FRotator(-6.0f, OpenYaw, 0.0f));
		}
	}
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
	if (UHGPartySubsystem* Party = GetWorld() ? GetWorld()->GetSubsystem<UHGPartySubsystem>() : nullptr)
	{
		Party->EnsurePartyInitialized(this, CachedPlayerChar.Get());
	}
	// v2.0 FINAL_FIX: Ensure NEW GAME spawn spot is open, grounded, and has >=6 m clear camera sightline!
	if (CachedPlayerChar.IsValid() && GetWorld())
	{
		FVector OpenLoc = CachedPlayerChar->GetActorLocation();
		float OpenYaw = CachedPlayerChar->GetActorRotation().Yaw;
		if (UHGStorySubsystem::FindOpenSpotNear(GetWorld(), OpenLoc, OpenLoc + CachedPlayerChar->GetActorForwardVector() * 1000.0f, CachedPlayerChar.Get(), OpenLoc, OpenYaw, true))
		{
			CachedPlayerChar->SetActorLocationAndRotation(OpenLoc, FRotator(0.0f, OpenYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			SetControlRotation(FRotator(-6.0f, OpenYaw, 0.0f));
		}
	}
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
		// v1.2: Route W (+1) / S (-1) through the vehicle's explicit Forward/Brake/StopHold/Reverse state
		// machine. Steering is NEVER cleared here (fixes v1.0 bug 7737ff2 where W zeroed steering every frame).
		CurrentVehicleThrottle = FMath::Clamp(Val.Get<float>(), -1.0f, 1.0f);
		CachedVehicle->SetPlayerControls(CurrentVehicleThrottle, CurrentVehicleSteer, bVehicleHandbrakeHeld);
	}
}

void AHGPlayerController::OnVehicleSteer(const FInputActionValue& Val)
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		CurrentVehicleSteer = FMath::Clamp(Val.Get<float>(), -1.0f, 1.0f);
		CachedVehicle->SetPlayerControls(CurrentVehicleThrottle, CurrentVehicleSteer, bVehicleHandbrakeHeld);
	}
}

void AHGPlayerController::OnVehicleHandbrakePressed()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		bVehicleHandbrakeHeld = true;
		CachedVehicle->SetPlayerControls(CurrentVehicleThrottle, CurrentVehicleSteer, true);
	}
}

void AHGPlayerController::OnVehicleHandbrakeReleased()
{
	if (CachedVehicle.IsValid() && GetPawn() == CachedVehicle.Get())
	{
		bVehicleHandbrakeHeld = false;
		CachedVehicle->SetPlayerControls(CurrentVehicleThrottle, CurrentVehicleSteer, false);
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
	if (bWorldMapOpen)
	{
		ToggleWorldMap();
		return;
	}
	TogglePauseMenu();
}

void AHGPlayerController::ToggleWorldMap()
{
	if (!bIsInGameplay || bIsPaused) return;
	bWorldMapOpen = !bWorldMapOpen;
	bMapDragging = false;
	if (bWorldMapOpen)
	{
		if (APawn* P = GetPawn())
		{
			WorldMapCenterCm = FVector2D(P->GetActorLocation().X, P->GetActorLocation().Y);
		}
		ApplyMenuInputMode(true);
		ShowToastBanner(TEXT("Map: Drag/WASD pan | Wheel/+/- zoom | Click GPS pin | [Enter] Fast Travel | [M] Close"));
	}
	else
	{
		ApplyMenuInputMode(bDemoPanelOpen);
	}
}

void AHGPlayerController::SetCustomGpsTarget(const FVector& WorldLoc, const FString& Label)
{
	bHasCustomGpsTarget = true;
	CustomGpsTargetLoc = WorldLoc;
	CustomGpsTargetLabel = Label;
}

void AHGPlayerController::ClearCustomGpsTarget()
{
	bHasCustomGpsTarget = false;
	CustomGpsTargetLabel.Empty();
}

bool AHGPlayerController::GetCustomGpsTarget(FVector& OutLoc, FString& OutLabel) const
{
	if (!bHasCustomGpsTarget) return false;
	OutLoc = CustomGpsTargetLoc;
	OutLabel = CustomGpsTargetLabel;
	return true;
}

bool AHGPlayerController::TryFastTravelToLandmark(const FString& LandmarkName, const FVector& WorldLoc)
{
	UWorld* World = GetWorld();
	if (!World) return false;
	if (UHGWantedDirectorSubsystem* Wanted = World->GetSubsystem<UHGWantedDirectorSubsystem>(); Wanted && Wanted->GetWantedStars() > 0)
	{
		ShowToastBanner(TEXT("Cannot Fast Travel while Wanted! Lose the police first."));
		return false;
	}
	if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>(); Story && Story->IsMissionActive())
	{
		ShowToastBanner(TEXT("Cannot Fast Travel during an active Story Mission."));
		return false;
	}
	APawn* P = GetPawn();
	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!P || !City) return false;

	// v1.2.1 FIX: landmarks are often in the middle of a block (1-110 m from a road), so arriving exactly there
	// put the player between buildings. Now: nearest road, standing at its edge and facing along it.
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	const TArray<FHGRoadEdge>& Edges = City->GetRoadEdges();
	const int32 NodeIdx = City->FindNearestRoadNode(WorldLoc);
	if (!Nodes.IsValidIndex(NodeIdx)) return false;
	const FVector RoadLoc = Nodes[NodeIdx].Location;

	// Build the destination blocks FIRST, so the free-space test below sees the real walls and poles
	if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(World, AHGCityLoader::StaticClass())))
	{
		Loader->ForceStreamAroundLocation(RoadLoc);
	}

	AHGVehicleBase* V = Cast<AHGVehicleBase>(P);
	const float ClearRadius = V ? 230.0f : 60.0f;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGFastTravelSpot), false, P);
	FVector Dest(RoadLoc.X, RoadLoc.Y, 0.0f);
	float DestYaw = P->GetActorRotation().Yaw;
	bool bFoundSpot = false;
	for (int32 EIdx : Nodes[NodeIdx].OutgoingEdgeIndices)
	{
		if (bFoundSpot) break;
		if (!Edges.IsValidIndex(EIdx) || !Nodes.IsValidIndex(Edges[EIdx].ToNodeIdx)) continue;
		const FVector Dir = (Nodes[Edges[EIdx].ToNodeIdx].Location - RoadLoc).GetSafeNormal2D();
		if (Dir.IsNearlyZero()) continue;
		const FVector Left(Dir.Y, -Dir.X, 0.0f);
		// Car: left lane. On foot: footpath beside the road.
		const float Side = V ? 165.0f : (Edges[EIdx].WidthCm * 0.5f + 110.0f);
		for (float Along : { 150.0f, 500.0f, 900.0f })
		{
			if (Along > Edges[EIdx].LengthCm) break;
			const FVector Cand = RoadLoc + Dir * Along + Left * Side;
			const FVector Center(Cand.X, Cand.Y, ClearRadius + 25.0f);
			if (!World->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(ClearRadius), QP))
			{
				Dest = FVector(Cand.X, Cand.Y, 0.0f);
				DestYaw = Dir.Rotation().Yaw;
				bFoundSpot = true;
				break;
			}
		}
	}

	if (V)
	{
		V->ResetPhysicsUprightZeroVelocity(FVector(Dest.X, Dest.Y, 6.0f), DestYaw);
		V->SetPlayerControls(0.0f, 0.0f, false);
	}
	else
	{
		P->SetActorLocationAndRotation(FVector(Dest.X, Dest.Y, 96.0f), FRotator(0.0f, DestYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	SetControlRotation(FRotator(-10.0f, DestYaw, 0.0f));
	// Short fade from black hides the first frames while textures and shadows settle
	if (PlayerCameraManager) PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 1.0f, FLinearColor::Black, false, false);

	if (bWorldMapOpen) ToggleWorldMap();
	ClearCustomGpsTarget(); // we have arrived
	ShowToastBanner(FString::Printf(TEXT("Fast Traveled to %s!"), *LandmarkName));
	return true;
}

void AHGPlayerController::OnToggleWorldMap() { ToggleWorldMap(); }
void AHGPlayerController::OnMapZoomIn() { if (bWorldMapOpen) WorldMapZoom = FMath::Clamp(WorldMapZoom * 1.25f, 0.15f, 6.0f); }
void AHGPlayerController::OnMapZoomOut() { if (bWorldMapOpen) WorldMapZoom = FMath::Clamp(WorldMapZoom / 1.25f, 0.15f, 6.0f); }

void AHGPlayerController::OnMapClick()
{
	if (!bWorldMapOpen || !GetWorld()) return;
	float MX = 0.0f, MY = 0.0f;
	if (!GetMousePosition(MX, MY)) return;
	int32 VW = 1280, VH = 720;
	GetViewportSize(VW, VH);
	const float MapW = FMath::Max(400.0f, VW - 120.0f);
	const float MapH = FMath::Max(300.0f, VH - 160.0f);
	const float MapX = (VW - MapW) * 0.5f;
	const float MapY = (VH - MapH) * 0.5f;
	if (MX < MapX || MX > MapX + MapW || MY < MapY || MY > MapY + MapH) return;

	// Inverse of DrawFullWorldMap projection (ScaleCmPerPx = 650 / WorldMapZoom)
	const float CmPerPx = 650.0f / FMath::Max(WorldMapZoom, 0.15f);
	const float DX = (MX - (MapX + MapW * 0.5f)) * CmPerPx;
	const float DY = (MY - (MapY + MapH * 0.5f)) * CmPerPx;
	const FVector ClickedWorld(WorldMapCenterCm.X + DX, WorldMapCenterCm.Y + DY, 0.0f);

	// Snap to landmark if click is within 45 px of one
	FString PinLabel = TEXT("GPS Waypoint");
	FVector PinLoc = ClickedWorld;
	if (UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
	{
		float BestDistSq = (45.0f * CmPerPx) * (45.0f * CmPerPx);
		for (const FHGLandmark& Lm : City->GetLandmarks())
		{
			const float D2 = FVector::DistSquared2D(Lm.Location, ClickedWorld);
			if (D2 < BestDistSq)
			{
				BestDistSq = D2;
				PinLoc = Lm.Location;
				PinLabel = Lm.Name;
			}
		}
	}
	SetCustomGpsTarget(PinLoc, PinLabel);
	ShowToastBanner(FString::Printf(TEXT("GPS set to: %s  (press [Enter] to Fast Travel if landmark)"), *PinLabel));
}

void AHGPlayerController::OnMapFastTravel()
{
	if (!bWorldMapOpen || !bHasCustomGpsTarget || !GetWorld()) return;
	if (UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
	{
		for (const FHGLandmark& Lm : City->GetLandmarks())
		{
			if (FVector::DistSquared2D(Lm.Location, CustomGpsTargetLoc) < 12000.0f * 12000.0f)
			{
				TryFastTravelToLandmark(Lm.Name, Lm.Location);
				return;
			}
		}
	}
	ShowToastBanner(TEXT("Click near a named landmark first to Fast Travel."));
}

void AHGPlayerController::StartNPCDialogue(const FString& NpcId, const FString& NpcName, const FString& NpcRole)
{
	ActiveNpcId = NpcId;
	ActiveNpcName = NpcName;
	ActiveNpcRole = NpcRole;
	bDialogueChoicesActive = true;
	ChooseNPCDialogueOption(0); // Immediate contextual greeting
}

void AHGPlayerController::ChooseNPCDialogueOption(int32 ChoiceIdx)
{
	if (!bDialogueChoicesActive && ActiveNpcId.IsEmpty()) return;
	UWorld* World = GetWorld();
	if (!World) return;

	FString District = TEXT("Hazaribagh");
	if (UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
	{
		if (APawn* P = GetPawn()) District = City->GetNearestDistrictName(P->GetActorLocation());
	}
	int32 Stars = 0;
	if (UHGWantedDirectorSubsystem* Wanted = World->GetSubsystem<UHGWantedDirectorSubsystem>()) Stars = Wanted->GetWantedStars();
	int32 Hour = 10;
	FString WeatherName = TEXT("Clear");
	if (UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Hour = FMath::FloorToInt(Env->GetTimeOfDay());
		WeatherName = (Env->GetWeather() == EHGWeatherType::Rain) ? TEXT("Rain") : (Env->GetWeather() == EHGWeatherType::Fog ? TEXT("Fog") : TEXT("Clear"));
	}
	bool bMissionActive = false;
	if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>()) bMissionActive = Story->IsMissionActive();

	const EHGDialogueChoice Choice = static_cast<EHGDialogueChoice>(FMath::Clamp(ChoiceIdx, 0, 3));
	if (UHGOllamaDialogueSubsystem* Dlg = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>())
	{
		FString SuggestedLandmark;
		Dlg->RequestNPCDialogueChoice(ActiveNpcId, ActiveNpcName, ActiveNpcRole, Choice, District, Stars, Hour, WeatherName, bMissionActive, SuggestedLandmark);
		if (!SuggestedLandmark.IsEmpty())
		{
			if (UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
			{
				bool bFound = false;
				const FVector Loc = City->GetLandmarkLocation(SuggestedLandmark, bFound);
				if (bFound)
				{
					SetCustomGpsTarget(Loc, SuggestedLandmark);
					ShowToastBanner(FString::Printf(TEXT("GPS pinned by %s: %s"), *ActiveNpcName, *SuggestedLandmark));
				}
			}
		}
	}
}

void AHGPlayerController::OnDialogueChoice1() { if (bIsInGameplay && GetWorld() && GetWorld()->GetTimeSeconds() <= DialogueExpireWorldTime) ChooseNPCDialogueOption(0); }
void AHGPlayerController::OnDialogueChoice2() { if (bIsInGameplay && GetWorld() && GetWorld()->GetTimeSeconds() <= DialogueExpireWorldTime) ChooseNPCDialogueOption(1); }
void AHGPlayerController::OnDialogueChoice3() { if (bIsInGameplay && GetWorld() && GetWorld()->GetTimeSeconds() <= DialogueExpireWorldTime) ChooseNPCDialogueOption(2); }
void AHGPlayerController::OnDialogueChoice4() { if (bIsInGameplay && GetWorld() && GetWorld()->GetTimeSeconds() <= DialogueExpireWorldTime) ChooseNPCDialogueOption(3); }

void AHGPlayerController::OnDemoPanelToggle()
{
	ToggleDemoPanel();
}

void AHGPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (bWorldMapOpen)
	{
		// Pan world map with right-mouse drag or WASD / Arrow keys.
		const float PanCmPerSec = (18000.0f / FMath::Max(WorldMapZoom, 0.15f));
		if (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up))    WorldMapCenterCm.Y -= PanCmPerSec * DeltaTime;
		if (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down))  WorldMapCenterCm.Y += PanCmPerSec * DeltaTime;
		if (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left))  WorldMapCenterCm.X -= PanCmPerSec * DeltaTime;
		if (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) WorldMapCenterCm.X += PanCmPerSec * DeltaTime;

		float MX = 0.0f, MY = 0.0f;
		if (IsInputKeyDown(EKeys::RightMouseButton) && GetMousePosition(MX, MY))
		{
			if (bMapDragging)
			{
				const float CmPerPx = 650.0f / FMath::Max(WorldMapZoom, 0.15f);
				WorldMapCenterCm.X -= (MX - LastMapMousePos.X) * CmPerPx;
				WorldMapCenterCm.Y -= (MY - LastMapMousePos.Y) * CmPerPx;
			}
			bMapDragging = true;
			LastMapMousePos = FVector2D(MX, MY);
		}
		else
		{
			bMapDragging = false;
		}
		WorldMapCenterCm.X = FMath::Clamp(WorldMapCenterCm.X, -2500000.0, 2500000.0);
		WorldMapCenterCm.Y = FMath::Clamp(WorldMapCenterCm.Y, -2500000.0, 2500000.0);
	}
	if (bRunStep1DriveTest)
	{
		TickStep1DriveTest(DeltaTime);
	}
	if (bRunJhandaDriveTest)
	{
		TickJhandaDriveTest(DeltaTime);
	}
	if (bRunP1Video)
	{
		TickP1VideoCapture(DeltaTime);
	}
	if (bRunHeroSwitchTest)
	{
		TickHeroSwitchTest(DeltaTime);
	}
	if (bRunCity8Test)
	{
		TickCity8Test(DeltaTime);
	}
	if (bRunCharOnlyCloseups)
	{
		TickCharOnlyCloseups(DeltaTime);
	}
	if (bRunPlaythroughTest)
	{
		TickPlaythroughTest(DeltaTime);
	}
}

void AHGPlayerController::StartStep1DriveTest()
{
	UWorld* World = GetWorld();
	if (!World) return;

	// Open flat pad strictly OUTSIDE WorldHalfM (25 km) so zero random rural trees/props interfere,
	// while still inside FlatGroundCollider (+-26 km).
	const FVector PadCenter(2560000.0f, 0.0f, 0.0f);
	Step1PadActor = nullptr;

	bRunStep1DriveTest = true;
	Step1OnlyVehIdx = -1;
	FParse::Value(FCommandLine::Get(), TEXT("Step1Vehicle="), Step1OnlyVehIdx);
	if (Step1OnlyVehIdx < -1 || Step1OnlyVehIdx > 4) Step1OnlyVehIdx = -1;
	Step1VehIdx = (Step1OnlyVehIdx >= 0) ? Step1OnlyVehIdx : 0;
	Step1AllPassed = true;
	Step1JsonLines.Reset();
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Docs/step1_clips"), true);

	if (UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->SetTimePaused(true);
		Env->SetWeather(EHGWeatherType::Clear);
		Env->SetTimeOfDay(11.5f);
	}

	BeginStep1Vehicle(Step1VehIdx);
}

void AHGPlayerController::BeginStep1Vehicle(int32 VehIdx)
{
	static const EHGVehicleKind Kinds[5] = {
		EHGVehicleKind::AutoRickshaw,
		EHGVehicleKind::Bike,
		EHGVehicleKind::SUV,
		EHGVehicleKind::PoliceCruiser,
		EHGVehicleKind::Bus
	};
	if (VehIdx >= 5 || (Step1OnlyVehIdx >= 0 && VehIdx != Step1OnlyVehIdx))
	{
		FinishStep1DriveTest();
		return;
	}

	if (Step1ActiveVeh)
	{
		if (CachedPlayerChar.IsValid() && GetPawn() == Step1ActiveVeh)
		{
			Step1ActiveVeh->ExitVehicle();
		}
		Step1ActiveVeh->Destroy();
		Step1ActiveVeh = nullptr;
	}

	const FVector SpawnLoc(2550000.0f, 0.0f, 6.0f);
	Step1ActiveVeh = AHGVehicleBase::SpawnConfiguredVehicle(GetWorld(), FTransform(FRotator(0.0f, 90.0f, 0.0f), SpawnLoc), Kinds[VehIdx]);
	if (!Step1ActiveVeh)
	{
		Step1AllPassed = false;
		BeginStep1Vehicle(VehIdx + 1);
		return;
	}

	Step1CfgCount = Step1ActiveVeh->GetConfigureCallCount();
	Step1PoliceCleared = true;
	Step1EnterExitOk = 0;

	if (Kinds[VehIdx] == EHGVehicleKind::PoliceCruiser)
	{
		Step1ActiveVeh->bIsPoliceAI = true;
		Step1ActiveVeh->bIsTrafficAI = true;
		Step1ActiveVeh->SetSirenActive(true);
	}

	if (CachedPlayerChar.IsValid())
	{
		// Verify 20 enter/exit cycles cleanly and that hijacking a police car clears bIsPoliceAI forever.
		for (int32 cy = 0; cy < 20; ++cy)
		{
			if (Step1ActiveVeh->TryEnterVehicle(CachedPlayerChar.Get()))
			{
				if (Kinds[VehIdx] == EHGVehicleKind::PoliceCruiser && Step1ActiveVeh->bIsPoliceAI)
				{
					Step1PoliceCleared = false;
				}
				Step1ActiveVeh->ExitVehicle();
				if (GetPawn() == CachedPlayerChar.Get())
				{
					++Step1EnterExitOk;
				}
			}
		}
		// Enter once for the driving test sequence.
		Step1ActiveVeh->ResetPhysicsUprightZeroVelocity(SpawnLoc, 90.0f);
		Step1ActiveVeh->TryEnterVehicle(CachedPlayerChar.Get());
		Step1ActiveVeh->SetFirstPersonView(false);
		Step1ActiveVeh->SnapChaseCameraBehind(this);
	}

	Step1Phase = 0;
	Step1PhaseTimer = 0.0f;
	Step1AccumYaw = 0.0f;
	Step1MinUpZ = 1.0f;
	Step1PrevYaw = Step1ActiveVeh->GetActorRotation().Yaw;
	Step1StartPos = Step1ActiveVeh->GetActorLocation();
	Step1StartFwd = Step1ActiveVeh->GetActorForwardVector();
	Step1FwdDistM = Step1FwdSpeed = 0.0f;
	Step1RightYaw = Step1LeftYaw = Step1CircleYaw = 0.0f;
	Step1BrakeSec = Step1BrakeSpeed = 0.0f;
	Step1RevDispM = Step1RevSpeed = Step1RevTurnYaw = 0.0f;
	Step1HoldDriftM = Step1HoldSpeed = 0.0f;

	OnVehicleHandbrakeReleased();
	OnVehicleSteer(FInputActionValue(0.0f));
	OnVehicleThrottle(FInputActionValue(0.0f));
}

void AHGPlayerController::TickStep1DriveTest(float DeltaTime)
{
	if (!Step1ActiveVeh || Step1ShotPending) return;
	const float Dt = FMath::Min(DeltaTime, 0.05f);
	Step1PhaseTimer += Dt;

	const float CurYaw = Step1ActiveVeh->GetActorRotation().Yaw;
	const float dYaw = FMath::FindDeltaAngleDegrees(Step1PrevYaw, CurYaw);
	Step1PrevYaw = CurYaw;
	Step1MinUpZ = FMath::Min(Step1MinUpZ, Step1ActiveVeh->GetActorUpVector().Z);

	auto AdvancePhase = [this](int32 Next)
	{
		Step1Phase = Next;
		Step1PhaseTimer = 0.0f;
		Step1AccumYaw = 0.0f;
		Step1PrevYaw = Step1ActiveVeh->GetActorRotation().Yaw;
		Step1StartPos = Step1ActiveVeh->GetActorLocation();
		Step1StartFwd = Step1ActiveVeh->GetActorForwardVector();
	};

	auto CaptureClipFrame = [this](const FString& Label)
	{
		if (GEngine && GEngine->GameViewport)
		{
			Step1ShotPending = true;
			const FString SafeVeh = Step1ActiveVeh->GetVehicleDisplayName().Replace(TEXT(" "), TEXT("_"));
			Step1PendingShotPath = FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Docs/step1_clips/%s_%s.png"), *SafeVeh, *Label);
			GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
			GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnStep1ScreenshotCaptured);
			FScreenshotRequest::RequestScreenshot(TEXT("step1_clip"), true, false);
		}
	};

	// Keep chase camera roughly behind car during automated clip captures
	SetControlRotation(FRotator(-14.0f, CurYaw, 0.0f));

	switch (Step1Phase)
	{
	case 0: // Settle 0.5s with handbrake
		OnVehicleHandbrakePressed();
		OnVehicleThrottle(FInputActionValue(0.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		if (Step1PhaseTimer >= 0.5f)
		{
			OnVehicleHandbrakeReleased();
			AdvancePhase(1);
		}
		break;

	case 1: // Forward W (2.5s)
		OnVehicleThrottle(FInputActionValue(1.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		if (Step1PhaseTimer >= 2.5f)
		{
			Step1FwdDistM = FVector::Dist2D(Step1StartPos, Step1ActiveVeh->GetActorLocation()) * 0.01f;
			Step1FwdSpeed = Step1ActiveVeh->GetSignedForwardSpeedKmh();
			CaptureClipFrame(TEXT("1_forward"));
			AdvancePhase(2);
		}
		break;

	case 2: // Right 90 deg turn (W + D)
		OnVehicleThrottle(FInputActionValue(0.85f));
		OnVehicleSteer(FInputActionValue(1.0f));
		Step1AccumYaw += dYaw;
		if (Step1AccumYaw >= 90.0f || Step1PhaseTimer >= 7.0f)
		{
			Step1RightYaw = Step1AccumYaw;
			CaptureClipFrame(TEXT("2_right90"));
			AdvancePhase(3);
		}
		break;

	case 3: // Left 90 deg turn (W + A)
		OnVehicleThrottle(FInputActionValue(0.85f));
		OnVehicleSteer(FInputActionValue(-1.0f));
		Step1AccumYaw += dYaw;
		if (Step1AccumYaw <= -90.0f || Step1PhaseTimer >= 7.0f)
		{
			Step1LeftYaw = Step1AccumYaw;
			CaptureClipFrame(TEXT("3_left90"));
			AdvancePhase(4);
		}
		break;

	case 4: // Full 360 deg circle (W + D)
		OnVehicleThrottle(FInputActionValue(0.80f));
		OnVehicleSteer(FInputActionValue(1.0f));
		Step1AccumYaw += dYaw;
		if (Step1AccumYaw >= 360.0f || Step1PhaseTimer >= 22.0f)
		{
			Step1CircleYaw = Step1AccumYaw;
			CaptureClipFrame(TEXT("4_circle360"));
			AdvancePhase(5);
		}
		break;

	case 5: // Brake to stop (S)
		OnVehicleThrottle(FInputActionValue(-1.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		if (Step1ActiveVeh->GetSignedForwardSpeedKmh() <= 3.0f || Step1PhaseTimer >= 6.0f)
		{
			Step1BrakeSec = Step1PhaseTimer;
			Step1BrakeSpeed = Step1ActiveVeh->GetSignedForwardSpeedKmh();
			AdvancePhase(6);
		}
		break;

	case 6: // Reverse straight (hold S past StopHold dwell)
		OnVehicleThrottle(FInputActionValue(-1.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		if (Step1PhaseTimer >= 2.5f)
		{
			Step1RevDispM = FVector::DotProduct(Step1ActiveVeh->GetActorLocation() - Step1StartPos, Step1StartFwd) * 0.01f;
			Step1RevSpeed = Step1ActiveVeh->GetSignedForwardSpeedKmh();
			CaptureClipFrame(TEXT("5_reverse"));
			AdvancePhase(7);
		}
		break;

	case 7: // Reverse turn (S + D)
		OnVehicleThrottle(FInputActionValue(-1.0f));
		OnVehicleSteer(FInputActionValue(1.0f));
		Step1AccumYaw += dYaw;
		if (Step1PhaseTimer >= 2.5f)
		{
			Step1RevTurnYaw = Step1AccumYaw;
			CaptureClipFrame(TEXT("6_reverse_turn"));
			OnVehicleThrottle(FInputActionValue(0.0f));
			OnVehicleSteer(FInputActionValue(0.0f));
			OnVehicleHandbrakePressed();
			AdvancePhase(8);
		}
		break;

	case 8: // Stop & handbrake hold (2s brake settle + 2s drift check)
		OnVehicleThrottle(FInputActionValue(0.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		OnVehicleHandbrakePressed();
		if (Step1PhaseTimer >= 2.5f)
		{
			AdvancePhase(9);
		}
		break;

	case 9:
		OnVehicleHandbrakePressed();
		if (Step1PhaseTimer >= 2.0f)
		{
			Step1HoldDriftM = FVector::Dist2D(Step1StartPos, Step1ActiveVeh->GetActorLocation()) * 0.01f;
			Step1HoldSpeed = Step1ActiveVeh->GetSpeedKmh();
			const bool bPass = (Step1CfgCount == 1)
				&& (Step1FwdDistM > 5.0f && Step1FwdSpeed > 15.0f)
				&& (Step1RightYaw >= 85.0f)
				&& (Step1LeftYaw <= -85.0f)
				&& (Step1CircleYaw >= 355.0f)
				&& (Step1BrakeSpeed <= 3.5f)
				&& (Step1RevDispM < -2.0f && Step1RevSpeed < -5.0f)
				&& (FMath::Abs(Step1RevTurnYaw) >= 12.0f)
				&& (Step1HoldDriftM < 0.5f && Step1HoldSpeed < 1.5f)
				&& (Step1MinUpZ >= 0.80f)
				&& (Step1EnterExitOk == 20)
				&& Step1PoliceCleared;
			Step1AllPassed = Step1AllPassed && bPass;
			const FString Line = FString::Printf(
				TEXT("  {\"vehicle\":\"%s\",\"pass\":%s,\"cfg_count\":%d,\"fwd_dist_m\":%.2f,\"fwd_kmh\":%.1f,\"right90_yaw\":%.1f,\"left90_yaw\":%.1f,\"circle360_yaw\":%.1f,\"brake_sec\":%.2f,\"brake_kmh\":%.1f,\"rev_disp_m\":%.2f,\"rev_kmh\":%.1f,\"rev_turn_yaw\":%.1f,\"hold_drift_m\":%.2f,\"hold_kmh\":%.1f,\"min_up_z\":%.3f,\"enter_exit_ok\":%d,\"police_cleared\":%s}"),
				*Step1ActiveVeh->GetVehicleDisplayName(), bPass ? TEXT("true") : TEXT("false"), Step1CfgCount,
				Step1FwdDistM, Step1FwdSpeed, Step1RightYaw, Step1LeftYaw, Step1CircleYaw,
				Step1BrakeSec, Step1BrakeSpeed, Step1RevDispM, Step1RevSpeed, Step1RevTurnYaw,
				Step1HoldDriftM, Step1HoldSpeed, Step1MinUpZ, Step1EnterExitOk, Step1PoliceCleared ? TEXT("true") : TEXT("false"));
			Step1JsonLines.Add(Line);
			UE_LOG(LogHG, Display, TEXT("STEP1 %s"), *Line);
			Step1VehIdx++;
			BeginStep1Vehicle(Step1VehIdx);
		}
		break;
	}
}

void AHGPlayerController::OnStep1ScreenshotCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap)
{
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
	}
	TArray64<uint8> PngBytes;
	FImageUtils::PNGCompressImageArray(Width, Height, Bitmap, PngBytes);
	const bool bSaved = FFileHelper::SaveArrayToFile(PngBytes, *Step1PendingShotPath);
	UE_LOG(LogHG, Display, TEXT("STEP1_SHOT %s saved=%d (%dx%d, %lld bytes)"), *Step1PendingShotPath, bSaved ? 1 : 0, Width, Height, PngBytes.Num());
	Step1ShotPending = false;
}

void AHGPlayerController::FinishStep1DriveTest()
{
	bRunStep1DriveTest = false;
	const FString Report = FString::Printf(TEXT("{\n  \"all_passed\": %s,\n  \"vehicles\": [\n%s\n  ]\n}\n"),
		Step1AllPassed ? TEXT("true") : TEXT("false"), *FString::Join(Step1JsonLines, TEXT(",\n")));
	const FString ReportPath = (Step1OnlyVehIdx >= 0)
		? FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Docs/step1_vehicle_%d.json"), Step1OnlyVehIdx)
		: FString(TEXT("F:/Projects/HazaribaghGaliz/Docs/step1_vehicle_report.json"));
	FFileHelper::SaveStringToFile(Report, *ReportPath);
	UE_LOG(LogHG, Display, TEXT("STEP1 COMPLETE all_passed=%s saved=%s"), Step1AllPassed ? TEXT("true") : TEXT("false"), *ReportPath);
	if (Step1ActiveVeh) { Step1ActiveVeh->Destroy(); Step1ActiveVeh = nullptr; }
	if (Step1PadActor) { Step1PadActor->Destroy(); Step1PadActor = nullptr; }
	FPlatformMisc::RequestExit(false);
}

bool AHGPlayerController::VerifyFrameHasActor(AActor* Actor, const TCHAR* Label, FString& OutDiag) const
{
	if (!Actor) { OutDiag = TEXT("NULL"); return false; }
	if (Actor->IsHidden()) { OutDiag = TEXT("HIDDEN"); return false; }
	FVector Origin, Extents;
	Actor->GetActorBounds(true, Origin, Extents);
	FVector2D ScreenPos;
	const bool bProj = ProjectWorldLocationToScreen(Origin, ScreenPos, true);
	int32 VPX = 1280, VPY = 720;
	GetViewportSize(VPX, VPY);
	const bool bInScreen = bProj && ScreenPos.X >= 0 && ScreenPos.X <= VPX && ScreenPos.Y >= 0 && ScreenPos.Y <= VPY;
	FVector CamLoc; FRotator CamRot;
	GetPlayerViewPoint(CamLoc, CamRot);
	const float DistM = FVector::Dist(CamLoc, Origin) * 0.01f;
	const float DotFwd = FVector::DotProduct(CamRot.Vector(), (Origin - CamLoc).GetSafeNormal());
	OutDiag = FString::Printf(TEXT("%s dist=%.1fm dot=%.2f scr=(%.0f,%.0f/%dx%d) proj=%d"),
		Label, DistM, DotFwd, ScreenPos.X, ScreenPos.Y, VPX, VPY, bProj ? 1 : 0);
	return bInScreen && DotFwd > 0.25f && DistM < 80.0f;
}

void AHGPlayerController::StartJhandaDriveTest()
{
	UWorld* World = GetWorld();
	if (!World) return;

	// Pick the longest clear real road edge near Jhanda Chowk (within 350 m) so the 150 m test runs on a real street!
	const FVector Chowk(-33561.0f, 14398.0f, 0.0f);
	FVector RoadStart = Chowk + FVector(-1400.0f, -1200.0f, 6.0f);
	FVector RoadDir(1.0f, 0.0f, 0.0f);
	float BestLen = 0.0f;
	if (const UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
	{
		const auto& Nodes = City->GetRoadNodes();
		const auto& Edges = City->GetRoadEdges();
		for (const auto& E : Edges)
		{
			if (!Nodes.IsValidIndex(E.FromNodeIdx) || !Nodes.IsValidIndex(E.ToNodeIdx)) continue;
			const FVector A = Nodes[E.FromNodeIdx].Location;
			const FVector B = Nodes[E.ToNodeIdx].Location;
			if (FVector::Dist2D(A, Chowk) > 35000.0f) continue;
			const float Len = FVector::Dist2D(A, B);
			if (Len > BestLen)
			{
				BestLen = Len;
				RoadStart = FVector(A.X, A.Y, A.Z + 6.0f);
				RoadDir = (B - A).GetSafeNormal2D();
			}
		}
	}
	JhandaFwdDir = RoadDir;
	JhandaStartYaw = RoadDir.Rotation().Yaw;
	JhandaStartLoc = RoadStart;

	if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(World, AHGCityLoader::StaticClass())))
	{
		Loader->ForceStreamAroundLocation(RoadStart);
	}
	if (UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->SetTimePaused(true);
		Env->SetWeather(EHGWeatherType::Clear);
		Env->SetTimeOfDay(12.5f);
	}

	// Spawn player auto on the real road + one live traffic auto alongside (parallel lane)
	const FVector RightDir(-RoadDir.Y, RoadDir.X, 0.0f);
	JhandaAuto = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(FRotator(0.0f, JhandaStartYaw, 0.0f), RoadStart), EHGVehicleKind::AutoRickshaw);
	JhandaTrafficAuto = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(FRotator(0.0f, JhandaStartYaw, 0.0f), RoadStart + RightDir * 320.0f + RoadDir * 600.0f), EHGVehicleKind::AutoRickshaw);
	if (!JhandaAuto)
	{
		UE_LOG(LogHG, Error, TEXT("[JHANDA DRIVE] FAILED to spawn player AutoRickshaw!"));
		FPlatformMisc::RequestExitWithStatus(false, 1);
		return;
	}
	JhandaAuto->bIsTrafficAI = false;
	JhandaAuto->ResetPhysicsUprightZeroVelocity(RoadStart, JhandaStartYaw);
	if (JhandaTrafficAuto)
	{
		JhandaTrafficAuto->bIsTrafficAI = false;
		JhandaTrafficAuto->SetDriveInputs(0.35f, 0.0f, 0.0f, false);
	}

	if (CachedPlayerChar.IsValid())
	{
		JhandaAuto->TryEnterVehicle(CachedPlayerChar.Get());
		JhandaAuto->SetFirstPersonView(false);
		JhandaAuto->SnapChaseCameraBehind(this);
	}

	bRunJhandaDriveTest = true;
	JhandaPhase = 0;
	JhandaTimer = 0.0f;
	JhandaMaxSpeedKmh = JhandaMaxPitchDeg = JhandaMaxRollDeg = 0.0f;
	JhandaMinUpZ = 1.0f;
	JhandaDistM = JhandaLeftYaw = JhandaRightYaw = JhandaBrakeSpeed = JhandaRevDispM = JhandaRevSpeed = 0.0f;
	JhandaWheelContacts = JhandaTrafficWheelContacts = 0;
	JhandaTrafficMaxPitch = JhandaTrafficMaxRoll = 0.0f;
	JhandaLogLines.Reset();
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots"), true);
	UE_LOG(LogHG, Display, TEXT("[JHANDA DRIVE] Start on real road edge len=%.1fm pos=%s yaw=%.1f"), BestLen * 0.01f, *RoadStart.ToCompactString(), JhandaStartYaw);
	OnVehicleHandbrakeReleased();
}

void AHGPlayerController::TickJhandaDriveTest(float DeltaTime)
{
	if (!JhandaAuto || Step1ShotPending) return;
	const float Dt = FMath::Min(DeltaTime, 0.05f);
	JhandaTimer += Dt;

	const FRotator R = JhandaAuto->GetActorRotation();
	const float Spd = JhandaAuto->GetSpeedKmh();
	JhandaMaxSpeedKmh = FMath::Max(JhandaMaxSpeedKmh, Spd);
	JhandaMaxPitchDeg = FMath::Max(JhandaMaxPitchDeg, FMath::Abs(R.Pitch));
	JhandaMaxRollDeg  = FMath::Max(JhandaMaxRollDeg,  FMath::Abs(R.Roll));
	JhandaMinUpZ      = FMath::Min(JhandaMinUpZ,      JhandaAuto->GetActorUpVector().Z);
	if (UChaosWheeledVehicleMovementComponent* MC = Cast<UChaosWheeledVehicleMovementComponent>(JhandaAuto->GetVehicleMovementComponent()))
	{
		for (int32 i = 0; i < MC->GetNumWheels(); ++i)
		{
			if (MC->GetWheelState(i).bInContact) JhandaWheelContacts++;
		}
	}
	if (JhandaTrafficAuto)
	{
		const FRotator TR = JhandaTrafficAuto->GetActorRotation();
		JhandaTrafficMaxPitch = FMath::Max(JhandaTrafficMaxPitch, FMath::Abs(TR.Pitch));
		JhandaTrafficMaxRoll  = FMath::Max(JhandaTrafficMaxRoll,  FMath::Abs(TR.Roll));
		if (UChaosWheeledVehicleMovementComponent* TMC = Cast<UChaosWheeledVehicleMovementComponent>(JhandaTrafficAuto->GetVehicleMovementComponent()))
		{
			for (int32 i = 0; i < TMC->GetNumWheels(); ++i)
			{
				if (TMC->GetWheelState(i).bInContact) JhandaTrafficWheelContacts++;
			}
		}
		JhandaTrafficAuto->SetDriveInputs(0.28f, 0.0f, 0.0f, false);
	}
	SetControlRotation(FRotator(-12.0f, R.Yaw, 0.0f));

	auto Shot = [this](const TCHAR* Name)
	{
		if (GEngine && GEngine->GameViewport)
		{
			Step1ShotPending = true;
			Step1PendingShotPath = FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots/%s"), Name);
			GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
			GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnStep1ScreenshotCaptured);
			FScreenshotRequest::RequestScreenshot(TEXT("jhanda_drive_shot"), true, false);
		}
	};

	switch (JhandaPhase)
	{
	case 0: // Settle + capture BEFORE shot
		OnVehicleHandbrakePressed();
		if (JhandaTimer >= 0.8f)
		{
			Shot(TEXT("jhanda_drive_before.png"));
			OnVehicleHandbrakeReleased();
			JhandaStartLoc = JhandaAuto->GetActorLocation();
			JhandaPhase = 1; JhandaTimer = 0.0f;
		}
		break;
	case 1: // Drive straight toward 150 m (max 14s)
		OnVehicleThrottle(FInputActionValue(1.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		JhandaDistM = FVector::Dist2D(JhandaStartLoc, JhandaAuto->GetActorLocation()) * 0.01f;
		if (JhandaDistM >= 150.0f || JhandaTimer >= 14.0f)
		{
			JhandaPhase = 2; JhandaTimer = 0.0f; JhandaStartYaw = R.Yaw;
			Shot(TEXT("jhanda_drive_mid.png"));
		}
		break;
	case 2: // Turn left
		OnVehicleThrottle(FInputActionValue(0.6f));
		OnVehicleSteer(FInputActionValue(-0.9f));
		if (JhandaTimer >= 2.0f)
		{
			JhandaLeftYaw = FMath::FindDeltaAngleDegrees(JhandaStartYaw, R.Yaw);
			JhandaPhase = 3; JhandaTimer = 0.0f; JhandaStartYaw = R.Yaw;
		}
		break;
	case 3: // Turn right
		OnVehicleThrottle(FInputActionValue(0.6f));
		OnVehicleSteer(FInputActionValue(0.9f));
		if (JhandaTimer >= 2.0f)
		{
			JhandaRightYaw = FMath::FindDeltaAngleDegrees(JhandaStartYaw, R.Yaw);
			JhandaPhase = 4; JhandaTimer = 0.0f;
		}
		break;
	case 4: // Brake to stop
		OnVehicleThrottle(FInputActionValue(-1.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		if (JhandaAuto->GetSignedForwardSpeedKmh() <= 2.5f || JhandaTimer >= 4.5f)
		{
			JhandaBrakeSpeed = JhandaAuto->GetSignedForwardSpeedKmh();
			JhandaStartLoc = JhandaAuto->GetActorLocation();
			JhandaFwdDir = JhandaAuto->GetActorForwardVector();
			JhandaPhase = 5; JhandaTimer = 0.0f;
		}
		break;
	case 5: // Reverse
		OnVehicleThrottle(FInputActionValue(-1.0f));
		OnVehicleSteer(FInputActionValue(0.0f));
		if (JhandaTimer >= 2.5f)
		{
			JhandaRevDispM = FVector::DotProduct(JhandaAuto->GetActorLocation() - JhandaStartLoc, JhandaFwdDir) * 0.01f;
			JhandaRevSpeed = JhandaAuto->GetSignedForwardSpeedKmh();
			OnVehicleThrottle(FInputActionValue(0.0f));
			OnVehicleHandbrakePressed();
			JhandaPhase = 6; JhandaTimer = 0.0f;
		}
		break;
	case 6: // Exit auto & capture AFTER shot
		JhandaAuto->ExitVehicle();
		Shot(TEXT("jhanda_drive_after.png"));
		JhandaPhase = 7; JhandaTimer = 0.0f;
		break;
	case 7:
		if (JhandaTimer >= 0.8f)
		{
			FinishJhandaDriveTest();
		}
		break;
	}
}

void AHGPlayerController::FinishJhandaDriveTest()
{
	bRunJhandaDriveTest = false;
	const bool bPass = (JhandaDistM >= 50.0f) && (JhandaMaxSpeedKmh <= 65.0f) && (JhandaMinUpZ >= 0.85f) && (JhandaWheelContacts > 20) && (JhandaRevDispM < -1.0f);
	const FString Report = FString::Printf(
		TEXT("{\n  \"pass\": %s,\n  \"dist_m\": %.2f,\n  \"max_speed_kmh\": %.1f,\n  \"max_pitch_deg\": %.2f,\n  \"max_roll_deg\": %.2f,\n  \"min_up_z\": %.3f,\n  \"left_yaw_deg\": %.1f,\n  \"right_yaw_deg\": %.1f,\n  \"brake_kmh\": %.1f,\n  \"rev_disp_m\": %.2f,\n  \"rev_kmh\": %.1f,\n  \"wheel_contact_samples\": %d,\n  \"traffic_auto_spawned\": %s,\n  \"traffic_max_pitch_deg\": %.2f,\n  \"traffic_max_roll_deg\": %.2f,\n  \"traffic_wheel_contact_samples\": %d\n}\n"),
		bPass ? TEXT("true") : TEXT("false"),
		JhandaDistM, JhandaMaxSpeedKmh, JhandaMaxPitchDeg, JhandaMaxRollDeg, JhandaMinUpZ,
		JhandaLeftYaw, JhandaRightYaw, JhandaBrakeSpeed, JhandaRevDispM, JhandaRevSpeed, JhandaWheelContacts,
		JhandaTrafficAuto ? TEXT("true") : TEXT("false"), JhandaTrafficMaxPitch, JhandaTrafficMaxRoll, JhandaTrafficWheelContacts);
	FFileHelper::SaveStringToFile(Report, TEXT("F:/Projects/HazaribaghGaliz/Docs/jhanda_drive_report.json"));
	UE_LOG(LogHG, Display, TEXT("[JHANDA DRIVE DONE]\n%s"), *Report);
	FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
}

static FVector GP1VideoRoadOrigin = FVector::ZeroVector;

void AHGPlayerController::StartP1VideoCapture()
{
	UWorld* World = GetWorld();
	if (!World) return;
	// Pick the longest clear straight real road edge near Jhanda Chowk so the hero walks down the road,
	// enters the parked auto, and drives smoothly along the street (never jammed into the clock tower!)
	const FVector Chowk(-33561.0f, 14398.0f, 0.0f);
	FVector RoadStart = Chowk + FVector(-1400.0f, -1200.0f, 6.0f);
	FVector RoadDir(1.0f, 0.0f, 0.0f);
	float BestLen = 0.0f;
	if (const UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
	{
		const auto& Nodes = City->GetRoadNodes();
		const auto& Edges = City->GetRoadEdges();
		for (const auto& E : Edges)
		{
			if (!Nodes.IsValidIndex(E.FromNodeIdx) || !Nodes.IsValidIndex(E.ToNodeIdx)) continue;
			const FVector A = Nodes[E.FromNodeIdx].Location;
			const FVector B = Nodes[E.ToNodeIdx].Location;
			if (FVector::Dist2D(A, Chowk) > 35000.0f) continue;
			const float Len = FVector::Dist2D(A, B);
			if (Len > BestLen)
			{
				BestLen = Len;
				RoadStart = FVector(A.X, A.Y, A.Z + 6.0f);
				RoadDir = (B - A).GetSafeNormal2D();
			}
		}
	}
	const float RoadYaw = RoadDir.Rotation().Yaw;
	JhandaFwdDir = RoadDir;
	// Store road origin & exit flag locally so autopilot stays strictly on the asphalt centre line!
	GP1VideoRoadOrigin = RoadStart;
	const FVector StartWalkLoc = RoadStart - RoadDir * 350.0f + FVector(0.0f, 0.0f, 94.0f);
	const FVector AutoLoc = RoadStart + RoadDir * 450.0f;

	if (UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->SetTimePaused(true);
		Env->SetWeather(EHGWeatherType::Clear);
		Env->SetTimeOfDay(12.5f);
	}
	if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(World, AHGCityLoader::StaticClass())))
	{
		Loader->ForceStreamAroundLocation(RoadStart);
	}
	P1VideoAuto = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(FRotator(0.0f, RoadYaw, 0.0f), AutoLoc), EHGVehicleKind::AutoRickshaw);
	if (P1VideoAuto)
	{
		P1VideoAuto->bIsTrafficAI = false;
		P1VideoAuto->ResetPhysicsUprightZeroVelocity(AutoLoc, RoadYaw);
	}
	if (CachedPlayerChar.IsValid())
	{
		CachedPlayerChar->SetFirstPersonView(false);
		CachedPlayerChar->SetActorLocationAndRotation(StartWalkLoc, FRotator(0.0f, RoadYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	SetControlRotation(FRotator(-10.0f, RoadYaw, 0.0f));
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Temp/p1_video_frames"), true);
	bRunP1Video = true;
	P1VideoFrameIdx = 0;
	P1VideoElapsed = 0.0f;
	P1VideoNextFrameAt = 0.0f;
	P1VideoShotPending = false;
	P1VideoEnteredAuto = false;
	UE_LOG(LogHG, Display, TEXT("[P1 VIDEO] Recording 20s @ 10fps (%d frames) on real road len=%.1fm yaw=%.1f"), P1VideoMaxFrames, BestLen * 0.01f, RoadYaw);
}

void AHGPlayerController::TickP1VideoCapture(float DeltaTime)
{
	if (!bRunP1Video || P1VideoShotPending) return;
	const float Dt = FMath::Min(DeltaTime, 0.05f);
	P1VideoElapsed += Dt;

	// Script: 0..4.5s walk cleanly to parked auto (stop outside door); 4.5..5s enter; 5..15.5s follow road centre line; 15.5..17.5s brake; 17.5..20s exit & stand!
	if (!P1VideoEnteredAuto && P1VideoElapsed < 4.5f && CachedPlayerChar.IsValid())
	{
		const float DistToAuto = P1VideoAuto ? FVector::Dist2D(CachedPlayerChar->GetActorLocation(), P1VideoAuto->GetActorLocation()) : 500.0f;
		if (DistToAuto > 260.0f)
		{
			const FVector WalkDir = P1VideoAuto ? (P1VideoAuto->GetActorLocation() - CachedPlayerChar->GetActorLocation()).GetSafeNormal2D() : JhandaFwdDir;
			CachedPlayerChar->AddMovementInput(WalkDir, 0.85f);
		}
		SetControlRotation(FRotator(-10.0f, JhandaFwdDir.Rotation().Yaw, 0.0f));
	}
	else if (!P1VideoEnteredAuto && P1VideoAuto && CachedPlayerChar.IsValid())
	{
		P1VideoAuto->TryEnterVehicle(CachedPlayerChar.Get());
		P1VideoAuto->SetFirstPersonView(false);
		P1VideoAuto->SnapChaseCameraBehind(this);
		P1VideoEnteredAuto = true;
		OnVehicleHandbrakeReleased();
	}
	else if (P1VideoEnteredAuto && P1VideoAuto)
	{
		if (P1VideoElapsed < 15.5f)
		{
			// Closed-loop steering along the exact road centre line -> NEVER leaves the asphalt!
			const FVector Pos = P1VideoAuto->GetActorLocation();
			const float Proj = FVector::DotProduct(Pos - GP1VideoRoadOrigin, JhandaFwdDir);
			const FVector LookTarget = GP1VideoRoadOrigin + JhandaFwdDir * (Proj + 850.0f);
			const float DesiredYaw = (LookTarget - Pos).GetSafeNormal2D().Rotation().Yaw;
			const float YawErr = FMath::FindDeltaAngleDegrees(P1VideoAuto->GetActorRotation().Yaw, DesiredYaw);
			OnVehicleThrottle(FInputActionValue(0.68f));
			OnVehicleSteer(FInputActionValue(FMath::Clamp(YawErr / 28.0f, -0.55f, 0.55f)));
			SetControlRotation(FRotator(-11.0f, P1VideoAuto->GetActorRotation().Yaw, 0.0f));
		}
		else if (P1VideoElapsed < 17.5f)
		{
			OnVehicleThrottle(FInputActionValue(0.0f));
			OnVehicleSteer(FInputActionValue(0.0f));
			OnVehicleHandbrakePressed();
			SetControlRotation(FRotator(-11.0f, P1VideoAuto->GetActorRotation().Yaw, 0.0f));
		}
		else if (GetPawn() == P1VideoAuto)
		{
			P1VideoAuto->ExitVehicle();
			if (CachedPlayerChar.IsValid())
			{
				CachedPlayerChar->SetFirstPersonView(false);
			}
		}
		else
		{
			SetControlRotation(FRotator(-10.0f, JhandaFwdDir.Rotation().Yaw, 0.0f));
		}
	}

	if (P1VideoElapsed >= P1VideoNextFrameAt && P1VideoFrameIdx < P1VideoMaxFrames)
	{
		P1VideoNextFrameAt += 0.10f; // 10 fps -> 200 frames = 20.0s
		if (GEngine && GEngine->GameViewport)
		{
			P1VideoShotPending = true;
			GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
			GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnVideoFrameCaptured);
			FScreenshotRequest::RequestScreenshot(TEXT("p1_vid_frame"), false, false);
		}
	}
}

void AHGPlayerController::OnVideoFrameCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap)
{
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
	}
	TArray64<uint8> PngBytes;
	FImageUtils::PNGCompressImageArray(Width, Height, Bitmap, PngBytes);
	const FString FramePath = FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Temp/p1_video_frames/frame_%04d.png"), P1VideoFrameIdx);
	FFileHelper::SaveArrayToFile(PngBytes, *FramePath);
	P1VideoFrameIdx++;
	P1VideoShotPending = false;
	if (P1VideoFrameIdx >= P1VideoMaxFrames)
	{
		bRunP1Video = false;
		UE_LOG(LogHG, Display, TEXT("[P1 VIDEO] Finished capturing %d frames."), P1VideoFrameIdx);
		FPlatformMisc::RequestExit(false);
	}
}

void AHGPlayerController::OnSwitchHero()
{
	if (!bIsInGameplay || bIsPaused || bWorldMapOpen) return;
	UHGPartySubsystem* Party = GetWorld() ? GetWorld()->GetSubsystem<UHGPartySubsystem>() : nullptr;
	if (!Party) return;
	FString BlockedReason;
	if (!Party->TrySwitchHero(this, BlockedReason, false))
	{
		ShowToastBanner(FString::Printf(TEXT("Switch blocked: %s"), *BlockedReason));
	}
	else if (AHGPlayerCharacter* H = Party->GetActiveHero())
	{
		ShowToastBanner(FString::Printf(TEXT("Active hero: %s"), *H->GetHeroDisplayName()));
	}
}

void AHGPlayerController::StartHeroSwitchTest()
{
	UWorld* World = GetWorld();
	UHGPartySubsystem* Party = World ? World->GetSubsystem<UHGPartySubsystem>() : nullptr;
	if (!World || !Party) { FPlatformMisc::RequestExitWithStatus(false, 1); return; }

	Party->EnsurePartyInitialized(this, CachedPlayerChar.Get());
	const FVector Chowk(-33561.0f, 14398.0f, 0.0f);
	const FVector RishiPos(-34580.0f, 14160.0f, 98.0f);
	const FVector KishuPos(-34480.0f, 14320.0f, 98.0f);

	if (UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->SetTimePaused(true);
		Env->SetWeather(EHGWeatherType::Clear);
		Env->SetTimeOfDay(12.5f); // Clear noon daylight to inspect arms, clothes, hair & moire cleanly!
	}
	if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(World, AHGCityLoader::StaticClass())))
	{
		Loader->ForceStreamAroundLocation(Chowk);
	}
	if (AHGPlayerCharacter* R = Party->GetHeroPawn(EHGHeroId::Rishi))
	{
		R->SetFirstPersonView(false);
		R->SetActorLocationAndRotation(RishiPos, FRotator(0.0f, 15.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (AHGPlayerCharacter* K = Party->GetHeroPawn(EHGHeroId::Kishu))
	{
		K->SetFirstPersonView(false);
		K->SetActorLocationAndRotation(KishuPos, FRotator(0.0f, -15.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	SetControlRotation(FRotator(-8.0f, 15.0f, 0.0f));
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Temp/switch_video_frames"), true);
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots"), true);
	bRunHeroSwitchTest = true;
	HeroSwitchStep = 0;
	HeroSwitchTimer = 0.0f;
	SwitchVidFrame = 0;
	bSwitchVidPending = false;
	UE_LOG(LogHG, Display, TEXT("[HERO SWITCH TEST] Starting dual-hero showcase + 200-switch stress + save/load test!"));
}

void AHGPlayerController::TickHeroSwitchTest(float DeltaTime)
{
	if (!bRunHeroSwitchTest || bSwitchVidPending) return;
	UWorld* World = GetWorld();
	UHGPartySubsystem* Party = World ? World->GetSubsystem<UHGPartySubsystem>() : nullptr;
	if (!World || !Party) return;
	HeroSwitchTimer += FMath::Min(DeltaTime, 0.05f);

	auto TakeShot = [this](const FString& Path)
	{
		if (GEngine && GEngine->GameViewport)
		{
			bSwitchVidPending = true;
			PendingHeroShot = Path;
			GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
			GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnHeroSwitchFrameCaptured);
			FScreenshotRequest::RequestScreenshot(TEXT("hero_switch_shot"), true, false);
		}
	};

	if (HeroSwitchStep == 0 && HeroSwitchTimer >= 2.0f)
	{
		TakeShot(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots/heroes_rishi_and_kishu.png"));
		HeroSwitchStep = 10; HeroSwitchTimer = 0.0f;
	}
	else if (HeroSwitchStep >= 10 && HeroSwitchStep <= 15 && HeroSwitchTimer >= 0.45f)
	{
		// Exact front / side / back verification of BOTH Idle (10..12) and Walk (13..15)!
		AHGPlayerCharacter* R = Party->GetHeroPawn(EHGHeroId::Rishi);
		AHGPlayerCharacter* K = Party->GetHeroPawn(EHGHeroId::Kishu);
		if (R && K)
		{
			const bool bIsWalk = (HeroSwitchStep >= 13);
			if (bIsWalk)
			{
				R->SetActorTickEnabled(false);
				K->SetActorTickEnabled(false);
				// Mid-stride voxel walk pose for visual verification of both heroes
				auto SetWalkPose = [](AHGPlayerCharacter* C, float Stride)
				{
					if (!C) return;
					if (USceneComponent* LL = Cast<USceneComponent>(C->GetDefaultSubobjectByName(TEXT("LeftLegPivot"))))  LL->SetRelativeRotation(FRotator(Stride, 0.f, 0.f));
					if (USceneComponent* RL = Cast<USceneComponent>(C->GetDefaultSubobjectByName(TEXT("RightLegPivot")))) RL->SetRelativeRotation(FRotator(-Stride, 0.f, 0.f));
					if (USceneComponent* LA = Cast<USceneComponent>(C->GetDefaultSubobjectByName(TEXT("LeftArmPivot"))))  LA->SetRelativeRotation(FRotator(-Stride * 0.85f, 0.f, 0.f));
					if (USceneComponent* RA = Cast<USceneComponent>(C->GetDefaultSubobjectByName(TEXT("RightArmPivot")))) RA->SetRelativeRotation(FRotator(Stride * 0.85f, 0.f, 0.f));
				};
				SetWalkPose(R, 30.0f);
				SetWalkPose(K, -28.0f);
			}
			const int32 AngleIdx = (HeroSwitchStep - 10) % 3; // 0=front, 1=side, 2=back
			const FVector Mid = (R->GetActorLocation() + K->GetActorLocation()) * 0.5f + FVector(0.0f, 0.0f, 8.0f);
			const FVector Fwd = R->GetActorForwardVector();
			const FVector Right = R->GetActorRightVector();
			const FVector Offset = (AngleIdx == 0) ? (Fwd * 310.0f) : ((AngleIdx == 1) ? (Right * 340.0f) : (-Fwd * 310.0f));
			const FVector CamPos = Mid + Offset + FVector(0.0f, 0.0f, 32.0f);
			const FRotator LookRot = (Mid - CamPos).Rotation();
			ACameraActor* PoseCam = Cast<ACameraActor>(UGameplayStatics::GetActorOfClass(World, ACameraActor::StaticClass()));
			if (!PoseCam) PoseCam = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CamPos, LookRot);
			if (PoseCam)
			{
				PoseCam->SetActorLocationAndRotation(CamPos, LookRot);
				SetViewTargetWithBlend(PoseCam, 0.0f);
			}
			const TCHAR* AngName = (AngleIdx == 0) ? TEXT("front") : ((AngleIdx == 1) ? TEXT("side") : TEXT("back"));
			TakeShot(FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots/pose_%s_%s.png"), bIsWalk ? TEXT("walk") : TEXT("idle"), AngName));
		}
		HeroSwitchStep++; HeroSwitchTimer = 0.0f;
	}
	else if (HeroSwitchStep == 16 && HeroSwitchTimer >= 0.4f)
	{
		if (AHGPlayerCharacter* R = Party->GetHeroPawn(EHGHeroId::Rishi)) { R->SetActorTickEnabled(true); }
		if (AHGPlayerCharacter* K = Party->GetHeroPawn(EHGHeroId::Kishu)) { K->SetActorTickEnabled(true); }
		// Test real far-switch rise -> move -> drop camera arc (Kishu moved 85 m away!)
		if (AHGPlayerCharacter* K = Party->GetHeroPawn(EHGHeroId::Kishu))
		{
			K->SetActorLocation(K->GetActorLocation() + FVector(8500.0f, 0.0f, 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		FString Reason;
		Party->TrySwitchHero(this, Reason, false); // fires real 1.9s aerial camera arc!
		HeroSwitchStep = 17; HeroSwitchTimer = 0.0f;
	}
	else if (HeroSwitchStep == 17 && HeroSwitchTimer >= 0.90f)
	{
		TakeShot(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots/far_switch_mid.png"));
		HeroSwitchStep = 18; HeroSwitchTimer = 0.0f;
	}
	else if (HeroSwitchStep == 18 && HeroSwitchTimer >= 1.25f)
	{
		// Restore heroes together beside Jhanda Chowk & continue normal switch test
		if (AHGPlayerCharacter* R = Party->GetHeroPawn(EHGHeroId::Rishi))
		{
			R->SetActorLocationAndRotation(FVector(-34580.0f, 14160.0f, 98.0f), FRotator(0.0f, 15.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (AHGPlayerCharacter* K = Party->GetHeroPawn(EHGHeroId::Kishu))
		{
			K->SetActorLocationAndRotation(FVector(-34480.0f, 14320.0f, 98.0f), FRotator(0.0f, -15.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (AHGPlayerCharacter* Active = Party->GetActiveHero())
		{
			SetViewTargetWithBlend(Active, 0.0f);
		}
		HeroSwitchStep = 1; HeroSwitchTimer = 0.0f;
	}
	else if (HeroSwitchStep == 1 && HeroSwitchTimer >= 0.4f)
	{
		if (Party->GetActiveHeroId() != EHGHeroId::Kishu) OnSwitchHero(); // Guarantee Kishu is active!
		HeroSwitchStep = 2; HeroSwitchTimer = 0.0f;
	}
	else if (HeroSwitchStep == 2 && HeroSwitchTimer >= 1.2f)
	{
		TakeShot(TEXT("F:/Projects/HazaribaghGaliz/Docs/screenshots/hero_kishu_active.png"));
		HeroSwitchStep = 3; HeroSwitchTimer = 0.0f;
	}
	else if (HeroSwitchStep == 3)
	{
		// Record 60 short-video frames (6s @ 10fps) switching Rishi <-> Kishu every 15 frames!
		if (SwitchVidFrame < 60 && HeroSwitchTimer >= 0.10f)
		{
			HeroSwitchTimer = 0.0f;
			if (SwitchVidFrame == 15 || SwitchVidFrame == 30 || SwitchVidFrame == 45)
			{
				OnSwitchHero();
			}
			TakeShot(FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Temp/switch_video_frames/sw_%04d.png"), SwitchVidFrame));
			SwitchVidFrame++;
		}
		else if (SwitchVidFrame >= 60)
		{
			HeroSwitchStep = 4; HeroSwitchTimer = 0.0f;
		}
	}
	else if (HeroSwitchStep == 4)
	{
		// Run 200-switch stress test across on-foot, auto, night, rain, and wanted chase!
		UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>();
		UHGWantedDirectorSubsystem* Wanted = World->GetSubsystem<UHGWantedDirectorSubsystem>();
		AHGVehicleBase* TestAuto = AHGVehicleBase::SpawnConfiguredVehicle(
			World, FTransform(FRotator(0.0f, 15.0f, 0.0f), FVector(-34300.0f, 14100.0f, 6.0f)), EHGVehicleKind::AutoRickshaw);

		int32 OkCount = 0;
		bool bLostHero = false, bFellThrough = false;
		for (int32 i = 0; i < 200; ++i)
		{
			if (i == 40 && Env) { Env->SetTimeOfDay(22.5f); Env->SetWeather(EHGWeatherType::Rain); }
			if (i == 80 && Wanted) { Wanted->ForceWantedStars(3); }
			if (i == 120 && TestAuto && Party->GetActiveHero()) { TestAuto->TryEnterVehicle(Party->GetActiveHero()); }
			if (i == 160 && TestAuto) { TestAuto->ExitVehicle(); }

			FString Reason;
			if (Party->TrySwitchHero(this, Reason, true)) OkCount++;
			AHGPlayerCharacter* R = Party->GetHeroPawn(EHGHeroId::Rishi);
			AHGPlayerCharacter* K = Party->GetHeroPawn(EHGHeroId::Kishu);
			if (!R || !K) { bLostHero = true; break; }
			if (!R->GetCurrentVehicle() && R->GetActorLocation().Z < -50.0f) bFellThrough = true;
			if (!K->GetCurrentVehicle() && K->GetActorLocation().Z < -50.0f) bFellThrough = true;
		}

		// Test v2 save/load as Rishi, then as Kishu, plus legacy v1 save migration!
		bool bSaveRishiOk = false, bSaveKishuOk = false, bLegacyMigOk = false;
		if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
		{
			FString Ign;
			if (Party->GetActiveHeroId() != EHGHeroId::Rishi) Party->TrySwitchHero(this, Ign, true);
			bSaveRishiOk = GI->SaveGameToSlotIndex(1) && GI->LoadGameFromSlotIndex(1) && (Party->GetActiveHeroId() == EHGHeroId::Rishi);

			if (Party->GetActiveHeroId() != EHGHeroId::Kishu) Party->TrySwitchHero(this, Ign, true);
			bSaveKishuOk = GI->SaveGameToSlotIndex(2) && GI->LoadGameFromSlotIndex(2) && (Party->GetActiveHeroId() == EHGHeroId::Kishu);

			// Simulate legacy v1 save with invalid KishuState
			if (UHGSaveGame* OldSave = Cast<UHGSaveGame>(UGameplayStatics::CreateSaveGameObject(UHGSaveGame::StaticClass())))
			{
				OldSave->SaveVersion = 1;
				OldSave->PlayerLocation = FVector(-34580.0f, 14160.0f, 100.0f);
				OldSave->KishuState.bValid = false;
				OldSave->RishiState.bValid = false;
				UGameplayStatics::SaveGameToSlot(OldSave, TEXT("HG_SaveSlot_0"), 0);
				bLegacyMigOk = GI->LoadGameFromSlotIndex(0) && (Party->GetHeroPawn(EHGHeroId::Kishu) != nullptr)
					&& FVector::Dist2D(Party->GetHeroPawn(EHGHeroId::Rishi)->GetActorLocation(), Party->GetHeroPawn(EHGHeroId::Kishu)->GetActorLocation()) < 600.0f;
			}
		}

		const bool bAllPass = (OkCount == 200) && !bLostHero && !bFellThrough && bSaveRishiOk && bSaveKishuOk && bLegacyMigOk;
		const FString Report = FString::Printf(
			TEXT("{\n  \"pass\": %s,\n  \"switches_ok\": %d,\n  \"lost_hero\": %s,\n  \"fell_through\": %s,\n  \"save_load_rishi\": %s,\n  \"save_load_kishu\": %s,\n  \"legacy_v1_migration\": %s,\n  \"switch_video_frames\": %d\n}\n"),
			bAllPass ? TEXT("true") : TEXT("false"), OkCount,
			bLostHero ? TEXT("true") : TEXT("false"), bFellThrough ? TEXT("true") : TEXT("false"),
			bSaveRishiOk ? TEXT("true") : TEXT("false"), bSaveKishuOk ? TEXT("true") : TEXT("false"),
			bLegacyMigOk ? TEXT("true") : TEXT("false"), SwitchVidFrame);
		FFileHelper::SaveStringToFile(Report, TEXT("F:/Projects/HazaribaghGaliz/Docs/hero_switch_report.json"));
		UE_LOG(LogHG, Display, TEXT("[HERO SWITCH TEST DONE]\n%s"), *Report);
		if (TestAuto) TestAuto->Destroy();
		bRunHeroSwitchTest = false;
		FPlatformMisc::RequestExitWithStatus(false, bAllPass ? 0 : 1);
	}
}

void AHGPlayerController::OnHeroSwitchFrameCaptured(int32 Width, int32 Height, const TArray<FColor>& Bitmap)
{
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
	}
	TArray64<uint8> PngBytes;
	FImageUtils::PNGCompressImageArray(Width, Height, Bitmap, PngBytes);
	const FString OutPath = bCloseupsShotPending ? PendingCloseupShot
		: (bPlayShotPending ? PendingPlayShot : (bCity8ShotPending ? PendingCity8Shot : PendingHeroShot));
	FFileHelper::SaveArrayToFile(PngBytes, *OutPath);
	bSwitchVidPending = false;
	bCity8ShotPending = false;
	bCloseupsShotPending = false;
	bPlayShotPending = false;
}

void AHGPlayerController::StartCity8Test()
{
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Docs/city8"), true);
	bRunCity8Test = true;
	City8Idx = 0;
	City8Timer = 0.0f;
	City8FpsFrames = 0;
	City8FpsAccum = 0.0f;
	City8FpsLines.Empty();
	if (UWorld* W = GetWorld())
	{
		if (UHGEnvironmentSubsystem* Env = W->GetSubsystem<UHGEnvironmentSubsystem>())
		{
			Env->SetTimeOfDay(13.0f);
			Env->SetWeather(EHGWeatherType::Clear);
		}
		City8Cam = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector(-34400.0f, 13400.0f, 340.0f), FRotator(-10.0f, 50.0f, 0.0f));
	}
}

void AHGPlayerController::TickCity8Test(float DeltaTime)
{
	if (!bRunCity8Test || bCity8ShotPending) return;
	struct FCitySpot { const TCHAR* Name; FVector PlayerLoc; FVector CamOffset; FRotator CamRot; bool bLogFps; };
	static const FCitySpot Spots[] = {
		{ TEXT("01_jhanda_chowk"), FVector(-34400, 14100, 100),  FVector::ZeroVector, FRotator(-6, 18, 0),   true  },
		{ TEXT("02_bus_stand"),    FVector(-17289, 64850, 100),  FVector::ZeroVector, FRotator(-5, 90, 0),   false },
		{ TEXT("03_jheel"),        FVector(19200, -83800, 100),  FVector::ZeroVector, FRotator(-8, 0, 0),    true  },
		{ TEXT("04_canary_hill"),  FVector(211600, -7752, 100),  FVector::ZeroVector, FRotator(-4, 0, 0),    false },
		{ TEXT("05_bara_bazar"),   FVector(-59600, 5538, 100),   FVector::ZeroVector, FRotator(-5, 0, 0),    false },
		{ TEXT("06_matwari"),      FVector(101701, 79500, 100),  FVector::ZeroVector, FRotator(-5, 90, 0),   false },
		{ TEXT("07_village"),      FVector(-155000, -145000, 100), FVector::ZeroVector, FRotator(-6, 35, 0), false },
		{ TEXT("08_highway"),      FVector(195266, -400915, 100), FVector::ZeroVector, FRotator(-5, 15, 0),  true  },
	};
	constexpr int32 NumSpots = UE_ARRAY_COUNT(Spots);
	if (City8Idx >= NumSpots)
	{
		FString Out = TEXT("{\n  \"fps\": [\n");
		for (int32 i = 0; i < City8FpsLines.Num(); ++i)
		{
			Out += TEXT("    ") + City8FpsLines[i] + (i + 1 < City8FpsLines.Num() ? TEXT(",\n") : TEXT("\n"));
		}
		Out += TEXT("  ]\n}\n");
		FFileHelper::SaveStringToFile(Out, TEXT("F:/Projects/HazaribaghGaliz/Docs/city8_fps.json"));
		UE_LOG(LogHG, Display, TEXT("[CITY8 TEST DONE]\n%s"), *Out);
		bRunCity8Test = false;
		FPlatformMisc::RequestExitWithStatus(false, 0);
		return;
	}

	const FCitySpot& S = Spots[City8Idx];
	if (City8Timer == 0.0f)
	{
		if (APawn* P = GetPawn())
		{
			P->SetActorLocationAndRotation(S.PlayerLoc, FRotator(0.0f, S.CamRot.Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			SetControlRotation(S.CamRot);
			// Normal player-height third-person camera (with CameraBoom collision test active!)
			SetViewTargetWithBlend(P, 0.0f);
		}
		City8FpsFrames = 0;
		City8FpsAccum = 0.0f;
	}
	City8Timer += DeltaTime;
	if (City8Timer > 1.0f)
	{
		City8FpsFrames++;
		City8FpsAccum += DeltaTime;
	}
	if (City8Timer >= 3.2f)
	{
		if (S.bLogFps && City8FpsAccum > 0.0f)
		{
			const float Fps = City8FpsFrames / City8FpsAccum;
			City8FpsLines.Add(FString::Printf(TEXT("{\"place\":\"%s\",\"fps\":%.1f,\"frames\":%d}"), S.Name, Fps, City8FpsFrames));
			UE_LOG(LogHG, Display, TEXT("[CITY8 FPS] %s = %.1f fps (%d frames)"), S.Name, Fps, City8FpsFrames);
		}
		if (GEngine && GEngine->GameViewport)
		{
			PendingCity8Shot = FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Docs/city8/%s.png"), S.Name);
			bCity8ShotPending = true;
			GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
			GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnHeroSwitchFrameCaptured);
			FScreenshotRequest::RequestScreenshot(false);
		}
		City8Idx++;
		City8Timer = 0.0f;
	}
}

void AHGPlayerController::StartCharOnlyCloseups()
{
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Docs/char_only/closeups"), true);
	bRunCharOnlyCloseups = true;
	CloseupsStep = 0;
	CloseupsTimer = 0.0f;
	bCloseupsShotPending = false;
	if (UWorld* W = GetWorld())
	{
		if (UHGEnvironmentSubsystem* Env = W->GetSubsystem<UHGEnvironmentSubsystem>())
		{
			Env->SetTimePaused(true);
			Env->SetTimeOfDay(11.5f);
			Env->SetWeather(EHGWeatherType::Clear);
		}
		const FVector Base(2550000.0f, 0.0f, 0.0f);
		CloseupsCam = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Base + FVector(300.0f, 0.0f, 120.0f), FRotator(0.0f, 180.0f, 0.0f));

		// Spawn crowd woman & man cleanly offset to the side on the open pad, facing sun (-X = Yaw 180).
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		CloseupsWoman = W->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), Base + FVector(0.0f, 1000.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f), SP);
		if (CloseupsWoman)
		{
			CloseupsWoman->InitializeNPC(EHGFaction::Civilian, TEXT("civ_woman_saree_0"), TEXT("Sunita Devi"), TEXT("Citizen"));
			CloseupsWoman->SetActorTickEnabled(false);
		}
		CloseupsMan = W->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), Base + FVector(0.0f, 1500.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f), SP);
		if (CloseupsMan)
		{
			CloseupsMan->InitializeNPC(EHGFaction::Civilian, TEXT("civ_man_0"), TEXT("Ramesh Prasad"), TEXT("Citizen"));
			if (CloseupsMan->IsFemaleCharacter())
			{
				CloseupsMan->InitializeNPC(EHGFaction::Civilian, TEXT("civ_man_1"), TEXT("Ramesh Prasad"), TEXT("Citizen"));
			}
			CloseupsMan->SetActorTickEnabled(false);
		}

		CloseupsBike = AHGVehicleBase::SpawnConfiguredVehicle(W, FTransform(FRotator(0.0f, 0.0f, 0.0f), Base + FVector(0.0f, 2200.0f, 6.0f)), EHGVehicleKind::Bike);
		if (CloseupsBike)
		{
			CloseupsBike->SetKinematicAIMode(true);
		}

		CloseupsAuto = AHGVehicleBase::SpawnConfiguredVehicle(W, FTransform(FRotator(0.0f, 0.0f, 0.0f), Base + FVector(0.0f, 3000.0f, 6.0f)), EHGVehicleKind::AutoRickshaw);
		if (CloseupsAuto)
		{
			CloseupsAuto->bIsTrafficAI = true;
			CloseupsAuto->SetKinematicAIMode(true);
		}
	}
}

void AHGPlayerController::TickCharOnlyCloseups(float DeltaTime)
{
	if (!bRunCharOnlyCloseups || bCloseupsShotPending) return;
	UWorld* W = GetWorld();
	if (!W) return;

	const FVector Base(2550000.0f, 0.0f, 0.0f);
	auto AimCam = [this](const FVector& CamLoc, const FVector& TargetLoc)
	{
		if (!CloseupsCam) return;
		CloseupsCam->SetActorLocationAndRotation(CamLoc, (TargetLoc - CamLoc).Rotation());
		SetViewTargetWithBlend(CloseupsCam, 0.0f);
	};
	auto Shoot = [this](const TCHAR* Name)
	{
		if (GEngine && GEngine->GameViewport)
		{
			PendingCloseupShot = FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Docs/char_only/closeups/%s.png"), Name);
			bCloseupsShotPending = true;
			GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
			GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnHeroSwitchFrameCaptured);
			FScreenshotRequest::RequestScreenshot(false);
			UE_LOG(LogHG, Display, TEXT("[CHARONLY CLOSEUP] Captured %s"), *PendingCloseupShot);
		}
	};

	if (CloseupsStep >= 9)
	{
		UE_LOG(LogHG, Display, TEXT("[CHARONLY CLOSEUPS DONE] 9 shots saved"));
		bRunCharOnlyCloseups = false;
		FPlatformMisc::RequestExitWithStatus(false, 0);
		return;
	}

	if (CloseupsTimer == 0.0f)
	{
		UHGPartySubsystem* Party = W->GetSubsystem<UHGPartySubsystem>();
		switch (CloseupsStep)
		{
		case 0: // 01_rishi_front (sunlit face facing -X)
			if (Party && Party->GetActiveHeroId() != EHGHeroId::Rishi)
			{
				FString Err;
				Party->TrySwitchHero(this, Err, true);
			}
			if (APawn* P = GetPawn())
			{
				P->SetActorLocationAndRotation(Base + FVector(0.0f, 0.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				AimCam(P->GetActorLocation() + FVector(-215.0f, 35.0f, 18.0f), P->GetActorLocation() + FVector(0.0f, 0.0f, 8.0f));
			}
			break;
		case 1: // 02_rishi_back
			if (APawn* P = GetPawn())
			{
				P->SetActorLocationAndRotation(Base + FVector(0.0f, 0.0f, 100.0f), FRotator(0.0f, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				AimCam(P->GetActorLocation() + FVector(-215.0f, -35.0f, 18.0f), P->GetActorLocation() + FVector(0.0f, 0.0f, 8.0f));
			}
			break;
		case 2: // 03_kishu_front (sunlit face facing -X — proves zero legacy cube head!)
			if (Party && Party->GetActiveHeroId() != EHGHeroId::Kishu)
			{
				FString Err;
				Party->TrySwitchHero(this, Err, true);
			}
			if (APawn* P = GetPawn())
			{
				P->SetActorLocationAndRotation(Base + FVector(0.0f, 450.0f, 100.0f), FRotator(0.0f, 180.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				AimCam(P->GetActorLocation() + FVector(-215.0f, 35.0f, 18.0f), P->GetActorLocation() + FVector(0.0f, 0.0f, 8.0f));
			}
			break;
		case 3: // 04_crowd_woman_front
			if (CloseupsWoman)
			{
				const FVector Loc = CloseupsWoman->GetActorLocation();
				AimCam(Loc + FVector(-215.0f, 35.0f, 15.0f), Loc + FVector(0.0f, 0.0f, 5.0f));
			}
			break;
		case 4: // 05_crowd_man_front
			if (CloseupsMan)
			{
				const FVector Loc = CloseupsMan->GetActorLocation();
				AimCam(Loc + FVector(-215.0f, 35.0f, 15.0f), Loc + FVector(0.0f, 0.0f, 5.0f));
			}
			break;
		case 5: // 06_bike_rishi_back
			if (Party && Party->GetActiveHeroId() != EHGHeroId::Rishi)
			{
				FString Err;
				Party->TrySwitchHero(this, Err, true);
			}
			if (CloseupsBike)
			{
				AHGPlayerCharacter* Rishi = Party ? Party->GetHeroPawn(EHGHeroId::Rishi) : CachedPlayerChar.Get();
				CloseupsBike->SetKinematicAIMode(false);
				CloseupsBike->ResetPhysicsUprightZeroVelocity(Base + FVector(0.0f, 2200.0f, 6.0f), 0.0f);
				if (Rishi) CloseupsBike->TryEnterVehicle(Rishi);
				CloseupsBike->SetFirstPersonView(false);
				CloseupsBike->SetKinematicAIMode(true);
				const FVector Loc = CloseupsBike->GetActorLocation();
				AimCam(Loc + FVector(-260.0f, -45.0f, 130.0f), Loc + FVector(0.0f, 0.0f, 92.0f));
			}
			break;
		case 6: // 07_bike_rishi_side
			if (CloseupsBike)
			{
				const FVector Loc = CloseupsBike->GetActorLocation();
				AimCam(Loc + FVector(10.0f, 240.0f, 108.0f), Loc + FVector(0.0f, 0.0f, 88.0f));
			}
			break;
		case 7: // 08_auto_occupants_side (sunlit side)
			if (CloseupsBike && GetPawn() == CloseupsBike)
			{
				CloseupsBike->ExitVehicle();
			}
			if (CloseupsAuto)
			{
				const FVector Loc = CloseupsAuto->GetActorLocation();
				AimCam(Loc + FVector(20.0f, -260.0f, 118.0f), Loc + FVector(-15.0f, 0.0f, 92.0f));
			}
			break;
		case 8: // 09_cockpit_fpp (Rishi inside bike in FPP [V] — verify head is hidden!)
			if (CloseupsBike)
			{
				AHGPlayerCharacter* Rishi = Party ? Party->GetHeroPawn(EHGHeroId::Rishi) : CachedPlayerChar.Get();
				CloseupsBike->SetKinematicAIMode(false);
				if (Rishi) CloseupsBike->TryEnterVehicle(Rishi);
				CloseupsBike->SetFirstPersonView(true);
				CloseupsBike->SnapChaseCameraBehind(this);
				SetViewTargetWithBlend(CloseupsBike, 0.0f);
				UE_LOG(LogHG, Display, TEXT("[CHARONLY FPP] LegacyVisible=%d LowPolyHeadVisible=%d BikeSeatVisible=%d"),
					CloseupsBike->IsAnyLegacyDriverMeshVisible() ? 1 : 0,
					CloseupsBike->IsLowPolyDriverHeadVisible() ? 1 : 0,
					CloseupsBike->IsDriverSeatMeshVisible() ? 1 : 0);
			}
			break;
		}
	}

	CloseupsTimer += DeltaTime;
	if (CloseupsTimer >= 1.4f)
	{
		static const TCHAR* Names[9] = {
			TEXT("01_rishi_front"),
			TEXT("02_rishi_back"),
			TEXT("03_kishu_front"),
			TEXT("04_crowd_woman_front"),
			TEXT("05_crowd_man_front"),
			TEXT("06_bike_rishi_back"),
			TEXT("07_bike_rishi_side"),
			TEXT("08_auto_occupants_side"),
			TEXT("09_cockpit_fpp")
		};
		Shoot(Names[CloseupsStep]);
		CloseupsStep++;
		CloseupsTimer = 0.0f;
	}
}

void AHGPlayerController::StartPlaythroughTest()
{
	IFileManager::Get().MakeDirectory(TEXT("F:/Projects/HazaribaghGaliz/Docs/playthrough"), true);
	bRunPlaythroughTest = true;
	PlayMissionList.Reset();
	FString CustomMissions;
	if (FParse::Value(FCommandLine::Get(), TEXT("PlayMissions="), CustomMissions) && !CustomMissions.IsEmpty())
	{
		CustomMissions.ParseIntoArray(PlayMissionList, TEXT(","), true);
		bPlayNightShotTaken = true;
	}
	else
	{
		PlayMissionList = { TEXT("M01"), TEXT("M12"), TEXT("M22"), TEXT("M26") };
		bPlayNightShotTaken = false;
	}
	PlayMissionIdx = 0;
	PlayPhase = 0;
	PlayLastStage = -1;
	PlayTimer = 0.0f;
	PlayStageElapsed = 0.0f;
	PlayStuckTimer = 0.0f;
	PlayRecoverTimer = 0.0f;
	PlayActionCooldown = 0.0f;
	PlayRecoverSide = 1;
	PlayWalkCheckTimer = 0.0f;
	PlayLastCheckPos = FVector::ZeroVector;
	bPlayStartShotTaken = false;
	bPlayMidShotTaken = false;
	bPlaySawRescue = false;
	PlayRoutePts.Reset();
	PlayRouteStage = -1;
	PlayRouteMission = -1;
	PlayRouteWpIdx = 0;
	PlayPassCount = 0;
	PlayFailCount = 0;
	PlayLogLines.Empty();
	if (UWorld* W = GetWorld())
	{
		if (UHGEnvironmentSubsystem* Env = W->GetSubsystem<UHGEnvironmentSubsystem>())
		{
			Env->SetTimeOfDay(13.0f);
			Env->SetWeather(EHGWeatherType::Clear);
		}
		// Audit ALL 36 mission start spots immediately using FindOpenSpotNear!
		if (UHGStorySubsystem* Story = W->GetSubsystem<UHGStorySubsystem>())
		{
			TArray<FString> AuditLines;
			int32 AuditFails = 0;
			Story->AuditAllMissionStarts(AuditLines, AuditFails);
			FString AuditOut = FString::Printf(TEXT("=== 36-MISSION OPEN-SPOT START AUDIT (fails=%d) ===\n"), AuditFails);
			for (const FString& L : AuditLines) AuditOut += L + TEXT("\n");
			FFileHelper::SaveStringToFile(AuditOut, TEXT("F:/Projects/HazaribaghGaliz/Docs/mission_starts_audit.txt"));
			UE_LOG(LogHG, Display, TEXT("[START AUDIT] Completed %d missions, fails=%d"), AuditLines.Num(), AuditFails);
			PlayLogLines.Add(FString::Printf(TEXT("START_AUDIT total=%d fails=%d"), AuditLines.Num(), AuditFails));
		}
	}
}

void AHGPlayerController::TickPlaythroughTest(float DeltaTime)
{
	if (!bRunPlaythroughTest || bPlayShotPending) return;
	UWorld* W = GetWorld();
	UHGStorySubsystem* Story = W ? W->GetSubsystem<UHGStorySubsystem>() : nullptr;
	UHGCityDataSubsystem* City = W ? W->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!Story || !City) return;

	if (PlayMissionList.Num() == 0)
	{
		PlayMissionList = { TEXT("M01"), TEXT("M12"), TEXT("M22"), TEXT("M26") };
	}
	if (PlayMissionIdx >= PlayMissionList.Num())
	{
		PlayLogLines.Add(FString::Printf(TEXT("SUMMARY pass=%d fail=%d"), PlayPassCount, PlayFailCount));
		FString Report;
		for (const FString& L : PlayLogLines) Report += L + TEXT("\n");
		FFileHelper::SaveStringToFile(Report, TEXT("F:/Projects/HazaribaghGaliz/Docs/playthrough_report.txt"));
		UE_LOG(LogHG, Display, TEXT("[REAL AUTOPILOT DONE]\n%s"), *Report);
		bRunPlaythroughTest = false;
		FPlatformMisc::RequestExitWithStatus(false, PlayFailCount == 0 ? 0 : 1);
		return;
	}

	const FString MId = PlayMissionList[PlayMissionIdx];
	auto Capture = [&](const TCHAR* Tag)
	{
		if (GEngine && GEngine->GameViewport)
		{
			PendingPlayShot = FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Docs/playthrough/%s_%s.png"), *MId, Tag);
			bPlayShotPending = true;
			GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
			GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnHeroSwitchFrameCaptured);
			FScreenshotRequest::RequestScreenshot(false);
		}
	};

	// Take one dedicated night comparison shot (22:30 @ Bus Stand / Jhanda) before starting missions
	if (!bPlayNightShotTaken)
	{
		if (UHGEnvironmentSubsystem* Env = W->GetSubsystem<UHGEnvironmentSubsystem>())
		{
			if (PlayTimer == 0.0f)
			{
				Env->SetTimeOfDay(22.5f);
				Env->SetWeather(EHGWeatherType::Clear);
				if (APawn* P = GetPawn())
				{
					P->SetActorLocationAndRotation(FVector(-17289.0f, 64600.0f, 100.0f), FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
					SetControlRotation(FRotator(-6.0f, 90.0f, 0.0f));
					SetViewTargetWithBlend(P, 0.0f);
				}
			}
			PlayTimer += DeltaTime;
			if (PlayTimer >= 1.8f)
			{
				bPlayNightShotTaken = true;
				PlayTimer = 0.0f;
				PendingPlayShot = TEXT("F:/Projects/HazaribaghGaliz/Docs/playthrough/night_compare.png");
				bPlayShotPending = true;
				GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
				GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGPlayerController::OnHeroSwitchFrameCaptured);
				FScreenshotRequest::RequestScreenshot(false);
				// Do NOT restore time of day on the same frame; Phase 0 restores noon after the capture completes!
			}
			return;
		}
	}

	// Phase 0: Launch mission strictly at Stage 0 via real menu/open-spot start
	if (PlayPhase == 0)
	{
		// Restore noon daylight after night_compare.png has finished capturing!
		if (PlayMissionIdx == 0)
		{
			if (UHGEnvironmentSubsystem* Env = W->GetSubsystem<UHGEnvironmentSubsystem>())
			{
				Env->SetTimeOfDay(13.0f);
				Env->SetWeather(EHGWeatherType::Clear);
			}
		}
		// Clear wanted level between test missions only before starting next mission
		if (UHGWantedDirectorSubsystem* Wanted = W->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ClearWantedLevel();
		}
		int32 FoundIdx = INDEX_NONE;
		const TArray<FHGMissionDef>& All = Story->GetMissions();
		for (int32 i = 0; i < All.Num(); ++i)
		{
			if (All[i].Id.Equals(MId, ESearchCase::IgnoreCase)) { FoundIdx = i; break; }
		}
		if (FoundIdx == INDEX_NONE)
		{
			PlayFailCount++;
			PlayLogLines.Add(FString::Printf(TEXT("FAIL %s: mission not found in missions.json"), *MId));
			PlayMissionIdx++;
			return;
		}
		Story->StartMissionByIndex(FoundIdx, 0, true);
		if (APawn* P = GetPawn()) SetViewTargetWithBlend(P, 0.0f);
		PlayPhase = 1;
		PlayLastStage = 0;
		PlayTimer = 0.0f;
		PlayStageElapsed = 0.0f;
		PlayStuckTimer = 0.0f;
		PlayRecoverTimer = 0.0f;
		PlayActionCooldown = 0.0f;
		bPlayStartShotTaken = false;
		bPlayMidShotTaken = false;
		bPlaySawRescue = false;
		PlayRoutePts.Reset();
		PlayRouteMission = -1;
		PlayRouteStage = -1;
		UE_LOG(LogHG, Display, TEXT("[AUTOPILOT] %s START idx=%d callLines=%d"), *MId, FoundIdx, Story->GetCallLinesForActiveHero().Num());
		return;
	}

	// Phase 2: Mission ended naturally -> wait briefly for MISSION PASSED card, capture end shot
	if (PlayPhase == 2)
	{
		PlayTimer += DeltaTime;
		if (PlayTimer >= 1.4f)
		{
			Capture(TEXT("end"));
			PlayMissionIdx++;
			PlayPhase = 0;
			PlayTimer = 0.0f;
		}
		return;
	}

	// Phase 1: Play EVERY stage strictly through real game rules!
	if (!Story->IsMissionActive())
	{
		const bool bWasCompleted = Story->GetCompletedMissionIds().Contains(MId);
		if (bWasCompleted)
		{
			PlayPassCount++;
			PlayLogLines.Add(FString::Printf(TEXT("PASS %s rescue_triggered=%d time=%.1fs"), *MId, bPlaySawRescue ? 1 : 0, PlayTimer));
			UE_LOG(LogHG, Display, TEXT("[AUTOPILOT] PASS %s (rescue=%d, time=%.1fs)"), *MId, bPlaySawRescue ? 1 : 0, PlayTimer);
		}
		else
		{
			PlayFailCount++;
			const FVector Pos = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
			PlayLogLines.Add(FString::Printf(TEXT("FAIL %s: ended without completing stage=%d pos=(%.0f,%.0f,%.0f)"), *MId, PlayLastStage, Pos.X, Pos.Y, Pos.Z));
			Capture(TEXT("fail"));
		}
		PlayPhase = 2;
		PlayTimer = 0.0f;
		return;
	}

	PlayTimer += DeltaTime;
	PlayStageElapsed += DeltaTime;
	PlayActionCooldown = FMath::Max(0.0f, PlayActionCooldown - DeltaTime);

	const int32 CurMission = Story->GetCurrentMissionIndex();
	const int32 CurStage = Story->GetCurrentStageIndex();
	const TArray<FHGMissionDef>& AllM = Story->GetMissions();
	if (!AllM.IsValidIndex(CurMission) || !AllM[CurMission].Stages.IsValidIndex(CurStage)) return;
	const FHGMissionStage& Stage = AllM[CurMission].Stages[CurStage];

	if (CurStage != PlayLastStage)
	{
		UE_LOG(LogHG, Display, TEXT("[AUTOPILOT] %s advanced stage %d -> %d (%s)"), *MId, PlayLastStage, CurStage, *Stage.LandmarkName);
		PlayLastStage = CurStage;
		PlayStageElapsed = 0.0f;
		PlayStuckTimer = 0.0f;
		PlayRecoverTimer = 0.0f;
		PlayRoutePts.Reset();
		PlayRouteStage = -1;
	}

	// Capture clean START screenshot ~0.5s into stage 0 (mission card + open-spot camera!)
	if (!bPlayStartShotTaken && PlayTimer >= 0.5f)
	{
		bPlayStartShotTaken = true;
		Capture(TEXT("start"));
		return;
	}

	// Observe organic rescue trigger
	if (UHGRescueSubsystem* Rescue = W->GetSubsystem<UHGRescueSubsystem>(); Rescue && Rescue->IsRescueActive())
	{
		if (!bPlaySawRescue)
		{
			bPlaySawRescue = true;
			UE_LOG(LogHG, Display, TEXT("[AUTOPILOT] %s observed ORGANIC rescue trigger at stage %d!"), *MId, CurStage);
		}
	}

	// Capture MID screenshot when past stage 0 or when rescue fires
	if (!bPlayMidShotTaken && (CurStage >= 1 || bPlaySawRescue) && PlayStageElapsed >= 1.5f)
	{
		bPlayMidShotTaken = true;
		Capture(TEXT("mid"));
		return;
	}

	APawn* CurPawn = GetPawn();
	if (!CurPawn) return;
	const FVector CurLoc = CurPawn->GetActorLocation();
	const FVector ObjLoc = Story->GetActiveObjectiveLocation();
	const float DistToObj = FVector::Dist2D(CurLoc, ObjLoc);

	// Honest per-stage timeout!
	const float StageLimit = (Stage.Type == EHGMissionStageType::ReachLocation || Stage.Type == EHGMissionStageType::EvadeWanted) ? 300.0f : 120.0f;
	if (PlayStageElapsed >= StageLimit)
	{
		PlayFailCount++;
		const FString Line = FString::Printf(TEXT("FAIL %s timeout stage=%d/%d type=%d dist=%.1fm elapsed=%.1fs pos=(%.0f,%.0f,%.0f) rescue=%d"),
			*MId, CurStage, AllM[CurMission].Stages.Num(), static_cast<int32>(Stage.Type),
			DistToObj / 100.0f, PlayStageElapsed, CurLoc.X, CurLoc.Y, CurLoc.Z, bPlaySawRescue ? 1 : 0);
		PlayLogLines.Add(Line);
		UE_LOG(LogHG, Error, TEXT("[AUTOPILOT] %s"), *Line);
		Capture(TEXT("fail"));
		Story->StopActiveMission();
		PlayPhase = 2;
		PlayTimer = 0.0f;
		return;
	}

	// Helper: build real A* road waypoint route once per stage
	auto EnsureRoute = [&](const FVector& Goal)
	{
		if (PlayRouteMission == CurMission && PlayRouteStage == CurStage && PlayRoutePts.Num() > 0) return;
		PlayRoutePts.Reset();
		PlayRouteMission = CurMission;
		PlayRouteStage = CurStage;
		PlayRouteWpIdx = 0;
		const int32 SN = City->FindNearestRoadNode(CurLoc);
		const int32 GN = City->FindNearestRoadNode(Goal);
		TArray<int32> NodePath;
		if (SN != INDEX_NONE && GN != INDEX_NONE && City->FindRoadPathAStar(SN, GN, NodePath))
		{
			const TArray<FHGRoadNode>& RNodes = City->GetRoadNodes();
			for (int32 idx = 0; idx < NodePath.Num(); ++idx)
			{
				if (RNodes.IsValidIndex(NodePath[idx])) PlayRoutePts.Add(RNodes[NodePath[idx]].Location);
			}
		}
		PlayRoutePts.Add(Goal);
	};

	auto DriveOrWalkToward = [&](const FVector& Goal)
	{
		EnsureRoute(Goal);
		FVector TargetPt = Goal;
		if (DistToObj > 2500.0f && PlayRoutePts.Num() > 1)
		{
			while (PlayRouteWpIdx + 1 < PlayRoutePts.Num() && FVector::Dist2D(CurLoc, PlayRoutePts[PlayRouteWpIdx]) < 950.0f)
			{
				PlayRouteWpIdx++;
			}
			// Advance cleanly if already past the current node along the segment
			while (PlayRouteWpIdx + 1 < PlayRoutePts.Num())
			{
				const FVector CurWp = PlayRoutePts[PlayRouteWpIdx];
				const FVector NextWp = PlayRoutePts[PlayRouteWpIdx + 1];
				const FVector SegDir = (NextWp - CurWp).GetSafeNormal2D();
				if (FVector::DotProduct(CurLoc - CurWp, SegDir) > 450.0f && FVector::Dist2D(CurLoc, NextWp) < FVector::Dist2D(CurWp, NextWp) + 900.0f)
				{
					PlayRouteWpIdx++;
				}
				else break;
			}
			// Pure-pursuit lookahead clamped to the actual road segment (never cuts diagonally across corners!)
			const FVector WpA = PlayRoutePts[FMath::Clamp(PlayRouteWpIdx > 0 ? PlayRouteWpIdx - 1 : 0, 0, PlayRoutePts.Num() - 1)];
			const FVector WpB = PlayRoutePts[FMath::Clamp(PlayRouteWpIdx, 0, PlayRoutePts.Num() - 1)];
			const FVector AB = WpB - WpA;
			const float ABLen = AB.Size2D();
			if (ABLen > 100.0f)
			{
				const FVector ABDir = AB / ABLen;
				const float Proj = FMath::Clamp(FVector::DotProduct(CurLoc - WpA, ABDir), 0.0f, ABLen);
				const float LookAhead = FMath::Min(ABLen, Proj + 1250.0f);
				TargetPt = WpA + ABDir * LookAhead;
			}
			else
			{
				TargetPt = WpB;
			}
		}
		else if (PlayRoutePts.Num() > 0)
		{
			TargetPt = PlayRoutePts.Last();
		}

		const FVector ToPt = (TargetPt - CurLoc).GetSafeNormal2D();
		if (AHGVehicleBase* Veh = Cast<AHGVehicleBase>(CurPawn))
		{
			const float SpeedKmh = FMath::Abs(Veh->GetSpeedKmh());
			if (SpeedKmh < 5.0f) PlayStuckTimer += DeltaTime;
			else PlayStuckTimer = 0.0f;

			if (PlayRecoverTimer > 0.0f)
			{
				PlayRecoverTimer -= DeltaTime;
				if (PlayRecoverTimer > 0.75f)
				{
					// Phase 1: reverse STRAIGHT back with gentle counter-steer so we pull off the wall/pole instead of wedging deeper!
					Veh->SetPlayerControls(-0.85f, static_cast<float>(PlayRecoverSide) * 0.25f, false);
				}
				else
				{
					// Phase 2: pull forward gently turning back toward the road centerline
					const float RecYaw = ToPt.Rotation().Yaw;
					const float RecDiff = FMath::FindDeltaAngleDegrees(Veh->GetActorRotation().Yaw, RecYaw);
					Veh->SetPlayerControls(0.55f, FMath::Clamp(RecDiff / 25.0f, -1.0f, 1.0f), false);
				}
				if (PlayRecoverTimer <= 0.0f)
				{
					PlayRoutePts.Reset(); // re-snap cleanly to nearest road node after freeing
				}
				return;
			}

			if (PlayStuckTimer > 1.25f)
			{
				PlayStuckTimer = 0.0f;
				// If a real driver is already within 90m of a tight bazaar marker and gets blocked, park & walk the rest via real [F]!
				if (Stage.Type == EHGMissionStageType::ReachLocation && DistToObj < 9000.0f && PlayActionCooldown <= 0.0f)
				{
					PlayActionCooldown = 0.8f;
					OnEnterExitVehicle();
					return;
				}
				PlayRecoverTimer = 1.9f;
				PlayRecoverSide = -PlayRecoverSide;
				return;
			}

			const float DesiredYaw = ToPt.Rotation().Yaw;
			const float YawDiff = FMath::FindDeltaAngleDegrees(Veh->GetActorRotation().Yaw, DesiredYaw);
			const float Steer = FMath::Clamp(YawDiff / 26.0f, -1.0f, 1.0f);
			const float MaxTargetKmh = (FMath::Abs(YawDiff) > 45.0f) ? 20.0f : (FMath::Abs(YawDiff) > 22.0f ? 38.0f : 64.0f);
			float Throttle = (SpeedKmh > MaxTargetKmh) ? 0.0f : ((FMath::Abs(YawDiff) > 45.0f) ? 0.45f : 0.94f);
			// Reverse immediately ONLY if a tight corner forces YawDiff > 110 deg at low speed (clean 3-point turn)
			if (FMath::Abs(YawDiff) > 110.0f && SpeedKmh < 12.0f)
			{
				Throttle = -0.65f;
				Veh->SetPlayerControls(Throttle, -FMath::Sign(YawDiff) * 0.9f, false);
			}
			else
			{
				Veh->SetPlayerControls(Throttle, Steer, false);
			}
			SetControlRotation(FRotator(-8.0f, DesiredYaw, 0.0f));
		}
		else if (AHGPlayerCharacter* Hero = Cast<AHGPlayerCharacter>(CurPawn))
		{
			// v2.0 FINAL_FIX: On long ReachLocation/EvadeWanted stages (>350m), grab nearest parked drivable vehicle via real [F]!
			if (DistToObj > 35000.0f)
			{
				TArray<AActor*> Vehs;
				UGameplayStatics::GetAllActorsOfClass(W, AHGVehicleBase::StaticClass(), Vehs);
				AHGVehicleBase* BestV = nullptr;
				float BestVD = 8000.0f;
				for (AActor* VA : Vehs)
				{
					AHGVehicleBase* V = Cast<AHGVehicleBase>(VA);
					if (!V || V->HasPlayerDriver() || V->IsInKinematicAIMode()) continue;
					const float D = FVector::Dist2D(CurLoc, V->GetActorLocation());
					if (D < BestVD) { BestVD = D; BestV = V; }
				}
				if (BestV)
				{
					const FVector ToV = (BestV->GetActorLocation() - CurLoc).GetSafeNormal2D();
					if (BestVD > 320.0f)
					{
						Hero->SetSprinting(BestVD > 1000.0f);
						Hero->AddMovementInput(ToV, 1.0f);
						SetControlRotation(FRotator(-6.0f, ToV.Rotation().Yaw, 0.0f));
					}
					else if (PlayActionCooldown <= 0.0f)
					{
						OnEnterExitVehicle();
						PlayActionCooldown = 0.6f;
					}
					return;
				}
			}

			// v2.0 FINAL_FIX: Walking stuck sidestep recovery (pole, stall, kerb!)
			PlayWalkCheckTimer += DeltaTime;
			if (PlayWalkCheckTimer >= 1.2f)
			{
				if (FVector::Dist2D(CurLoc, PlayLastCheckPos) < 65.0f && PlayRecoverTimer <= 0.0f)
				{
					PlayRecoverTimer = 1.05f;
					PlayRecoverSide = -PlayRecoverSide;
					Hero->Jump();
				}
				PlayLastCheckPos = CurLoc;
				PlayWalkCheckTimer = 0.0f;
			}
			if (PlayRecoverTimer > 0.0f)
			{
				PlayRecoverTimer -= DeltaTime;
				const FVector SideDir(-ToPt.Y * PlayRecoverSide, ToPt.X * PlayRecoverSide, 0.0f);
				Hero->SetSprinting(true);
				Hero->AddMovementInput((SideDir * 0.90f - ToPt * 0.25f).GetSafeNormal2D(), 1.0f);
				return;
			}

			Hero->SetSprinting(DistToObj > 800.0f);
			Hero->AddMovementInput(ToPt, 1.0f);
			SetControlRotation(FRotator(-6.0f, ToPt.Rotation().Yaw, 0.0f));
		}
	};

	switch (Stage.Type)
	{
	case EHGMissionStageType::EnterVehicle:
	{
		if (Cast<AHGVehicleBase>(CurPawn)) break;
		AHGPlayerCharacter* Hero = Cast<AHGPlayerCharacter>(CurPawn);
		if (!Hero) break;
		const FVector ToVeh = (ObjLoc - CurLoc).GetSafeNormal2D();
		if (DistToObj > 320.0f)
		{
			Hero->SetSprinting(DistToObj > 1000.0f);
			Hero->AddMovementInput(ToVeh, 1.0f);
			SetControlRotation(FRotator(-6.0f, ToVeh.Rotation().Yaw, 0.0f));
		}
		else if (PlayActionCooldown <= 0.0f)
		{
			// REAL interact call!
			OnEnterExitVehicle();
			PlayActionCooldown = 0.6f;
		}
		break;
	}
	case EHGMissionStageType::ReachLocation:
	{
		DriveOrWalkToward(ObjLoc);
		break;
	}
	case EHGMissionStageType::TalkNPC:
	{
		if (Cast<AHGVehicleBase>(CurPawn))
		{
			if (PlayActionCooldown <= 0.0f) { OnEnterExitVehicle(); PlayActionCooldown = 0.6f; }
			break;
		}
		AHGPlayerCharacter* Hero = Cast<AHGPlayerCharacter>(CurPawn);
		if (!Hero) break;
		const FVector ToNpc = (ObjLoc - CurLoc).GetSafeNormal2D();
		if (DistToObj > 420.0f)
		{
			Hero->SetSprinting(DistToObj > 1000.0f);
			Hero->AddMovementInput(ToNpc, 1.0f);
			SetControlRotation(FRotator(-6.0f, ToNpc.Rotation().Yaw, 0.0f));
		}
		else if (PlayActionCooldown <= 0.0f)
		{
			// REAL interact call!
			OnInteract();
			PlayActionCooldown = 0.6f;
		}
		break;
	}
	case EHGMissionStageType::NeutralizeTargets:
	{
		if (Cast<AHGVehicleBase>(CurPawn))
		{
			if (PlayActionCooldown <= 0.0f) { OnEnterExitVehicle(); PlayActionCooldown = 0.6f; }
			break;
		}
		AHGPlayerCharacter* Hero = Cast<AHGPlayerCharacter>(CurPawn);
		if (!Hero) break;
		if (!Hero->IsWeaponDrawn() && PlayActionCooldown <= 0.0f)
		{
			OnSwapWeapon();
			PlayActionCooldown = 0.3f;
		}
		AHGPedestrianNPC* Nearest = nullptr;
		float BestD = 1e12f;
		for (const TWeakObjectPtr<AHGPedestrianNPC>& E : Story->GetStageEnemies())
		{
			if (E.IsValid() && !E->IsStunned())
			{
				const float D = FVector::Dist2D(CurLoc, E->GetActorLocation());
				if (D < BestD) { BestD = D; Nearest = E.Get(); }
			}
		}
		if (!Nearest) break;
		const FVector ToEnemy = (Nearest->GetActorLocation() - CurLoc).GetSafeNormal2D();
		if (BestD > 1600.0f)
		{
			Hero->SetSprinting(BestD > 2500.0f);
			Hero->AddMovementInput(ToEnemy, 1.0f);
		}
		else if (Hero->GetHealth() < 55.0f || BestD < 750.0f)
		{
			// Backpedal & kite when hurt or crowded (normal player survival!)
			Hero->SetSprinting(false);
			Hero->AddMovementInput(-ToEnemy, 0.85f);
		}
		const FRotator AimRot = (Nearest->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f) - (CurLoc + FVector(0.0f, 0.0f, 50.0f))).Rotation();
		SetControlRotation(AimRot);
		if (BestD <= 2200.0f && PlayActionCooldown <= 0.0f)
		{
			// REAL weapon fire!
			Hero->PerformPrimaryAttack();
			PlayActionCooldown = 0.42f;
		}
		break;
	}
	case EHGMissionStageType::EvadeWanted:
	{
		UHGWantedDirectorSubsystem* Wanted = W->GetSubsystem<UHGWantedDirectorSubsystem>();
		const int32 Stars = Wanted ? Wanted->GetWantedStars() : 0;
		if (Stars > 0 && DistToObj < 8000.0f)
		{
			// Already near goal while still wanted — keep cruising past to break police LOS naturally!
			DriveOrWalkToward(ObjLoc + FVector(16000.0f, 0.0f, 0.0f));
		}
		else
		{
			DriveOrWalkToward(ObjLoc);
		}
		break;
	}
	default:
		break;
	}
}
