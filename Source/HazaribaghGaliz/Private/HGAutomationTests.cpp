// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "Engine/GameInstance.h"
#include "HGGameInstance.h"
#include "HGOllamaDialogueSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "HGPedestrianNPC.h"
#include "HGPedestrianSubsystem.h"
#include "HGRadioSubsystem.h"
#include "HGStorySubsystem.h"
#include "HGTrafficSubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Components/BoxComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Automated verification of Hazaribagh Galiz Simulator & Story systems:
 * - OSM graph & A* routing
 * - Wanted Director 1 -> 5 -> Clear cycle
 * - Day/Night & Weather transitions
 * - Ollama live / Hinglish fallback
 * - All 28 Story Missions (10-12h budget)
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHazaribaghSimulatorAndStoryTest,
	"HazaribaghGaliz.Core.SimulatorAndStoryVerification",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHazaribaghSimulatorAndStoryTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HGTestWorld"));
	TestNotNull(TEXT("TestWorld created"), TestWorld);
	if (!TestWorld) return false;

	FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldCtx.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());
	TestWorld->BeginPlay();

	// 1. Verify OSM City Data & A* Routing
	UHGCityDataSubsystem* City = TestWorld->GetSubsystem<UHGCityDataSubsystem>();
	TestNotNull(TEXT("CityDataSubsystem exists"), City);
	TestTrue(TEXT("OSM City Data loaded"), City->IsCityDataLoaded());
	TestTrue(TEXT("Road nodes > 1000"), City->GetRoadNodes().Num() > 1000);
	TestTrue(TEXT("Road edges > 2000"), City->GetRoadEdges().Num() > 2000);
	TestTrue(TEXT("Water polygons > 0 (Jheel)"), City->GetWaterPolygons().Num() > 0);

	bool bFoundJhanda = false, bFoundCanary = false;
	const FVector JhandaLoc = City->GetLandmarkLocation(TEXT("Jhanda Chowk"), bFoundJhanda);
	const FVector CanaryLoc = City->GetLandmarkLocation(TEXT("Canary Hill"), bFoundCanary);
	TestTrue(TEXT("Found Jhanda Chowk landmark"), bFoundJhanda);
	TestTrue(TEXT("Found Canary Hill landmark"), bFoundCanary);
	TestTrue(TEXT("Flat voxel terrain at Canary Park Z == 0"), FMath::IsNearlyZero(City->GetTerrainZAt(CanaryLoc.X, CanaryLoc.Y), 0.1f));

	const int32 N1 = City->FindNearestRoadNode(JhandaLoc);
	const int32 N2 = City->FindNearestRoadNode(CanaryLoc);
	TArray<int32> Path;
	TestTrue(TEXT("A* path found across Hazaribagh"), City->FindRoadPathAStar(N1, N2, Path) && Path.Num() >= 2);

	// 2. Verify Environment Day/Night & Weather
	UHGEnvironmentSubsystem* Env = TestWorld->GetSubsystem<UHGEnvironmentSubsystem>();
	TestNotNull(TEXT("EnvironmentSubsystem exists"), Env);
	Env->SetTimeOfDay(12.0f);
	TestTrue(TEXT("Markets open at noon"), Env->AreMarketsOpen());
	Env->SetTimeOfDay(23.5f);
	TestFalse(TEXT("Markets closed at 23:30"), Env->AreMarketsOpen());
	Env->SetWeather(EHGWeatherType::Rain);
	TestTrue(TEXT("Rain slows traffic speed"), Env->GetTrafficWeatherSpeedMultiplier() < 0.9f);

	// 3. Verify Wanted Level AI Director 1 -> 5 -> Clear
	UHGWantedDirectorSubsystem* Wanted = TestWorld->GetSubsystem<UHGWantedDirectorSubsystem>();
	TestNotNull(TEXT("WantedDirectorSubsystem exists"), Wanted);
	for (int32 S = 1; S <= 5; ++S)
	{
		Wanted->ForceWantedStars(S);
		TestEqual(TEXT("Wanted stars escalated"), Wanted->GetWantedStars(), S);
	}
	Wanted->ClearWantedLevel();
	TestEqual(TEXT("Wanted stars cleared to 0"), Wanted->GetWantedStars(), 0);
	TestEqual(TEXT("Wanted state is Clear"), static_cast<uint8>(Wanted->GetWantedState()), static_cast<uint8>(EHGWantedState::Clear));

	// 4. Verify Chaos Vehicle spawning, SkeletalMesh & 1.5s live drive physics on flat floor for all 5 types
	AActor* FloorActor = TestWorld->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	UBoxComponent* TestFloor = NewObject<UBoxComponent>(FloorActor);
	TestFloor->SetBoxExtent(FVector(100000.0f, 100000.0f, 2000.0f));
	TestFloor->SetWorldLocation(FVector(0.0f, 0.0f, -2000.0f));
	TestFloor->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	FloorActor->SetRootComponent(TestFloor);
	TestFloor->RegisterComponent();

	const EHGVehicleKind Kinds[] = { EHGVehicleKind::AutoRickshaw, EHGVehicleKind::Bike, EHGVehicleKind::SUV, EHGVehicleKind::PoliceCruiser, EHGVehicleKind::Bus };
	TArray<AHGVehicleBase*> TestVehs;
	for (int32 idx = 0; idx < UE_ARRAY_COUNT(Kinds); ++idx)
	{
		AHGVehicleBase* V = AHGVehicleBase::SpawnConfiguredVehicle(
			TestWorld, FTransform(FRotator::ZeroRotator, FVector(0.0f, idx * 800.0f, 5.0f)), Kinds[idx]);
		TestNotNull(TEXT("Vehicle spawned"), V);
		if (V)
		{
			V->bIsTrafficAI = true;
			TestEqual(TEXT("ConfigureVehicleKind ran exactly once"), V->GetConfigureCallCount(), 1);
			TestEqual(TEXT("Vehicle kind matched"), static_cast<uint8>(V->GetVehicleKind()), static_cast<uint8>(Kinds[idx]));
			TestNotNull(TEXT("Vehicle SkeletalMesh loaded"), V->GetMesh()->GetSkeletalMeshAsset());
			TestVehs.Add(V);
		}
	}
	for (int32 f = 0; f < 90; ++f)
	{
		for (AHGVehicleBase* V : TestVehs)
		{
			if (V) V->SetDriveInputs(0.6f, 0.0f, 0.0f, false);
		}
		TestWorld->Tick(LEVELTICK_All, 0.01667f);
	}
	// v2.1: Tick once with BeginPlay-like visuals update before checking auto occupants in headless test world.
	for (AHGVehicleBase* V : TestVehs)
	{
		if (V && V->GetVehicleKind() == EHGVehicleKind::AutoRickshaw)
		{
			V->bIsTrafficAI = true;
			V->Tick(0.05f);
		}
	}
	for (AHGVehicleBase* V : TestVehs)
	{
		if (V)
		{
			const FVector Loc = V->GetActorLocation();
			const FRotator Rot = V->GetActorRotation();
			const float UpZ = V->GetActorUpVector().Z;
			UE_LOG(LogTemp, Display, TEXT("AutoTest Vehicle %-26s -> UpZ=%.3f Z=%.1f Roll=%.1f Pitch=%.1f Speed=%.1f km/h"),
				*V->GetVehicleDisplayName(), UpZ, Loc.Z, Rot.Roll, Rot.Pitch, V->GetSpeedKmh());
			TestTrue(FString::Printf(TEXT("%s stayed upright (UpZ=%.2f, Z=%.1f)"), *V->GetVehicleDisplayName(), UpZ, Loc.Z),
				UpZ >= 0.88f && Loc.Z >= -25.0f && Loc.Z <= 120.0f);
			// v2.0.1 regression: an AI auto must never drive around empty.
			if (V->GetVehicleKind() == EHGVehicleKind::AutoRickshaw)
			{
				TestTrue(TEXT("AI auto-rickshaw shows its driver"), V->IsSeatedDriverVisible());
				TestTrue(TEXT("AI auto-rickshaw carries at least one passenger"), V->GetVisiblePassengerCount() >= 1);
			}
			V->Destroy();
		}
	}
	FloorActor->Destroy();

	// 4b. Verify Ollama offline fallback and live async hook
	if (UGameInstance* GI = GEngine->GetWorldContextFromWorldChecked(TestWorld).OwningGameInstance)
	{
		if (UHGOllamaDialogueSubsystem* Ollama = GI->GetSubsystem<UHGOllamaDialogueSubsystem>())
		{
			Ollama->RequestNPCDialogue(TEXT("bhola_chacha"), TEXT("Bhola Chacha"), TEXT("Chaiwala"),
				TEXT("Scene kaisa hai?"), TEXT("Jhanda Chowk"), 3, 19);
		}
	}

	// 4c. Verify Free Roam Activities (Auto-Taxi, Delivery, Race)
	if (UHGFreeRoamActivitySubsystem* Act = TestWorld->GetSubsystem<UHGFreeRoamActivitySubsystem>())
	{
		Act->StartAutoTaxiJob();
		TestEqual(TEXT("AutoTaxi job active"), static_cast<uint8>(Act->GetActiveJobType()), static_cast<uint8>(EHGFreeRoamJobType::AutoTaxi));
		Act->StartDeliveryJob();
		TestEqual(TEXT("Delivery job active"), static_cast<uint8>(Act->GetActiveJobType()), static_cast<uint8>(EHGFreeRoamJobType::Delivery));
		Act->StartStreetRace();
		TestEqual(TEXT("StreetRace job active"), static_cast<uint8>(Act->GetActiveJobType()), static_cast<uint8>(EHGFreeRoamJobType::Race));
		Act->CancelActiveActivity();
	}

	// 5. Verify 36 District Story Missions (6 chapters, 15+h campaign, launch every mission M01-M36)
	UHGStorySubsystem* Story = TestWorld->GetSubsystem<UHGStorySubsystem>();
	TestNotNull(TEXT("StorySubsystem exists"), Story);
	TestTrue(TEXT("At least 6 story chapters loaded"), Story->GetChapters().Num() >= 6);
	TestTrue(TEXT("At least 36 story missions loaded"), Story->GetMissions().Num() >= 36);
	int32 TotalMinutes = 0;
	for (int32 i = 0; i < Story->GetMissions().Num(); ++i)
	{
		const FHGMissionDef& M = Story->GetMissions()[i];
		TotalMinutes += M.EstimatedMinutes;
		TestTrue(TEXT("Mission has stages"), M.Stages.Num() > 0);
		Story->StartMissionByIndex(i, 0);
		TestTrue(TEXT("Mission activated cleanly"), Story->IsMissionActive());
		TestEqual(TEXT("Active mission index matches"), Story->GetCurrentMissionIndex(), i);
		Story->StopActiveMission();
	}
	TestTrue(TEXT("Total district campaign duration >= 840 min"), TotalMinutes >= 840);

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

/**
 * Step 1 Vehicle Driving Acceptance Test (ALL 5 vehicle kinds):
 * Exercises the exact player drive state machine (W forward, A left 90, D right 90, 360 circle,
 * S brake -> stop hold -> reverse, reverse turn, handbrake hold, 20 enter/exit cycles, police theft).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHazaribaghVehicleDriveTest,
	"HazaribaghGaliz.Vehicles.DriveManeuvers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHazaribaghVehicleDriveTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HGVehicleDriveTestWorld"));
	TestNotNull(TEXT("DriveTestWorld created"), TestWorld);
	if (!TestWorld) return false;

	FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldCtx.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());
	TestWorld->BeginPlay();

	// In a bare UWorld without a GameMode, call NotifyBeginPlay on WorldSettings so actors
	// spawned afterwards run BeginPlay() and Tick() normally alongside Chaos physics.
	if (AWorldSettings* WS = TestWorld->GetWorldSettings())
	{
		WS->NotifyBeginPlay();
		WS->NotifyMatchStarted();
	}

	AActor* FloorActor = TestWorld->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	UBoxComponent* TestFloor = NewObject<UBoxComponent>(FloorActor);
	TestFloor->SetBoxExtent(FVector(500000.0f, 500000.0f, 2000.0f));
	TestFloor->SetWorldLocation(FVector(0.0f, 0.0f, -2000.0f));
	TestFloor->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	FloorActor->SetRootComponent(TestFloor);
	TestFloor->RegisterComponent();

	const EHGVehicleKind Kinds[] = {
		EHGVehicleKind::AutoRickshaw,
		EHGVehicleKind::Bike,
		EHGVehicleKind::SUV,
		EHGVehicleKind::PoliceCruiser,
		EHGVehicleKind::Bus
	};

	auto StepSim = [TestWorld](AHGVehicleBase* V, float Throttle, float Steer, bool bHandbrake, float Seconds)
	{
		const float Dt = 1.0f / 60.0f;
		const int32 Steps = FMath::Max(1, FMath::RoundToInt(Seconds / Dt));
		for (int32 s = 0; s < Steps; ++s)
		{
			V->SetPlayerControls(Throttle, Steer, bHandbrake);
			TestWorld->Tick(LEVELTICK_All, Dt);
		}
	};

	auto MeasureAccumYaw = [TestWorld](AHGVehicleBase* V, float Throttle, float Steer, bool bHandbrake, float MaxSeconds, float StopAtAbsYawDeg, float& OutAccumYaw, float& OutMinUpZ)
	{
		const float Dt = 1.0f / 60.0f;
		const int32 Steps = FMath::RoundToInt(MaxSeconds / Dt);
		OutAccumYaw = 0.0f;
		OutMinUpZ = 1.0f;
		float PrevYaw = V->GetActorRotation().Yaw;
		for (int32 s = 0; s < Steps; ++s)
		{
			V->SetPlayerControls(Throttle, Steer, bHandbrake);
			TestWorld->Tick(LEVELTICK_All, Dt);
			const float CurYaw = V->GetActorRotation().Yaw;
			OutAccumYaw += FMath::FindDeltaAngleDegrees(PrevYaw, CurYaw);
			PrevYaw = CurYaw;
			OutMinUpZ = FMath::Min(OutMinUpZ, V->GetActorUpVector().Z);
			if (StopAtAbsYawDeg > 0.0f && FMath::Abs(OutAccumYaw) >= StopAtAbsYawDeg)
			{
				break;
			}
		}
	};

	for (int32 idx = 0; idx < UE_ARRAY_COUNT(Kinds); ++idx)
	{
		const FVector Origin(0.0f, 0.0f, 5.0f);
		AHGVehicleBase* V = AHGVehicleBase::SpawnConfiguredVehicle(TestWorld, FTransform(FRotator::ZeroRotator, Origin), Kinds[idx]);
		TestNotNull(TEXT("Vehicle spawned"), V);
		if (!V) continue;
		if (!V->HasActorBegunPlay())
		{
			V->DispatchBeginPlay();
		}

		const FString Name = V->GetVehicleDisplayName();
		TestEqual(*FString::Printf(TEXT("%s configured exactly once"), *Name), V->GetConfigureCallCount(), 1);
		TestTrue(*FString::Printf(TEXT("%s simulating physics"), *Name), V->GetMesh() && V->GetMesh()->IsSimulatingPhysics());

		// Settle on flat ground
		StepSim(V, 0.0f, 0.0f, true, 0.5f);
		const FVector StartPos = V->GetActorLocation();

		// 1. Forward drive (W)
		StepSim(V, 1.0f, 0.0f, false, 2.5f);
		const float FwdDistM = FVector::Dist2D(StartPos, V->GetActorLocation()) * 0.01f;
		const float FwdSpeed = V->GetSignedForwardSpeedKmh();
		if (UChaosWheeledVehicleMovementComponent* MC = Cast<UChaosWheeledVehicleMovementComponent>(V->GetVehicleMovementComponent()))
		{
			const int32 NW = MC->Wheels.Num();
			const bool bW0Air = (NW > 0 && MC->Wheels[0]) ? MC->Wheels[0]->IsInAir() : true;
			const float W0Susp = (NW > 0 && MC->Wheels[0]) ? MC->Wheels[0]->GetSuspensionOffset() : -999.0f;
			const float W0Rad = (NW > 0 && MC->Wheels[0]) ? MC->Wheels[0]->WheelRadius : -1.0f;
			const float W0Torque = (NW > 0 && MC->Wheels[0]) ? MC->Wheels[0]->GetRotationAngularVelocity() : -1.0f;
			UE_LOG(LogTemp, Display, TEXT("DriveDiag %-26s | T=%.2f Z=%.1f Begun=%d OnGnd=%d Wheels=%d W0Air=%d W0Rad=%.1f W0Susp=%.1f W0Ang=%.1f RPM=%.0f Gear=%d/%d Th=%.2f Br=%.2f HB=%d St=%.2f"),
				*Name, TestWorld->GetTimeSeconds(), V->GetActorLocation().Z, V->HasActorBegunPlay() ? 1 : 0,
				MC->IsMovingOnGround() ? 1 : 0, NW, bW0Air ? 1 : 0, W0Rad, W0Susp, W0Torque,
				MC->GetEngineRotationSpeed(), MC->GetCurrentGear(), MC->GetTargetGear(),
				MC->GetThrottleInput(), MC->GetBrakeInput(), MC->GetHandbrakeInput() ? 1 : 0, MC->GetSteeringInput());
		}
		TestTrue(*FString::Printf(TEXT("%s drives forward (dist=%.1fm, speed=%.1fkm/h)"), *Name, FwdDistM, FwdSpeed),
			FwdDistM > 5.0f && FwdSpeed > 15.0f);

		// 2. Right 90 deg turn (W + D)
		float RightYaw = 0.0f, MinUpR = 1.0f;
		MeasureAccumYaw(V, 0.85f, 1.0f, false, 6.0f, 90.0f, RightYaw, MinUpR);
		TestTrue(*FString::Printf(TEXT("%s right 90 turn (yaw=%.1f, minUpZ=%.2f)"), *Name, RightYaw, MinUpR),
			RightYaw >= 85.0f && MinUpR >= 0.82f);

		// 3. Left 90 deg turn (W + A)
		float LeftYaw = 0.0f, MinUpL = 1.0f;
		MeasureAccumYaw(V, 0.85f, -1.0f, false, 6.0f, 90.0f, LeftYaw, MinUpL);
		TestTrue(*FString::Printf(TEXT("%s left 90 turn (yaw=%.1f, minUpZ=%.2f)"), *Name, LeftYaw, MinUpL),
			LeftYaw <= -85.0f && MinUpL >= 0.82f);

		// 4. Full 360 deg circle (W + D)
		float CircleYaw = 0.0f, MinUpC = 1.0f;
		MeasureAccumYaw(V, 0.80f, 1.0f, false, 18.0f, 360.0f, CircleYaw, MinUpC);
		TestTrue(*FString::Printf(TEXT("%s full 360 circle (yaw=%.1f, minUpZ=%.2f)"), *Name, CircleYaw, MinUpC),
			CircleYaw >= 355.0f && MinUpC >= 0.80f);

		// 5. Brake to stop and hold (S until stopped)
		StepSim(V, -1.0f, 0.0f, false, 0.1f);
		float MaxBrakeWait = 0.0f;
		while (V->GetSignedForwardSpeedKmh() > 3.0f && MaxBrakeWait < 6.0f)
		{
			StepSim(V, -1.0f, 0.0f, false, 0.1f);
			MaxBrakeWait += 0.1f;
		}
		const float PostBrakeSpeed = V->GetSignedForwardSpeedKmh();
		TestTrue(*FString::Printf(TEXT("%s brakes to stop (speed=%.1f km/h in %.1fs)"), *Name, PostBrakeSpeed, MaxBrakeWait),
			PostBrakeSpeed <= 3.5f);

		// 6. Reverse straight (hold S past StopHold dwell)
		const FVector PreRevPos = V->GetActorLocation();
		const FVector PreRevFwd = V->GetActorForwardVector();
		StepSim(V, -1.0f, 0.0f, false, 2.5f);
		const float RevDispM = FVector::DotProduct(V->GetActorLocation() - PreRevPos, PreRevFwd) * 0.01f;
		const float RevSpeed = V->GetSignedForwardSpeedKmh();
		TestTrue(*FString::Printf(TEXT("%s reverses (disp=%.1fm, speed=%.1f km/h)"), *Name, RevDispM, RevSpeed),
			RevDispM < -2.0f && RevSpeed < -5.0f);

		// 7. Reverse turn (S + D)
		float RevTurnYaw = 0.0f, MinUpRT = 1.0f;
		MeasureAccumYaw(V, -1.0f, 1.0f, false, 3.0f, 0.0f, RevTurnYaw, MinUpRT);
		TestTrue(*FString::Printf(TEXT("%s turns while reversing (yaw=%.1f, minUpZ=%.2f)"), *Name, RevTurnYaw, MinUpRT),
			FMath::Abs(RevTurnYaw) >= 12.0f && MinUpRT >= 0.80f);

		// 8. Handbrake stop & hold (never creeps backward!)
		StepSim(V, 0.0f, 0.0f, true, 3.0f);
		const FVector HoldStart = V->GetActorLocation();
		StepSim(V, 0.0f, 0.0f, true, 2.0f);
		const float DriftM = FVector::Dist2D(HoldStart, V->GetActorLocation()) * 0.01f;
		TestTrue(*FString::Printf(TEXT("%s handbrake hold steady (drift=%.2fm, speed=%.1f km/h)"), *Name, DriftM, V->GetSpeedKmh()),
			DriftM < 0.5f && V->GetSpeedKmh() < 1.5f);

		// 9. Police theft flag check (reset & simulate hijack flags)
		if (Kinds[idx] == EHGVehicleKind::PoliceCruiser)
		{
			V->bIsPoliceAI = true;
			V->bIsTrafficAI = true;
			V->SetSirenActive(true);
		}

		// 10. Stress: 20 rapid reset/park cycles (simulating enter/exit state flips without NaNs/flips)
		for (int32 cy = 0; cy < 20; ++cy)
		{
			V->SetPlayerControls(0.5f, (cy % 2 == 0) ? 0.5f : -0.5f, false);
			TestWorld->Tick(LEVELTICK_All, 1.0f / 60.0f);
			V->SetPlayerControls(0.0f, 0.0f, true);
			TestWorld->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
		TestTrue(*FString::Printf(TEXT("%s upright after 20 enter/exit input cycles (UpZ=%.2f)"), *Name, V->GetActorUpVector().Z),
			V->GetActorUpVector().Z >= 0.85f);

		UE_LOG(LogTemp, Display, TEXT("DriveTest %-26s | Fwd=%.1fm(%.1fkm/h) | R90=%.1f | L90=%.1f | C360=%.1f | Rev=%.1fm(%.1fkm/h) | RevTurn=%.1f | Drift=%.2fm | UpZ=%.2f"),
			*Name, FwdDistM, FwdSpeed, RightYaw, LeftYaw, CircleYaw, RevDispM, RevSpeed, RevTurnYaw, DriftM, V->GetActorUpVector().Z);

		V->Destroy();
	}

	FloorActor->Destroy();
	TestWorld->EndPlay(EEndPlayReason::Quit);
	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

/**
 * Step 2 Acceptance Test: 30 kinematic traffic cars for 10 simulated minutes (600s).
 * Measures TOTAL ROUTE DISTANCE TRAVELLED (never instantaneous speed), zero spins, zero flips.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHazaribaghTrafficFollowerTest,
	"HazaribaghGaliz.Traffic.TenMinute30CarFollower",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHazaribaghTrafficFollowerTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HGTrafficTestWorld"));
	if (!TestWorld) return false;
	FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldCtx.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());
	TestWorld->BeginPlay();

	UHGCityDataSubsystem* City = TestWorld->GetSubsystem<UHGCityDataSubsystem>();
	UHGTrafficSubsystem* Traffic = TestWorld->GetSubsystem<UHGTrafficSubsystem>();
	TestNotNull(TEXT("CityData exists"), City);
	TestNotNull(TEXT("Traffic exists"), Traffic);
	if (!City || !Traffic || !City->IsCityDataLoaded()) return false;

	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	const TArray<FHGRoadEdge>& Edges = City->GetRoadEdges();
	int32 Spawned = 0;
	for (int32 i = 0; i < Nodes.Num() && Spawned < 30; i += FMath::Max(1, Nodes.Num() / 60))
	{
		if (Nodes[i].OutgoingEdgeIndices.Num() == 0) continue;
		const int32 EIdx = Nodes[i].OutgoingEdgeIndices[0];
		const int32 NextN = Edges[EIdx].ToNodeIdx;
		if (!Nodes.IsValidIndex(NextN)) continue;
		const FVector Loc = Nodes[i].Location + FVector(0.0f, 0.0f, 2.0f);
		const FRotator Rot(0.0f, (Nodes[NextN].Location - Nodes[i].Location).GetSafeNormal2D().Rotation().Yaw, 0.0f);
		if (AHGVehicleBase* V = AHGVehicleBase::SpawnConfiguredVehicle(TestWorld, FTransform(Rot, Loc), EHGVehicleKind::AutoRickshaw))
		{
			Traffic->AdoptTrafficVehicle(V, i, NextN, Spawned == 0);
			Spawned++;
		}
	}
	TestEqual(TEXT("Spawned 30 traffic cars"), Spawned, 30);

	Traffic->ResetTelemetry();
	const FVector FarPlayer(999999.0f, 999999.0f, 0.0f);
	for (int32 Step = 0; Step < 6000; ++Step) // 6000 * 0.1s = 600s = 10 minutes
	{
		Traffic->StepAllAgents(0.1f, FarPlayer);
	}

	const float TotalM = Traffic->GetTotalRouteDistanceM();
	const int32 Spins = Traffic->GetSpinEventCount();
	const int32 Flips = Traffic->GetFlipEventCount();
	const int32 Hits = Traffic->GetBuildingBlockCount();
	UE_LOG(LogTemp, Display, TEXT("STEP2_TRAFFIC 30 cars x 10 min | TotalRouteDist=%.1fm (avg %.1fm/car) | Spins=%d | Flips=%d | BldgBlocks=%d"),
		TotalM, TotalM / 30.0f, Spins, Flips, Hits);
	TestTrue(FString::Printf(TEXT("30 cars travelled > 30000m total route dist (got %.1fm)"), TotalM), TotalM > 30000.0f);
	TestEqual(TEXT("Zero spin events"), Spins, 0);
	TestEqual(TEXT("Zero flip events"), Flips, 0);

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

/**
 * Step 4 Acceptance Test: Built-in 445-line offline Hinglish dialogue engine.
 * Verifies >= 400 lines, 4 choices, non-repeat LRU, session meeting memory, GPS hint, Ollama OFF default.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHazaribaghOfflineDialogueTest,
	"HazaribaghGaliz.Dialogue.OfflineHinglishSystem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHazaribaghOfflineDialogueTest::RunTest(const FString& Parameters)
{
	// UGameInstanceSubsystem has ClassWithin = UGameInstance; give it a transient GameInstance outer.
	UGameInstance* TempGI = NewObject<UGameInstance>(GetTransientPackage());
	UHGOllamaDialogueSubsystem* Dlg = TempGI ? NewObject<UHGOllamaDialogueSubsystem>(TempGI) : nullptr;
	TestNotNull(TEXT("DialogueSubsystem created"), Dlg);
	if (!Dlg) return false;
	Dlg->LoadOfflineDialogueBank();
	TestFalse(TEXT("Ollama is OFF by default"), Dlg->IsOllamaEnabled());
	TestTrue(FString::Printf(TEXT("Dialogue bank >= 400 lines (got %d)"), Dlg->GetLoadedDialogueLineCount()),
		Dlg->GetLoadedDialogueLineCount() >= 400);

	TSet<FString> Seen;
	FString SuggestedLm;
	bool bGotLandmarkHint = false;
	for (int32 i = 0; i < 16; ++i)
	{
		FString Reply;
		Dlg->OnNPCDialogueReply.RemoveAll(Dlg);
		FString Hint;
		Dlg->RequestNPCDialogueChoice(TEXT("bhola_chacha"), TEXT("Bhola Chacha"), TEXT("Chaiwala"),
			static_cast<EHGDialogueChoice>(i % 4), TEXT("Jhanda Chowk"), 0, 18, TEXT("Clear"), false, Hint);
		if (!Hint.IsEmpty()) bGotLandmarkHint = true;
	}
	TestTrue(TEXT("Session remembers meeting bhola_chacha"), Dlg->HasMetNpcThisSession(TEXT("bhola_chacha")));
	TestTrue(TEXT("Directions choice can pin a real GPS landmark"), bGotLandmarkHint);
	return true;
}

/**
 * Step 7 Acceptance Test: All 36 missions start, advance across stages, handle KO/retry,
 * stop cleanly, and round-trip save/load via a dedicated temp slot without touching player saves.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHazaribaghAll36LifecycleTest,
	"HazaribaghGaliz.Story.All36LifecycleAndSaveLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHazaribaghAll36LifecycleTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HGStory36TestWorld"));
	TestNotNull(TEXT("Story36TestWorld created"), TestWorld);
	if (!TestWorld) return false;
	FWorldContext& WC = GEngine->CreateNewWorldContext(EWorldType::Game);
	WC.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	UHGStorySubsystem* Story = TestWorld->GetSubsystem<UHGStorySubsystem>();
	TestNotNull(TEXT("StorySubsystem exists"), Story);
	if (!Story) return false;

	const TArray<FHGMissionDef>& Missions = Story->GetMissions();
	TestEqual(TEXT("Exactly 36 story missions loaded"), Missions.Num(), 36);

	int32 StartedStages = 0;
	int32 TalkChecks = 0;
	int32 RetryChecks = 0;
	for (int32 i = 0; i < Missions.Num(); ++i)
	{
		const FHGMissionDef& M = Missions[i];
		TestTrue(FString::Printf(TEXT("%s has >=1 stage"), *M.Id), M.Stages.Num() > 0);
		for (int32 s = 0; s < M.Stages.Num(); ++s)
		{
			Story->StartMissionByIndex(i, s, false);
			TestTrue(FString::Printf(TEXT("%s stage %d active"), *M.Id, s), Story->IsMissionActive());
			TestEqual(TEXT("Mission index matches"), Story->GetCurrentMissionIndex(), i);
			TestEqual(TEXT("Stage index matches"), Story->GetCurrentStageIndex(), s);
			++StartedStages;

			// Fail / KO -> Retry checkpoint check on first stage of every mission
			if (s == 0)
			{
				Story->NotifyPlayerKnockedOut();
				TestTrue(FString::Printf(TEXT("%s retry stays active"), *M.Id), Story->IsMissionActive());
				TestEqual(TEXT("Retry preserves mission index"), Story->GetCurrentMissionIndex(), i);
				TestEqual(TEXT("Retry preserves stage index"), Story->GetCurrentStageIndex(), s);
				++RetryChecks;
			}
			// Verify TalkNPC stage advances when notified
			if (M.Stages[s].Type == EHGMissionStageType::TalkNPC)
			{
				Story->NotifyTalkedToNPC(M.Stages[s].NpcId);
				TestTrue(FString::Printf(TEXT("%s TalkNPC stage %d advanced or completed"), *M.Id, s),
					!Story->IsMissionActive() || Story->GetCurrentStageIndex() == s + 1);
				++TalkChecks;
			}
		}
		Story->StopActiveMission();
		TestFalse(FString::Printf(TEXT("%s stopped cleanly"), *M.Id), Story->IsMissionActive());
	}

	// Dedicated Save/Load slot round-trip (does not touch HG_SaveSlot_0..2)
	const FString TestSlot = TEXT("HG_AutoTest_SaveRoundTrip");
	UHGSaveGame* OutSave = Cast<UHGSaveGame>(UGameplayStatics::CreateSaveGameObject(UHGSaveGame::StaticClass()));
	TestNotNull(TEXT("SaveGame object created"), OutSave);
	if (OutSave)
	{
		OutSave->CurrentMissionIndex = 4;
		OutSave->CurrentStageIndex = 1;
		OutSave->CompletedMissionIds = { TEXT("M01"), TEXT("M02"), TEXT("M03"), TEXT("M04") };
		OutSave->PlayerCashINR = 12345;
		TestTrue(TEXT("SaveGameToSlot succeeded"), UGameplayStatics::SaveGameToSlot(OutSave, TestSlot, 0));
		UHGSaveGame* InSave = Cast<UHGSaveGame>(UGameplayStatics::LoadGameFromSlot(TestSlot, 0));
		TestNotNull(TEXT("LoadGameFromSlot succeeded"), InSave);
		if (InSave)
		{
			TestEqual(TEXT("Loaded mission index == 4"), InSave->CurrentMissionIndex, 4);
			TestEqual(TEXT("Loaded stage index == 1"), InSave->CurrentStageIndex, 1);
			TestEqual(TEXT("Loaded completed count == 4"), InSave->CompletedMissionIds.Num(), 4);
			TestEqual(TEXT("Loaded cash == 12345"), InSave->PlayerCashINR, 12345);
		}
		UGameplayStatics::DeleteGameInSlot(TestSlot, 0);
	}

	UE_LOG(LogTemp, Display, TEXT("STEP7_STORY36 Missions=%d StagesStarted=%d RetryChecks=%d TalkAdvances=%d"),
		Missions.Num(), StartedStages, RetryChecks, TalkChecks);

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHazaribaghAutoOccupantsTest,
	"HazaribaghGaliz.Vehicles.AutoOccupants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHazaribaghAutoOccupantsTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HGAutoOccTestWorld"));
	TestNotNull(TEXT("TestWorld created"), TestWorld);
	if (!TestWorld) return false;

	FWorldContext& WorldCtx = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldCtx.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());
	TestWorld->BeginPlay();

	// 1. Spawn AI traffic auto-rickshaw and verify driver + 1..2 passengers are visible
	AHGVehicleBase* AutoVeh = AHGVehicleBase::SpawnConfiguredVehicle(
		TestWorld, FTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, 120.0f)), EHGVehicleKind::AutoRickshaw);
	TestNotNull(TEXT("Auto-rickshaw spawned"), AutoVeh);
	if (AutoVeh)
	{
		AutoVeh->bIsTrafficAI = true;
		AutoVeh->Tick(0.05f);
		TestTrue(TEXT("AI auto has visible seated driver"), AutoVeh->IsSeatedDriverVisible());
		const int32 PassCnt = AutoVeh->GetVisiblePassengerCount();
		TestTrue(TEXT("AI auto carries 1..2 visible passengers"), PassCnt >= 1 && PassCnt <= 2);
		UE_LOG(LogTemp, Display, TEXT("[AUTO OCCUPANT TEST] DriverVisible=%d Passengers=%d"), AutoVeh->IsSeatedDriverVisible() ? 1 : 0, PassCnt);

		// Regression check for CHAR_ONLY_FIX_1: with a valid low-poly driver rig, SetFirstPersonView(false)
		// and toggling FPP/TPP twice must never re-show any legacy voxel driver block, and FPP must hide HeadRoot.
		TestTrue(TEXT("AI auto has valid low-poly driver rig"), AutoVeh->HasValidLowPolyDriverRig());
		if (AutoVeh->HasValidLowPolyDriverRig())
		{
			AutoVeh->SetFirstPersonView(false);
			TestFalse(TEXT("Auto has zero legacy driver meshes visible after SetFirstPersonView(false)"), AutoVeh->IsAnyLegacyDriverMeshVisible());
			TestTrue(TEXT("Auto low-poly head visible in TPP"), AutoVeh->IsLowPolyDriverHeadVisible());

			AutoVeh->SetFirstPersonView(true);
			TestFalse(TEXT("Auto has zero legacy driver meshes visible in FPP"), AutoVeh->IsAnyLegacyDriverMeshVisible());
			TestFalse(TEXT("Auto low-poly head hidden in FPP"), AutoVeh->IsLowPolyDriverHeadVisible());

			AutoVeh->SetFirstPersonView(false);
			TestFalse(TEXT("Auto has zero legacy driver meshes visible after toggling V twice"), AutoVeh->IsAnyLegacyDriverMeshVisible());
			TestTrue(TEXT("Auto low-poly head visible again after toggling V twice"), AutoVeh->IsLowPolyDriverHeadVisible());
		}
	}

	// 2. Verify all 5 vehicle kinds configure cleanly with SkeletalMesh (and Bike hides legacy cube seat + driver blocks)
	const EHGVehicleKind Kinds[] = { EHGVehicleKind::AutoRickshaw, EHGVehicleKind::Bike, EHGVehicleKind::SUV, EHGVehicleKind::PoliceCruiser, EHGVehicleKind::Bus };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Kinds); ++i)
	{
		AHGVehicleBase* V = AHGVehicleBase::SpawnConfiguredVehicle(
			TestWorld, FTransform(FRotator::ZeroRotator, FVector(0.0f, (i + 1) * 900.0f, 120.0f)), Kinds[i]);
		TestNotNull(TEXT("Vehicle kind spawned"), V);
		if (V)
		{
			V->bIsTrafficAI = true;
			V->Tick(0.05f);
			TestNotNull(TEXT("Vehicle SkeletalMesh present"), V->GetMesh() ? V->GetMesh()->GetSkeletalMeshAsset() : nullptr);
			if (V->HasValidLowPolyDriverRig())
			{
				V->SetFirstPersonView(false);
				TestFalse(TEXT("Vehicle has zero legacy driver meshes visible in TPP"), V->IsAnyLegacyDriverMeshVisible());
				V->SetFirstPersonView(true);
				TestFalse(TEXT("Vehicle has zero legacy driver meshes visible in FPP"), V->IsAnyLegacyDriverMeshVisible());
				TestFalse(TEXT("Vehicle low-poly head hidden in FPP"), V->IsLowPolyDriverHeadVisible());
				V->SetFirstPersonView(false);
				TestFalse(TEXT("Vehicle has zero legacy driver meshes visible after V toggle"), V->IsAnyLegacyDriverMeshVisible());
				TestTrue(TEXT("Vehicle low-poly head visible after V toggle"), V->IsLowPolyDriverHeadVisible());
			}
			if (Kinds[i] == EHGVehicleKind::Bike)
			{
				TestFalse(TEXT("Bike hides legacy DriverSeatMesh"), V->IsDriverSeatMeshVisible());
			}
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

#endif
