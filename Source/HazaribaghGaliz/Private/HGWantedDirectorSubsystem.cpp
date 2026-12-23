// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGWantedDirectorSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGVehicleBase.h"
#include "HGPedestrianNPC.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "Camera/PlayerCameraManager.h"

void UHGWantedDirectorSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ClearWantedLevel();
}

void UHGWantedDirectorSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (!PlayerPawn)
	{
		return;
	}

	UpdateWitnessReports(DeltaTime);

	if (WantedStars <= 0)
	{
		if (DecisionResetDelaySec > 0.0f)
		{
			DecisionResetDelaySec -= DeltaTime;
			if (DecisionResetDelaySec <= 0.0f && PendingReports.Num() == 0)
			{
				LastDecisionSummary = TEXT("City calm. No active alerts.");
			}
		}
		return;
	}

	UpdateSightAndSearchState(DeltaTime, PlayerPawn);
	if (WantedStars <= 0)
	{
		return; // evasion just cleared the level inside UpdateSightAndSearchState
	}

	// v1.1: Pacing. Heat cools while police can't see you; stars can climb only ONE step every 10 s
	// and only while police actively see you — so there is always a window to run and hide.
	const float Now = GetWorld()->GetTimeSeconds();
	if (WantedState != EHGWantedState::ActivePursuit)
	{
		HeatDecayAccum += DeltaTime * 4.0f;
		if (HeatDecayAccum >= 1.0f)
		{
			const int32 Dec = FMath::FloorToInt(HeatDecayAccum);
			HeatDecayAccum -= Dec;
			HeatScore = FMath::Max(0, HeatScore - Dec);
		}
	}
	else if (StarsForHeat(HeatScore) > WantedStars && (Now - LastStarRaiseTimeSec) >= 10.0f)
	{
		WantedStars = FMath::Min(WantedStars + 1, 5);
		LastStarRaiseTimeSec = Now;
		SearchRadiusCm = 4800.0f + WantedStars * 1600.0f;
		CooldownDurationSec = 8.0f + WantedStars * 4.0f;
		LastDecisionSummary = FString::Printf(TEXT("AI Director escalated to %d-Star (sustained crimes in sight)."), WantedStars);
	}

	UnitSpawnCheckTimer += DeltaTime;
	if (UnitSpawnCheckTimer >= 1.5f)
	{
		UnitSpawnCheckTimer = 0.0f;
		MaintainTacticalUnits(PlayerPawn);
		UpdateRoadblocks(PlayerPawn);
	}

	SteerPoliceCruisers(DeltaTime, PlayerPawn);
}

int32 UHGWantedDirectorSubsystem::StarsForHeat(int32 Heat)
{
	// v1.1 thresholds (old formula 1 + Heat/42 hit 3 stars after ~4 stun shots).
	if (Heat <= 0) return 0;
	if (Heat < 60) return 1;
	if (Heat < 130) return 2;
	if (Heat < 200) return 3;
	if (Heat < 260) return 4;
	return 5;
}

bool UHGWantedDirectorSubsystem::HasLineOfSight(const FVector& FromEye, const APawn* PlayerPawn, const AActor* Viewer) const
{
	UWorld* World = GetWorld();
	if (!World || !PlayerPawn) return false;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGWantedLOS), false);
	QP.AddIgnoredActor(PlayerPawn);
	if (Viewer) QP.AddIgnoredActor(Viewer);
	// Ignore the vehicle the player is sitting in, too
	if (const AActor* Attached = PlayerPawn->GetAttachParentActor()) QP.AddIgnoredActor(Attached);
	const FVector Target = PlayerPawn->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	// Buildings (BlockAll voxel HISMs) block Visibility; pawns/vehicles don't block "seeing".
	return !World->LineTraceTestByChannel(FromEye, Target, ECC_Visibility, QP);
}

void UHGWantedDirectorSubsystem::ReportCrime(const FString& CrimeType, const FVector& CrimeLocation, AActor* Suspect, int32 Severity)
{
	UWorld* World = GetWorld();
	if (!World) return;

	// v1.2.1: an AI-driven vehicle is not the player. Its accidents were giving the player witnesses and stars.
	if (const AHGVehicleBase* SuspectVeh = Cast<AHGVehicleBase>(Suspect))
	{
		if (!SuspectVeh->HasPlayerDriver()) return;
	}
	const float Now = World->GetTimeSeconds();

	// v1.1 FIX: one burst of shots = ONE incident. Before, every stun shot ("Discharge") and every hit
	// ("Assault") was a separate +25..+30 heat report -> 4-5 quick shots = instant 3 stars.
	// Now repeats of the same-or-lower severity inside a 6 s window only refresh the window.
	const bool bSameIncident = (Now - LastIncidentTimeSec) < 6.0f;
	if (bSameIncident && Severity <= LastIncidentSeverity)
	{
		LastIncidentTimeSec = Now;
		return;
	}
	LastIncidentTimeSec = Now;
	LastIncidentSeverity = Severity;

	// Find the nearest witness within 35 m who can actually SEE the crime (walls now block witnesses).
	TArray<AActor*> Peds;
	UGameplayStatics::GetAllActorsOfClass(World, AHGPedestrianNPC::StaticClass(), Peds);

	bool bPoliceDirectSight = false;
	TWeakObjectPtr<AHGPedestrianNPC> NearestWitness;
	float BestDistSq = 3500.0f * 3500.0f;
	const APawn* SuspectPawn = Cast<APawn>(Suspect);

	for (AActor* A : Peds)
	{
		AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A);
		if (!Ped || Ped->IsStunned()) continue;

		const float D2 = FVector::DistSquared(Ped->GetActorLocation(), CrimeLocation);
		if (D2 >= BestDistSq) continue;
		if (SuspectPawn && !HasLineOfSight(Ped->GetActorLocation() + FVector(0, 0, 60.0f), SuspectPawn, Ped)) continue;

		if (Ped->GetFaction() == EHGFaction::Police)
		{
			bPoliceDirectSight = true;
			NearestWitness = Ped;
			break;
		}
		BestDistSq = D2;
		NearestWitness = Ped;
	}

	if (bPoliceDirectSight)
	{
		// Police saw it: immediate, but still capped by the one-star-per-10s rule in EscalateHeat().
		EscalateHeat(Severity * 30, CrimeLocation);
		LastDecisionSummary = FString::Printf(TEXT("Enforcer drone/unit SAW %s! Units converging."), *CrimeType);
	}
	else if (NearestWitness.IsValid())
	{
		FHGWitnessReport Rep;
		Rep.CrimeType = CrimeType;
		Rep.Location = CrimeLocation;
		Rep.Severity = Severity;
		Rep.RemainingDelaySec = (Severity >= 2) ? 2.0f : 3.0f;
		Rep.WitnessActor = NearestWitness;
		Rep.Suspect = Suspect;
		PendingReports.Add(Rep);

		if (WantedStars == 0)
		{
			WantedState = EHGWantedState::WitnessReporting;
			LastDecisionSummary = FString::Printf(TEXT("Witness pinging DRISHTI-112 about %s... run or hide!"), *CrimeType);
		}
	}
	// No witness in sight -> nobody reports it (quiet crimes stay quiet).
}

void UHGWantedDirectorSubsystem::UpdateWitnessReports(float DeltaTime)
{
	for (int32 i = PendingReports.Num() - 1; i >= 0; --i)
	{
		FHGWitnessReport& Rep = PendingReports[i];
		if (!Rep.WitnessActor.IsValid() || Rep.WitnessActor->IsStunned())
		{
			PendingReports.RemoveAt(i);
			LastDecisionSummary = TEXT("Witness lost track of you");
			DecisionResetDelaySec = 5.0f;
			continue;
		}

		Rep.RemainingDelaySec -= DeltaTime;
		if (Rep.RemainingDelaySec <= 0.0f)
		{
			// v1.1: if the suspect already got 45 m+ away from the witness, the call is too vague -> dropped.
			const bool bSuspectEscaped = Rep.Suspect.IsValid() &&
				FVector::DistSquared(Rep.Suspect->GetActorLocation(), Rep.WitnessActor->GetActorLocation()) > 4500.0f * 4500.0f;
			if (bSuspectEscaped)
			{
				LastDecisionSummary = TEXT("Witness call too vague — you slipped away.");
				DecisionResetDelaySec = 5.0f;
			}
			else
			{
				EscalateHeat(Rep.Severity * 22, Rep.Location);
				LastDecisionSummary = FString::Printf(TEXT("Witness reported %s -> Dispatch tracking LKP."), *Rep.CrimeType);
			}
			PendingReports.RemoveAt(i);
		}
	}

	if (WantedStars == 0 && PendingReports.Num() == 0 && WantedState == EHGWantedState::WitnessReporting)
	{
		WantedState = EHGWantedState::Clear;
	}
}

void UHGWantedDirectorSubsystem::EscalateHeat(int32 AddedHeat, const FVector& SightLocation)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	HeatScore = FMath::Clamp(HeatScore + AddedHeat, 0, 300);
	const int32 ComputedStars = FMath::Max(1, StarsForHeat(HeatScore));

	// v1.1: Stars rise by at most ONE per 10 s (first star is always immediate).
	if (WantedStars == 0)
	{
		WantedStars = 1;
		LastStarRaiseTimeSec = Now;
	}
	else if (ComputedStars > WantedStars && (Now - LastStarRaiseTimeSec) >= 10.0f)
	{
		WantedStars = FMath::Min(WantedStars + 1, 5);
		LastStarRaiseTimeSec = Now;
	}

	WantedState = EHGWantedState::ActivePursuit;
	LastKnownPosition = SightLocation;
	TimeSinceLastSightSec = 0.0f;
	SearchRadiusCm = 4800.0f + WantedStars * 1600.0f;
	CooldownDurationSec = 8.0f + WantedStars * 4.0f;
}

void UHGWantedDirectorSubsystem::ForceWantedStars(int32 NewStars)
{
	NewStars = FMath::Clamp(NewStars, 0, 5);
	if (NewStars == 0)
	{
		ClearWantedLevel();
		return;
	}

	WantedStars = NewStars;
	static const int32 HeatForStars[6] = { 0, 30, 95, 165, 230, 280 };
	HeatScore = HeatForStars[NewStars];
	LastStarRaiseTimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	WantedState = EHGWantedState::ActivePursuit;
	TimeSinceLastSightSec = 0.0f;
	SearchRadiusCm = 5000.0f + WantedStars * 1600.0f;
	CooldownDurationSec = 8.0f + WantedStars * 4.0f;

	if (APawn* P = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		LastKnownPosition = P->GetActorLocation();
	}
	LastDecisionSummary = FString::Printf(TEXT("AI Director escalated to %d-Star response."), WantedStars);
}

void UHGWantedDirectorSubsystem::ClearWantedLevel()
{
	WantedStars = 0;
	HeatScore = 0;
	HeatDecayAccum = 0.0f;
	LastIncidentSeverity = 0;
	WantedState = EHGWantedState::Clear;
	PendingReports.Empty();
	TimeSinceLastSightSec = 0.0f;
	DecisionResetDelaySec = 0.0f;
	DespawnAllPolice();
	LastDecisionSummary = TEXT("City calm. No active alerts.");
}

float UHGWantedDirectorSubsystem::GetCooldownProgress01() const
{
	if (WantedStars <= 0 || WantedState == EHGWantedState::ActivePursuit)
	{
		return 0.0f;
	}
	return FMath::Clamp(TimeSinceLastSightSec / FMath::Max(1.0f, CooldownDurationSec), 0.0f, 1.0f);
}

void UHGWantedDirectorSubsystem::UpdateSightAndSearchState(float DeltaTime, APawn* PlayerPawn)
{
	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	bool bAnyUnitHasLOS = false;

	// Check if any cruiser or officer is within visual detection distance (65m for cruisers, 40m for foot)
	for (int32 i = ActivePoliceCruisers.Num() - 1; i >= 0; --i)
	{
		if (!ActivePoliceCruisers[i].IsValid())
		{
			ActivePoliceCruisers.RemoveAt(i);
			continue;
		}
		// v1.1: within 60 m AND an unobstructed line of sight (buildings now hide you -> galiyaan escapes work)
		if (!bAnyUnitHasLOS && FVector::DistSquared(ActivePoliceCruisers[i]->GetActorLocation(), PlayerLoc) < 6000.0f * 6000.0f &&
			HasLineOfSight(ActivePoliceCruisers[i]->GetActorLocation() + FVector(0, 0, 150.0f), PlayerPawn, ActivePoliceCruisers[i].Get()))
		{
			bAnyUnitHasLOS = true;
		}
	}
	for (int32 i = ActivePoliceOfficers.Num() - 1; i >= 0; --i)
	{
		if (!ActivePoliceOfficers[i].IsValid() || ActivePoliceOfficers[i]->IsStunned())
		{
			ActivePoliceOfficers.RemoveAt(i);
			continue;
		}
		if (!bAnyUnitHasLOS && FVector::DistSquared(ActivePoliceOfficers[i]->GetActorLocation(), PlayerLoc) < 4000.0f * 4000.0f &&
			HasLineOfSight(ActivePoliceOfficers[i]->GetActorLocation() + FVector(0, 0, 60.0f), PlayerPawn, ActivePoliceOfficers[i].Get()))
		{
			bAnyUnitHasLOS = true;
		}
	}

	if (bAnyUnitHasLOS)
	{
		LastKnownPosition = PlayerLoc;
		PredictedVelocity = PlayerPawn->GetVelocity();
		TimeSinceLastSightSec = 0.0f;
		WantedState = EHGWantedState::ActivePursuit;
		LastDecisionSummary = FString::Printf(TEXT("★%d Active Pursuit — %d units tracking target."), WantedStars, GetActivePoliceCount());
	}
	else
	{
		TimeSinceLastSightSec += DeltaTime;
		// Drift LKP slightly along last seen velocity to simulate predictive search cone
		LastKnownPosition += PredictedVelocity * DeltaTime * 0.25f;
		PredictedVelocity *= FMath::Max(0.0f, 1.0f - DeltaTime * 0.6f);

		if (TimeSinceLastSightSec > CooldownDurationSec * 0.45f)
		{
			WantedState = EHGWantedState::Cooldown;
			LastDecisionSummary = FString::Printf(TEXT("★%d Cooldown (%.0fs left) — Stay hidden!"),
				WantedStars, FMath::Max(0.0f, CooldownDurationSec - TimeSinceLastSightSec));
		}
		else
		{
			WantedState = EHGWantedState::SearchingLKP;
			LastDecisionSummary = FString::Printf(TEXT("★%d Searching LKP — Police sweeping %.0fm zone."),
				WantedStars, SearchRadiusCm / 100.0f);
		}

		if (TimeSinceLastSightSec >= CooldownDurationSec)
		{
			ClearWantedLevel();
			LastDecisionSummary = TEXT("Evasion successful! Wanted level cleared.");
		}
	}
}

bool UHGWantedDirectorSubsystem::PickPoliceSpawnPoint(const APawn* PlayerPawn, float MinDistCm, float MaxDistCm, bool bVehicle, FVector& OutLoc) const
{
	// v1.1 FIX ("police gaadi character ke upar gir jaati hai"): the old spawn picked a random road node
	// and, if it was < 45 m from the player, just shoved it +75 m along X with NO ground or overlap
	// check -> cruisers spawned inside buildings, got pushed onto roofs and dropped onto the player.
	// Now: road node at Min..Max distance, prefer OUT of the camera view, ground must be street level,
	// and the spot must be empty of pawns/vehicles.
	UWorld* World = GetWorld();
	UHGCityDataSubsystem* City = World ? World->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!World || !City || !City->IsCityDataLoaded() || !PlayerPawn) return false;

	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	FVector CamFwd = PlayerPawn->GetActorForwardVector();
	if (const APlayerController* PC = Cast<APlayerController>(PlayerPawn->GetController()))
	{
		if (PC->PlayerCameraManager) CamFwd = PC->PlayerCameraManager->GetCameraRotation().Vector();
	}
	CamFwd = CamFwd.GetSafeNormal2D();

	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGPoliceSpawn), false);
	QP.AddIgnoredActor(PlayerPawn);

	for (int32 Attempt = 0; Attempt < 14; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.0f, TWO_PI);
		const float Dist = FMath::FRandRange(MinDistCm, MaxDistCm);
		const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		// First 9 attempts: only directions behind / beside the camera so nothing pops in on screen.
		if (Attempt < 9 && FVector::DotProduct(Dir, CamFwd) > 0.2f) continue;

		FVector Cand = PlayerLoc + Dir * Dist;
		if (bVehicle)
		{
			const int32 NodeIdx = City->FindNearestRoadNode(Cand);
			if (!Nodes.IsValidIndex(NodeIdx)) continue;
			Cand = Nodes[NodeIdx].Location;
		}
		const float D2D = FVector::Dist2D(Cand, PlayerLoc);
		if (D2D < MinDistCm * 0.8f || D2D > MaxDistCm * 1.4f) continue;

		FHitResult Ground;
		if (!World->LineTraceSingleByChannel(Ground, FVector(Cand.X, Cand.Y, 800.0f), FVector(Cand.X, Cand.Y, -300.0f), ECC_WorldStatic, QP))
		{
			continue;
		}
		if (Ground.ImpactPoint.Z > 15.0f) continue; // roof / building block, not the street

		Cand.Z = Ground.ImpactPoint.Z + (bVehicle ? 4.0f : 100.0f);

		TArray<FOverlapResult> Overlaps;
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_Pawn);
		Obj.AddObjectTypesToQuery(ECC_Vehicle);
		Obj.AddObjectTypesToQuery(ECC_PhysicsBody);
		World->OverlapMultiByObjectType(Overlaps, Cand + FVector(0, 0, 90.0f), FQuat::Identity, Obj,
			FCollisionShape::MakeSphere(bVehicle ? 380.0f : 120.0f), QP);
		if (Overlaps.Num() > 0) continue;

		OutLoc = Cand;
		return true;
	}
	return false;
}

FHGCruiserNav& UHGWantedDirectorSubsystem::GetOrAddCruiserNav(AHGVehicleBase* Cruiser)
{
	for (FHGCruiserNav& N : CruiserNavs)
	{
		if (N.Cruiser.Get() == Cruiser) return N;
	}
	FHGCruiserNav& NewNav = CruiserNavs.AddDefaulted_GetRef();
	NewNav.Cruiser = Cruiser;
	NewNav.ReplanTimerSec = FMath::FRandRange(0.0f, 0.5f); // stagger re-plans across cruisers
	return NewNav;
}

void UHGWantedDirectorSubsystem::MaintainTacticalUnits(APawn* PlayerPawn)
{
	UWorld* World = GetWorld();
	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!City || !City->IsCityDataLoaded()) return;

	// Desired unit counts scale non-linearly with tactical tier
	const int32 DesiredCruisers = (WantedStars >= 2) ? FMath::Min(WantedStars, 5) : 0;
	const int32 DesiredOfficers = (WantedStars == 1) ? 2 : (WantedStars >= 4 ? 3 : 1);
	const FVector PlayerLoc = PlayerPawn->GetActorLocation();

	// v1.1: recycle cruisers that fell far behind (>280 m) so the director re-spawns them on a sane road.
	for (int32 i = ActivePoliceCruisers.Num() - 1; i >= 0; --i)
	{
		AHGVehicleBase* C = ActivePoliceCruisers[i].Get();
		if (C && !C->HasPlayerDriver() && FVector::DistSquared2D(C->GetActorLocation(), PlayerLoc) > 28000.0f * 28000.0f)
		{
			C->Destroy();
			ActivePoliceCruisers.RemoveAt(i);
		}
	}

	// Spawn at most ONE cruiser per 1.5 s check (spawning a Chaos vehicle is a CPU spike — spreading the
	// cost keeps the frame-rate smooth during chases).
	if (ActivePoliceCruisers.Num() < DesiredCruisers)
	{
		FVector SpawnLoc;
		if (PickPoliceSpawnPoint(PlayerPawn, 9000.0f, 14000.0f, true, SpawnLoc))
		{
			const FRotator Facing(0.0f, (PlayerLoc - SpawnLoc).Rotation().Yaw, 0.0f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
			if (AHGVehicleBase* Cruiser = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(Facing, SpawnLoc), EHGVehicleKind::PoliceCruiser, Params.SpawnCollisionHandlingOverride))
			{
				Cruiser->bIsPoliceAI = true;
				Cruiser->SetKinematicAIMode(true);
				Cruiser->SetActorLocationAndRotation(SpawnLoc, Facing, false, nullptr, ETeleportType::TeleportPhysics);
				Cruiser->SetSirenActive(true);
				ActivePoliceCruisers.Add(Cruiser);
			}
		}
	}

	// Spawn foot patrol constables / tactical officers (one per check, 30-50 m away, out of view)
	if (ActivePoliceOfficers.Num() < DesiredOfficers)
	{
		FVector SpawnLoc;
		if (PickPoliceSpawnPoint(PlayerPawn, 3000.0f, 5000.0f, false, SpawnLoc))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
			if (AHGPedestrianNPC* Officer = World->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params))
			{
				Officer->InitializeNPC(EHGFaction::Police, TEXT("police_unit"),
					WantedStars >= 4 ? TEXT("STF Exo-Trooper") : TEXT("Khaki-AI Constable"), TEXT("HZB Enforcement"));
				ActivePoliceOfficers.Add(Officer);
			}
		}
	}
}

void UHGWantedDirectorSubsystem::UpdateRoadblocks(APawn* PlayerPawn)
{
	if (WantedStars < 3)
	{
		return;
	}

	const int32 DesiredRoadblocks = (WantedStars >= 5) ? 3 : (WantedStars - 2);
	UWorld* World = GetWorld();
	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!City || !City->IsCityDataLoaded() || ActiveRoadblocks.Num() >= DesiredRoadblocks)
	{
		return;
	}

	// Predict player route 130m ahead along velocity vector and snap to nearest OSM intersection
	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	const FVector VelDir = PlayerPawn->GetVelocity().GetSafeNormal2D();
	const FVector PredictAhead = VelDir.IsNearlyZero()
		? LastKnownPosition + FVector(9000.0f, 0.0f, 0.0f)
		: PlayerLoc + VelDir * 13000.0f;

	const int32 NodeIdx = City->FindNearestRoadNode(PredictAhead);
	if (NodeIdx == INDEX_NONE) return;

	FVector BlockLoc = City->GetRoadNodes()[NodeIdx].Location;
	// v1.1: never closer than 70 m (no barricade popping in on top of / right next to the player)
	if (FVector::DistSquared2D(BlockLoc, PlayerLoc) < 7000.0f * 7000.0f) return;

	// v1.1: street-level ground check + empty-spot check before parking the barricade cruiser
	FHitResult Ground;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGRoadblockGround), false);
	if (!World->LineTraceSingleByChannel(Ground, FVector(BlockLoc.X, BlockLoc.Y, 800.0f), FVector(BlockLoc.X, BlockLoc.Y, -300.0f), ECC_WorldStatic, QP)
		|| Ground.ImpactPoint.Z > 15.0f)
	{
		return;
	}
	BlockLoc.Z = Ground.ImpactPoint.Z + 4.0f;
	const FRotator BlockRot(0.0f, (PlayerLoc - BlockLoc).GetSafeNormal2D().Rotation().Yaw + 90.0f, 0.0f);

	FHGRoadblockNode RB;
	RB.Location = BlockLoc;
	RB.Rotation = BlockRot;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;

	// Park a Police Cruiser across the lane as an interactive barricade
	if (AHGVehicleBase* BlockCruiser = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(BlockRot, BlockLoc), EHGVehicleKind::PoliceCruiser, Params.SpawnCollisionHandlingOverride))
	{
		BlockCruiser->ResetPhysicsUprightZeroVelocity(BlockLoc, BlockRot.Yaw);
		BlockCruiser->bIsPoliceAI = true;
		BlockCruiser->SetSirenActive(true);
		RB.SpawnedProps.Add(BlockCruiser);
	}
	else
	{
		return; // spot occupied -> try again on the next 1.5 s director tick
	}

	ActiveRoadblocks.Add(RB);
	LastDecisionSummary = FString::Printf(TEXT("★%d AI Director deployed roadblock #%d ahead of route."), WantedStars, ActiveRoadblocks.Num());
}

void UHGWantedDirectorSubsystem::SteerPoliceCruisers(float DeltaTime, APawn* PlayerPawn)
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	const bool bChasingLive = (WantedState == EHGWantedState::ActivePursuit);
	const FVector TargetLoc = bChasingLive ? PlayerPawn->GetActorLocation() : LastKnownPosition;
	// Player on foot -> cruisers stop further away so they never run the character over / climb onto him.
	const bool bPlayerOnFoot = PlayerPawn->IsA(ACharacter::StaticClass());

	// drop nav entries & prune stolen/destroyed cruisers PERMANENTLY (a stolen police car leaves police control for good).
	ActivePoliceCruisers.RemoveAll([](const TWeakObjectPtr<AHGVehicleBase>& C)
	{
		return !C.IsValid() || !C->bIsPoliceAI || C->HasPlayerDriver();
	});
	CruiserNavs.RemoveAll([](const FHGCruiserNav& N)
	{
		return !N.Cruiser.IsValid() || !N.Cruiser->bIsPoliceAI || N.Cruiser->HasPlayerDriver();
	});

	for (const TWeakObjectPtr<AHGVehicleBase>& CruiserPtr : ActivePoliceCruisers)
	{
		AHGVehicleBase* Cruiser = CruiserPtr.Get();
		if (!Cruiser || !Cruiser->bIsPoliceAI || Cruiser->HasPlayerDriver()) continue;
		if (!Cruiser->IsInKinematicAIMode()) Cruiser->SetKinematicAIMode(true);

		const FVector CruiserLoc = Cruiser->GetActorLocation();
		const float Dist = FVector::Dist2D(CruiserLoc, TargetLoc);

		// ---- Route: cached A* re-planned every 1.5 s (multi-segment look-ahead, faster than normal traffic)
		FVector NextWaypoint = TargetLoc;
		if (City && City->IsCityDataLoaded() && Dist > 2500.0f)
		{
			FHGCruiserNav& Nav = GetOrAddCruiserNav(Cruiser);
			Nav.ReplanTimerSec -= DeltaTime;
			if (Nav.ReplanTimerSec <= 0.0f || Nav.Path.Num() == 0)
			{
				Nav.ReplanTimerSec = 1.5f;
				Nav.Path.Reset();
				Nav.PathCursor = 1;
				const int32 StartN = City->FindNearestRoadNode(CruiserLoc);
				const int32 GoalN = City->FindNearestRoadNode(TargetLoc);
				City->FindRoadPathAStar(StartN, GoalN, Nav.Path);
			}
			const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
			while (Nav.Path.IsValidIndex(Nav.PathCursor) && Nodes.IsValidIndex(Nav.Path[Nav.PathCursor]) &&
				FVector::DistSquared2D(Nodes[Nav.Path[Nav.PathCursor]].Location, CruiserLoc) < 1000.0f * 1000.0f)
			{
				++Nav.PathCursor;
			}
			if (Nav.Path.IsValidIndex(Nav.PathCursor) && Nodes.IsValidIndex(Nav.Path[Nav.PathCursor]))
			{
				NextWaypoint = Nodes[Nav.Path[Nav.PathCursor]].Location;
			}
		}

		// Smooth kinematic pursuit follower (faster than traffic: up to 62 km/h, zero spins/flips).
		const float StandOffCm = bPlayerOnFoot ? 1400.0f : 800.0f;
		const float Dt = FMath::Min(DeltaTime, 0.1f);
		const FVector ToTarget = (NextWaypoint - CruiserLoc).GetSafeNormal2D();
		const float DesiredYaw = ToTarget.IsNearlyZero() ? Cruiser->GetActorRotation().Yaw : ToTarget.Rotation().Yaw;
		const float PrevYaw = Cruiser->GetActorRotation().Yaw;
		const float NewYaw = FMath::FixedTurn(PrevYaw, DesiredYaw, 125.0f * Dt);
		const float YawErr = FMath::Abs(FMath::FindDeltaAngleDegrees(PrevYaw, DesiredYaw));

		float TargetKmh = (Dist <= StandOffCm) ? 0.0f : (bChasingLive ? 62.0f : 42.0f);
		if (YawErr > 25.0f) TargetKmh = FMath::Min(TargetKmh, 30.0f);
		if (YawErr > 60.0f) TargetKmh = FMath::Min(TargetKmh, 14.0f); // v1.2.1: turn radius ~1.8 m, so a cruiser never circles its waypoint
		if (Dist < StandOffCm + 1200.0f) TargetKmh = FMath::Min(TargetKmh, 22.0f);

		const float MoveDistCm = (TargetKmh / 3.6f) * 100.0f * Dt;
		const FVector MoveDir = FRotator(0.0f, NewYaw, 0.0f).Vector().GetSafeNormal2D();
		const FVector NextLoc(CruiserLoc.X + MoveDir.X * MoveDistCm, CruiserLoc.Y + MoveDir.Y * MoveDistCm, 2.0f);

		// Building check so police never drive through walls.
		FHitResult WallHit;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(HGPoliceWall), false, Cruiser);
		if (MoveDistCm > 0.01f && !GetWorld()->LineTraceSingleByChannel(WallHit,
			FVector(CruiserLoc.X, CruiserLoc.Y, 95.0f),
			FVector(NextLoc.X + MoveDir.X * 140.0f, NextLoc.Y + MoveDir.Y * 140.0f, 95.0f),
			ECC_WorldStatic, QP))
		{
			Cruiser->SetActorLocationAndRotation(NextLoc, FRotator(0.0f, NewYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Cruiser->SetKinematicSpeedKmh(TargetKmh);
		}
		else if (WallHit.bBlockingHit && WallHit.ImpactPoint.Z <= 25.0f)
		{
			Cruiser->SetActorLocationAndRotation(NextLoc, FRotator(0.0f, NewYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Cruiser->SetKinematicSpeedKmh(TargetKmh);
		}
		else
		{
			Cruiser->SetKinematicSpeedKmh(0.0f);
		}
	}
}

void UHGWantedDirectorSubsystem::DespawnAllPolice()
{
	for (const TWeakObjectPtr<AHGVehicleBase>& C : ActivePoliceCruisers)
	{
		if (C.IsValid() && C->bIsPoliceAI && !C->HasPlayerDriver())
		{
			C->Destroy();
		}
	}
	ActivePoliceCruisers.Empty();
	CruiserNavs.Empty();

	for (const TWeakObjectPtr<AHGPedestrianNPC>& O : ActivePoliceOfficers)
	{
		if (O.IsValid())
		{
			O->Destroy();
		}
	}
	ActivePoliceOfficers.Empty();

	for (FHGRoadblockNode& RB : ActiveRoadblocks)
	{
		for (const TWeakObjectPtr<AActor>& Prop : RB.SpawnedProps)
		{
			if (Prop.IsValid())
			{
				if (AHGVehicleBase* V = Cast<AHGVehicleBase>(Prop.Get()))
				{
					if (V->HasPlayerDriver()) continue;
				}
				Prop->Destroy();
			}
		}
	}
	ActiveRoadblocks.Empty();
}
