// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGRescueSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGPedestrianNPC.h"
#include "HGVehicleBase.h"
#include "HGPlayerCharacter.h"
#include "HGPartySubsystem.h"
#include "HGPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"

void UHGRescueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	RescuePhase = ERescuePhase::None;
	bRescueActive = false;
}

void UHGRescueSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bRescueActive)
	{
		UpdateRescuePhase(DeltaTime);
	}
}

bool UHGRescueSubsystem::TriggerScriptedRescue(const FString& MissionId, bool bBoth, const FVector& PlayerLoc)
{
	if (bRescueActive) return false; // Only one rescue at a time
	if (!GetWorld()) return false;

	UE_LOG(LogHG, Log, TEXT("[RESCUE] Triggering scripted rescue for %s (both=%d)"), *MissionId, bBoth ? 1 : 0);

	ActiveRescueMission = MissionId;
	bRescueBoth = bBoth;
	bSachinMessageShown = false;
	TargetPlayerLocation = PlayerLoc;
	bRescueActive = true;
	RescuePhase = ERescuePhase::Spawning;
	PhaseTimer = 0.0f;

	SpawnRescuers(bBoth, PlayerLoc);
	return true;
}

void UHGRescueSubsystem::SpawnRescuers(bool bBoth, const FVector& PlayerLoc)
{
	UWorld* World = GetWorld();
	if (!World) return;

	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!City) return;

	// Find a safe road spawn point far from player and outside camera view
	FVector SpawnLoc = FindSafeRoadSpawnPoint(PlayerLoc);
	if (SpawnLoc.IsZero())
	{
		UE_LOG(LogHG, Warning, TEXT("[RESCUE] No safe spawn point found, skipping rescue but giving help anyway"));
		// Still give the help without visual arrival
		AHGPlayerCharacter* PlayerChar = nullptr;
		if (UHGPartySubsystem* Party = World->GetSubsystem<UHGPartySubsystem>())
		{
			PlayerChar = Party->GetActiveHero();
		}
		if (PlayerChar)
		{
			ApplyRescueHelp(nullptr, TEXT("Roshan")); // Roshan always comes
			if (bBoth)
			{
				ApplyRescueHelp(nullptr, TEXT("Sachin"));
			}
		}
		RescuePhase = ERescuePhase::Complete;
		return;
	}

	// Get road direction for proper vehicle orientation
	const int32 RoadN = City->FindNearestRoadNode(SpawnLoc);
	const TArray<FHGRoadNode>& RNodes = City->GetRoadNodes();
	float SpawnYaw = 0.0f;
	if (RNodes.IsValidIndex(RoadN) && RNodes[RoadN].OutgoingEdgeIndices.Num() > 0)
	{
		const int32 NextN = City->GetRoadEdges()[RNodes[RoadN].OutgoingEdgeIndices[0]].ToNodeIdx;
		if (RNodes.IsValidIndex(NextN))
		{
			const FVector Dir = (RNodes[NextN].Location - SpawnLoc).GetSafeNormal2D();
			SpawnYaw = Dir.Rotation().Yaw;
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// --- SPAWN ROSHAN (Auto-rickshaw or Jeep) ---
	// Roshan always arrives in an auto/jeep with fruit (health restore)
	EHGVehicleKind RoshanVehicleKind = EHGVehicleKind::AutoRickshaw; // Could be SUV for "jeep" feel
	if (AHGVehicleBase* RoshanVeh = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(FRotator(0.0f, SpawnYaw, 0.0f), SpawnLoc), RoshanVehicleKind, Params.SpawnCollisionHandlingOverride))
	{
		RoshanVeh->ResetPhysicsUprightZeroVelocity(SpawnLoc, SpawnYaw);
		RoshanVehicle = RoshanVeh;

		// Spawn Roshan NPC as driver - hide him while vehicle drives in (no AttachToVehicleAsPassenger for NPCs)
		FVector RoshanSpawn = SpawnLoc;
		RoshanSpawn.Z += 100.0f;
		if (AHGPedestrianNPC* Roshan = World->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), RoshanSpawn, FRotator(0.0f, SpawnYaw, 0.0f), Params))
		{
			Roshan->InitializeNPC(EHGFaction::Civilian, TEXT("roshan_rescue"), TEXT("Roshan"), TEXT("Loyal friend with fruit"));
			Roshan->bIsMissionTarget = false;
			RoshanNPC = Roshan;

			// Hide Roshan NPC while vehicle drives in (he's "driving" but we don't have passenger attachment for NPCs)
			Roshan->SetActorHiddenInGame(true);
			Roshan->SetActorEnableCollision(false);
			Roshan->SetActorTickEnabled(false);
		}
	}

	// --- SPAWN SACHIN (Bike) ---
	if (bBoth)
	{
		// Place Sachin 15 m behind Roshan along the road (never on the same node!)
		const FVector BackDir = -FRotator(0.0f, SpawnYaw, 0.0f).Vector();
		FVector SachinSpawnLoc = SpawnLoc + BackDir * 1500.0f;
		// Snap to a distinct nearby free road node if one exists >= 12m away
		for (int32 i = 0; i < RNodes.Num(); ++i)
		{
			if (i == RoadN) continue;
			const float D = FVector::Dist2D(RNodes[i].Location, SpawnLoc);
			if (D >= 1200.0f && D <= 4500.0f)
			{
				SachinSpawnLoc = RNodes[i].Location;
				break;
			}
		}

		if (AHGVehicleBase* SachinVeh = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(FRotator(0.0f, SpawnYaw, 0.0f), SachinSpawnLoc), EHGVehicleKind::Bike, Params.SpawnCollisionHandlingOverride))
		{
			SachinVeh->ResetPhysicsUprightZeroVelocity(SachinSpawnLoc, SpawnYaw);
			SachinVehicle = SachinVeh;

			// Spawn Sachin NPC
			FVector SachinNPCSpawn = SachinSpawnLoc;
			SachinNPCSpawn.Z += 100.0f;
			if (AHGPedestrianNPC* Sachin = World->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), SachinNPCSpawn, FRotator(0.0f, SpawnYaw, 0.0f), Params))
			{
				Sachin->InitializeNPC(EHGFaction::Civilian, TEXT("sachin_rescue"), TEXT("Sachin"), TEXT("Loyal friend on bike with smoke"));
				Sachin->bIsMissionTarget = false;
				SachinNPC = Sachin;

				// Hide Sachin NPC while vehicle drives in
				Sachin->SetActorHiddenInGame(true);
				Sachin->SetActorEnableCollision(false);
				Sachin->SetActorTickEnabled(false);
			}
		}
	}

	RescuePhase = ERescuePhase::DrivingIn;
	PhaseTimer = 0.0f;
	DriveInTimeout = 30.0f; // 30 seconds max to reach player
}

FVector UHGRescueSubsystem::FindSafeRoadSpawnPoint(const FVector& PlayerLoc, float MinDistCm) const
{
	UWorld* World = GetWorld();
	if (!World) return FVector::ZeroVector;

	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!City) return FVector::ZeroVector;

	const TArray<FHGRoadNode>& RNodes = City->GetRoadNodes();
	if (RNodes.Num() == 0) return FVector::ZeroVector;

	// v2.0 fix: Only consider nodes 120-250m from player (12000-25000 cm)
	// This ensures rescuers arrive quickly (within ~10-15 seconds at 40-60 km/h)
	// and don't spawn kilometres away causing 30s timeout.
	const float MinRescueDistCm = 12000.0f;  // 120 m
	const float MaxRescueDistCm = 25000.0f;  // 250 m
	const float EffectiveMinDist = FMath::Max(MinDistCm, MinRescueDistCm);

	TArray<int32> CandidateNodes;
	for (int32 i = 0; i < RNodes.Num(); ++i)
	{
		const FVector NodeLoc = RNodes[i].Location;
		const float Dist2D = FVector::Dist2D(NodeLoc, PlayerLoc);
		if (Dist2D >= EffectiveMinDist && Dist2D <= MaxRescueDistCm)
		{
			// Check ground first (cheap trace)
			FHitResult Hit;
			FCollisionQueryParams QP;
			if (World->LineTraceSingleByChannel(Hit, NodeLoc + FVector(0, 0, 500.0f), NodeLoc - FVector(0, 0, 900.0f), ECC_WorldStatic, QP))
			{
				// Check if this node is outside camera view
				bool bSafeOutOfView = true;
				if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
				{
					FVector CamLoc;
					FRotator CamRot;
					PC->GetPlayerViewPoint(CamLoc, CamRot);
					const FVector CamFwd = CamRot.Vector().GetSafeNormal();
					const FVector ToNode = (NodeLoc - CamLoc).GetSafeNormal();
					if (FVector::DotProduct(CamFwd, ToNode) > 0.25f)
					{
						bSafeOutOfView = false;
					}
				}
				if (bSafeOutOfView)
				{
					CandidateNodes.Add(i);
				}
			}
		}
	}

	if (CandidateNodes.Num() == 0)
	{
		// NO FALLBACK that could spawn in view or too far.
		// Return zero - caller will give help without visual arrival.
		return FVector::ZeroVector;
	}

	// Pick random candidate
	const int32 RandomIdx = FMath::RandRange(0, CandidateNodes.Num() - 1);
	return RNodes[CandidateNodes[RandomIdx]].Location;
}

void UHGRescueSubsystem::UpdateRescuePhase(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World) return;

	PhaseTimer += DeltaTime;

	switch (RescuePhase)
	{
	case ERescuePhase::DrivingIn:
	{
		// Check if rescuers have arrived near player
		AHGPlayerCharacter* PlayerChar = nullptr;
		if (UHGPartySubsystem* Party = World->GetSubsystem<UHGPartySubsystem>())
		{
			PlayerChar = Party->GetActiveHero();
		}

		if (PlayerChar)
		{
			const FVector PlayerLoc = PlayerChar->GetActorLocation();
			bool bRoshanArrived = false;
			bool bSachinArrived = false;

			if (RoshanVehicle.IsValid())
			{
				const float Dist = FVector::Dist2D(RoshanVehicle->GetActorLocation(), PlayerLoc);
				if (Dist < 1500.0f) // Close enough
				{
					bRoshanArrived = true;
				}
			}

			if (bRescueBoth && SachinVehicle.IsValid())
			{
				const float Dist = FVector::Dist2D(SachinVehicle->GetActorLocation(), PlayerLoc);
				if (Dist < 1500.0f)
				{
					bSachinArrived = true;
				}
			}

			// Both (or Roshan alone) arrived
			if (bRoshanArrived && (!bRescueBoth || bSachinArrived))
			{
				RescuePhase = ERescuePhase::ArrivedHelping;
				PhaseTimer = 0.0f;
				HelpDuration = 8.0f;

				// Show Roshan arrival dialogue and apply help
				if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
				{
					PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), TEXT("Roshan"), *RoshanArrivalLine));
				}

				// Unhide Roshan NPC beside vehicle
				if (RoshanNPC.IsValid() && RoshanVehicle.IsValid())
				{
					FVector ExitSpot = RoshanVehicle->GetActorLocation() + RoshanVehicle->GetActorRightVector() * 250.0f;
					RoshanNPC->SetActorLocation(ExitSpot);
					RoshanNPC->SetActorHiddenInGame(false);
					RoshanNPC->SetActorEnableCollision(true);
					RoshanNPC->SetActorTickEnabled(true);
				}

				ApplyRescueHelp(RoshanNPC.Get(), TEXT("Roshan"));

				if (bRescueBoth)
				{
					// Schedule Sachin's arrival message 3 seconds later
					// We'll handle this in the ArrivedHelping phase timer
				}
			}
			else
			{
				// Keep driving towards player using simple AI
				if (RoshanVehicle.IsValid() && RoshanNPC.IsValid())
				{
					MakeRescuerDriveToPlayer(RoshanNPC.Get(), RoshanVehicle.Get(), PlayerLoc);
				}
				if (bRescueBoth && SachinVehicle.IsValid() && SachinNPC.IsValid())
				{
					MakeRescuerDriveToPlayer(SachinNPC.Get(), SachinVehicle.Get(), PlayerLoc);
				}

				// Timeout: if taking too long, just give help and complete
				if (PhaseTimer > DriveInTimeout)
				{
					UE_LOG(LogHG, Warning, TEXT("[RESCUE] Drive-in timeout, giving help without visual arrival"));
					if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
					{
						PC->ShowToastBanner(TEXT("Roshan aur Sachin raaste me phase gaye, par madad bhej di!"));
					}
					ApplyRescueHelp(RoshanNPC.Get(), TEXT("Roshan"));
					if (bRescueBoth) ApplyRescueHelp(SachinNPC.Get(), TEXT("Sachin"));
					RescuePhase = ERescuePhase::Complete;
				}
			}
		}
		break;
	}

	case ERescuePhase::ArrivedHelping:
	{
		// Show Sachin's arrival message 3 seconds after Roshan
		if (bRescueBoth && PhaseTimer >= 3.0f && !bSachinMessageShown)
		{
			bSachinMessageShown = true;
			if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
			{
				PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), TEXT("Sachin"), *SachinArrivalLine));
			}

			// Unhide Sachin NPC beside vehicle
			if (SachinNPC.IsValid() && SachinVehicle.IsValid())
			{
				FVector ExitSpot = SachinVehicle->GetActorLocation() + SachinVehicle->GetActorRightVector() * 250.0f;
				SachinNPC->SetActorLocation(ExitSpot);
				SachinNPC->SetActorHiddenInGame(false);
				SachinNPC->SetActorEnableCollision(true);
				SachinNPC->SetActorTickEnabled(true);
			}

			ApplyRescueHelp(SachinNPC.Get(), TEXT("Sachin"));
		}

		// Stay and help for a few seconds, then leave
		if (PhaseTimer > HelpDuration)
		{
			RescuePhase = ERescuePhase::DrivingAway;
			PhaseTimer = 0.0f;
			LeaveTimeout = 20.0f;
			MakeRescuersLeave();
		}
		break;
	}

	case ERescuePhase::DrivingAway:
	{
		// Check if rescuers have driven far enough away
		bool bRoshanGone = false;
		bool bSachinGone = false;

		AHGPlayerCharacter* PlayerChar = nullptr;
		if (UHGPartySubsystem* Party = World->GetSubsystem<UHGPartySubsystem>())
		{
			PlayerChar = Party->GetActiveHero();
		}

		if (PlayerChar)
		{
			const FVector PlayerLoc = PlayerChar->GetActorLocation();

			if (RoshanVehicle.IsValid())
			{
				const float Dist = FVector::Dist2D(RoshanVehicle->GetActorLocation(), PlayerLoc);
				if (Dist > 5000.0f)
				{
					bRoshanGone = true;
				}
			}
			else
			{
				bRoshanGone = true; // Already destroyed or never spawned
			}

			if (bRescueBoth && SachinVehicle.IsValid())
			{
				const float Dist = FVector::Dist2D(SachinVehicle->GetActorLocation(), PlayerLoc);
				if (Dist > 5000.0f)
				{
					bSachinGone = true;
				}
			}
			else if (!bRescueBoth)
			{
				bSachinGone = true;
			}

			if (bRoshanGone && bSachinGone)
			{
				RescuePhase = ERescuePhase::Complete;
			}
		}

		if (PhaseTimer > LeaveTimeout)
		{
			RescuePhase = ERescuePhase::Complete;
		}
		break;
	}

	case ERescuePhase::Complete:
	{
		// Clean up
		if (RoshanNPC.IsValid()) RoshanNPC->Destroy();
		if (RoshanVehicle.IsValid()) RoshanVehicle->Destroy();
		if (SachinNPC.IsValid()) SachinNPC->Destroy();
		if (SachinVehicle.IsValid()) SachinVehicle->Destroy();

		RoshanNPC.Reset();
		RoshanVehicle.Reset();
		SachinNPC.Reset();
		SachinVehicle.Reset();

		bRescueActive = false;
		RescuePhase = ERescuePhase::None;
		ActiveRescueMission.Empty();
		break;
	}
	}
}

void UHGRescueSubsystem::MakeRescuerDriveToPlayer(AHGPedestrianNPC* Rescuer, AHGVehicleBase* Vehicle, const FVector& PlayerLoc)
{
	if (!Rescuer || !Vehicle) return;

	// Simple: make vehicle drive toward player using kinematic AI mode
	// The vehicle will follow road network toward player
	Vehicle->SetKinematicAIMode(true);

	// Find nearest road node to player and set as target
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (City)
	{
		const int32 TargetNode = City->FindNearestRoadNode(PlayerLoc);
		// For kinematic AI, we'd need to set a path. Since we don't have direct path setting,
		// we'll use a simpler approach: steer toward player on road
		// This is a simplified version - in practice would use the traffic subsystem's pathfinding
	}

	// Set speed to moderate
	Vehicle->SetKinematicSpeedKmh(40.0f);
}

void UHGRescueSubsystem::ApplyRescueHelp(AHGPedestrianNPC* Rescuer, const FString& RescuerName)
{
	UWorld* World = GetWorld();
	if (!World) return;

	AHGPlayerCharacter* PlayerChar = nullptr;
	if (UHGPartySubsystem* Party = World->GetSubsystem<UHGPartySubsystem>())
	{
		PlayerChar = Party->GetActiveHero();
	}

	if (!PlayerChar) return;

	if (RescuerName.Equals(TEXT("Roshan"), ESearchCase::IgnoreCase))
	{
		// Roshan brings fruit -> restores health
		const float CurrentHealth = PlayerChar->GetHealth();
		const float MaxHealth = PlayerChar->GetMaxHealth();
		const float HealAmount = FMath::Min(50.0f, MaxHealth - CurrentHealth); // Heal up to 50 HP
		if (HealAmount > 0.0f)
		{
			// Apply healing by reducing damage taken
			PlayerChar->SetVitals(CurrentHealth + HealAmount, PlayerChar->GetArmor());
		}

		// Show help line
		if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
		{
			PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), *RescuerName, *RoshanHelpLine));
		}
	}
	else if (RescuerName.Equals(TEXT("Sachin"), ESearchCase::IgnoreCase))
	{
		// Sachin uses smoke -> stuns/disorients nearby enemies
		// Find nearby enemies and stun them
		TArray<AActor*> NPCs;
		UGameplayStatics::GetAllActorsOfClass(World, AHGPedestrianNPC::StaticClass(), NPCs);
		int32 StunnedCount = 0;
		for (AActor* A : NPCs)
		{
			AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A);
			if (!Ped || Ped->IsStunned()) continue;
			if (Ped == Rescuer) continue; // Don't stun the rescuer
			const EHGFaction Fac = Ped->GetFaction();
			if (Fac != EHGFaction::Syndicate && Fac != EHGFaction::Cartel) continue;
			if (FVector::DistSquared2D(PlayerChar->GetActorLocation(), Ped->GetActorLocation()) < 3000.0f * 3000.0f)
			{
				Ped->ApplyStunDamage(50.0f, PlayerChar); // Strong stun from smoke
				StunnedCount++;
				if (StunnedCount >= 4) break; // Max 4 enemies affected
			}
		}

		if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
		{
			if (StunnedCount > 0)
			{
				PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\" (%d dushman andhe hue)"), *RescuerName, *SachinHelpLine, StunnedCount));
			}
			else
			{
				PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), *RescuerName, *SachinHelpLine));
			}
		}
	}
}

void UHGRescueSubsystem::MakeRescuersLeave()
{
	// Show leaving line
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), TEXT("Roshan"), *LeaveLine));
		if (bRescueBoth)
		{
			PC->ShowToastBanner(FString::Printf(TEXT("%s: \"%s\""), TEXT("Sachin"), *LeaveLine));
		}
	}

	// Make them drive away from player
	AHGPlayerCharacter* PlayerChar = nullptr;
	if (UHGPartySubsystem* Party = GetWorld()->GetSubsystem<UHGPartySubsystem>())
	{
		PlayerChar = Party->GetActiveHero();
	}

	if (PlayerChar)
	{
		const FVector PlayerLoc = PlayerChar->GetActorLocation();
		UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();

		// Find a road node far from player for them to drive toward
		if (City)
		{
			const TArray<FHGRoadNode>& RNodes = City->GetRoadNodes();
			for (int32 i = RNodes.Num() - 1; i >= 0; --i)
			{
				const float Dist = FVector::Dist2D(RNodes[i].Location, PlayerLoc);
				if (Dist > 8000.0f)
				{
					// Set kinematic AI to drive to this distant node
					if (RoshanVehicle.IsValid())
					{
						RoshanVehicle->SetKinematicAIMode(true);
						RoshanVehicle->SetKinematicSpeedKmh(60.0f);
					}
					if (bRescueBoth && SachinVehicle.IsValid())
					{
						SachinVehicle->SetKinematicAIMode(true);
						SachinVehicle->SetKinematicSpeedKmh(70.0f);
					}
					break;
				}
			}
		}
	}
}