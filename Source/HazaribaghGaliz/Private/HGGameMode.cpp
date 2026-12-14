// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGGameMode.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGCityLoader.h"
#include "HGHUD.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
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

	// Helper: line-trace from high above the city down so building roofs are cleanly detected
	auto TraceGroundAt = [&](float X, float Y, float FallbackZ) -> FVector
	{
		FHitResult Hit;
		FCollisionQueryParams QParams;
		if (APawn* P = UGameplayStatics::GetPlayerPawn(World, 0)) QParams.AddIgnoredActor(P);
		const FVector Start(X, Y, 9000.0f);
		const FVector End(X, Y, -500.0f);
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, QParams))
		{
			UE_LOG(LogHG, Log, TEXT("TraceGroundAt(%.0f, %.0f) HIT %s at Z=%.1f"), X, Y, *GetNameSafe(Hit.GetActor()), Hit.ImpactPoint.Z);
			return Hit.ImpactPoint;
		}
		UE_LOG(LogHG, Warning, TEXT("TraceGroundAt(%.0f, %.0f) MISSED! Using FallbackZ=%.1f"), X, Y, FallbackZ);
		return FVector(X, Y, FallbackZ);
	};

	// True only if the high trace lands on street/terrain height rather than a building roof
	auto IsOpenSkyRoad = [&](float X, float Y, FVector& OutGround) -> bool
	{
		const float ApproxTerrainZ = City->GetTerrainZAt(X, Y);
		OutGround = TraceGroundAt(X, Y, ApproxTerrainZ);
		return OutGround.Z <= ApproxTerrainZ + 35.0f;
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

	// 3. Spawn starter vehicles DIRECTLY in view down Road 44 + 6 more on nearby open-sky OSM nodes
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	const FVector RoadFwd = FRotator(0.0f, SpawnYaw, 0.0f).Vector();
	const FVector RoadSide(-RoadFwd.Y, RoadFwd.X, 0.0f);
	struct FCloseStarterVeh { float FwdDist; float SideOffset; EHGVehicleKind Kind; bool bTrafficAI; };
	static const FCloseStarterVeh CloseStarter[] = {
		{  850.0f, -150.0f, EHGVehicleKind::AutoRickshaw,  false }, // Parked right ahead-left on Road 44 (press [F] to drive!)
		{ 1400.0f,  150.0f, EHGVehicleKind::Bike,          false }, // Gali 150 Bike across lane
		{ 2250.0f, -150.0f, EHGVehicleKind::SUV,           true  }, // Moving Damodar SUV traffic ahead
		{ 3400.0f,  150.0f, EHGVehicleKind::PoliceCruiser, true  }, // Police patrol cruiser down the street
	};
	for (const FCloseStarterVeh& S : CloseStarter)
	{
		const FVector TryPos = GroundHub + RoadFwd * S.FwdDist + RoadSide * S.SideOffset;
		FVector RoadG;
		if (IsOpenSkyRoad(TryPos.X, TryPos.Y, RoadG))
		{
			if (AHGVehicleBase* Veh = World->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), RoadG + FVector(0.0f, 0.0f, 3.0f), FRotator(0.0f, SpawnYaw, 0.0f), Params))
			{
				Veh->ConfigureVehicleKind(S.Kind);
				Veh->bIsTrafficAI = S.bTrafficAI;
				Veh->bIsPassengerAuto = (S.Kind == EHGVehicleKind::AutoRickshaw);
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
		bool bClear = true;
		for (int32 ExistingIdx : NearbyNodes)
		{
			if (FVector::DistSquared2D(RoadNodes[NodeIdx].Location, RoadNodes[ExistingIdx].Location) < 1100.0f * 1100.0f)
			{
				bClear = false;
				break;
			}
		}
		if (!bClear) continue;

		FVector RoadGround;
		if (IsOpenSkyRoad(RoadNodes[NodeIdx].Location.X, RoadNodes[NodeIdx].Location.Y, RoadGround))
		{
			NearbyNodes.Add(NodeIdx);
			NearbyGrounds.Add(RoadGround);
			if (NearbyNodes.Num() >= 6) break;
		}
	}

	static const EHGVehicleKind VehKinds[6] = {
		EHGVehicleKind::Bus,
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
		if (AHGVehicleBase* Veh = World->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), RoadHit + FVector(0.0f, 0.0f, 3.0f), FRotator(0.0f, RoadYaw.Yaw, 0.0f), Params))
		{
			Veh->ConfigureVehicleKind(VehKinds[k % 6]);
			Veh->bIsTrafficAI = true;
		}
	}
}
