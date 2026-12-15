// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGStorySubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGGameInstance.h"
#include "HGPedestrianNPC.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGRadioSubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Dom/JsonObject.h"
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
			M.Chapter = O->GetIntegerField(TEXT("chapter"));
			M.Title = O->GetStringField(TEXT("title"));
			M.EstimatedMinutes = O->GetIntegerField(TEXT("estimated_minutes"));
			M.RewardINR = O->GetIntegerField(TEXT("reward_inr"));
			M.StartLandmark = O->GetStringField(TEXT("start_landmark"));
			M.Briefing = O->GetStringField(TEXT("briefing"));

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

void UHGStorySubsystem::StartMissionByIndex(int32 MissionIndex, int32 StageIndex)
{
	LoadMissionsJson();
	if (!Missions.IsValidIndex(MissionIndex)) return;

	CleanupStageActors();
	CurrentMissionIdx = MissionIndex;
	CurrentStageIdx = FMath::Max(0, StageIndex);
	bMissionActive = true;

	const FHGMissionDef& M = Missions[CurrentMissionIdx];

	// Teleport player to mission starting landmark when starting from stage 0
	if (StageIndex == 0)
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

	if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		PC->ShowToastBanner(FString::Printf(TEXT("%s: %s — %s"), *M.Id, *M.Title, *M.Briefing));
	}

	SetupCurrentStage();
}

void UHGStorySubsystem::StopActiveMission()
{
	bMissionActive = false;
	CleanupStageActors();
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

		const FVector VehSpawn = ActiveObjectiveLocation + FVector(300.0f, 200.0f, 80.0f);
		if (AHGVehicleBase* V = GetWorld()->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), VehSpawn, FRotator::ZeroRotator, Params))
		{
			V->ConfigureVehicleKind(Kind);
			StageVehicle = V;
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
					Fac == EHGFaction::Cartel ? TEXT("Jheel Cartel Guard") : TEXT("Koyla Syndicate Enforcer"),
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

	if (!bMissionActive || !Missions.IsValidIndex(CurrentMissionIdx)) return;
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	if (!M.Stages.IsValidIndex(CurrentStageIdx)) return;

	const FHGMissionStage& Stage = M.Stages[CurrentStageIdx];
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!PlayerPawn) return;

	// Draw mission objective beacon
	DrawDebugCylinder(GetWorld(), ActiveObjectiveLocation - FVector(0, 0, 50),
		ActiveObjectiveLocation + FVector(0, 0, 1800), 260.0f, 16, FColor(255, 115, 24), false, 0.05f, 0, 7.0f);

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

	if (CurrentMissionIdx + 1 < Missions.Num())
	{
		StartMissionByIndex(CurrentMissionIdx + 1, 0);
	}
	else
	{
		bMissionActive = false;
		CleanupStageActors();
		if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
		{
			PC->ShowToastBanner(TEXT("ALL 6 CHAPTERS COMPLETE — HAZARIBAGH AZAAD!"));
		}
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
		return TEXT("Explore Hazaribagh | [E] Talk | [F] Drive | [J] Taxi/Delivery/Race | [F8] Demo Panel");
	}
	const FHGMissionDef& M = Missions[CurrentMissionIdx];
	if (M.Stages.IsValidIndex(CurrentStageIdx))
	{
		return M.Stages[CurrentStageIdx].PromptText;
	}
	return M.Briefing;
}
