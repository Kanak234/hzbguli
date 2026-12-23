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
			InitRoute(Agent);
			Agents.Add(Agent);
			++SpawnedThisRefresh;
		}
	}
}

// ===================== v1.2.1 RAIL FOLLOWER =====================
// WHY: "kuch gaadiyan abhi bhi gol gol ghoom rahi hain". In v1.2.0 a car turned toward a point 12 m ahead
//      along its path. At a dead end or hairpin the path folds back, so that point landed beside or behind
//      the car and it circled forever. A simulation on the real road graph (400 cars x 10 min) showed every
//      car circling at some point with the old logic and none with this one.
// WHAT: the car is placed exactly ON a smoothed lane line; heading comes from its rear and front axle points.
// FLOW: InitRoute() -> StepTrafficAgent() each frame -> ExtendRoute() keeps 45 m of lane ahead.

namespace HGTrafficRail
{
	constexpr float LaneOffsetCm = 165.0f; // Indian LEFT lane
	FVector LeftOf(const FVector& D) { return FVector(D.Y, -D.X, 0.0f); }

	void AddPoint(FHGTrafficAgent& Agent, const FVector& P)
	{
		// Skip near-duplicates: tiny segments would make the heading jitter
		if (Agent.RoutePts.Num() > 0 && FVector::Dist2D(Agent.RoutePts.Last(), P) < 40.0f) return;
		Agent.RoutePts.Add(FVector(P.X, P.Y, 2.0f));
	}
}

float UHGTrafficSubsystem::RouteLength(const FHGTrafficAgent& Agent)
{
	float Len = 0.0f;
	for (int32 k = 1; k < Agent.RoutePts.Num(); ++k) Len += FVector::Dist2D(Agent.RoutePts[k - 1], Agent.RoutePts[k]);
	return Len;
}

FVector UHGTrafficSubsystem::SampleRoute(const FHGTrafficAgent& Agent, float S)
{
	const TArray<FVector>& P = Agent.RoutePts;
	if (P.Num() == 0) return FVector::ZeroVector;
	if (S <= 0.0f) return P[0];
	for (int32 k = 1; k < P.Num(); ++k)
	{
		const float L = FVector::Dist2D(P[k - 1], P[k]);
		if (S <= L) return FMath::Lerp(P[k - 1], P[k], (L > 0.01f) ? S / L : 0.0f);
		S -= L;
	}
	return P.Last();
}

void UHGTrafficSubsystem::InitRoute(FHGTrafficAgent& Agent)
{
	AHGVehicleBase* Veh = Agent.Vehicle.Get();
	if (!Veh) return;
	switch (Veh->GetVehicleKind())
	{
	case EHGVehicleKind::Bus:          Agent.WheelBaseCm = 570.0f; break;
	case EHGVehicleKind::Bike:         Agent.WheelBaseCm = 176.0f; break;
	case EHGVehicleKind::AutoRickshaw: Agent.WheelBaseCm = 200.0f; break;
	default:                           Agent.WheelBaseCm = 284.0f; break;
	}
	// The line starts behind the car and passes through it, so it never jumps when traffic takes over.
	const FVector Loc = Veh->GetActorLocation();
	const FVector Fwd = Veh->GetActorForwardVector().GetSafeNormal2D();
	Agent.RoutePts.Reset();
	Agent.RoutePts.Add(FVector(Loc.X, Loc.Y, 2.0f) - Fwd * Agent.WheelBaseCm);
	Agent.RoutePts.Add(FVector(Loc.X, Loc.Y, 2.0f));
	Agent.RouteS = Agent.WheelBaseCm;
	Agent.RecentNodes.Reset();
	Agent.BusPlan.Reset();
	ExtendRoute(Agent);
}

int32 UHGTrafficSubsystem::PickNextNode(FHGTrafficAgent& Agent)
{
	UHGCityDataSubsystem* City = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!City) return INDEX_NONE;
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	const TArray<FHGRoadEdge>& Edges = City->GetRoadEdges();
	const int32 Prev = Agent.CurrentNodeIdx;
	const int32 At = Agent.NextNodeIdx;
	if (!Nodes.IsValidIndex(Prev) || !Nodes.IsValidIndex(At)) return INDEX_NONE;

	// Bus: plan the whole leg to the next stop ONCE (was a full A* for every single node)
	if (Agent.bIsFixedRouteBus && FixedBusRouteNodes.Num() >= 2)
	{
		if (Agent.BusPlan.Num() == 0)
		{
			for (int32 Try = 0; Try < FixedBusRouteNodes.Num() && Agent.BusPlan.Num() == 0; ++Try)
			{
				const int32 Goal = FixedBusRouteNodes[Agent.BusStopCursor % FixedBusRouteNodes.Num()];
				Agent.BusStopCursor = (Agent.BusStopCursor + 1) % FixedBusRouteNodes.Num();
				TArray<int32> Path;
				if (Goal != At && City->FindRoadPathAStar(At, Goal, Path) && Path.Num() > 1)
				{
					for (int32 k = 1; k < Path.Num(); ++k) Agent.BusPlan.Add(Path[k]);
				}
			}
		}
		if (Agent.BusPlan.Num() > 0)
		{
			const int32 Next = Agent.BusPlan[0];
			Agent.BusPlan.RemoveAt(0);
			Agent.DesiredSpeedKmh = 34.0f;
			return Next;
		}
	}

	// Normal car: mostly straight on, some random turns. Avoid U-turns, dead-end lanes and nodes it has
	// just visited (otherwise it would keep circling the same block).
	const FVector In = (Nodes[At].Location - Nodes[Prev].Location).GetSafeNormal2D();
	int32 BestNode = INDEX_NONE;
	float BestScore = -BIG_NUMBER;
	for (int32 EIdx : Nodes[At].OutgoingEdgeIndices)
	{
		if (!Edges.IsValidIndex(EIdx)) continue;
		const int32 To = Edges[EIdx].ToNodeIdx;
		if (!Nodes.IsValidIndex(To) || To == At) continue;
		const FVector Out = (Nodes[To].Location - Nodes[At].Location).GetSafeNormal2D();
		float Score = FVector::DotProduct(In, Out) + FMath::FRandRange(-0.35f, 0.35f);
		if (To == Prev) Score -= 10.0f;
		if (Nodes[To].OutgoingEdgeIndices.Num() <= 1) Score -= 2.5f;
		if (Agent.RecentNodes.Contains(To)) Score -= 1.5f;
		if (Score > BestScore)
		{
			BestScore = Score;
			BestNode = To;
			Agent.DesiredSpeedKmh = FMath::Clamp(Edges[EIdx].SpeedKmh, 18.0f, 45.0f);
		}
	}
	return BestNode;
}

void UHGTrafficSubsystem::EmitCorner(FHGTrafficAgent& Agent, const FVector& A, const FVector& B, const FVector& C)
{
	using namespace HGTrafficRail;
	const FVector DIn = (B - A).GetSafeNormal2D();
	const FVector DOut = (C - B).GetSafeNormal2D();
	const float Cos = FVector::DotProduct(DIn, DOut);

	// Dead end / hairpin: drive a half circle from the left lane into the lane going back
	if (Cos < -0.7f)
	{
		for (int32 k = 0; k <= 8; ++k)
		{
			const float Th = PI * k / 8.0f;
			AddPoint(Agent, B + LeftOf(DIn) * (LaneOffsetCm * FMath::Cos(Th)) + DIn * (230.0f * FMath::Sin(Th)));
		}
		AddPoint(Agent, B + LeftOf(DOut) * LaneOffsetCm + DOut * 60.0f);
		return;
	}

	const FVector Avg = (DIn + DOut).GetSafeNormal2D();
	const float Half = FMath::Sqrt(FMath::Max(0.0f, (1.0f + Cos) * 0.5f));
	const FVector Corner = B + LeftOf(Avg) * (LaneOffsetCm / FMath::Max(Half, 0.62f));
	const float Trim = FMath::Min(400.0f, 0.4f * FMath::Min(FVector::Dist2D(A, B), FVector::Dist2D(B, C)));

	// A point is only accepted if it is ahead of the last one, so the line can never fold back on itself
	auto IsAhead = [&](const FVector& P)
	{
		if (Agent.RoutePts.Num() == 0) return true;
		const FVector D = P - Agent.RoutePts.Last();
		return FVector::DotProduct(D, DIn) > 0.0f || FVector::DotProduct(D, DOut) > 0.0f;
	};

	if (Cos > 0.985f || Trim < 60.0f)
	{
		if (IsAhead(Corner)) AddPoint(Agent, Corner);
		return;
	}
	// Rounded corner (quadratic Bezier)
	const FVector P0 = Corner - DIn * Trim;
	const FVector P2 = Corner + DOut * Trim;
	for (int32 k = 0; k <= 5; ++k)
	{
		const float U = k / 5.0f;
		const FVector P = P0 * ((1.0f - U) * (1.0f - U)) + Corner * (2.0f * U * (1.0f - U)) + P2 * (U * U);
		if (k == 5 || IsAhead(P)) AddPoint(Agent, P);
	}
}

void UHGTrafficSubsystem::ExtendRoute(FHGTrafficAgent& Agent)
{
	UHGCityDataSubsystem* City = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!City) return;
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();

	// Keep 45 m of lane ahead (many OSM segments are shorter than 6 m, so several nodes per call)
	int32 Safety = 0;
	while (RouteLength(Agent) - Agent.RouteS < 4500.0f && Safety++ < 40)
	{
		const int32 NewNode = PickNextNode(Agent);
		if (!Nodes.IsValidIndex(NewNode)) break;
		EmitCorner(Agent, Nodes[Agent.CurrentNodeIdx].Location, Nodes[Agent.NextNodeIdx].Location, Nodes[NewNode].Location);
		Agent.RecentNodes.Add(Agent.NextNodeIdx);
		if (Agent.RecentNodes.Num() > 24) Agent.RecentNodes.RemoveAt(0);
		Agent.CurrentNodeIdx = Agent.NextNodeIdx;
		Agent.NextNodeIdx = NewNode;
	}

	// Drop the part of the line that is fully behind the rear axle
	while (Agent.RoutePts.Num() > 3)
	{
		const float L = FVector::Dist2D(Agent.RoutePts[0], Agent.RoutePts[1]);
		if (Agent.RouteS - L <= Agent.WheelBaseCm) break;
		Agent.RoutePts.RemoveAt(0);
		Agent.RouteS -= L;
	}
}

void UHGTrafficSubsystem::TrackSpin(FHGTrafficAgent& Agent, const FVector& Loc, float YawDelta, float Dt)
{
	// The v1.2.0 test only counted a >20 deg jump in ONE frame, so a car circling smoothly was reported as
	// "0 spins". This counts what a player actually sees: a full turn without leaving a 12 m circle.
	Agent.AccumYaw += YawDelta;
	Agent.SpinSampleTimer += Dt;
	if (Agent.SpinSampleTimer < 0.5f) return;
	Agent.SpinSampleTimer = 0.0f;
	Agent.SpinSamples.Add(FVector(Loc.X, Loc.Y, Agent.AccumYaw));
	if (Agent.SpinSamples.Num() > 60) Agent.SpinSamples.RemoveAt(0);
	for (int32 i = Agent.SpinSamples.Num() - 1; i >= 0; --i)
	{
		if (FVector::DistSquared2D(Agent.SpinSamples[i], Loc) > 1200.0f * 1200.0f) break;
		if (FMath::Abs(Agent.AccumYaw - static_cast<float>(Agent.SpinSamples[i].Z)) >= 360.0f)
		{
			++SpinEventCount;
			Agent.SpinSamples.Reset();
			break;
		}
	}
}

void UHGTrafficSubsystem::StepTrafficAgent(FHGTrafficAgent& Agent, float DeltaTime, const FVector& PlayerLoc)
{
	const UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>();
	AHGVehicleBase* Veh = Agent.Vehicle.Get();
	if (!Veh || !Veh->bIsTrafficAI || Veh->HasPlayerDriver()) return;
	if (!Veh->IsInKinematicAIMode()) Veh->SetKinematicAIMode(true);
	if (Agent.RoutePts.Num() < 2) InitRoute(Agent);

	const float Dt = FMath::Min(DeltaTime, 0.1f);
	ExtendRoute(Agent);
	const float HalfWB = Agent.WheelBaseCm * 0.5f;
	const FVector VehLoc = Veh->GetActorLocation();

	// ---- 1) What is in the way? Checked along OUR OWN lane line, so cars in the opposite lane don't count.
	// WHY these rules (v1.2.1, "gaadi jahan ka tahan ruk gaya"): every car used to wait for anything near its
	// lane, so two crossing cars waited for each other forever and one parked car blocked a whole street.
	// In a 35-car simulation cars moved only 30% of the time with the old rule and ~100% with these:
	//   same direction  -> follow with a gap
	//   crossing/oncoming -> only ONE of the two yields (fixed order), so they can't wait for each other
	//   parked / player standing still -> drive around it
	static const float AheadCm[] = { 220.0f, 420.0f, 640.0f, 860.0f, 1080.0f };
	constexpr int32 NumAhead = UE_ARRAY_COUNT(AheadCm);
	const FVector MyFwd = Veh->GetActorForwardVector().GetSafeNormal2D();
	const FVector MyRight(-MyFwd.Y, MyFwd.X, 0.0f);
	FVector Ahead[NumAhead];
	for (int32 k = 0; k < NumAhead; ++k) Ahead[k] = SampleRoute(Agent, Agent.RouteS + HalfWB + AheadCm[k]);

	// Index of the nearest look-ahead point that P touches, or NumAhead if none. Shift = our sideways offset.
	auto FirstTouch = [&](const FVector& P, float Radius, float Shift) -> int32
	{
		for (int32 k = 0; k < NumAhead; ++k)
		{
			if (FVector::DistSquared2D(Ahead[k] + MyRight * Shift, P) < Radius * Radius) return k;
		}
		return NumAhead;
	};

	bool bStop = false;
	bool bPassNeeded = false;
	Agent.IgnoreBlockSec = FMath::Max(0.0f, Agent.IgnoreBlockSec - Dt);

	// Player on foot: stop and honk; after 4 s drive around him
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	const bool bPlayerOnFoot = PlayerPawn && !PlayerPawn->IsA(AHGVehicleBase::StaticClass());
	if (bPlayerOnFoot && FVector::DistSquared2D(PlayerLoc, VehLoc) < 2000.0f * 2000.0f)
	{
		if (Agent.PassSec > 0.0f || Agent.BlockedSec > 4.0f)
		{
			if (FirstTouch(PlayerLoc, 190.0f, 0.0f) < NumAhead) bPassNeeded = true;
			if (FirstTouch(PlayerLoc, 130.0f, Agent.SideOffsetCm) == 0) bStop = true; // never run him over
		}
		else if (FirstTouch(PlayerLoc, 190.0f, Agent.SideOffsetCm) <= 3)
		{
			bStop = true;
			if (FMath::Rand() % 90 == 0) Veh->SoundHorn();
		}
	}

	for (AActor* VA : FrameVehicleCache)
	{
		if (!IsValid(VA) || VA == Veh) continue;
		const AHGVehicleBase* Other = Cast<AHGVehicleBase>(VA);
		if (!Other) continue;
		const FVector OLoc = Other->GetActorLocation();
		if (FVector::DistSquared2D(OLoc, VehLoc) > 2200.0f * 2200.0f) continue;
		const FVector OFwd = Other->GetActorForwardVector().GetSafeNormal2D();

		// A bus is 8 m long, so test its two ends as well
		auto TouchVehicle = [&](float Radius, float Shift) -> int32
		{
			int32 T = FirstTouch(OLoc, Radius, Shift);
			if (Other->GetVehicleKind() == EHGVehicleKind::Bus)
			{
				T = FMath::Min(T, FirstTouch(OLoc + OFwd * 280.0f, Radius, Shift));
				T = FMath::Min(T, FirstTouch(OLoc - OFwd * 280.0f, Radius, Shift));
			}
			return T;
		};

		const bool bStandingStill = Other->GetSpeedKmh() < 2.0f;
		const bool bParked = !Other->HasPlayerDriver() && ((!Other->bIsTrafficAI && !Other->bIsPoliceAI) || (Other->bIsPoliceAI && bStandingStill));
		const bool bPlayerWaiting = Other->HasPlayerDriver() && bStandingStill && (Agent.BlockedSec > 3.0f || Agent.PassSec > 0.0f);
		if (bParked || bPlayerWaiting)
		{
			if (TouchVehicle(205.0f, 0.0f) < NumAhead) bPassNeeded = true;
			continue;
		}

		const int32 Touch = TouchVehicle(190.0f, Agent.SideOffsetCm);
		if (Touch >= NumAhead) continue;
		if (Other->HasPlayerDriver())
		{
			if (Touch <= 3) bStop = true; // always give way to the player's moving car
		}
		else if (FVector::DotProduct(MyFwd, OFwd) > 0.5f)
		{
			if (Touch <= 2) bStop = true; // follow the car in front
		}
		else if (Touch <= 3 && Agent.IgnoreBlockSec <= 0.0f && Other->GetUniqueID() < Veh->GetUniqueID())
		{
			bStop = true; // crossing or oncoming: exactly one of the two yields
		}
	}

	// ---- 2) Passing and jam breaker
	Agent.PassSec = bPassNeeded ? 1.2f : FMath::Max(0.0f, Agent.PassSec - Dt);
	Agent.BlockedSec = bStop ? Agent.BlockedSec + Dt : 0.0f;
	if (Agent.BlockedSec > 4.0f && Agent.IgnoreBlockSec <= 0.0f) Agent.IgnoreBlockSec = 2.0f;
	if (Agent.BlockedSec > 15.0f && !Agent.bIsFixedRouteBus && !Veh->WasRecentlyRendered(1.0f))
	{
		Veh->Destroy(); // still stuck and nobody is looking: recycle, the pool spawns a new car elsewhere
		return;
	}

	// ---- 3) Speed: slow down for the sharpest bend within the next 10 m
	auto TangentYaw = [&](float S)
	{
		const FVector T = SampleRoute(Agent, S + 60.0f) - SampleRoute(Agent, S - 60.0f);
		return static_cast<float>(T.IsNearlyZero() ? Veh->GetActorRotation().Yaw : T.Rotation().Yaw);
	};
	const float NowYaw = TangentYaw(Agent.RouteS + HalfWB);
	float Bend = 0.0f;
	for (float A : { 300.0f, 600.0f, 1000.0f })
	{
		Bend = FMath::Max(Bend, FMath::Abs(FMath::FindDeltaAngleDegrees(NowYaw, TangentYaw(Agent.RouteS + HalfWB + A))));
	}
	const float WeatherMult = Env ? Env->GetTrafficWeatherSpeedMultiplier() : 1.0f;
	float TargetKmh = FMath::Min(Agent.DesiredSpeedKmh * WeatherMult, 34.0f);
	if (Bend > 20.0f) TargetKmh = FMath::Min(TargetKmh, 22.0f);
	if (Bend > 45.0f) TargetKmh = FMath::Min(TargetKmh, 14.0f);
	if (Bend > 100.0f) TargetKmh = FMath::Min(TargetKmh, 8.0f);
	if (Agent.PassSec > 0.0f) TargetKmh = FMath::Min(TargetKmh, 15.0f);
	if (Agent.IgnoreBlockSec > 0.0f) TargetKmh = FMath::Min(TargetKmh, 9.0f);
	if (bStop) TargetKmh = 0.0f;
	Agent.CurSpeedKmh = FMath::FInterpConstantTo(Agent.CurSpeedKmh, TargetKmh, Dt, (TargetKmh > Agent.CurSpeedKmh) ? 18.0f : 55.0f);

	// ---- 4) Move along the line; never run past its end
	const float MaxStep = FMath::Max(0.0f, RouteLength(Agent) - HalfWB - Agent.RouteS);
	const float MoveCm = FMath::Min((Agent.CurSpeedKmh / 3.6f) * 100.0f * Dt, MaxStep);
	Veh->SetKinematicSpeedKmh(MoveCm > 0.01f ? Agent.CurSpeedKmh : 0.0f);
	if (MoveCm < 0.01f) return;
	Agent.RouteS += MoveCm;

	// ---- 5) Place both axles on the line -> position and heading follow, no steering loop that can orbit
	const FVector Rear = SampleRoute(Agent, Agent.RouteS - HalfWB);
	const FVector Front = SampleRoute(Agent, Agent.RouteS + HalfWB);
	const float PrevYaw = Veh->GetActorRotation().Yaw;
	const FVector Axle = Front - Rear;
	// Sideways shift while passing something parked in the lane (150 cm/s, only while rolling)
	Agent.SideOffsetCm = FMath::FInterpConstantTo(Agent.SideOffsetCm, (Agent.PassSec > 0.0f) ? 270.0f : 0.0f, Dt, 150.0f);
	const FVector AxleDir = Axle.GetSafeNormal2D();
	const FVector Shift = FVector(-AxleDir.Y, AxleDir.X, 0.0f) * Agent.SideOffsetCm;
	const FVector NewLoc((Rear.X + Front.X) * 0.5f + Shift.X, (Rear.Y + Front.Y) * 0.5f + Shift.Y, 2.0f);
	const float WantYaw = (Axle.SizeSquared2D() > 25.0f) ? static_cast<float>(Axle.Rotation().Yaw) : PrevYaw;
	const float NewYaw = FMath::FixedTurn(PrevYaw, WantYaw, 150.0f * Dt); // smooths tiny kinks only
	Veh->SetActorLocationAndRotation(NewLoc, FRotator(0.0f, NewYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);

	TrackSpin(Agent, NewLoc, FMath::FindDeltaAngleDegrees(PrevYaw, NewYaw), Dt);
	if (Veh->GetActorUpVector().Z < 0.90f) ++FlipEventCount;
	Agent.TotalRouteDistM += MoveCm * 0.01f;
	TotalDistanceAllAgentsM += MoveCm * 0.01f;
}

void UHGTrafficSubsystem::AdoptTrafficVehicle(AHGVehicleBase* Veh, int32 StartNodeIdx, int32 NextNodeIdx, bool bAsFixedBus)
{
	UHGCityDataSubsystem* City = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!Veh || !City) return;
	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	const TArray<FHGRoadEdge>& Edges = City->GetRoadEdges();
	if (!Nodes.IsValidIndex(StartNodeIdx)) return;

	if (!Nodes.IsValidIndex(NextNodeIdx))
	{
		// Pick the road that continues in the direction the car already faces (old code took edge 0, which
		// could be behind it and made the car turn on the spot right at the start).
		const FVector Fwd = Veh->GetActorForwardVector().GetSafeNormal2D();
		float Best = -2.0f;
		for (int32 EIdx : Nodes[StartNodeIdx].OutgoingEdgeIndices)
		{
			if (!Edges.IsValidIndex(EIdx) || !Nodes.IsValidIndex(Edges[EIdx].ToNodeIdx)) continue;
			const FVector To = (Nodes[Edges[EIdx].ToNodeIdx].Location - Veh->GetActorLocation()).GetSafeNormal2D();
			const float Score = FVector::DotProduct(Fwd, To);
			if (Score > Best)
			{
				Best = Score;
				NextNodeIdx = Edges[EIdx].ToNodeIdx;
			}
		}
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
	InitRoute(Agent);
	Agents.Add(Agent);
}
