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
	StepAllAgents(DeltaTime, PlayerLoc);
}

void UHGTrafficSubsystem::StepAllAgents(float DeltaTime, const FVector& PlayerLoc)
{
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AHGVehicleBase::StaticClass(), Found);
		FrameVehicleCache.Reset(Found.Num());
		for (AActor* A : Found) FrameVehicleCache.Add(A);
	}

	for (int32 i = Agents.Num() - 1; i >= 0; --i)
	{
		if (!Agents[i].Vehicle.IsValid() || Agents[i].Vehicle->HasPlayerDriver() || !Agents[i].Vehicle->bIsTrafficAI)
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

		EHGVehicleKind Kind = EHGVehicleKind::AutoRickshaw;
		if (bSpawnBus)
		{
			Kind = EHGVehicleKind::Bus;
		}
		else
		{
			const int32 R = FMath::Rand() % 10;
			if (R < 4) Kind = EHGVehicleKind::AutoRickshaw;
			else if (R < 7) Kind = EHGVehicleKind::Bike;
			else Kind = EHGVehicleKind::SUV;
		}

		if (AHGVehicleBase* Veh = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(Facing, SpawnLoc), Kind, Params.SpawnCollisionHandlingOverride))
		{
			Veh->bIsFixedRouteBus = bSpawnBus;
			Veh->bIsTrafficAI = true;
			Veh->bIsPassengerAuto = (Kind == EHGVehicleKind::AutoRickshaw);
			// Step 2: Normal traffic cars use smooth kinematic lane following (no physics steering).
			Veh->SetKinematicAIMode(true);
			Veh->SetActorLocationAndRotation(SpawnLoc, Facing, false, nullptr, ETeleportType::TeleportPhysics);

			FHGTrafficAgent Agent;
			Agent.Vehicle = Veh;
			Agent.CurrentNodeIdx = StartNode;
			Agent.NextNodeIdx = NextNode;
			Agent.bIsFixedRouteBus = bSpawnBus;
			Agent.DesiredSpeedKmh = City->GetRoadEdges()[FirstEdgeIdx].SpeedKmh;
			Agent.CurSpeedKmh = FMath::Min(Agent.DesiredSpeedKmh * 0.6f, 22.0f);
			Agent.LookAheadNodes.Add(StartNode);
			Agent.LookAheadNodes.Add(NextNode);
			EnsureLookAheadPath(Agent);
			Agents.Add(Agent);
			++SpawnedThisRefresh;
		}
	}
}

void UHGTrafficSubsystem::EnsureLookAheadPath(FHGTrafficAgent& Agent)
{
	UHGCityDataSubsystem* City = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!City) return;
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	const TArray<FHGRoadEdge>& Edges = City->GetRoadEdges();

	if (Agent.LookAheadNodes.Num() == 0 && Nodes.IsValidIndex(Agent.NextNodeIdx))
	{
		if (Nodes.IsValidIndex(Agent.CurrentNodeIdx)) Agent.LookAheadNodes.Add(Agent.CurrentNodeIdx);
		Agent.LookAheadNodes.Add(Agent.NextNodeIdx);
	}

	// Keep extending the multi-segment node queue until we have >= 40m of road ahead
	// (critical because ~20% of Hazaribagh OSM road segments are shorter than 6m).
	auto CalcPathLenCm = [&]() -> float
	{
		float Len = 0.0f;
		for (int32 k = 1; k < Agent.LookAheadNodes.Num(); ++k)
		{
			if (Nodes.IsValidIndex(Agent.LookAheadNodes[k - 1]) && Nodes.IsValidIndex(Agent.LookAheadNodes[k]))
			{
				Len += FVector::Dist2D(Nodes[Agent.LookAheadNodes[k - 1]].Location, Nodes[Agent.LookAheadNodes[k]].Location);
			}
		}
		return Len;
	};

	int32 Safety = 0;
	while (CalcPathLenCm() < 4000.0f && Agent.LookAheadNodes.Num() > 0 && Safety++ < 16)
	{
		const int32 LastIdx = Agent.LookAheadNodes.Last();
		const int32 PrevIdx = (Agent.LookAheadNodes.Num() >= 2) ? Agent.LookAheadNodes[Agent.LookAheadNodes.Num() - 2] : INDEX_NONE;
		if (!Nodes.IsValidIndex(LastIdx) || Nodes[LastIdx].OutgoingEdgeIndices.Num() == 0) break;

		int32 ChosenNode = INDEX_NONE;
		if (Agent.bIsFixedRouteBus && FixedBusRouteNodes.Num() >= 2)
		{
			const int32 GoalStopNode = FixedBusRouteNodes[Agent.BusStopCursor % FixedBusRouteNodes.Num()];
			if (LastIdx == GoalStopNode)
			{
				Agent.BusStopCursor = (Agent.BusStopCursor + 1) % FixedBusRouteNodes.Num();
			}
			TArray<int32> Path;
			if (City->FindRoadPathAStar(LastIdx, FixedBusRouteNodes[Agent.BusStopCursor % FixedBusRouteNodes.Num()], Path) && Path.Num() > 1)
			{
				ChosenNode = Path[1];
			}
		}

		if (ChosenNode == INDEX_NONE)
		{
			const TArray<int32>& Out = Nodes[LastIdx].OutgoingEdgeIndices;
			const FVector InDir = Nodes.IsValidIndex(PrevIdx)
				? (Nodes[LastIdx].Location - Nodes[PrevIdx].Location).GetSafeNormal2D()
				: FVector::ZeroVector;
			int32 BestEdge = Out[0];
			float BestScore = -2.0f;
			for (int32 EIdx : Out)
			{
				const int32 To = Edges[EIdx].ToNodeIdx;
				if (!Nodes.IsValidIndex(To) || To == PrevIdx) continue;
				const FVector OutDir = (Nodes[To].Location - Nodes[LastIdx].Location).GetSafeNormal2D();
				// Prefer continuing smoothly forward (avoiding hairpin turns/loops).
				const float Alignment = InDir.IsNearlyZero() ? 0.5f : FVector::DotProduct(InDir, OutDir);
				const float Score = Alignment + FMath::FRandRange(-0.18f, 0.18f);
				if (Score > BestScore)
				{
					BestScore = Score;
					BestEdge = EIdx;
				}
			}
			ChosenNode = Edges[BestEdge].ToNodeIdx;
			Agent.DesiredSpeedKmh = FMath::Clamp(Edges[BestEdge].SpeedKmh, 18.0f, 45.0f);
		}

		if (!Nodes.IsValidIndex(ChosenNode) || ChosenNode == LastIdx) break;
		Agent.LookAheadNodes.Add(ChosenNode);
	}

	// Build smooth left-hand lane waypoints (Indian traffic: LEFT = (Dir.Y, -Dir.X) * 165 cm).
	Agent.PathPoints.Reset(Agent.LookAheadNodes.Num());
	for (int32 k = 0; k < Agent.LookAheadNodes.Num(); ++k)
	{
		const int32 NIdx = Agent.LookAheadNodes[k];
		if (!Nodes.IsValidIndex(NIdx)) continue;
		FVector Dir = FVector::ForwardVector;
		if (k + 1 < Agent.LookAheadNodes.Num() && Nodes.IsValidIndex(Agent.LookAheadNodes[k + 1]))
		{
			Dir = (Nodes[Agent.LookAheadNodes[k + 1]].Location - Nodes[NIdx].Location).GetSafeNormal2D();
		}
		else if (k > 0 && Nodes.IsValidIndex(Agent.LookAheadNodes[k - 1]))
		{
			Dir = (Nodes[NIdx].Location - Nodes[Agent.LookAheadNodes[k - 1]].Location).GetSafeNormal2D();
		}
		if (k > 0 && k + 1 < Agent.LookAheadNodes.Num() && Nodes.IsValidIndex(Agent.LookAheadNodes[k - 1]))
		{
			const FVector PrevDir = (Nodes[NIdx].Location - Nodes[Agent.LookAheadNodes[k - 1]].Location).GetSafeNormal2D();
			const FVector Avg = (PrevDir + Dir).GetSafeNormal2D();
			if (!Avg.IsNearlyZero()) Dir = Avg;
		}
		const FVector LeftLane(Dir.Y, -Dir.X, 0.0f);
		Agent.PathPoints.Add(FVector(Nodes[NIdx].Location.X + LeftLane.X * 165.0f, Nodes[NIdx].Location.Y + LeftLane.Y * 165.0f, 2.0f));
	}
}

void UHGTrafficSubsystem::StepTrafficAgent(FHGTrafficAgent& Agent, float DeltaTime, const FVector& PlayerLoc)
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	const UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>();
	AHGVehicleBase* Veh = Agent.Vehicle.Get();
	if (!City || !Veh || !Veh->bIsTrafficAI || Veh->HasPlayerDriver()) return;

	if (!Veh->IsInKinematicAIMode())
	{
		Veh->SetKinematicAIMode(true);
	}

	const float Dt = FMath::Min(DeltaTime, 0.1f);
	if (Agent.StopTimerSec > 0.0f)
	{
		Agent.StopTimerSec -= Dt;
		Agent.CurSpeedKmh = FMath::FInterpConstantTo(Agent.CurSpeedKmh, 0.0f, Dt, 42.0f);
		Veh->SetKinematicSpeedKmh(Agent.CurSpeedKmh);
		return;
	}

	EnsureLookAheadPath(Agent);
	if (Agent.PathPoints.Num() < 2)
	{
		PickNextEdgeForAgent(Agent);
		return;
	}

	const FVector VehLoc = Veh->GetActorLocation();
	const FVector Fwd = Veh->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = Veh->GetActorRightVector().GetSafeNormal2D();

	// Pop already-passed short waypoints so cars never orbit tiny <6m OSM segments.
	while (Agent.PathPoints.Num() >= 3 && Agent.LookAheadNodes.Num() >= 3)
	{
		const FVector ToNext = Agent.PathPoints[1] - VehLoc;
		const FVector SegDir = (Agent.PathPoints[1] - Agent.PathPoints[0]).GetSafeNormal2D();
		if (ToNext.Size2D() < 350.0f || FVector::DotProduct(ToNext, SegDir) <= 0.0f)
		{
			Agent.LookAheadNodes.RemoveAt(0);
			Agent.PathPoints.RemoveAt(0);
			Agent.CurrentNodeIdx = Agent.LookAheadNodes[0];
			Agent.NextNodeIdx = Agent.LookAheadNodes[1];
			EnsureLookAheadPath(Agent);
		}
		else
		{
			break;
		}
	}

	// Obstacle check: stop cleanly for player or vehicles in our lane ahead (12 m).
	bool bBlocked = false;
	const FVector ToPlayer = PlayerLoc - VehLoc;
	const float PlayerDist = ToPlayer.Size2D();
	if (PlayerDist < 1100.0f && FVector::DotProduct(Fwd, ToPlayer.GetSafeNormal2D()) > 0.72f)
	{
		bBlocked = true;
		if (PlayerDist < 850.0f && (FMath::Rand() % 60 == 0)) Veh->SoundHorn();
	}
	if (!bBlocked)
	{
		for (AActor* VA : FrameVehicleCache)
		{
			if (!VA || VA == Veh) continue;
			const FVector ToOther = VA->GetActorLocation() - VehLoc;
			const float Ahead = FVector::DotProduct(ToOther, Fwd);
			if (Ahead < 120.0f || Ahead > 1250.0f) continue;
			if (FMath::Abs(FVector::DotProduct(ToOther, Right)) < 220.0f)
			{
				bBlocked = true;
				break;
			}
		}
	}

	// Look-ahead aim point (~12m ahead along the multi-segment polyline -> smooth cornering!).
	FVector AimPoint = Agent.PathPoints.Last();
	float RemCm = 1200.0f;
	FVector Cursor = VehLoc;
	for (int32 k = 1; k < Agent.PathPoints.Num(); ++k)
	{
		const FVector P = Agent.PathPoints[k];
		const float SegLen = FVector::Dist2D(Cursor, P);
		if (SegLen >= RemCm)
		{
			AimPoint = FMath::Lerp(Cursor, P, RemCm / FMath::Max(SegLen, 1.0f));
			break;
		}
		RemCm -= SegLen;
		Cursor = P;
	}

	const FVector ToAim = (AimPoint - VehLoc).GetSafeNormal2D();
	const float DesiredYaw = ToAim.IsNearlyZero() ? Veh->GetActorRotation().Yaw : ToAim.Rotation().Yaw;
	const float PrevYaw = Veh->GetActorRotation().Yaw;
	const float YawErr = FMath::Abs(FMath::FindDeltaAngleDegrees(PrevYaw, DesiredYaw));

	const float WeatherMult = Env ? Env->GetTrafficWeatherSpeedMultiplier() : 1.0f;
	float TargetKmh = FMath::Min(Agent.DesiredSpeedKmh * WeatherMult, 34.0f);
	if (YawErr > 18.0f) TargetKmh = FMath::Min(TargetKmh, 20.0f);
	if (YawErr > 42.0f) TargetKmh = FMath::Min(TargetKmh, 13.0f);
	if (bBlocked) TargetKmh = 0.0f;

	const float AccelRate = (TargetKmh > Agent.CurSpeedKmh) ? 18.0f : 38.0f;
	Agent.CurSpeedKmh = FMath::FInterpConstantTo(Agent.CurSpeedKmh, TargetKmh, Dt, AccelRate);
	Veh->SetKinematicSpeedKmh(Agent.CurSpeedKmh);

	const float MoveDistCm = (Agent.CurSpeedKmh / 3.6f) * 100.0f * Dt;
	if (MoveDistCm < 0.01f)
	{
		return;
	}

	// Smoothly rotate heading toward the multi-segment look-ahead point (capped yaw rate -> zero spins!).
	const float NewYaw = FMath::FixedTurn(PrevYaw, DesiredYaw, 95.0f * Dt);
	const float StepYawDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(PrevYaw, NewYaw));
	if (StepYawDelta > 20.0f) SpinEventCount++;

	const FVector MoveDir = FRotator(0.0f, NewYaw, 0.0f).Vector().GetSafeNormal2D();
	const FVector NextLoc(VehLoc.X + MoveDir.X * MoveDistCm, VehLoc.Y + MoveDir.Y * MoveDistCm, 2.0f);

	// Prevent driving through solid buildings (check static building wall blocks at mid-chassis height).
	FHitResult WallHit;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGTrafficWall), false, Veh);
	if (GetWorld()->LineTraceSingleByChannel(WallHit,
		FVector(VehLoc.X, VehLoc.Y, 95.0f),
		FVector(NextLoc.X + MoveDir.X * 120.0f, NextLoc.Y + MoveDir.Y * 120.0f, 95.0f),
		ECC_WorldStatic, QP))
	{
		// Only count solid static walls (Z > 25cm), never flat ground or curbs.
		if (WallHit.ImpactPoint.Z > 25.0f)
		{
			BuildingBlockCount++;
			Agent.CurSpeedKmh = 0.0f;
			Veh->SetKinematicSpeedKmh(0.0f);
			// Re-pick an open forward direction safely.
			PickNextEdgeForAgent(Agent);
			return;
		}
	}

	Veh->SetActorLocationAndRotation(NextLoc, FRotator(0.0f, NewYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	if (Veh->GetActorUpVector().Z < 0.90f) FlipEventCount++;

	const float DistM = MoveDistCm * 0.01f;
	Agent.TotalRouteDistM += DistM;
	TotalDistanceAllAgentsM += DistM;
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
	Veh->SetKinematicAIMode(true);
	FHGTrafficAgent Agent;
	Agent.Vehicle = Veh;
	Agent.CurrentNodeIdx = StartNodeIdx;
	Agent.NextNodeIdx = NextNodeIdx;
	Agent.bIsFixedRouteBus = bAsFixedBus;
	Agent.DesiredSpeedKmh = 36.0f;
	Agent.CurSpeedKmh = 18.0f;
	Agent.LookAheadNodes.Add(StartNodeIdx);
	Agent.LookAheadNodes.Add(NextNodeIdx);
	EnsureLookAheadPath(Agent);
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
	Agent.LookAheadNodes.Reset();
	Agent.PathPoints.Reset();
	Agent.LookAheadNodes.Add(Agent.CurrentNodeIdx);
	Agent.LookAheadNodes.Add(Agent.NextNodeIdx);
}
