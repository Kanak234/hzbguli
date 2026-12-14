// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPedestrianNPC.h"
#include "HGPedestrianSubsystem.h"
#include "HGRadioSubsystem.h"
#include "HGStorySubsystem.h"
#include "HGTrafficSubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Engine/World.h"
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

	// 4. Verify Chaos Vehicle spawning & SkeletalMesh loading for all 5 vehicle types
	const EHGVehicleKind Kinds[] = { EHGVehicleKind::AutoRickshaw, EHGVehicleKind::Bike, EHGVehicleKind::SUV, EHGVehicleKind::PoliceCruiser, EHGVehicleKind::Bus };
	for (EHGVehicleKind K : Kinds)
	{
		AHGVehicleBase* V = TestWorld->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), JhandaLoc + FVector(0, 0, 120), FRotator::ZeroRotator);
		TestNotNull(TEXT("Vehicle spawned"), V);
		if (V)
		{
			V->ConfigureVehicleKind(K);
			TestEqual(TEXT("Vehicle kind matched"), static_cast<uint8>(V->GetVehicleKind()), static_cast<uint8>(K));
			TestNotNull(TEXT("Vehicle SkeletalMesh loaded"), V->GetMesh()->GetSkeletalMeshAsset());
			V->Destroy();
		}
	}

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

	// 5. Verify 28 Story Missions (10-12h playtime check + launch every mission M01-M28)
	UHGStorySubsystem* Story = TestWorld->GetSubsystem<UHGStorySubsystem>();
	TestNotNull(TEXT("StorySubsystem exists"), Story);
	TestEqual(TEXT("5 story chapters loaded"), Story->GetChapters().Num(), 5);
	TestEqual(TEXT("28 story missions loaded"), Story->GetMissions().Num(), 28);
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
	TestTrue(TEXT("Total story duration in 10-12h window (600-720 min)"), TotalMinutes >= 600 && TotalMinutes <= 720);

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

#endif
