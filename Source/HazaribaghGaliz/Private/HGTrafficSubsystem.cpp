// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGTrafficSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGVehicleBase.h"
#include "Kismet/GameplayStatics.h"

void UHGTrafficSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	EnsureBusRouteNodes();
}

void UHGTrafficSubsystem::EnsureBusRouteNodes()
{
	if (FixedBusRouteNodes.Num() > 0) return;
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!City || !City->IsCityDataLoaded()) return;

	static const TCHAR* Stops[] = {
		TEXT("Hazaribagh Bus Stand"),
		TEXT("Jhanda Chowk"),
		TEXT("Matwari Crossing"),
		TEXT("Canary Hill"),
		TEXT("Hazaribagh Jheel"),
		TEXT("Korrah Industrial Yard"),
		TEXT("Bara Bazar Galiyaan")
	};
	for (const TCHAR* StopName : Stops)
	{
		bool bFound = false;
		const FVector Loc = City->GetLandmarkLocation(StopName, bFound);
		if (bFound)
		{
			const int32 NodeIdx = City->FindNearestRoadNode(Loc);
			if (NodeIdx != INDEX_NONE)
			{
				FixedBusRouteNodes.Add(NodeIdx);
			}
		}
	}
}

void UHGTrafficSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	EnsureBusRouteNodes();
	PoolRefreshTimer += DeltaTime;
	if (PoolRefreshTimer >= 0.8f)
	{
		PoolRefreshTimer = 0.0f;
		MaintainTrafficPool();
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	const FVector PlayerLoc = Player ? Player->GetActorLocation() : FVector::ZeroVector;

	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AHGVehicleBase::StaticClass(), Found);
		FrameVehicleCache.Reset(Found.Num());
		for (AActor* A : Found) FrameVehicleCache.Add(A);
	}

	for (int32 i = Agents.Num() - 1; i >= 0; --i)
	{
		if (!Agents[i].Vehicle.IsValid() || Agents[i].Vehicle->HasPlayerDriver())
		{
			Agents.RemoveAt(i);
			continue;
		}
		StepTrafficAgent(Agents[i], DeltaTime, PlayerLoc);
	}
}

void UHGTrafficSubsystem::MaintainTrafficPool()
{
	UWorld* World = GetWorld();
	UHGCityDataSubsystem* City = World ? World->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!City || !City->IsCityDataLoaded() || !Player) return;

	const FVector PlayerLoc = Player->GetActorLocation();
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	if (Nodes.Num() == 0) return;

	// Recycle vehicles >260m from player
	for (int32 i = Agents.Num() - 1; i >= 0; --i)
	{
		AHGVehicleBase* V = Agents[i].Vehicle.Get();
		if (!V || V->HasPlayerDriver())
		{
			Agents.RemoveAt(i);
			continue;
		}
		if (!V->bIsFixedRouteBus && FVector::DistSquared2D(V->GetActorLocation(), PlayerLoc) > 26000.0f * 26000.0f)
		{
			V->Destroy();
			Agents.RemoveAt(i);
		}
	}

	const UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>();
	const float Scale = Env ? (Env->GetCityActivityMultiplier() * Env->DemoTrafficDensityScale) : 1.0f;
	const int32 DesiredTraffic = FMath::Clamp(FMath::RoundToInt(28.0f * Scale), 8, 42);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;

	// v1.1 perf: max 2 new Chaos vehicles per 0.8 s refresh (each spawn creates a physics body +
	// wheel setup; 10+ in one frame was a visible hitch every time the pool refilled).
	int32 Attempts = 0;
	int32 SpawnedThisRefresh = 0;
	while (Agents.Num() < DesiredTraffic && SpawnedThisRefresh < 2 && Attempts++ < 36)
	{
		const bool bSpawnBus = (Agents.Num() == 0 && FixedBusRouteNodes.Num() > 1);
		int32 StartNode = INDEX_NONE;

		if (bSpawnBus)
		{
			StartNode = FixedBusRouteNodes[0];
		}
		else
		{
			// Search closer around player (1.5km -> 10.5km range mapped below 18..110m) so vehicles visibly fill active roads
			const FVector Cand = PlayerLoc + FVector(FMath::FRandRange(-10500.0f, 10500.0f), FMath::FRandRange(-10500.0f, 10500.0f), 0.0f);
			StartNode = City->FindNearestRoadNode(Cand);
		}
		if (!Nodes.IsValidIndex(StartNode) || Nodes[StartNode].OutgoingEdgeIndices.Num() == 0) continue;

		const int32 FirstEdgeIdx = Nodes[StartNode].OutgoingEdgeIndices[FMath::Rand() % Nodes[StartNode].OutgoingEdgeIndices.Num()];
		const FHGRoadEdge& FirstEdge = City->GetRoadEdges()[FirstEdgeIdx];
		if (!bSpawnBus && FirstEdge.WidthCm < 500.0f && Attempts < 28) continue; // Prefer wider road lanes so chaos chassis never clips curbs

		const int32 NextNode = FirstEdge.ToNodeIdx;
		if (!Nodes.IsValidIndex(NextNode)) continue;

		// Interpolate anywhere along the edge segment so vehicles spread naturally down straight roads rather than only intersections
		const float EdgeT = bSpawnBus ? 0.0f : FMath::FRandRange(0.0f, 0.75f);
		const FVector EdgePos = FMath::Lerp(Nodes[StartNode].Location, Nodes[NextNode].Location, EdgeT);
		const FVector SegDir = (Nodes[NextNode].Location - Nodes[StartNode].Location).GetSafeNormal2D();
		// v1.1: Indian LEFT-hand lane. UE axes are X-forward / Y-right, so LEFT of SegDir = (Dir.Y, -Dir.X).
		// (Old code used (-Dir.Y, Dir.X), which is actually the RIGHT side.) Same 160 cm as steering below.
		const FVector LaneOffset = FVector(SegDir.Y, -SegDir.X, 0.0f) * 160.0f;

		// Downward 140cm sweep to guarantee flat open asphalt clear of sidewalks, props, and buildings
		FHitResult RoadHit;
		FCollisionQueryParams QP;
		const float RawX = EdgePos.X + LaneOffset.X;
		const float RawY = EdgePos.Y + LaneOffset.Y;
		if (!World->SweepSingleByChannel(RoadHit, FVector(RawX, RawY, 5000.0f), FVector(RawX, RawY, -300.0f),
			FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(140.0f), QP))
		{
			continue;
		}
		if (RoadHit.ImpactPoint.Z > 6.0f || RoadHit.ImpactPoint.Z < -12.0f) continue;

		const FVector SpawnLoc(RawX, RawY, RoadHit.ImpactPoint.Z + 2.0f);
		// v1.1: never pop a car into existence within 45 m of the player
		if (!bSpawnBus && FVector::DistSquared2D(SpawnLoc, PlayerLoc) < 4500.0f * 4500.0f) continue;

		// Reject spawn spots within 900 cm of ANY existing parked or driving vehicle
		TArray<AActor*> ExistingVehicles;
		UGameplayStatics::GetAllActorsOfClass(World, AHGVehicleBase::StaticClass(), ExistingVehicles);
		bool bNearOtherVehicle = false;
		for (AActor* ExActor : ExistingVehicles) // (only runs on refresh ticks, max 36 attempts)
		{
			if (ExActor && FVector::DistSquared2D(SpawnLoc, ExActor->GetActorLocation()) < 900.0f * 900.0f)
			{
				bNearOtherVehicle = true;
				break;
			}
		}
		if (bNearOtherVehicle) continue;

		const FRotator Facing(0.0f, SegDir.Rotation().Yaw, 0.0f);

		if (AHGVehicleBase* Veh = World->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), SpawnLoc, Facing, Params))
		{
			EHGVehicleKind Kind = EHGVehicleKind::AutoRickshaw;
			if (bSpawnBus)
			{
				Kind = EHGVehicleKind::Bus;
				Veh->bIsFixedRouteBus = true;
			}
			else
			{
				const int32 R = FMath::Rand() % 10;
				if (R < 4) Kind = EHGVehicleKind::AutoRickshaw;
				else if (R < 7) Kind = EHGVehicleKind::Bike;
				else Kind = EHGVehicleKind::SUV;
			}

			Veh->ConfigureVehicleKind(Kind);
			Veh->ResetPhysicsUprightZeroVelocity(SpawnLoc, Facing.Yaw);
			Veh->bIsTrafficAI = true;
			Veh->bIsPassengerAuto = (Kind == EHGVehicleKind::AutoRickshaw);

			FHGTrafficAgent Agent;
			Agent.Vehicle = Veh;
			Agent.CurrentNodeIdx = StartNode;
			Agent.NextNodeIdx = NextNode;
			Agent.bIsFixedRouteBus = bSpawnBus;
			Agent.DesiredSpeedKmh = City->GetRoadEdges()[FirstEdgeIdx].SpeedKmh;
			Agents.Add(Agent);
			++SpawnedThisRefresh;
		}
	}
}

void UHGTrafficSubsystem::StepTrafficAgent(FHGTrafficAgent& Agent, float DeltaTime, const FVector& PlayerLoc)
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	const UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>();
	AHGVehicleBase* Veh = Agent.Vehicle.Get();
	if (!City || !Veh) return;
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	if (!Nodes.IsValidIndex(Agent.NextNodeIdx)) return;

	// Hold AI traffic gently braked for 0.55s at startup so Frame-0 loading hitches settle cleanly
	if (GetWorld()->GetTimeSeconds() < 0.55f)
	{
		Veh->SetDriveInputs(0.0f, 0.0f, 1.0f, true);
		return;
	}

	if (Agent.StopTimerSec > 0.0f)
	{
		Agent.StopTimerSec -= DeltaTime;
		Veh->SetDriveInputs(0.0f, 0.0f, 0.85f, true);
		return;
	}

	const FVector VehLoc = Veh->GetActorLocation();

	// ===================== v1.1 FIX: "gaadiyan apne aap gol gol ghoom rahi hain" =====================
	// ROOT CAUSE (old code): lane target = node + 1.6 m "left" where "left" was computed from the
	// CAR->NODE direction. As the car moved the target rotated with it, and with steering clamped to
	// 0.30 the turning circle (~8-10 m) could never reach the 5.5 m arrival radius -> endless orbit.
	// NEW: (1) lane offset from the fixed EDGE direction (prev node -> next node) so the target is a
	// fixed point; (2) pure-pursuit look-ahead along the lane; (3) "passed the node" check;
	// (4) orbit watchdog; (5) slow down for sharp heading errors instead of clamping steer.
	const FVector NodeB = Nodes[Agent.NextNodeIdx].Location;
	const FVector NodeA = Nodes.IsValidIndex(Agent.CurrentNodeIdx) ? Nodes[Agent.CurrentNodeIdx].Location : VehLoc;
	FVector EdgeDir = (NodeB - NodeA).GetSafeNormal2D();
	if (EdgeDir.IsNearlyZero()) EdgeDir = (NodeB - VehLoc).GetSafeNormal2D();
	const FVector LeftLane(EdgeDir.Y, -EdgeDir.X, 0.0f); // true LEFT (Indian traffic)
	const FVector LaneA = NodeA + LeftLane * 160.0f;
	const FVector LaneB = NodeB + LeftLane * 160.0f;

	const float DistToNode = FVector::Dist2D(VehLoc, LaneB);
	const bool bPassedNode = FVector::DotProduct(VehLoc - LaneB, EdgeDir) > 0.0f; // already beyond B along the edge

	// Orbit watchdog
	if (DistToNode < Agent.BestDistToNodeCm - 50.0f)
	{
		Agent.BestDistToNodeCm = DistToNode;
		Agent.NoProgressSec = 0.0f;
	}
	else
	{
		Agent.NoProgressSec += DeltaTime;
	}

	if (DistToNode < 600.0f || bPassedNode || Agent.NoProgressSec > 4.0f)
	{
		// Pause briefly at intersections or bus stops (not when we got here via the watchdog)
		if (Nodes[Agent.NextNodeIdx].bIsIntersection && Agent.NoProgressSec <= 4.0f && (FMath::Rand() % 3 == 0))
		{
			Agent.StopTimerSec = Agent.bIsFixedRouteBus ? 2.5f : 1.4f;
		}
		PickNextEdgeForAgent(Agent);
		Agent.BestDistToNodeCm = BIG_NUMBER;
		Agent.NoProgressSec = 0.0f;
		return; // steer toward the new edge next frame
	}

	// Pure pursuit: project the car onto the lane segment, aim 9 m further along it (clamped at B).
	const float SegLen = FVector::Dist2D(LaneA, LaneB);
	const float Along = FMath::Clamp(FVector::DotProduct(VehLoc - LaneA, EdgeDir), 0.0f, SegLen);
	const float AimAlong = FMath::Min(Along + 900.0f, SegLen);
	const FVector AimPoint = LaneA + EdgeDir * AimAlong;

	// Obstacle / Player reaction check (brake and honk if player blocks forward cone)
	const FVector Fwd = Veh->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = Veh->GetActorRightVector().GetSafeNormal2D();
	const FVector ToPlayer = PlayerLoc - VehLoc;
	const float PlayerDist = ToPlayer.Size2D();
	const bool bPlayerAhead = (PlayerDist < 1200.0f) && (FVector::DotProduct(Fwd, ToPlayer.GetSafeNormal2D()) > 0.72f);

	if (bPlayerAhead)
	{
		Veh->SetDriveInputs(0.0f, 0.0f, 1.0f, true);
		if (PlayerDist < 900.0f && (FMath::Rand() % 40 == 0))
		{
			Veh->SoundHorn();
		}
		return;
	}

	// Forward radar against ALL vehicles (cached once per frame).
	// v1.1: only vehicles roughly IN OUR LANE count (lateral offset < 2.4 m). The old 0.58 cone also
	// caught cars on the opposite lane / side street, so two cars facing each other froze forever.
	for (AActor* VA : FrameVehicleCache)
	{
		if (!VA || VA == Veh) continue;
		const FVector ToOther = VA->GetActorLocation() - VehLoc;
		const float Ahead = FVector::DotProduct(ToOther, Fwd);
		if (Ahead < 100.0f || Ahead > 1400.0f) continue;
		const float Lateral = FMath::Abs(FVector::DotProduct(ToOther, Right));
		if (Lateral < 240.0f)
		{
			Veh->SetDriveInputs(0.0f, 0.0f, 1.0f, false);
			return;
		}
	}

	// Heading error (deg) to the aim point; positive = target to the right
	const FVector ToAim = (AimPoint - VehLoc).GetSafeNormal2D();
	const float HeadingErrDeg = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Right, ToAim), FVector::DotProduct(Fwd, ToAim)));
	const float AbsErr = FMath::Abs(HeadingErrDeg);

	const float WeatherMult = Env ? Env->GetTrafficWeatherSpeedMultiplier() : 1.0f;
	float TargetKmh = FMath::Min(Agent.DesiredSpeedKmh * WeatherMult, 32.0f);
	if (DistToNode < 950.0f) TargetKmh = FMath::Min(TargetKmh, 20.0f); // intersections
	if (AbsErr > 25.0f) TargetKmh = FMath::Min(TargetKmh, 12.0f);     // sharp turn -> slow first
	if (AbsErr > 70.0f) TargetKmh = FMath::Min(TargetKmh, 7.0f);

	const float CurKmh = Veh->GetSpeedKmh();
	if (CurKmh < 1.8f)
	{
		Agent.StuckTimerSec += DeltaTime;
		if (Agent.StuckTimerSec > 3.5f)
		{
			Agent.StuckTimerSec = 0.0f;
			PickNextEdgeForAgent(Agent);
			Agent.BestDistToNodeCm = BIG_NUMBER;
			Agent.NoProgressSec = 0.0f;
		}
	}
	else
	{
		Agent.StuckTimerSec = 0.0f;
	}

	float Throttle = (CurKmh < TargetKmh) ? 0.52f : 0.0f;
	float Brake = (CurKmh > TargetKmh + 6.0f) ? 0.5f : 0.0f;

	// Proportional steering: full lock at 35 deg error; less authority at speed for stability.
	const float SteerLimit = (CurKmh > 22.0f) ? 0.55f : 1.0f;
	const float Steer = FMath::Clamp(HeadingErrDeg / 35.0f, -SteerLimit, SteerLimit);

	Veh->SetDriveInputs(Throttle, Steer, Brake, false);
}

void UHGTrafficSubsystem::AdoptTrafficVehicle(AHGVehicleBase* Veh, int32 StartNodeIdx, int32 NextNodeIdx, bool bAsFixedBus)
{
	UHGCityDataSubsystem* City = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!Veh || !City) return;
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	if (!Nodes.IsValidIndex(StartNodeIdx)) return;

	if (!Nodes.IsValidIndex(NextNodeIdx) && Nodes[StartNodeIdx].OutgoingEdgeIndices.Num() > 0)
	{
		const int32 EdgeIdx = Nodes[StartNodeIdx].OutgoingEdgeIndices[0];
		NextNodeIdx = City->GetRoadEdges()[EdgeIdx].ToNodeIdx;
	}
	if (!Nodes.IsValidIndex(NextNodeIdx)) return;

	Veh->bIsTrafficAI = true;
	Veh->bIsFixedRouteBus = bAsFixedBus;
	FHGTrafficAgent Agent;
	Agent.Vehicle = Veh;
	Agent.CurrentNodeIdx = StartNodeIdx;
	Agent.NextNodeIdx = NextNodeIdx;
	Agent.bIsFixedRouteBus = bAsFixedBus;
	Agent.DesiredSpeedKmh = 38.0f;
	Agents.Add(Agent);
}

void UHGTrafficSubsystem::PickNextEdgeForAgent(FHGTrafficAgent& Agent)
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!City) return;
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	const TArray<FHGRoadEdge>& Edges = City->GetRoadEdges();

	const int32 PrevNode = Agent.CurrentNodeIdx;
	Agent.CurrentNodeIdx = Agent.NextNodeIdx;
	if (!Nodes.IsValidIndex(Agent.CurrentNodeIdx) || Nodes[Agent.CurrentNodeIdx].OutgoingEdgeIndices.Num() == 0)
	{
		return;
	}

	// Fixed-route Buses use A* to route between the 7 major Hazaribagh stops
	if (Agent.bIsFixedRouteBus && FixedBusRouteNodes.Num() >= 2)
	{
		const int32 GoalStopNode = FixedBusRouteNodes[Agent.BusStopCursor % FixedBusRouteNodes.Num()];
		if (Agent.CurrentNodeIdx == GoalStopNode)
		{
			Agent.BusStopCursor = (Agent.BusStopCursor + 1) % FixedBusRouteNodes.Num();
			Agent.StopTimerSec = 3.0f;
		}
		TArray<int32> Path;
		if (City->FindRoadPathAStar(Agent.CurrentNodeIdx, FixedBusRouteNodes[Agent.BusStopCursor % FixedBusRouteNodes.Num()], Path) && Path.Num() > 1)
		{
			Agent.NextNodeIdx = Path[1];
			Agent.DesiredSpeedKmh = 38.0f;
			return;
		}
	}

	// Prefer continuing forward rather than immediate U-turn.
	// v1.1: also reject turns sharper than ~110 deg when a gentler option exists (hairpins made cars
	// overshoot and circle back).
	const TArray<int32>& Out = Nodes[Agent.CurrentNodeIdx].OutgoingEdgeIndices;
	const FVector InDir = Nodes.IsValidIndex(PrevNode)
		? (Nodes[Agent.CurrentNodeIdx].Location - Nodes[PrevNode].Location).GetSafeNormal2D()
		: FVector::ZeroVector;
	TArray<int32> Candidates;
	for (int32 EIdx : Out)
	{
		if (Edges[EIdx].ToNodeIdx == PrevNode) continue;
		if (!InDir.IsNearlyZero() && Nodes.IsValidIndex(Edges[EIdx].ToNodeIdx))
		{
			const FVector OutDir = (Nodes[Edges[EIdx].ToNodeIdx].Location - Nodes[Agent.CurrentNodeIdx].Location).GetSafeNormal2D();
			if (FVector::DotProduct(InDir, OutDir) < -0.35f) continue;
		}
		Candidates.Add(EIdx);
	}
	if (Candidates.Num() == 0)
	{
		for (int32 EIdx : Out)
		{
			if (Edges[EIdx].ToNodeIdx != PrevNode) Candidates.Add(EIdx);
		}
	}
	const int32 ChosenEdgeIdx = (Candidates.Num() > 0)
		? Candidates[FMath::Rand() % Candidates.Num()]
		: Out[FMath::Rand() % Out.Num()];

	Agent.NextNodeIdx = Edges[ChosenEdgeIdx].ToNodeIdx;
	Agent.DesiredSpeedKmh = Edges[ChosenEdgeIdx].SpeedKmh;
}
