// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPedestrianSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGPedestrianNPC.h"
#include "Kismet/GameplayStatics.h"

void UHGPedestrianSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	SpawnNamedHazaribaghNPCs();
}

void UHGPedestrianSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bKeyNPCsSpawned)
	{
		SpawnNamedHazaribaghNPCs();
	}

	RefreshTimer += DeltaTime;
	if (RefreshTimer >= 2.0f)
	{
		RefreshTimer = 0.0f;
		MaintainAmbientCrowds();
	}
}

void UHGPedestrianSubsystem::SpawnNamedHazaribaghNPCs()
{
	UWorld* World = GetWorld();
	UHGCityDataSubsystem* City = World ? World->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!City || !City->IsCityDataLoaded()) return;

	bKeyNPCsSpawned = true;

	struct FNpcSpec { const TCHAR* Landmark; EHGFaction Faction; const TCHAR* Id; const TCHAR* Name; const TCHAR* Role; };
	static const FNpcSpec Specs[] = {
		{ TEXT("Jhanda Chowk"),          EHGFaction::Shopkeeper, TEXT("bhola_chacha"),  TEXT("Bhola Chacha"),   TEXT("Veteran Chaiwala at Jhanda Chowk") },
		{ TEXT("Boddom Bazar Garage"),   EHGFaction::Civilian,   TEXT("guddu_spark"),   TEXT("Guddu Spark"),    TEXT("Boddom Bazar Auto & Bike Mechanic") },
		{ TEXT("Jheel FM Studio"),       EHGFaction::Civilian,   TEXT("naina_tirkey"),  TEXT("Naina Tirkey"),   TEXT("91.4 Jheel FM Investigative RJ") },
		{ TEXT("Bara Bazar Galiyaan"),   EHGFaction::Shopkeeper, TEXT("gali_merchant"), TEXT("Ramesh Seth"),    TEXT("Bara Bazar Cloth Merchant") },
		{ TEXT("Hazaribagh Bus Stand"),  EHGFaction::Civilian,   TEXT("auto_informant"),TEXT("Pappu Auto-Wala"),TEXT("Bus Stand Auto Driver") },
		{ TEXT("Hazaribagh Jheel"),      EHGFaction::Civilian,   TEXT("jheel_boatman"), TEXT("Kalu Boatman"),   TEXT("Hazaribagh Jheel Watchman") },
		{ TEXT("Bara Bazar Galiyaan"),   EHGFaction::Shopkeeper, TEXT("spice_vendor"),  TEXT("Meena Devi"),     TEXT("Bara Bazar Masala Vendor") }
	};

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 Index = 0;
	for (const FNpcSpec& S : Specs)
	{
		bool bFound = false;
		FVector Loc = City->GetLandmarkLocation(S.Landmark, bFound);
		if (!bFound) continue;
		Loc += FVector((Index % 3) * 350.0f - 300.0f, 320.0f, 110.0f);
		Loc.Z = City->GetTerrainZAt(Loc.X, Loc.Y) + 110.0f;

		if (AHGPedestrianNPC* NPC = World->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), Loc, FRotator::ZeroRotator, Params))
		{
			NPC->InitializeNPC(S.Faction, S.Id, S.Name, S.Role);
			KeyNPCs.Add(NPC);
		}
		++Index;
	}
}

void UHGPedestrianSubsystem::MaintainAmbientCrowds()
{
	UWorld* World = GetWorld();
	UHGCityDataSubsystem* City = World ? World->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!City || !City->IsCityDataLoaded() || !Player) return;

	// Prune dead or far-away ambient pedestrians (>160m)
	const FVector PlayerLoc = Player->GetActorLocation();
	for (int32 i = AmbientPeds.Num() - 1; i >= 0; --i)
	{
		AHGPedestrianNPC* Ped = AmbientPeds[i].Get();
		if (!Ped || FVector::DistSquared2D(Ped->GetActorLocation(), PlayerLoc) > 16000.0f * 16000.0f)
		{
			if (Ped) Ped->Destroy();
			AmbientPeds.RemoveAt(i);
		}
	}

	const UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>();
	const float Activity = Env ? Env->GetCityActivityMultiplier() * Env->DemoTrafficDensityScale : 1.0f;
	const int32 DesiredCount = FMath::Clamp(FMath::RoundToInt(18.0f * Activity), 3, 32);

	const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
	if (Nodes.Num() == 0) return;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	int32 Attempts = 0;
	while (AmbientPeds.Num() < DesiredCount && Attempts++ < 15)
	{
		const FVector RandPos = PlayerLoc + FVector(FMath::FRandRange(-9500.0f, 9500.0f), FMath::FRandRange(-9500.0f, 9500.0f), 0.0f);
		const int32 NodeIdx = City->FindNearestRoadNode(RandPos);
		if (NodeIdx == INDEX_NONE) continue;

		FVector SpawnLoc = Nodes[NodeIdx].Location + FVector(FMath::FRandRange(-280.0f, 280.0f), FMath::FRandRange(-280.0f, 280.0f), 110.0f);
		if (FVector::DistSquared2D(SpawnLoc, PlayerLoc) < 1800.0f * 1800.0f) continue;

		if (AHGPedestrianNPC* Ped = World->SpawnActor<AHGPedestrianNPC>(AHGPedestrianNPC::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params))
		{
			const bool bIsShop = (Env && Env->AreMarketsOpen() && (Attempts % 4 == 0));
			Ped->InitializeNPC(bIsShop ? EHGFaction::Shopkeeper : EHGFaction::Civilian,
				FString::Printf(TEXT("ped_%d"), FMath::Rand() % 1000),
				bIsShop ? TEXT("Gali Shopkeeper") : TEXT("Hazaribagh Resident"),
				bIsShop ? TEXT("Local Shopkeeper") : TEXT("Pedestrian walking in Hazaribagh"));
			AmbientPeds.Add(Ped);
		}
	}
}

void UHGPedestrianSubsystem::BroadcastDangerPanic(const FVector& Location, float RadiusCm)
{
	const float R2 = RadiusCm * RadiusCm;
	for (const TWeakObjectPtr<AHGPedestrianNPC>& PedPtr : AmbientPeds)
	{
		if (AHGPedestrianNPC* Ped = PedPtr.Get())
		{
			if (FVector::DistSquared(Ped->GetActorLocation(), Location) <= R2)
			{
				Ped->AlertDanger(Location);
			}
		}
	}
}
