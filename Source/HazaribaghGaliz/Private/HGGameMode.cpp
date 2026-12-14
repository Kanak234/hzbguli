// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGGameMode.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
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

	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!City || !City->IsCityDataLoaded())
	{
		return;
	}

	// Place player near Jhanda Chowk / Hazaribagh central hub at ground height
	bool bFoundHub = false;
	FVector HubLoc = City->GetLandmarkLocation(TEXT("Jhanda Chowk"), bFoundHub);
	if (!bFoundHub) HubLoc = FVector(-33590.0f, 14398.0f, 0.0f);
	HubLoc.Z = City->GetTerrainZAt(HubLoc.X, HubLoc.Y) + 120.0f;

	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0))
	{
		PlayerPawn->SetActorLocation(HubLoc, false, nullptr, ETeleportType::TeleportPhysics);
	}

	// Spawn a ready-to-drive lineup of all 4 Chaos Vehicle classes around Jhanda Chowk
	struct FStarterVeh { FVector Offset; EHGVehicleKind Kind; };
	static const FStarterVeh Lineup[] = {
		{ FVector(450.0f,  250.0f, 75.0f), EHGVehicleKind::AutoRickshaw },
		{ FVector(450.0f, -250.0f, 75.0f), EHGVehicleKind::Bike },
		{ FVector(900.0f,  250.0f, 85.0f), EHGVehicleKind::SUV },
		{ FVector(950.0f, -350.0f, 95.0f), EHGVehicleKind::Bus }
	};

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	for (const FStarterVeh& S : Lineup)
	{
		FVector Loc = HubLoc + S.Offset;
		Loc.Z = City->GetTerrainZAt(Loc.X, Loc.Y) + S.Offset.Z;
		if (AHGVehicleBase* Veh = GetWorld()->SpawnActor<AHGVehicleBase>(AHGVehicleBase::StaticClass(), Loc, FRotator::ZeroRotator, Params))
		{
			Veh->ConfigureVehicleKind(S.Kind);
		}
	}
}
