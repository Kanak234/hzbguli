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

	UnitSpawnCheckTimer += DeltaTime;
	if (UnitSpawnCheckTimer >= 1.5f)
	{
		UnitSpawnCheckTimer = 0.0f;
		MaintainTacticalUnits(PlayerPawn);
		UpdateRoadblocks(PlayerPawn);
	}

	SteerPoliceCruisers(DeltaTime, PlayerPawn);
}

void UHGWantedDirectorSubsystem::ReportCrime(const FString& CrimeType, const FVector& CrimeLocation, AActor* Suspect, int32 Severity)
{
	UWorld* World = GetWorld();
	if (!World) return;

	// Check if any Police or Civilian witness is within visual reporting range (35m)
	TArray<AActor*> Peds;
	UGameplayStatics::GetAllActorsOfClass(World, AHGPedestrianNPC::StaticClass(), Peds);

	bool bPoliceDirectSight = false;
	TWeakObjectPtr<AHGPedestrianNPC> NearestWitness;
	float BestDistSq = 3500.0f * 3500.0f;

	for (AActor* A : Peds)
	{
		AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A);
		if (!Ped || Ped->IsStunned()) continue;

		const float D2 = FVector::DistSquared(Ped->GetActorLocation(), CrimeLocation);
		if (D2 < BestDistSq)
		{
			if (Ped->GetFaction() == EHGFaction::Police)
			{
				bPoliceDirectSight = true;
				NearestWitness = Ped;
				break;
			}
			BestDistSq = D2;
			NearestWitness = Ped;
		}
	}

	// Police direct sight escalates immediately; civilian witnesses take 1.4s to call dispatch
	if (bPoliceDirectSight || Severity >= 2)
	{
		EscalateHeat(Severity * 30, CrimeLocation);
		LastDecisionSummary = FString::Printf(TEXT("Dispatch alert: %s verified! Units converging."), *CrimeType);
	}
	else if (NearestWitness.IsValid())
	{
		FHGWitnessReport Rep;
		Rep.CrimeType = CrimeType;
		Rep.Location = CrimeLocation;
		Rep.Severity = Severity;
		Rep.RemainingDelaySec = 1.4f;
		Rep.WitnessActor = NearestWitness;
		PendingReports.Add(Rep);

		if (WantedStars == 0)
		{
			WantedState = EHGWantedState::WitnessReporting;
			LastDecisionSummary = FString::Printf(TEXT("Witness calling 112 for %s..."), *CrimeType);
		}
	}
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
			EscalateHeat(Rep.Severity * 25, Rep.Location);
			LastDecisionSummary = FString::Printf(TEXT("Witness reported %s -> Dispatch tracking LKP."), *Rep.CrimeType);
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
	HeatScore = FMath::Clamp(HeatScore + AddedHeat, 0, 220);
	const int32 ComputedStars = FMath::Clamp(1 + (HeatScore / 42), 1, 5);
	WantedStars = FMath::Max(WantedStars, ComputedStars);
	WantedState = EHGWantedState::ActivePursuit;
	LastKnownPosition = SightLocation;
	TimeSinceLastSightSec = 0.0f;
	SearchRadiusCm = 4800.0f + WantedStars * 1600.0f;
	CooldownDurationSec = 12.0f + WantedStars * 4.0f;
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
	HeatScore = NewStars * 42;
	WantedState = EHGWantedState::ActivePursuit;
	TimeSinceLastSightSec = 0.0f;
	SearchRadiusCm = 5000.0f + WantedStars * 1600.0f;
	CooldownDurationSec = 12.0f + WantedStars * 4.0f;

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
		if (FVector::DistSquared(ActivePoliceCruisers[i]->GetActorLocation(), PlayerLoc) < 6800.0f * 6800.0f)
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
		if (FVector::DistSquared(ActivePoliceOfficers[i]->GetActorLocation(), PlayerLoc) < 4200.0f * 4200.0f)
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

void UHGWantedDirectorSubsystem::MaintainTacticalUnits(APawn* PlayerPawn)
{
	UWorld* World = GetWorld();
	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!City || !City->IsCityDataLoaded()) return;

	// Desired unit counts scale non-linearly with tactical tier
	const int32 DesiredCruisers = (WantedStars >= 2) ? FMath::Min(WantedStars, 5) : 0;
	const int32 DesiredOfficers = (WantedStars == 1) ? 2 : (WantedStars >= 4 ? 3 : 1);

	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();

	// Spawn interceptor Police Cruisers on OSM road nodes ~90m-140m away
	while (ActivePoliceCruisers.Num() < DesiredCruisers && Nodes.Num() > 0)
	{
		FVector SpawnLoc = PlayerLoc + FVector(FMath::FRandRange(-11000.0f, 11000.0f), FMath::FRandRange(-11000.0f, 11000.0f), 0.0f);
		const int32 NodeIdx = City->FindNearestRoadNode(SpawnLoc);
		if (NodeIdx != INDEX_NONE)
		{
			SpawnLoc = Nodes[NodeIdx].Location + FVector(0.0f, 0.0f, 65.0f);
		}
		if (FVector::DistSquared2D(SpawnLoc, PlayerLoc) < 4500.0f * 4500.0f)
		{
			SpawnLoc += FVector(7500.0f, 0.0f, 0.0f);
		}

		const FRotator Facing = (LastKnownPosition - SpawnLoc).Rotation();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (AHGVehicleBase* Cruiser = World->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), SpawnLoc, Facing, Params))
		{
			Cruiser->ConfigureVehicleKind(EHGVehicleKind::PoliceCruiser);
			Cruiser->bIsPoliceAI = true;
			Cruiser->SetSirenActive(true);
			ActivePoliceCruisers.Add(Cruiser);
		}
		else
		{
			break;
		}
	}

	// Spawn foot patrol constables / tactical officers
	while (ActivePoliceOfficers.Num() < DesiredOfficers)
	{
		const float Angle = FMath::FRandRange(0.0f, TWO_PI);
		const float Dist = FMath::FRandRange(2800.0f, 5200.0f);
		FVector SpawnLoc = LastKnownPosition + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.0f);
		SpawnLoc.Z = City->GetTerrainZAt(SpawnLoc.X, SpawnLoc.Y) + 110.0f;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (AHGPedestrianNPC* Officer = World->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params))
		{
			Officer->InitializeNPC(EHGFaction::Police, TEXT("police_unit"),
				WantedStars >= 4 ? TEXT("STF Tactical Officer") : TEXT("Hazaribagh Constable"), TEXT("City Police"));
			ActivePoliceOfficers.Add(Officer);
		}
		else
		{
			break;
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
	FVector PredictAhead = PlayerPawn->GetActorLocation() + PlayerPawn->GetVelocity().GetSafeNormal2D() * 13000.0f;
	if (PredictAhead.IsNearlyZero())
	{
		PredictAhead = LastKnownPosition + FVector(9000.0f, 0.0f, 0.0f);
	}

	const int32 NodeIdx = City->FindNearestRoadNode(PredictAhead);
	if (NodeIdx == INDEX_NONE) return;

	const FVector BlockLoc = City->GetRoadNodes()[NodeIdx].Location + FVector(0.0f, 0.0f, 40.0f);
	const FRotator BlockRot = (PlayerPawn->GetActorLocation() - BlockLoc).GetSafeNormal2D().Rotation() + FRotator(0.0f, 90.0f, 0.0f);

	FHGRoadblockNode RB;
	RB.Location = BlockLoc;
	RB.Rotation = BlockRot;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// Park a Police Cruiser across the lane as an interactive barricade
	if (AHGVehicleBase* BlockCruiser = World->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), BlockLoc, BlockRot, Params))
	{
		BlockCruiser->ConfigureVehicleKind(EHGVehicleKind::PoliceCruiser);
		BlockCruiser->bIsPoliceAI = true;
		BlockCruiser->SetSirenActive(true);
		RB.SpawnedProps.Add(BlockCruiser);
	}

	ActiveRoadblocks.Add(RB);
	LastDecisionSummary = FString::Printf(TEXT("★%d AI Director deployed roadblock #%d ahead of route."), WantedStars, ActiveRoadblocks.Num());
}

void UHGWantedDirectorSubsystem::SteerPoliceCruisers(float DeltaTime, APawn* PlayerPawn)
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	const FVector TargetLoc = (WantedState == EHGWantedState::ActivePursuit) ? PlayerPawn->GetActorLocation() : LastKnownPosition;

	for (const TWeakObjectPtr<AHGVehicleBase>& CruiserPtr : ActivePoliceCruisers)
	{
		AHGVehicleBase* Cruiser = CruiserPtr.Get();
		if (!Cruiser || Cruiser->HasPlayerDriver()) continue;

		FVector NextWaypoint = TargetLoc;
		if (City && City->IsCityDataLoaded() && FVector::DistSquared2D(Cruiser->GetActorLocation(), TargetLoc) > 5000.0f * 5000.0f)
		{
			const int32 StartN = City->FindNearestRoadNode(Cruiser->GetActorLocation());
			const int32 GoalN = City->FindNearestRoadNode(TargetLoc);
			TArray<int32> Path;
			if (City->FindRoadPathAStar(StartN, GoalN, Path) && Path.Num() > 1)
			{
				NextWaypoint = City->GetRoadNodes()[Path[FMath::Min(2, Path.Num() - 1)]].Location;
			}
		}

		const FVector ToTarget = (NextWaypoint - Cruiser->GetActorLocation()).GetSafeNormal2D();
		const FVector Forward = Cruiser->GetActorForwardVector().GetSafeNormal2D();
		const FVector Right = Cruiser->GetActorRightVector().GetSafeNormal2D();
		const float DotFwd = FVector::DotProduct(Forward, ToTarget);
		const float DotRight = FVector::DotProduct(Right, ToTarget);
		const float Dist = FVector::Dist2D(Cruiser->GetActorLocation(), TargetLoc);

		const float Steer = FMath::Clamp(DotRight * 2.2f, -1.0f, 1.0f);
		float Throttle = (Dist > 1100.0f) ? 0.85f : 0.0f;
		float Brake = (Dist <= 1100.0f) ? 0.9f : 0.0f;
		if (DotFwd < -0.25f)
		{
			Throttle = -0.45f; // Reverse turn if facing away
		}
		Cruiser->SetDriveInputs(Throttle, Steer, Brake, Brake > 0.5f);
	}
}

void UHGWantedDirectorSubsystem::DespawnAllPolice()
{
	for (const TWeakObjectPtr<AHGVehicleBase>& C : ActivePoliceCruisers)
	{
		if (C.IsValid() && !C->HasPlayerDriver())
		{
			C->Destroy();
		}
	}
	ActivePoliceCruisers.Empty();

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
