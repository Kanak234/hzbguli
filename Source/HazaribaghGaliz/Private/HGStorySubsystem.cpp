// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGStorySubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGGameInstance.h"
#include "HGPartySubsystem.h"
#include "HGPedestrianNPC.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGRadioSubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "HGRescueSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DrawDebugHelpers.h"
#include "HGCityLoader.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

void UHGStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadMissionsJson();

	// v2.0: Get reference to RescueSubsystem for scripted rescues
	RescueSubsystem = GetWorld()->GetSubsystem<UHGRescueSubsystem>();
}

void UHGStorySubsystem::LoadMissionsJson()
{
	if (bMissionsLoaded) return;

	TArray<FString> Candidates;
	Candidates.Add(FPaths::ProjectContentDir() / TEXT("Data/missions.json"));
	Candidates.Add(FPaths::ProjectDir() / TEXT("Data/missions.json"));

	FString JsonStr;
	for (const FString& Path : Candidates)
	{
		if (FFileHelper::LoadFileToString(JsonStr, *Path))
		{
			break;
		}
	}
	if (JsonStr.IsEmpty())
	{
		UE_LOG(LogHG, Error, TEXT("missions.json not found!"));
		return;
	}

	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) return;

	if (const TArray<TSharedPtr<FJsonValue>>* ChapArr = nullptr; Root->TryGetArrayField(TEXT("chapters"), ChapArr))
	{
		for (const TSharedPtr<FJsonValue>& V : *ChapArr)
		{
			const TSharedPtr<FJsonObject>& O = V->AsObject();
			FHGChapterDef C;
			C.Chapter = O->GetIntegerField(TEXT("chapter"));
			C.Title = O->GetStringField(TEXT("title"));
			C.Subtitle = O->GetStringField(TEXT("subtitle"));
			Chapters.Add(MoveTemp(C));
		}
	}

	if (const TArray<TSharedPtr<FJsonValue>>* MissArr = nullptr; Root->TryGetArrayField(TEXT("missions"), MissArr))
	{
		for (const TSharedPtr<FJsonValue>& V : *MissArr)
		{
			const TSharedPtr<FJsonObject>& O = V->AsObject();
			FHGMissionDef M;
			M.Id = O->GetStringField(TEXT("id"));
			M.HeroTag = O->HasField(TEXT("hero")) ? O->GetStringField(TEXT("hero")) : TEXT("any");
			M.Chapter = O->GetIntegerField(TEXT("chapter"));
			M.Title = O->GetStringField(TEXT("title"));
			M.EstimatedMinutes = O->GetIntegerField(TEXT("estimated_minutes"));
			M.RewardINR = O->GetIntegerField(TEXT("reward_inr"));
			M.StartLandmark = O->GetStringField(TEXT("start_landmark"));
			M.Briefing = O->GetStringField(TEXT("briefing"));
			// v1.1 optional story-guidance fields
			O->TryGetStringField(TEXT("contact"), M.ContactName);
			if (const TArray<TSharedPtr<FJsonValue>>* CallArr = nullptr; O->TryGetArrayField(TEXT("call"), CallArr))
			{
				for (const TSharedPtr<FJsonValue>& L : *CallArr)
				{
					M.CallLines.Add(L->AsString());
				}
			}

			// v2.0: Load hero-specific call lines
			if (const TArray<TSharedPtr<FJsonValue>>* CallRishiArr = nullptr; O->TryGetArrayField(TEXT("call_rishi"), CallRishiArr))
			{
				for (const TSharedPtr<FJsonValue>& L : *CallRishiArr)
				{
					M.CallLinesRishi.Add(L->AsString());
				}
			}
			if (const TArray<TSharedPtr<FJsonValue>>* CallKishuArr = nullptr; O->TryGetArrayField(TEXT("call_kishu"), CallKishuArr))
			{
				for (const TSharedPtr<FJsonValue>& L : *CallKishuArr)
				{
					M.CallLinesKishu.Add(L->AsString());
				}
			}

			// v2.0: Load banter lines
			if (const TArray<TSharedPtr<FJsonValue>>* BanterArr = nullptr; O->TryGetArrayField(TEXT("banter"), BanterArr))
			{
				for (const TSharedPtr<FJsonValue>& B : *BanterArr)
				{
					const TSharedPtr<FJsonObject>& BO = B->AsObject();
					FHGStoryBanterEntry Entry;
					Entry.Speaker = BO->GetStringField(TEXT("speaker"));
					Entry.Line = BO->GetStringField(TEXT("line"));
					M.BanterLines.Add(MoveTemp(Entry));
				}
			}

			// v2.0: Load passed line
			if (const TSharedPtr<FJsonObject>* PassedObj = nullptr; O->TryGetObjectField(TEXT("passed"), PassedObj))
			{
				FHGStoryPassedLine PL;
				PL.Speaker = (*PassedObj)->GetStringField(TEXT("speaker"));
				PL.Line = (*PassedObj)->GetStringField(TEXT("line"));
				M.PassedLine = MoveTemp(PL);
			}

			// v2.0: Load Rahul Siyar lines (optional)
			if (const TArray<TSharedPtr<FJsonValue>>* RahulArr = nullptr; O->TryGetArrayField(TEXT("rahul_siyar"), RahulArr))
			{
				for (const TSharedPtr<FJsonValue>& R : *RahulArr)
				{
					const TSharedPtr<FJsonObject>& RO = R->AsObject();
					FHGStoryBanterEntry Entry;
					Entry.Speaker = RO->GetStringField(TEXT("speaker"));
					Entry.Line = RO->GetStringField(TEXT("line"));
					M.RahulSiyarLines.Add(MoveTemp(Entry));
				}
			}

			// v2.0: Load rescue lines (optional)
			if (const TArray<TSharedPtr<FJsonValue>>* RescueArr = nullptr; O->TryGetArrayField(TEXT("rescue"), RescueArr))
			{
				for (const TSharedPtr<FJsonValue>& R : *RescueArr)
				{
					const TSharedPtr<FJsonObject>& RO = R->AsObject();
					FHGStoryBanterEntry Entry;
					Entry.Speaker = RO->GetStringField(TEXT("speaker"));
					Entry.Line = RO->GetStringField(TEXT("line"));
					M.RescueLines.Add(MoveTemp(Entry));
				}
			}

			const TArray<TSharedPtr<FJsonValue>>& StArr = O->GetArrayField(TEXT("stages"));
			for (const TSharedPtr<FJsonValue>& SV : StArr)
			{
				const TSharedPtr<FJsonObject>& SO = SV->AsObject();
				FHGMissionStage St;
				const FString TypeStr = SO->GetStringField(TEXT("type"));
				if (TypeStr == TEXT("EnterVehicle")) St.Type = EHGMissionStageType::EnterVehicle;
				else if (TypeStr == TEXT("TalkNPC")) St.Type = EHGMissionStageType::TalkNPC;
				else if (TypeStr == TEXT("NeutralizeTargets")) St.Type = EHGMissionStageType::NeutralizeTargets;
				else if (TypeStr == TEXT("EvadeWanted")) St.Type = EHGMissionStageType::EvadeWanted;
				else St.Type = EHGMissionStageType::ReachLocation;

				SO->TryGetStringField(TEXT("landmark"), St.LandmarkName);
				SO->TryGetStringField(TEXT("prompt"), St.PromptText);
				double Rad = 2000.0;
				if (SO->TryGetNumberField(TEXT("radius_cm"), Rad)) St.RadiusCm = static_cast<float>(Rad);
				SO->TryGetStringField(TEXT("vehicle"), St.VehicleType);
				SO->TryGetStringField(TEXT("npc_id"), St.NpcId);
				SO->TryGetStringField(TEXT("npc_name"), St.NpcName);
				SO->TryGetStringField(TEXT("npc_role"), St.NpcRole);
				SO->TryGetStringField(TEXT("faction"), St.Faction);
				SO->TryGetNumberField(TEXT("count"), St.TargetCount);
				SO->TryGetNumberField(TEXT("target_stars"), St.TargetWantedStars);

				M.Stages.Add(MoveTemp(St));
			}
			Missions.Add(MoveTemp(M));
		}
	}

	bMissionsLoaded = true;
	UE_LOG(LogHG, Log, TEXT("Loaded %d chapters, %d story missions."), Chapters.Num(), Missions.Num());
}

void UHGStorySubsystem::StartMissionByIndex(int32 MissionIndex, int32 StageIndex, bool bTeleportToStart)
{
	LoadMissionsJson();
	if (!Missions.IsValidIndex(MissionIndex)) return;

	CleanupStageActors();
	CurrentMissionIdx = MissionIndex;
	CurrentStageIdx = FMath::Max(0, StageIndex);
	bMissionActive = true;

	const FHGMissionDef& M = Missions[CurrentMissionIdx];

	// v2.0: Check if mission requires specific hero and prompt switch if needed
	if (M.HeroTag.Equals(TEXT("rishi"), ESearchCase::IgnoreCase) ||
	    M.HeroTag.Equals(TEXT("kishu"), ESearchCase::IgnoreCase))
	{
		// Don't prompt for M01 (Rishi intro) - it's the starting mission
		if (!(CurrentMissionIdx == 0 && M.HeroTag.Equals(TEXT("rishi"), ESearchCase::IgnoreCase)))
		{
			bHeroSwitchPromptShown = false;
			MaybePromptHeroSwitch();
		}
	}

	// Teleport player to an open, camera-clear spot beside the mission starting landmark when launched from the MENU.
	// (v1.1: walking into the mission marker starts the mission in place — no teleport surprise.)
	if (StageIndex == 0 && bTeleportToStart)
	{
		if (UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
		{
			bool bFound = false;
			const FVector StartLoc = City->GetLandmarkLocation(M.StartLandmark, bFound);
			if (bFound)
			{
				// Face along the route toward the first stage objective (or road direction)
				FVector FaceTarget = StartLoc + FVector(1000.0f, 0.0f, 0.0f);
				if (M.Stages.Num() > 0 && !M.Stages[0].LandmarkName.IsEmpty())
				{
					bool bFoundSt = false;
					const FVector StLoc = City->GetLandmarkLocation(M.Stages[0].LandmarkName, bFoundSt);
					if (bFoundSt && FVector::Dist2D(StLoc, StartLoc) > 200.0f) FaceTarget = StLoc;
				}
				if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(GetWorld(), AHGCityLoader::StaticClass())))
				{
					Loader->ForceStreamAroundLocation(StartLoc);
				}
				if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
				{
					// Exit vehicle first if driving
					if (AHGVehicleBase* Veh = Cast<AHGVehicleBase>(Pawn))
					{
						Veh->ExitVehicle();
					}
					if (APawn* FootPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
					{
						FVector SafeLoc = StartLoc;
						float SafeYaw = 0.0f;
						const bool bOk = FindOpenSpotNear(GetWorld(), StartLoc, FaceTarget, FootPawn, SafeLoc, SafeYaw, true);
						if (!bOk)
						{
							UE_LOG(LogHG, Warning, TEXT("[START SPOT] Failed open-spot check for %s (%s); using fallback %s"), *M.Id, *M.StartLandmark, *SafeLoc.ToCompactString());
						}
						FootPawn->SetActorLocationAndRotation(SafeLoc, FRotator(0.0f, SafeYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
						if (AController* C = FootPawn->GetController())
						{
							C->SetControlRotation(FRotator(-6.0f, SafeYaw, 0.0f));
						}
					}
				}
			}
		}
	}

	// Clear per-mission rescue/Rahul flags strictly on fresh mission start (NOT checkpoint retry!)
	CombatElapsedSec = 0.0f;
	if (StageIndex == 0 && bTeleportToStart)
	{
		CompletedRescueMissions.Remove(M.Id);
		PlayedRahulSiyarMissions.Remove(M.Id);
	}

	// v1.1: big persistent mission card (7 s) instead of a 5 s toast that other toasts overwrote.
	if (StageIndex == 0)
	{
		ShowMissionCard(FString::Printf(TEXT("%s  ·  %s"), *M.Id, *M.Title), M.Briefing, 7.0f);
	}
	PhoneCallStartTime = -100.0f; // hang up any ringing call once the mission is under way

	// v2.0: Pick hero-specific call lines
	PickCallLinesForActiveHero();

	// v2.0: Reset banter state
	ActiveBanterLines = M.BanterLines;
	ActivePassedLine = M.PassedLine;
	BanterLineIndex = 0;
	BanterTimer = 0.0f;
	bBanterPlaying = false;

	SetupCurrentStage();

	// v2.0 FINAL_FIX: Park a real drivable vehicle beside the player whenever Stage 0 is a long drive (>400m) with no EnterVehicle stage (e.g. M12, M26!)
	if (StageIndex == 0 && bTeleportToStart && M.Stages.Num() > 0 && M.Stages[0].Type == EHGMissionStageType::ReachLocation)
	{
		if (UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
		{
			bool bFoundGoal = false;
			const FVector GoalLoc = City->GetLandmarkLocation(M.Stages[0].LandmarkName, bFoundGoal);
			APawn* FootP = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
			if (FootP && bFoundGoal && FVector::Dist2D(FootP->GetActorLocation(), GoalLoc) > 40000.0f)
			{
				const FVector HeroPos = FootP->GetActorLocation();
				const int32 RN = City->FindNearestRoadNode(HeroPos);
				const TArray<FHGRoadNode>& RNodes = City->GetRoadNodes();
				FVector VehLoc = HeroPos + FootP->GetActorForwardVector() * 550.0f;
				float VehYaw = FootP->GetActorRotation().Yaw;
				if (RNodes.IsValidIndex(RN))
				{
					VehLoc = RNodes[RN].Location;
					if (RNodes[RN].OutgoingEdgeIndices.Num() > 0)
					{
						const int32 NextN = City->GetRoadEdges()[RNodes[RN].OutgoingEdgeIndices[0]].ToNodeIdx;
						if (RNodes.IsValidIndex(NextN))
						{
							const FVector Dir = (RNodes[NextN].Location - VehLoc).GetSafeNormal2D();
							VehYaw = Dir.Rotation().Yaw;
							VehLoc += Dir * 450.0f;
						}
					}
				}
				FHitResult G;
				if (GetWorld()->LineTraceSingleByChannel(G, FVector(VehLoc.X, VehLoc.Y, 600.0f), FVector(VehLoc.X, VehLoc.Y, -300.0f), ECC_WorldStatic))
				{
					VehLoc.Z = FMath::Min(G.ImpactPoint.Z, 12.0f) + 4.0f;
				}
				else VehLoc.Z = 4.0f;
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				const EHGVehicleKind Kind = (M.Id == TEXT("M12") || M.Id == TEXT("M26")) ? EHGVehicleKind::SUV : EHGVehicleKind::AutoRickshaw;
				if (AHGVehicleBase* ParkedRide = AHGVehicleBase::SpawnConfiguredVehicle(GetWorld(), FTransform(FRotator(0.0f, VehYaw, 0.0f), VehLoc), Kind, SP.SpawnCollisionHandlingOverride))
				{
					ParkedRide->ResetPhysicsUprightZeroVelocity(VehLoc, VehYaw);
					StageVehicle = ParkedRide;
					UE_LOG(LogHG, Log, TEXT("[STORY] Spawned drivable starter ride (%d) for %s at %s"), static_cast<int32>(Kind), *M.Id, *VehLoc.ToCompactString());
				}
			}
		}
	}
}

void UHGStorySubsystem::StopActiveMission()
{
	bMissionActive = false;
	CleanupStageActors();
	UpdateObjectiveBeacon(false, FVector::ZeroVector);
}

void UHGStorySubsystem::RetryCurrentCheckpoint()
{
	if (!Missions.IsValidIndex(CurrentMissionIdx)) return;
	// v2.0 FINAL_FIX: Allow scripted rescue to trigger again on checkpoint retry!
	CompletedRescueMissions.Remove(Missions[CurrentMissionIdx].Id);
	CombatElapsedSec = 0.0f;
	// Restore player near active objective (NOT 2.4 km away at Jhanda Chowk!)
	StartMissionByIndex(CurrentMissionIdx, CurrentStageIdx, false);
	if (APawn* P = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		FVector SafeLoc = ActiveObjectiveLocation;
		float SafeYaw = 0.0f;
		FindOpenSpotNear(GetWorld(), ActiveObjectiveLocation, ActiveObjectiveLocation + FVector(1000.0f, 0.0f, 0.0f), P, SafeLoc, SafeYaw, true);
		P->SetActorLocationAndRotation(SafeLoc, FRotator(0.0f, SafeYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void UHGStorySubsystem::SetupCurrentStage()
{
	CleanupStageActors();
	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx)) return;
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	if (!M.Stages.IsValidIndex(CurrentStageIdx))
	{
		CompleteCurrentMission();
		return;
	}

	const FHGMissionStage& Stage = M.Stages[CurrentStageIdx];
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!City) return;

	bool bFound = false;
	ActiveObjectiveLocation = City->GetLandmarkLocation(Stage.LandmarkName, bFound);
	if (!bFound) ActiveObjectiveLocation = FVector::ZeroVector;
	ActiveObjectiveLocation.Z = City->GetTerrainZAt(ActiveObjectiveLocation.X, ActiveObjectiveLocation.Y);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	if (Stage.Type == EHGMissionStageType::EnterVehicle)
	{
		EHGVehicleKind Kind = EHGVehicleKind::AutoRickshaw;
		if (Stage.VehicleType.Equals(TEXT("Bike"), ESearchCase::IgnoreCase)) Kind = EHGVehicleKind::Bike;
		else if (Stage.VehicleType.Equals(TEXT("SUV"), ESearchCase::IgnoreCase)) Kind = EHGVehicleKind::SUV;
		else if (Stage.VehicleType.Equals(TEXT("Bus"), ESearchCase::IgnoreCase)) Kind = EHGVehicleKind::Bus;

		// v1.1: park the mission vehicle ON the nearest road lane, upright, with a ground trace
		// (old: objective + (3m,2m,+80cm), which could be inside a building and then drop from a roof).
		FVector VehSpawn = ActiveObjectiveLocation + FVector(300.0f, 200.0f, 0.0f);
		float VehYaw = 0.0f;
		const int32 RoadN = City->FindNearestRoadNode(ActiveObjectiveLocation);
		const TArray<FHGRoadNode>& RNodes = City->GetRoadNodes();
		if (RNodes.IsValidIndex(RoadN))
		{
			VehSpawn = RNodes[RoadN].Location;
			if (RNodes[RoadN].OutgoingEdgeIndices.Num() > 0)
			{
				const int32 NextN = City->GetRoadEdges()[RNodes[RoadN].OutgoingEdgeIndices[0]].ToNodeIdx;
				if (RNodes.IsValidIndex(NextN))
				{
					const FVector Dir = (RNodes[NextN].Location - VehSpawn).GetSafeNormal2D();
					VehYaw = Dir.Rotation().Yaw;
					VehSpawn += Dir * 500.0f + FVector(Dir.Y, -Dir.X, 0.0f) * 200.0f; // 5 m along, kerb side (left)
				}
			}
		}
		FHitResult Ground;
		if (GetWorld()->LineTraceSingleByChannel(Ground, FVector(VehSpawn.X, VehSpawn.Y, 800.0f), FVector(VehSpawn.X, VehSpawn.Y, -300.0f), ECC_WorldStatic))
		{
			VehSpawn.Z = FMath::Min(Ground.ImpactPoint.Z, 10.0f) + 4.0f;
		}
		else
		{
			VehSpawn.Z = 4.0f;
		}
		if (AHGVehicleBase* V = AHGVehicleBase::SpawnConfiguredVehicle(GetWorld(), FTransform(FRotator(0.0f, VehYaw, 0.0f), VehSpawn), Kind, Params.SpawnCollisionHandlingOverride))
		{
			V->ResetPhysicsUprightZeroVelocity(VehSpawn, VehYaw);
			StageVehicle = V;
			// v1.2.1 FIX: beacon + GPS must point at the CAR. They stayed on the landmark, e.g. ~49 m away in M01.
			ActiveObjectiveLocation = V->GetActorLocation();
		}
	}
	else if (Stage.Type == EHGMissionStageType::NeutralizeTargets)
	{
		const EHGFaction Fac = Stage.Faction.Equals(TEXT("Cartel"), ESearchCase::IgnoreCase) ? EHGFaction::Cartel : EHGFaction::Syndicate;
		const int32 Count = FMath::Max(1, Stage.TargetCount);
		for (int32 i = 0; i < Count; ++i)
		{
			const float Ang = (TWO_PI * i) / Count;
			const FVector RawLoc = ActiveObjectiveLocation + FVector(FMath::Cos(Ang) * 1400.0f, FMath::Sin(Ang) * 1400.0f, 0.0f);
			FVector SpawnLoc = RawLoc;
			float SpawnYaw = 0.0f;
			FindOpenSpotNear(GetWorld(), RawLoc, ActiveObjectiveLocation, nullptr, SpawnLoc, SpawnYaw, false);
			if (AHGPedestrianNPC* Enemy = GetWorld()->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), SpawnLoc, FRotator(0.0f, SpawnYaw, 0.0f), Params))
			{
				Enemy->InitializeNPC(Fac, FString::Printf(TEXT("enemy_%d"), i),
					Fac == EHGFaction::Cartel ? TEXT("Jheel Cartel Hover-Runner") : TEXT("Koyla Combine Cyber-Enforcer"),
					TEXT("Hostile syndicate operative"));
				Enemy->bIsMissionTarget = true;
				StageEnemies.Add(Enemy);
			}
		}
	}
	else if (Stage.Type == EHGMissionStageType::EvadeWanted)
	{
		if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ForceWantedStars(FMath::Max(1, Stage.TargetWantedStars));
		}
		bWaitingForWantedClear = true;
	}
}

void UHGStorySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!PlayerPawn) return;

	// v1.1: no active mission -> the Story Director offers the next one (phone call + marker)
	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx))
	{
		UpdateStoryDirector(DeltaTime, PlayerPawn);
		return;
	}
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	if (!M.Stages.IsValidIndex(CurrentStageIdx)) return;

	const FHGMissionStage& Stage = M.Stages[CurrentStageIdx];

	// v1.2.1: "get in the vehicle" objective follows the real vehicle, even if something pushed it
	if (Stage.Type == EHGMissionStageType::EnterVehicle && StageVehicle.IsValid())
	{
		ActiveObjectiveLocation = StageVehicle->GetActorLocation();
	}

	// v1.1: TalkNPC objective follows the actual NPC (he may have wandered from the landmark)
	if (Stage.Type == EHGMissionStageType::TalkNPC && !Stage.NpcId.IsEmpty())
	{
		TArray<AActor*> Peds;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AHGPedestrianNPC::StaticClass(), Peds);
		for (AActor* A : Peds)
		{
			if (const AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A); Ped && Ped->GetNpcId().Equals(Stage.NpcId, ESearchCase::IgnoreCase))
			{
				ActiveObjectiveLocation = Ped->GetActorLocation();
				break;
			}
		}
	}

	// v1.1: REAL in-world beacon (Shipping-safe). The old DrawDebugCylinder never rendered in the
	// packaged game — that's why nobody could see where to go.
	UpdateObjectiveBeacon(Stage.Type != EHGMissionStageType::NeutralizeTargets, ActiveObjectiveLocation);

	const float Dist = FVector::Dist2D(PlayerPawn->GetActorLocation(), ActiveObjectiveLocation);

	switch (Stage.Type)
	{
	case EHGMissionStageType::ReachLocation:
		if (Dist <= Stage.RadiusCm)
		{
			AdvanceStage();
		}
		break;

	case EHGMissionStageType::EnterVehicle:
		if (AHGVehicleBase* DrivenVeh = Cast<AHGVehicleBase>(PlayerPawn))
		{
			if (!StageVehicle.IsValid() || DrivenVeh == StageVehicle.Get())
			{
				AdvanceStage();
			}
		}
		break;

	case EHGMissionStageType::NeutralizeTargets:
	{
		int32 Alive = 0;
		for (const TWeakObjectPtr<AHGPedestrianNPC>& E : StageEnemies)
		{
			if (E.IsValid() && !E->IsStunned())
			{
				++Alive;
			}
		}
		if (Alive == 0)
		{
			AdvanceStage();
		}
		break;
	}

	case EHGMissionStageType::EvadeWanted:
	{
		UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>();
		const int32 Stars = Wanted ? Wanted->GetWantedStars() : 0;
		if (Stars == 0 && Dist <= Stage.RadiusCm)
		{
			AdvanceStage();
		}
		break;
	}

	default:
		break;
	}

	// v2.0: Show banter during driving stages (EnterVehicle, ReachLocation while in vehicle)
	if (Stage.Type == EHGMissionStageType::EnterVehicle || Stage.Type == EHGMissionStageType::ReachLocation)
	{
		if (AHGVehicleBase* Veh = Cast<AHGVehicleBase>(PlayerPawn))
		{
			MaybeShowBanter();
		}
	}

	// v2.0 FINAL_FIX: Track real combat engagement time only while hero is within 60 m of living stage enemies!
	bool bNearLivingEnemy = false;
	for (const TWeakObjectPtr<AHGPedestrianNPC>& E : StageEnemies)
	{
		if (E.IsValid() && !E->IsStunned() && FVector::Dist2D(PlayerPawn->GetActorLocation(), E->GetActorLocation()) <= 6000.0f)
		{
			bNearLivingEnemy = true;
			break;
		}
	}
	if (bNearLivingEnemy)
	{
		CombatElapsedSec += DeltaTime;
	}
	else
	{
		CombatElapsedSec = 0.0f;
	}

	// v2.0: Check for scripted rescues
	if (Stage.Type == EHGMissionStageType::NeutralizeTargets || Stage.Type == EHGMissionStageType::EvadeWanted)
	{
		MaybeTriggerRescue();
	}

	// v2.0: Check for Rahul Siyar lines
	MaybeShowRahulSiyarLine();
}

void UHGStorySubsystem::NotifyTalkedToNPC(const FString& NpcId)
{
	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx)) return;
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	if (!M.Stages.IsValidIndex(CurrentStageIdx)) return;

	const FHGMissionStage& Stage = M.Stages[CurrentStageIdx];
	if (Stage.Type == EHGMissionStageType::TalkNPC &&
		(Stage.NpcId.IsEmpty() || Stage.NpcId.Equals(NpcId, ESearchCase::IgnoreCase)))
	{
		AdvanceStage();
	}
}

void UHGStorySubsystem::NotifyPlayerKnockedOut()
{
	if (!bMissionActive) return;
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		PC->ShowToastBanner(TEXT("Knocked out! Checkpoint restored — press onward!"));
	}
	RetryCurrentCheckpoint();
}

void UHGStorySubsystem::AdvanceStage()
{
	++CurrentStageIdx;

	// Save checkpoint progress to GameInstance
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetWorld()->GetGameInstance()))
	{
		GI->PendingMissionIndex = CurrentMissionIdx;
		GI->PendingStageIndex = CurrentStageIdx;
	}

	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
		{
			if (USoundWave* Chime = Radio->LoadSoundWaveFromWavFile(TEXT("Audio/SFX_Mission_Chime.wav")))
			{
				UGameplayStatics::PlaySound2D(GetWorld(), Chime, 0.7f);
			}
		}
	}

	SetupCurrentStage();
}

void UHGStorySubsystem::CompleteCurrentMission()
{
	const FHGMissionDef Completed = Missions[CurrentMissionIdx];
	CompletedMissionIds.AddUnique(Completed.Id);

	if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		if (AHGPlayerCharacter* PlayerChar = PC->GetPlayerCharacterRef())
		{
			PlayerChar->AddCashINR(Completed.RewardINR);
		}
		PC->ShowToastBanner(FString::Printf(TEXT("MISSION PASSED: %s (+Rs %d)"), *Completed.Title, Completed.RewardINR));
	}

	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetWorld()->GetGameInstance()))
	{
		GI->CompletedMissionIds = CompletedMissionIds;
	}

	// v2.0: Show mission passed line from dialogue
	if (!ActivePassedLine.Line.IsEmpty())
	{
		if (AHGPlayerController* PC2 = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
		{
			PC2->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), *ActivePassedLine.Speaker, *ActivePassedLine.Line));
		}
	}

	// v1.1: NO instant teleport into the next mission. The mission ends, a "MISSION PASSED" card shows,
	// and a few seconds later the next contact phones you and a marker + GPS route appear (GTA-IV flow).
	bMissionActive = false;
	CleanupStageActors();
	UpdateObjectiveBeacon(false, FVector::ZeroVector);
	DirectorIdleSec = 0.0f;
	LastCalledMissionIdx = INDEX_NONE;
	CompletedRescueMissions.Empty(); // Reset rescue tracking for next mission
	PlayedRahulSiyarMissions.Empty();
	bHeroSwitchPromptShown = false;
	if (CurrentMissionIdx + 1 < Missions.Num())
	{
		ShowMissionCard(TEXT("MISSION PASSED"), FString::Printf(TEXT("%s  (+Rs %d)\nThoda ghoomo-phiro... agla kaam phone pe aayega."), *Completed.Title, Completed.RewardINR), 6.0f);
	}
	else
	{
		ShowMissionCard(TEXT("HAZARIBAGH 2172 — AZAAD!"), TEXT("Saare 6 chapters complete. Free roam jaari rakho."), 9.0f);
	}
}

void UHGStorySubsystem::CleanupStageActors()
{
	for (const TWeakObjectPtr<AHGPedestrianNPC>& E : StageEnemies)
	{
		if (E.IsValid()) E->Destroy();
	}
	StageEnemies.Empty();
	StageVehicle.Reset();
	bWaitingForWantedClear = false;
}

FString UHGStorySubsystem::GetCurrentMissionHeader() const
{
	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx))
	{
		return TEXT("SIMULATOR / FREE ROAM");
	}
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	return FString::Printf(TEXT("CH %d · %s: %s"), M.Chapter, *M.Id, *M.Title);
}

FString UHGStorySubsystem::GetCurrentObjectivePrompt() const
{
	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx))
	{
		FVector MarkerLoc; FString Label, Contact;
		if (GetMissionStartMarker(MarkerLoc, Label, Contact))
		{
			return FString::Printf(TEXT("Agla mission: %s — GPS ki magenta line follow karo, marker me ruko. [T] call dobara suno"), *Label);
		}
		return TEXT("Explore Hazaribagh | [E] Talk | [F] Drive | [J] Taxi/Delivery/Race | [F8] Demo Panel");
	}
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	if (M.Stages.IsValidIndex(CurrentStageIdx))
	{
		return M.Stages[CurrentStageIdx].PromptText;
	}
	return M.Briefing;
}


// =====================================================================================
// v1.1 STORY DIRECTOR — GTA-IV style guidance (phone call -> marker -> GPS -> objectives)
// =====================================================================================

int32 UHGStorySubsystem::GetNextAvailableMissionIndex() const
{
	// Completed list = ours + whatever a loaded save put in the GameInstance
	TArray<FString> Done = CompletedMissionIds;
	if (const UHGGameInstance* GI = Cast<UHGGameInstance>(GetWorld() ? GetWorld()->GetGameInstance() : nullptr))
	{
		for (const FString& Id : GI->CompletedMissionIds) Done.AddUnique(Id);
	}
	for (int32 i = 0; i < Missions.Num(); ++i)
	{
		if (!Done.Contains(Missions[i].Id)) return i;
	}
	return INDEX_NONE;
}

FVector UHGStorySubsystem::GetMissionStartLocation(int32 MissionIdx, bool& bFound) const
{
	bFound = false;
	const UHGCityDataSubsystem* City = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!City || !Missions.IsValidIndex(MissionIdx)) return FVector::ZeroVector;
	FVector Loc = City->GetLandmarkLocation(Missions[MissionIdx].StartLandmark, bFound);
	Loc.Z = 0.0f;
	return Loc;
}

bool UHGStorySubsystem::GetMissionStartMarker(FVector& OutLoc, FString& OutLabel, FString& OutContact) const
{
	if (bMissionActive) return false;
	const int32 Next = GetNextAvailableMissionIndex();
	if (!Missions.IsValidIndex(Next)) return false;
	bool bFound = false;
	OutLoc = GetMissionStartLocation(Next, bFound);
	if (!bFound) return false;
	const FHGMissionDef& M = Missions[Next];
	OutLabel = FString::Printf(TEXT("%s %s @ %s"), *M.Id, *M.Title, *M.StartLandmark);
	FString Caller; TArray<FString> Dummy;
	BuildDefaultCallForMission(Next, Caller, Dummy);
	OutContact = Caller;
	return true;
}

bool UHGStorySubsystem::HasGuidanceTarget(FVector& OutLoc) const
{
	if (bMissionActive)
	{
		OutLoc = ActiveObjectiveLocation;
		return true;
	}
	FString L, C;
	return GetMissionStartMarker(OutLoc, L, C);
}

FString UHGStorySubsystem::GetStageProgressText() const
{
	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx)) return FString();
	return FString::Printf(TEXT("Step %d/%d"), CurrentStageIdx + 1, Missions[CurrentMissionIdx].Stages.Num());
}

void UHGStorySubsystem::GetActiveEnemyLocations(TArray<FVector>& OutLocs) const
{
	for (const TWeakObjectPtr<AHGPedestrianNPC>& E : StageEnemies)
	{
		if (E.IsValid() && !E->IsStunned()) OutLocs.Add(E->GetActorLocation());
	}
}

FString UHGStorySubsystem::GetCurrentTalkTargetId() const
{
	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx)) return FString();
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	if (!M.Stages.IsValidIndex(CurrentStageIdx)) return FString();
	const FHGMissionStage& St = M.Stages[CurrentStageIdx];
	return (St.Type == EHGMissionStageType::TalkNPC) ? St.NpcId : FString();
}

void UHGStorySubsystem::BuildDefaultCallForMission(int32 MissionIdx, FString& OutCaller, TArray<FString>& OutLines) const
{
	if (!Missions.IsValidIndex(MissionIdx)) return;
	const FHGMissionDef& M = Missions[MissionIdx];
	OutCaller = M.ContactName.IsEmpty() ? FString(TEXT("Bhola Chacha")) : M.ContactName;
	if (M.CallLines.Num() > 0)
	{
		OutLines = M.CallLines;
	}
	else
	{
		OutLines.Add(M.Briefing);
	}
	// Address whichever hero is currently active (e.g., "Kishu beta!" instead of hardcoded "Rishi beta!")
	FString ActiveHeroName = TEXT("Rishi");
	if (GetWorld())
	{
		if (const UHGPartySubsystem* Party = GetWorld()->GetSubsystem<UHGPartySubsystem>())
		{
			if (const AHGPlayerCharacter* H = Party->GetActiveHero())
			{
				ActiveHeroName = H->GetHeroDisplayName();
			}
		}
	}
	if (ActiveHeroName != TEXT("Rishi"))
	{
		for (FString& Line : OutLines)
		{
			Line.ReplaceInline(TEXT("Rishi"), *ActiveHeroName, ESearchCase::CaseSensitive);
		}
	}
	OutLines.Add(FString::Printf(TEXT("[GPS] %s pe aao — map pe magenta line follow karo."), *M.StartLandmark));
}

void UHGStorySubsystem::StartPhoneCall(const FString& Caller, const TArray<FString>& Lines)
{
	PhoneCaller = Caller;
	PhoneLines = Lines;
	PhoneCallStartTime = GetWorld()->GetTimeSeconds();
	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
		{
			if (USoundWave* Ring = Radio->LoadSoundWaveFromWavFile(TEXT("Audio/SFX_Mission_Chime.wav")))
			{
				UGameplayStatics::PlaySound2D(GetWorld(), Ring, 0.8f);
			}
		}
	}
}

bool UHGStorySubsystem::IsPhoneCallActive() const
{
	if (!GetWorld() || PhoneLines.Num() == 0) return false;
	const float Elapsed = GetWorld()->GetTimeSeconds() - PhoneCallStartTime;
	return Elapsed >= 0.0f && Elapsed < 1.5f + PhoneLines.Num() * 4.5f;
}

FString UHGStorySubsystem::GetPhoneCurrentLine() const
{
	if (!IsPhoneCallActive()) return FString();
	const float Elapsed = GetWorld()->GetTimeSeconds() - PhoneCallStartTime;
	if (Elapsed < 1.5f) return TEXT("*ring ring* ... Jugaad-Phone pe call aa raha hai");
	const int32 LineIdx = FMath::Clamp(FMath::FloorToInt((Elapsed - 1.5f) / 4.5f), 0, PhoneLines.Num() - 1);
	return PhoneLines[LineIdx];
}

void UHGStorySubsystem::ReplayLastCall()
{
	if (bMissionActive)
	{
		// During a mission: re-show the briefing card instead
		if (Missions.IsValidIndex(CurrentMissionIdx))
		{
			const FHGMissionDef& M = Missions[CurrentMissionIdx];
			ShowMissionCard(FString::Printf(TEXT("%s  ·  %s"), *M.Id, *M.Title), M.Briefing, 7.0f);
		}
		return;
	}
	const int32 Next = GetNextAvailableMissionIndex();
	if (!Missions.IsValidIndex(Next)) return;
	FString Caller; TArray<FString> Lines;
	BuildDefaultCallForMission(Next, Caller, Lines);
	StartPhoneCall(Caller, Lines);
	LastCalledMissionIdx = Next;
}

void UHGStorySubsystem::ShowMissionCard(const FString& Title, const FString& Body, float Seconds)
{
	MissionCardTitle = Title;
	MissionCardBody = Body;
	// v2.1 HUD cleanup: keep mission card concise (max 5 seconds), then rely on the single top line.
	const float ClampedSec = FMath::Min(Seconds, 5.0f);
	MissionCardExpireTime = GetWorld() ? GetWorld()->GetTimeSeconds() + ClampedSec : ClampedSec;
}

bool UHGStorySubsystem::IsMissionCardVisible() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < MissionCardExpireTime;
}

void UHGStorySubsystem::UpdateStoryDirector(float DeltaTime, APawn* PlayerPawn)
{
	const AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0));
	if (!PC || !PC->IsInGameplay())
	{
		UpdateObjectiveBeacon(false, FVector::ZeroVector);
		return;
	}

	const int32 Next = GetNextAvailableMissionIndex();
	if (!Missions.IsValidIndex(Next))
	{
		UpdateObjectiveBeacon(false, FVector::ZeroVector);
		return;
	}

	bool bFound = false;
	const FVector StartLoc = GetMissionStartLocation(Next, bFound);
	if (!bFound) return;

	// 1) Phone call: first one 4 s into play (so new players instantly know what to do), later ones
	//    6 s after the previous mission passed. Re-offered every 3 minutes if ignored.
	DirectorIdleSec += DeltaTime;
	const bool bNeverCalled = (LastCalledMissionIdx != Next);
	if ((bNeverCalled && DirectorIdleSec > (CompletedMissionIds.Num() == 0 ? 4.0f : 6.0f)) || DirectorIdleSec > 180.0f)
	{
		FString Caller; TArray<FString> Lines;
		BuildDefaultCallForMission(Next, Caller, Lines);
		StartPhoneCall(Caller, Lines);
		LastCalledMissionIdx = Next;
		DirectorIdleSec = 0.0f;
	}

	// 2) Mission-start marker = beacon at the landmark (also the GPS target, see AHGHUD)
	UpdateObjectiveBeacon(true, StartLoc);

	// 3) Start the mission when the player stands/stops in the 9 m marker for 1 s.
	//    Blocked while wanted or during a free-roam job, with a clear reason on screen.
	const float Dist = FVector::Dist2D(PlayerPawn->GetActorLocation(), StartLoc);
	if (Dist > 900.0f)
	{
		MarkerDwellSec = 0.0f;
		return;
	}
	AHGPlayerController* MutablePC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0));
	if (const UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>(); Wanted && Wanted->GetWantedStars() > 0)
	{
		if (MutablePC) MutablePC->ShowToastBanner(TEXT("Pehle police se bacho (wanted level hatao), phir mission shuru hoga."));
		MarkerDwellSec = 0.0f;
		return;
	}
	if (UHGFreeRoamActivitySubsystem* Act = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>(); Act && Act->GetActiveJobType() != EHGFreeRoamJobType::None)
	{
		if (MutablePC) MutablePC->ShowToastBanner(TEXT("Free-roam job chal raha hai — pehle use khatam karo."));
		MarkerDwellSec = 0.0f;
		return;
	}
	const float Speed = PlayerPawn->GetVelocity().Size2D();
	if (Speed < 400.0f) // walking pace or a slowed-down car
	{
		MarkerDwellSec += DeltaTime;
		if (MarkerDwellSec >= 1.0f)
		{
			MarkerDwellSec = 0.0f;
			StartMissionByIndex(Next, 0, false);
		}
	}
}

void UHGStorySubsystem::UpdateObjectiveBeacon(bool bShow, const FVector& Loc)
{
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("ReelCapture")))
	{
		bShow = false;
	}
#endif
	UWorld* World = GetWorld();
	if (!World) return;

	if (!bShow)
	{
		if (ObjectiveBeacon) ObjectiveBeacon->SetActorHiddenInGame(true);
		return;
	}

	if (!ObjectiveBeacon)
	{
		// Tall glowing voxel pillar (Shipping-safe replacement for DrawDebugCylinder).
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ObjectiveBeacon = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Loc, FRotator::ZeroRotator, Params);
		if (ObjectiveBeacon)
		{
			UStaticMeshComponent* SMC = ObjectiveBeacon->GetStaticMeshComponent();
			SMC->SetMobility(EComponentMobility::Movable);
			if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
			{
				SMC->SetStaticMesh(Cyl);
			}
			SMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SMC->SetCastShadow(false);
			if (UMaterialInterface* Neon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real3D/Materials/MI_Beacon_Shaft.MI_Beacon_Shaft")))
			{
				SMC->SetMaterial(0, Neon);
			}
			else if (UMaterialInterface* LegacyNeon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_NeonBeacon.MV_NeonBeacon")))
			{
				SMC->SetMaterial(0, LegacyNeon);
			}
			ObjectiveBeacon->SetActorScale3D(FVector(0.95f, 0.95f, 26.0f)); // sleek neon light shaft
		}
	}
	if (ObjectiveBeacon)
	{
		ObjectiveBeacon->SetActorHiddenInGame(false);
		ObjectiveBeacon->SetActorLocation(FVector(Loc.X, Loc.Y, 1500.0f)); // cube is centred -> base at Z 0
	}
}

void UHGStorySubsystem::ResetCampaignProgress()
{
	StopActiveMission();
	CompletedMissionIds.Empty();
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetWorld() ? GetWorld()->GetGameInstance() : nullptr))
	{
		GI->CompletedMissionIds.Empty();
		GI->PendingMissionIndex = 0;
		GI->PendingStageIndex = 0;
	}
	CurrentMissionIdx = 0;
	CurrentStageIdx = 0;
	DirectorIdleSec = 0.0f;
	LastCalledMissionIdx = INDEX_NONE;
	CompletedRescueMissions.Empty();
	PlayedRahulSiyarMissions.Empty();
	bHeroSwitchPromptShown = false;
}

// =====================================================================================
// v2.0 §6A: Hero-specific dialogue, banter, rescues, Rahul Siyar, hero switch prompts
// =====================================================================================

void UHGStorySubsystem::PickCallLinesForActiveHero()
{
	ActiveCallLines.Empty();
	if (!Missions.IsValidIndex(CurrentMissionIdx)) return;

	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	FString ActiveHeroName = TEXT("Rishi");
	if (UHGPartySubsystem* Party = GetWorld()->GetSubsystem<UHGPartySubsystem>())
	{
		if (AHGPlayerCharacter* H = Party->GetActiveHero())
		{
			ActiveHeroName = H->GetHeroDisplayName();
		}
	}

	if (ActiveHeroName.Equals(TEXT("Kishu"), ESearchCase::IgnoreCase))
	{
		if (M.CallLinesKishu.Num() > 0)
		{
			ActiveCallLines = M.CallLinesKishu;
		}
		else if (M.CallLines.Num() > 0)
		{
			// Fallback to old 'call' field, replacing Rishi with Kishu
			ActiveCallLines = M.CallLines;
			for (FString& Line : ActiveCallLines)
			{
				Line.ReplaceInline(TEXT("Rishi"), TEXT("Kishu beti"), ESearchCase::CaseSensitive);
				Line.ReplaceInline(TEXT("beta"), TEXT("beti"), ESearchCase::CaseSensitive);
				Line.ReplaceInline(TEXT("tum karoge"), TEXT("tum kar logi"), ESearchCase::CaseSensitive);
			}
		}
	}
	else // Rishi or fallback
	{
		if (M.CallLinesRishi.Num() > 0)
		{
			ActiveCallLines = M.CallLinesRishi;
		}
		else if (M.CallLines.Num() > 0)
		{
			ActiveCallLines = M.CallLines;
		}
	}

	// Start the phone call with hero-specific lines
	if (ActiveCallLines.Num() > 0)
	{
		StartPhoneCall(M.ContactName.IsEmpty() ? TEXT("Bhola Chacha") : M.ContactName, ActiveCallLines);
	}
}

TArray<FString> UHGStorySubsystem::GetCallLinesForActiveHero() const
{
	return ActiveCallLines;
}

TArray<FHGStoryBanterEntry> UHGStorySubsystem::GetBanterLines() const
{
	return ActiveBanterLines;
}

FHGStoryPassedLine UHGStorySubsystem::GetPassedLine() const
{
	return ActivePassedLine;
}

void UHGStorySubsystem::MaybeShowBanter()
{
	if (ActiveBanterLines.Num() == 0 || bBanterPlaying) return;
	if (BanterLineIndex >= ActiveBanterLines.Num()) return;

	// Play banter lines every ~15-20 seconds during driving
	BanterTimer += GetWorld()->GetDeltaSeconds();
	if (BanterTimer < 18.0f) return;

	BanterTimer = 0.0f;
	bBanterPlaying = true;

	const FHGStoryBanterEntry& Entry = ActiveBanterLines[BanterLineIndex];
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), *Entry.Speaker, *Entry.Line));
	}

	BanterLineIndex++;
	if (BanterLineIndex >= ActiveBanterLines.Num())
	{
		BanterLineIndex = 0; // Loop back to start
	}
	bBanterPlaying = false;
}

bool UHGStorySubsystem::IsCurrentMissionHeroLocked() const
{
	if (!Missions.IsValidIndex(CurrentMissionIdx)) return false;
	const FString& HeroTag = Missions[CurrentMissionIdx].HeroTag;
	return HeroTag.Equals(TEXT("rishi"), ESearchCase::IgnoreCase) || HeroTag.Equals(TEXT("kishu"), ESearchCase::IgnoreCase);
}

FString UHGStorySubsystem::GetRequiredHeroName() const
{
	if (!Missions.IsValidIndex(CurrentMissionIdx)) return FString();
	const FString& HeroTag = Missions[CurrentMissionIdx].HeroTag;
	if (HeroTag.Equals(TEXT("rishi"), ESearchCase::IgnoreCase)) return TEXT("Rishi");
	if (HeroTag.Equals(TEXT("kishu"), ESearchCase::IgnoreCase)) return TEXT("Kishu");
	return FString();
}

void UHGStorySubsystem::MaybePromptHeroSwitch()
{
	if (bHeroSwitchPromptShown) return;
	if (!IsCurrentMissionHeroLocked()) return;

	const FString RequiredHero = GetRequiredHeroName();
	if (RequiredHero.IsEmpty()) return;

	// Check if active hero matches required hero
	UHGPartySubsystem* Party = GetWorld()->GetSubsystem<UHGPartySubsystem>();
	if (!Party) return;

	AHGPlayerCharacter* ActiveHero = Party->GetActiveHero();
	if (!ActiveHero) return;

	if (!ActiveHero->GetHeroDisplayName().Equals(RequiredHero, ESearchCase::IgnoreCase))
	{
		// Show on-screen prompt to switch
		if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
		{
			PC->ShowToastBanner(FString::Printf(TEXT("Yeh mission %s ke liye hai. [Tab] dabake switch karo!"), *RequiredHero));
		}
		bHeroSwitchPromptShown = true;
	}
}

void UHGStorySubsystem::MaybeTriggerRescue()
{
	if (!RescueSubsystem || !Missions.IsValidIndex(CurrentMissionIdx)) return;

	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	const FString MissionId = M.Id;

	// Only trigger once per mission attempt (cleared on RetryCurrentCheckpoint / StartMissionByIndex stage 0)
	if (CompletedRescueMissions.Contains(MissionId)) return;

	// M12: Roshan alone (Chapter 3 ambush)
	// M26: Roshan + Sachin together (Chapter 5 showdown)
	if (!MissionId.Equals(TEXT("M12"), ESearchCase::IgnoreCase) &&
	    !MissionId.Equals(TEXT("M26"), ESearchCase::IgnoreCase))
	{
		return;
	}

	AHGPlayerCharacter* PlayerChar = nullptr;
	if (UHGPartySubsystem* Party = GetWorld()->GetSubsystem<UHGPartySubsystem>())
	{
		PlayerChar = Party->GetActiveHero();
	}
	if (!PlayerChar) return;
	const FVector HeroLoc = PlayerChar->GetActorLocation();

	// v2.0 FINAL_FIX: Hero MUST be within 60 m of living stage enemies!
	int32 LivingWithin60m = 0;
	int32 LivingWithin20m = 0;
	for (const TWeakObjectPtr<AHGPedestrianNPC>& E : StageEnemies)
	{
		if (E.IsValid() && !E->IsStunned())
		{
			const float D = FVector::Dist2D(HeroLoc, E->GetActorLocation());
			if (D <= 6000.0f) LivingWithin60m++;
			if (D <= 2000.0f) LivingWithin20m++;
		}
	}
	if (LivingWithin60m == 0) return;

	const bool bLowHealth = (PlayerChar->GetHealth() < PlayerChar->GetMaxHealth() * 0.30f);
	const bool bSurrounded = (LivingWithin20m >= 2);
	const bool bLongFight = (CombatElapsedSec >= 20.0f);
	if (!bLowHealth && !bSurrounded && !bLongFight) return;

	const bool bBoth = MissionId.Equals(TEXT("M26"), ESearchCase::IgnoreCase);
	// Only mark completed once TriggerScriptedRescue actually starts!
	if (RescueSubsystem->TriggerScriptedRescue(MissionId, bBoth, HeroLoc))
	{
		CompletedRescueMissions.Add(MissionId);
		UE_LOG(LogHG, Log, TEXT("[RESCUE] Started organically for %s (both=%d, within20m=%d, combatSec=%.1f, hp=%.0f)"),
			*MissionId, bBoth ? 1 : 0, LivingWithin20m, CombatElapsedSec, PlayerChar->GetHealth());
	}
}

void UHGStorySubsystem::MaybeShowRahulSiyarLine()
{
	if (!Missions.IsValidIndex(CurrentMissionIdx)) return;

	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	const FString MissionId = M.Id;

	// Rahul Siyar appears in M07, M09, M22 (per V2_PLAN.md)
	if (!MissionId.Equals(TEXT("M07"), ESearchCase::IgnoreCase) &&
	    !MissionId.Equals(TEXT("M09"), ESearchCase::IgnoreCase) &&
	    !MissionId.Equals(TEXT("M22"), ESearchCase::IgnoreCase))
	{
		return;
	}

	if (PlayedRahulSiyarMissions.Contains(MissionId)) return;

	// Play Rahul Siyar's line (from JSON or scripted fallback for M07/M09/M22)
	FString Speaker = TEXT("Rahul Siyar");
	FString Line;
	if (M.RahulSiyarLines.Num() > 0)
	{
		Speaker = M.RahulSiyarLines[0].Speaker;
		Line = M.RahulSiyarLines[0].Line;
	}
	else if (MissionId.Equals(TEXT("M07"), ESearchCase::IgnoreCase))
	{
		Line = TEXT("Hazaribagh mein har gali apna hisaab rakhti hai — chabi le li toh peechhe mat mudna.");
	}
	else if (MissionId.Equals(TEXT("M09"), ESearchCase::IgnoreCase))
	{
		Line = TEXT("Canary Hill ke upar hawa tez hai, aur mera hisaab bhi saaf — bas upar milo!");
	}
	else if (MissionId.Equals(TEXT("M22"), ESearchCase::IgnoreCase))
	{
		Line = TEXT("Tum dono yahan tak aa gaye? Rahul Siyar ke adda se koi khali haath nahi jaata!");
	}
	if (Line.IsEmpty()) return;

	PlayedRahulSiyarMissions.Add(MissionId);
	UE_LOG(LogHG, Log, TEXT("[RAHUL SIYAR] %s: %s"), *Speaker, *Line);
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), *Speaker, *Line));
	}
}

bool UHGStorySubsystem::FindOpenSpotNear(UWorld* World, const FVector& Anchor, const FVector& FaceTarget, AActor* IgnoreActor, FVector& OutLoc, float& OutYawDeg, bool bPreferRoadSide)
{
	OutLoc = Anchor + FVector(0.0f, 0.0f, 98.0f);
	const FVector ToTarget = (FaceTarget - Anchor).GetSafeNormal2D();
	OutYawDeg = ToTarget.IsNearlyZero() ? 0.0f : ToTarget.Rotation().Yaw;
	if (!World) return false;

	// Build prioritized center candidates: road node side first (plaza/street), then anchor itself
	TArray<FVector> Centers;
	if (bPreferRoadSide)
	{
		if (UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
		{
			const int32 RN = City->FindNearestRoadNode(Anchor);
			const TArray<FHGRoadNode>& RNodes = City->GetRoadNodes();
			if (RNodes.IsValidIndex(RN))
			{
				Centers.Add(RNodes[RN].Location);
			}
		}
	}
	Centers.Add(Anchor);

	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGFindOpenSpot), false);
	if (IgnoreActor) QP.AddIgnoredActor(IgnoreActor);
	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(42.0f, 92.0f);

	static const float Radii[] = { 0.0f, 600.0f, 1200.0f, 1800.0f, 2400.0f, 3200.0f };
	constexpr int32 NumAngles = 16;

	for (const FVector& Base : Centers)
	{
		for (float R : Radii)
		{
			const int32 Steps = (R == 0.0f) ? 1 : NumAngles;
			for (int32 ai = 0; ai < Steps; ++ai)
			{
				const float Ang = (TWO_PI * ai) / static_cast<float>(Steps);
				const FVector TestXY = Base + FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, 0.0f);

				// 1. Ground hit check
				FHitResult Ground;
				if (!World->LineTraceSingleByChannel(Ground, FVector(TestXY.X, TestXY.Y, 600.0f), FVector(TestXY.X, TestXY.Y, -600.0f), ECC_WorldStatic, QP))
				{
					continue;
				}
				if (Ground.ImpactNormal.Z < 0.72f || Ground.ImpactPoint.Z > 350.0f || Ground.ImpactPoint.Z < -80.0f)
				{
					continue;
				}

				const FVector CandLoc(TestXY.X, TestXY.Y, Ground.ImpactPoint.Z + 98.0f);

				// 2. Zero capsule overlap (not inside any building, tower, or canopy column!)
				if (World->OverlapBlockingTestByChannel(CandLoc, FQuat::Identity, ECC_WorldStatic, Capsule, QP))
				{
					continue;
				}

				// 3. Require at least 6 m clear behind the hero along the route-facing camera ray!
				const FVector Dir = (FaceTarget - CandLoc).GetSafeNormal2D();
				const float Yaw = Dir.IsNearlyZero() ? OutYawDeg : Dir.Rotation().Yaw;
				const FVector CamStart = CandLoc + FVector(0.0f, 0.0f, 65.0f);
				const FVector CamBack = CamStart - FRotator(0.0f, Yaw, 0.0f).Vector() * 600.0f;
				FHitResult CamHit;
				if (World->LineTraceSingleByChannel(CamHit, CamStart, CamBack, ECC_WorldStatic, QP))
				{
					continue;
				}

				OutLoc = CandLoc;
				OutYawDeg = Yaw;
				return true;
			}
		}
	}
	return false;
}

void UHGStorySubsystem::AuditAllMissionStarts(TArray<FString>& OutReportLines, int32& OutFailCount) const
{
	OutReportLines.Reset();
	OutFailCount = 0;
	UWorld* W = GetWorld();
	UHGCityDataSubsystem* City = W ? W->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	AHGCityLoader* Loader = W ? Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(W, AHGCityLoader::StaticClass())) : nullptr;
	if (!W || !City) return;

	for (const FHGMissionDef& M : Missions)
	{
		bool bFound = false;
		const FVector Anchor = City->GetLandmarkLocation(M.StartLandmark, bFound);
		if (!bFound)
		{
			OutFailCount++;
			OutReportLines.Add(FString::Printf(TEXT("FAIL %s: missing landmark '%s'"), *M.Id, *M.StartLandmark));
			continue;
		}
		if (Loader) Loader->ForceStreamAroundLocation(Anchor);
		FVector FaceTarget = Anchor + FVector(1000.0f, 0.0f, 0.0f);
		if (M.Stages.Num() > 0 && !M.Stages[0].LandmarkName.IsEmpty())
		{
			bool bF2 = false;
			const FVector S0 = City->GetLandmarkLocation(M.Stages[0].LandmarkName, bF2);
			if (bF2 && FVector::Dist2D(S0, Anchor) > 200.0f) FaceTarget = S0;
		}
		FVector OutLoc;
		float OutYaw = 0.0f;
		const bool bOk = FindOpenSpotNear(W, Anchor, FaceTarget, nullptr, OutLoc, OutYaw, true);
		if (!bOk)
		{
			OutFailCount++;
			OutReportLines.Add(FString::Printf(TEXT("FAIL %s (%s): no 6m-camera-clear spot found!"), *M.Id, *M.StartLandmark));
		}
		else
		{
			OutReportLines.Add(FString::Printf(TEXT("PASS %s (%s): spot=(%.0f,%.0f,%.0f) yaw=%.0f dist=%.1fm"),
				*M.Id, *M.StartLandmark, OutLoc.X, OutLoc.Y, OutLoc.Z, OutYaw, FVector::Dist2D(OutLoc, Anchor) / 100.0f));
		}
	}
}