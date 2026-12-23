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
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DrawDebugHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

void UHGStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadMissionsJson();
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

	// Teleport player to mission starting landmark when starting from stage 0 via the MENU only.
	// (v1.1: walking into the mission marker starts the mission in place — no teleport surprise.)
	if (StageIndex == 0 && bTeleportToStart)
	{
		if (UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
		{
			bool bFound = false;
			const FVector StartLoc = City->GetLandmarkLocation(M.StartLandmark, bFound);
			if (bFound)
			{
				if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
				{
					// Exit vehicle first if driving
					if (AHGVehicleBase* Veh = Cast<AHGVehicleBase>(Pawn))
					{
						Veh->ExitVehicle();
					}
					if (APawn* FootPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
					{
						FootPawn->SetActorLocation(StartLoc + FVector(0, -450, 120), false, nullptr, ETeleportType::TeleportPhysics);
					}
				}
			}
		}
	}

	// v1.1: big persistent mission card (7 s) instead of a 5 s toast that other toasts overwrote.
	if (StageIndex == 0)
	{
		ShowMissionCard(FString::Printf(TEXT("%s  ·  %s"), *M.Id, *M.Title), M.Briefing, 7.0f);
	}
	PhoneCallStartTime = -100.0f; // hang up any ringing call once the mission is under way
	SetupCurrentStage();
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
	StartMissionByIndex(CurrentMissionIdx, CurrentStageIdx);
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
			const FVector Offset(FMath::Cos(Ang) * 550.0f, FMath::Sin(Ang) * 550.0f, 110.0f);
			FVector SpawnLoc = ActiveObjectiveLocation + Offset;
			SpawnLoc.Z = City->GetTerrainZAt(SpawnLoc.X, SpawnLoc.Y) + 110.0f;
			if (AHGPedestrianNPC* Enemy = GetWorld()->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params))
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

	// v1.1: NO instant teleport into the next mission. The mission ends, a "MISSION PASSED" card shows,
	// and a few seconds later the next contact phones you and a marker + GPS route appear (GTA-IV flow).
	bMissionActive = false;
	CleanupStageActors();
	UpdateObjectiveBeacon(false, FVector::ZeroVector);
	DirectorIdleSec = 0.0f;
	LastCalledMissionIdx = INDEX_NONE;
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
	MissionCardExpireTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : Seconds;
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
}
