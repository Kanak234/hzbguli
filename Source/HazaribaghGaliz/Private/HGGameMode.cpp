// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGGameMode.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGCityLoader.h"
#include "HGHUD.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGTrafficSubsystem.h"
#include "HGVehicleBase.h"
#include "Kismet/GameplayStatics.h"

AHGGameMode::AHGGameMode()
{
	DefaultPawnClass = AHGPlayerCharacter::StaticClass();
	PlayerControllerClass = AHGPlayerController::StaticClass();
	HUDClass = AHGHUD::StaticClass();
}

void AHGGameMode::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World) return;

	// 1. Spawn AHGCityLoader and build the full Hazaribagh OSM city, collision, sun, sky, clouds, and EV100 exposure
	FActorSpawnParameters LoaderParams;
	LoaderParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AHGCityLoader* Loader = World->SpawnActor<AHGCityLoader>(AHGCityLoader::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, LoaderParams))
	{
		Loader->BuildRuntimeCityWorld();
	}

	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!City || !City->IsCityDataLoaded())
	{
		return;
	}

	// Helper: 130cm cylinder/sphere sweep from high above so flat open-sky road asphalt (Z <= 6cm) is selected cleanly clear of curbs & buildings
	auto TraceGroundAt = [&](float X, float Y, float FallbackZ) -> FVector
	{
		FHitResult Hit;
		FCollisionQueryParams QParams;
		if (APawn* P = UGameplayStatics::GetPlayerPawn(World, 0)) QParams.AddIgnoredActor(P);
		const FVector Start(X, Y, 9000.0f);
		const FVector End(X, Y, -500.0f);
		if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(130.0f), QParams))
		{
			UE_LOG(LogHG, Log, TEXT("TraceGroundAt(%.0f, %.0f) HIT %s at Z=%.1f"), X, Y, *GetNameSafe(Hit.GetActor()), Hit.ImpactPoint.Z);
			return Hit.ImpactPoint;
		}
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, QParams))
		{
			return Hit.ImpactPoint;
		}
		UE_LOG(LogHG, Warning, TEXT("TraceGroundAt(%.0f, %.0f) MISSED! Using FallbackZ=%.1f"), X, Y, FallbackZ);
		return FVector(X, Y, FallbackZ);
	};

	// True only if the sweep lands cleanly on flat street/terrain height rather than a building, curb, or pole
	auto IsOpenSkyRoad = [&](float X, float Y, FVector& OutGround) -> bool
	{
		const float ApproxTerrainZ = City->GetTerrainZAt(X, Y);
		OutGround = TraceGroundAt(X, Y, ApproxTerrainZ);
		return OutGround.Z <= ApproxTerrainZ + 6.0f && OutGround.Z >= ApproxTerrainZ - 12.0f;
	};

	// 2. Place player at nearest open-sky OSM road node around Jhanda Chowk (never inside/on top of a building)
	bool bFoundHub = false;
	FVector HubLoc = City->GetLandmarkLocation(TEXT("Jhanda Chowk"), bFoundHub);
	if (!bFoundHub) HubLoc = FVector(-33590.0f, 14398.0f, 0.0f);

	const TArray<FHGRoadNode>& RoadNodes = City->GetRoadNodes();
	TArray<TPair<float, int32>> HubCandidates;
	for (int32 i = 0; i < RoadNodes.Num(); ++i)
	{
		if (RoadNodes[i].OutgoingEdgeIndices.Num() == 0) continue;
		const float D2 = FVector::DistSquared2D(RoadNodes[i].Location, HubLoc);
		if (D2 < 6000.0f * 6000.0f)
		{
			HubCandidates.Emplace(D2, i);
		}
	}
	HubCandidates.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });

	int32 ChosenHubIdx = City->FindNearestRoadNode(HubLoc);
	FVector GroundHub(HubLoc.X, HubLoc.Y, City->GetTerrainZAt(HubLoc.X, HubLoc.Y));
	bool bFoundOpenHub = false;
	for (const TPair<float, int32>& Cand : HubCandidates)
	{
		const FVector& Loc = RoadNodes[Cand.Value].Location;
		FVector TestGround;
		if (IsOpenSkyRoad(Loc.X, Loc.Y, TestGround))
		{
			ChosenHubIdx = Cand.Value;
			GroundHub = TestGround;
			bFoundOpenHub = true;
			break;
		}
	}
	if (!bFoundOpenHub && ChosenHubIdx != INDEX_NONE)
	{
		const FVector& Loc = RoadNodes[ChosenHubIdx].Location;
		GroundHub = TraceGroundAt(Loc.X, Loc.Y, City->GetTerrainZAt(Loc.X, Loc.Y));
	}

	float SpawnYaw = 21.3f;
	if (ChosenHubIdx != INDEX_NONE && RoadNodes[ChosenHubIdx].OutgoingEdgeIndices.Num() > 0)
	{
		// Prefer outgoing road segment heading East (+X) down Road 44 toward Jhanda Chowk Plaza & Canary Hill
		float BestDx = -MAX_FLT;
		for (int32 EdgeIdx : RoadNodes[ChosenHubIdx].OutgoingEdgeIndices)
		{
			const int32 NextN = City->GetRoadEdges()[EdgeIdx].ToNodeIdx;
			if (RoadNodes.IsValidIndex(NextN))
			{
				const FVector Delta = (RoadNodes[NextN].Location - RoadNodes[ChosenHubIdx].Location).GetSafeNormal2D();
				if (Delta.X > BestDx)
				{
					BestDx = Delta.X;
					SpawnYaw = Delta.Rotation().Yaw;
				}
			}
		}
	}

	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		const FRotator SpawnFace(0.0f, SpawnYaw, 0.0f);
		PlayerPawn->SetActorLocationAndRotation(GroundHub + FVector(0.0f, 0.0f, 110.0f), SpawnFace, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* PC = PlayerPawn->GetController())
		{
			PC->SetControlRotation(FRotator(-8.0f, SpawnYaw, 0.0f));
		}
	}

	// 3. Spawn starter vehicles DIRECTLY in view down Road 44 + 6 more on nearby open-sky OSM nodes (>= 9m clear of each other)
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;

	UHGTrafficSubsystem* TrafficSub = World->GetSubsystem<UHGTrafficSubsystem>();
	const FVector RoadFwd = FRotator(0.0f, SpawnYaw, 0.0f).Vector();
	const FVector RoadSide(-RoadFwd.Y, RoadFwd.X, 0.0f);
	TArray<FVector> SpawnedVehPositions;
	auto IsFarFromVehicles = [&](const FVector& Pos, float MinSepCm) -> bool
	{
		const float MinSepSq = MinSepCm * MinSepCm;
		for (const FVector& Ex : SpawnedVehPositions)
		{
			if (FVector::DistSquared2D(Pos, Ex) < MinSepSq) return false;
		}
		return true;
	};

	struct FCloseStarterVeh { float FwdDist; float SideOffset; EHGVehicleKind Kind; bool bTrafficAI; };
	static const FCloseStarterVeh CloseStarter[] = {
		{  850.0f, -155.0f, EHGVehicleKind::AutoRickshaw,  false }, // Parked starter Auto neatly on left lane [Press F]
		{ 2050.0f,  155.0f, EHGVehicleKind::Bike,          false }, // Parked starter Gali 150 Bike neatly on right lane
		{ 3500.0f, -135.0f, EHGVehicleKind::SUV,           true  }, // Actively driven Damodar SUV cruising down lane
		{ 5200.0f,  135.0f, EHGVehicleKind::PoliceCruiser, true  }, // Actively driven Police cruiser ahead
	};
	for (const FCloseStarterVeh& S : CloseStarter)
	{
		const FVector TryPos = GroundHub + RoadFwd * S.FwdDist + RoadSide * S.SideOffset;
		if (!IsFarFromVehicles(TryPos, 950.0f)) continue;
		FVector RoadG;
		if (IsOpenSkyRoad(TryPos.X, TryPos.Y, RoadG))
		{
			const FVector UprightPos(RoadG.X, RoadG.Y, RoadG.Z + 2.0f);
			if (AHGVehicleBase* Veh = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(FRotator(0.0f, SpawnYaw, 0.0f), UprightPos), S.Kind, Params.SpawnCollisionHandlingOverride))
			{
				Veh->ResetPhysicsUprightZeroVelocity(UprightPos, SpawnYaw);
				Veh->bIsTrafficAI = S.bTrafficAI;
				Veh->bIsPassengerAuto = (S.Kind == EHGVehicleKind::AutoRickshaw);
				SpawnedVehPositions.Add(UprightPos);
				if (S.bTrafficAI && TrafficSub)
				{
					const int32 SNode = City->FindNearestRoadNode(TryPos);
					TrafficSub->AdoptTrafficVehicle(Veh, SNode, INDEX_NONE, false);
				}
			}
		}
	}

	TArray<TPair<float, int32>> VehicleCandidates;
	for (int32 i = 0; i < RoadNodes.Num(); ++i)
	{
		if (RoadNodes[i].OutgoingEdgeIndices.Num() == 0) continue;
		const float D2 = FVector::DistSquared2D(RoadNodes[i].Location, GroundHub);
		if (D2 > 4200.0f * 4200.0f && D2 < 9500.0f * 9500.0f)
		{
			VehicleCandidates.Emplace(D2, i);
		}
	}
	VehicleCandidates.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });

	TArray<int32> NearbyNodes;
	TArray<FVector> NearbyGrounds;
	for (const TPair<float, int32>& Cand : VehicleCandidates)
	{
		const int32 NodeIdx = Cand.Value;
		if (!IsFarFromVehicles(RoadNodes[NodeIdx].Location, 1100.0f)) continue;

		FVector RoadGround;
		if (IsOpenSkyRoad(RoadNodes[NodeIdx].Location.X, RoadNodes[NodeIdx].Location.Y, RoadGround))
		{
			NearbyNodes.Add(NodeIdx);
			NearbyGrounds.Add(RoadGround);
			SpawnedVehPositions.Add(RoadGround);
			if (NearbyNodes.Num() >= 6) break;
		}
	}

	static const EHGVehicleKind VehKinds[6] = {
		EHGVehicleKind::AutoRickshaw, // Replaced voxel Bus in Phase 1 until Phase 2 real 3D bus mesh is ready
		EHGVehicleKind::AutoRickshaw,
		EHGVehicleKind::SUV,
		EHGVehicleKind::Bike,
		EHGVehicleKind::AutoRickshaw,
		EHGVehicleKind::PoliceCruiser
	};

	for (int32 k = 0; k < NearbyNodes.Num(); ++k)
	{
		const FHGRoadNode& RN = RoadNodes[NearbyNodes[k]];
		const int32 NextN = City->GetRoadEdges()[RN.OutgoingEdgeIndices[0]].ToNodeIdx;
		const FRotator RoadYaw = (RoadNodes[NextN].Location - RN.Location).GetSafeNormal2D().Rotation();
		const FVector RoadHit = NearbyGrounds[k];
		const FVector UprightPos(RoadHit.X, RoadHit.Y, RoadHit.Z + 2.0f);
		const EHGVehicleKind Kind = VehKinds[k % 6];
		if (AHGVehicleBase* Veh = AHGVehicleBase::SpawnConfiguredVehicle(World, FTransform(FRotator(0.0f, RoadYaw.Yaw, 0.0f), UprightPos), Kind, Params.SpawnCollisionHandlingOverride))
		{
			Veh->ResetPhysicsUprightZeroVelocity(UprightPos, RoadYaw.Yaw);
			Veh->bIsTrafficAI = true;
			Veh->bIsPassengerAuto = (Kind == EHGVehicleKind::AutoRickshaw);
			if (TrafficSub)
			{
				TrafficSub->AdoptTrafficVehicle(Veh, NearbyNodes[k], NextN, Kind == EHGVehicleKind::Bus);
			}
		}
	}
}
