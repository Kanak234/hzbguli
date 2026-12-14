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
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 Attempts = 0;
	while (Agents.Num() < DesiredTraffic && Attempts++ < 36)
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
		const int32 NextNode = City->GetRoadEdges()[FirstEdgeIdx].ToNodeIdx;
		if (!Nodes.IsValidIndex(NextNode)) continue;

		// Interpolate anywhere along the edge segment so vehicles spread naturally down straight roads rather than only intersections
		const float EdgeT = bSpawnBus ? 0.0f : FMath::FRandRange(0.0f, 0.75f);
		const FVector EdgePos = FMath::Lerp(Nodes[StartNode].Location, Nodes[NextNode].Location, EdgeT);
		const FVector SegDir = (Nodes[NextNode].Location - Nodes[StartNode].Location).GetSafeNormal2D();
		const FVector LaneOffset = FVector(-SegDir.Y, SegDir.X, 0.0f) * 140.0f;

		// Line-trace onto flat road surface and verify no building overhead before spawning upright
		FHitResult RoadHit;
		FCollisionQueryParams QP;
		const float RawX = EdgePos.X + LaneOffset.X;
		const float RawY = EdgePos.Y + LaneOffset.Y;
		FVector SpawnLoc(RawX, RawY, 3.0f);
		if (World->LineTraceSingleByChannel(RoadHit, FVector(RawX, RawY, 5000.0f), FVector(RawX, RawY, -300.0f), ECC_WorldStatic, QP))
		{
			if (RoadHit.ImpactPoint.Z > 40.0f) continue; // Inside/on top of a building roof, skip spot
			SpawnLoc.Z = RoadHit.ImpactPoint.Z + 3.0f;
		}
		if (!bSpawnBus && FVector::DistSquared2D(SpawnLoc, PlayerLoc) < 1600.0f * 1600.0f) continue;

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
			Veh->bIsTrafficAI = true;
			Veh->bIsPassengerAuto = (Kind == EHGVehicleKind::AutoRickshaw);

			FHGTrafficAgent Agent;
			Agent.Vehicle = Veh;
			Agent.CurrentNodeIdx = StartNode;
			Agent.NextNodeIdx = NextNode;
			Agent.bIsFixedRouteBus = bSpawnBus;
			Agent.DesiredSpeedKmh = City->GetRoadEdges()[FirstEdgeIdx].SpeedKmh;
			Agents.Add(Agent);
		}
	}
}

void UHGTrafficSubsystem::StepTrafficAgent(FHGTrafficAgent& Agent, float DeltaTime, const FVector& PlayerLoc)
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	const UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>();
	AHGVehicleBase* Veh = Agent.Vehicle.Get();
	if (!City || !Veh || !City->GetRoadNodes().IsValidIndex(Agent.NextNodeIdx)) return;

	if (Agent.StopTimerSec > 0.0f)
	{
		Agent.StopTimerSec -= DeltaTime;
		Veh->SetDriveInputs(0.0f, 0.0f, 0.85f, true);
		return;
	}

	const FVector VehLoc = Veh->GetActorLocation();
	const FVector TargetNodeLoc = City->GetRoadNodes()[Agent.NextNodeIdx].Location;

	// Left-hand Indian traffic lane offset (+160 cm to the left of road centerline)
	const FVector SegDir = (TargetNodeLoc - VehLoc).GetSafeNormal2D();
	const FVector LeftVec(-SegDir.Y, SegDir.X, 0.0f);
	const FVector LaneTarget = TargetNodeLoc + LeftVec * 160.0f;

	const float DistToNode = FVector::Dist2D(VehLoc, LaneTarget);
	if (DistToNode < 550.0f)
	{
		// Pause briefly at intersections or bus stops
		if (City->GetRoadNodes()[Agent.NextNodeIdx].bIsIntersection && (FMath::Rand() % 3 == 0))
		{
			Agent.StopTimerSec = Agent.bIsFixedRouteBus ? 2.5f : 1.4f;
		}
		PickNextEdgeForAgent(Agent);
	}

	// Obstacle / Player reaction check (brake and honk if player blocks forward cone)
	const FVector Fwd = Veh->GetActorForwardVector().GetSafeNormal2D();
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

	const float WeatherMult = Env ? Env->GetTrafficWeatherSpeedMultiplier() : 1.0f;
	const float TargetKmh = Agent.DesiredSpeedKmh * WeatherMult;
	const float CurKmh = Veh->GetSpeedKmh();
	const float Throttle = (CurKmh < TargetKmh) ? 0.62f : 0.1f;

	const FVector ToLane = (LaneTarget - VehLoc).GetSafeNormal2D();
	const float DotRight = FVector::DotProduct(Veh->GetActorRightVector().GetSafeNormal2D(), ToLane);
	const float Steer = FMath::Clamp(DotRight * 2.1f, -1.0f, 1.0f);

	Veh->SetDriveInputs(Throttle, Steer, 0.0f, false);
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

	// Prefer continuing forward rather than immediate U-turn
	const TArray<int32>& Out = Nodes[Agent.CurrentNodeIdx].OutgoingEdgeIndices;
	TArray<int32> Candidates;
	for (int32 EIdx : Out)
	{
		if (Edges[EIdx].ToNodeIdx != PrevNode)
		{
			Candidates.Add(EIdx);
		}
	}
	const int32 ChosenEdgeIdx = (Candidates.Num() > 0)
		? Candidates[FMath::Rand() % Candidates.Num()]
		: Out[FMath::Rand() % Out.Num()];

	Agent.NextNodeIdx = Edges[ChosenEdgeIdx].ToNodeIdx;
	Agent.DesiredSpeedKmh = Edges[ChosenEdgeIdx].SpeedKmh;
}
