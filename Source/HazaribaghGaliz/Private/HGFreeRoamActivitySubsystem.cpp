// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGFreeRoamActivitySubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGRadioSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

void UHGFreeRoamActivitySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (ActiveJob == EHGFreeRoamJobType::None)
	{
		UpdateWaypointBeacon(false, FVector::ZeroVector);
		return;
	}

	UWorld* World = GetWorld();
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!World || !PlayerPawn) return;

	if (RemainingTimerSec > 0.0f)
	{
		RemainingTimerSec -= DeltaTime;
		if (RemainingTimerSec <= 0.0f)
		{
			CurrentPrompt = TEXT("Activity Time Expired! Press [J] to start a new job.");
			ActiveJob = EHGFreeRoamJobType::None;
			UpdateWaypointBeacon(false, FVector::ZeroVector);
			return;
		}
	}

	// v1.2: Real Shipping-safe amber emissive beacon pillar (replaces DrawDebugCylinder).
	UpdateWaypointBeacon(true, TargetWaypoint);

	const float Dist = FVector::Dist2D(PlayerPawn->GetActorLocation(), TargetWaypoint);
	if (Dist > 1650.0f)
	{
		return;
	}

	UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>();
	if (!City) return;

	if (ActiveJob == EHGFreeRoamJobType::AutoTaxi)
	{
		if (StageIndex == 0)
		{
			StageIndex = 1;
			const TArray<FHGLandmark>& Lms = City->GetLandmarks();
			if (Lms.Num() > 0)
			{
				const FHGLandmark& Drop = Lms[FMath::Rand() % Lms.Num()];
				TargetWaypoint = Drop.Location;
				TargetName = Drop.Name;
				RemainingTimerSec = 360.0f;
				CurrentPrompt = FString::Printf(TEXT("Passenger boarded! Drop off at %s (%.0fs)"), *TargetName, RemainingTimerSec);
			}
		}
		else
		{
			CompleteActivity(1200, TEXT("District Auto Fare Complete! +Rs 1200"));
		}
	}
	else if (ActiveJob == EHGFreeRoamJobType::Delivery)
	{
		if (StageIndex == 0)
		{
			StageIndex = 1;
			bool bFound = false;
			TargetWaypoint = City->GetLandmarkLocation(TEXT("Sindur Highway Chowk"), bFound);
			if (!bFound) TargetWaypoint = City->GetLandmarkLocation(TEXT("Hazaribagh Jheel"), bFound);
			RemainingTimerSec = 300.0f;
			CurrentPrompt = TEXT("Cargo loaded! Deliver to Sindur Highway Chowk");
		}
		else
		{
			CompleteActivity(1500, TEXT("Bara Bazar-Sindur Delivery Complete! +Rs 1500"));
		}
	}
	else if (ActiveJob == EHGFreeRoamJobType::Race)
	{
		++StageIndex;
		if (StageIndex >= RaceCheckpoints.Num())
		{
			CompleteActivity(1500, TEXT("Hazaribagh Street Race Winner! +Rs 1500"));
		}
		else
		{
			bool bFound = false;
			TargetWaypoint = City->GetLandmarkLocation(RaceCheckpoints[StageIndex], bFound);
			TargetName = RaceCheckpoints[StageIndex];
			CurrentPrompt = FString::Printf(TEXT("Race Checkpoint %d/%d: %s"), StageIndex + 1, RaceCheckpoints.Num(), *TargetName);
		}
	}
}

void UHGFreeRoamActivitySubsystem::StartAutoTaxiJob()
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!City || City->GetLandmarks().Num() < 2) return;

	const TArray<FHGLandmark>& Lms = City->GetLandmarks();
	const FHGLandmark& Pick = Lms[FMath::Rand() % Lms.Num()];
	ActiveJob = EHGFreeRoamJobType::AutoTaxi;
	StageIndex = 0;
	TargetWaypoint = Pick.Location;
	TargetName = Pick.Name;
	RemainingTimerSec = 120.0f;
	CurrentPrompt = FString::Printf(TEXT("Auto-Taxi Job: Pick up passenger at %s"), *TargetName);
}

void UHGFreeRoamActivitySubsystem::StartDeliveryJob()
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!City) return;

	bool bFound = false;
	TargetWaypoint = City->GetLandmarkLocation(TEXT("Bara Bazar Galiyaan"), bFound);
	if (!bFound) return;

	ActiveJob = EHGFreeRoamJobType::Delivery;
	StageIndex = 0;
	TargetName = TEXT("Bara Bazar Galiyaan");
	RemainingTimerSec = 120.0f;
	CurrentPrompt = TEXT("Delivery Job: Pick up spice crate at Bara Bazar Galiyaan");
}

void UHGFreeRoamActivitySubsystem::StartStreetRace()
{
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!City) return;

	RaceCheckpoints = {
		TEXT("Jhanda Chowk"),
		TEXT("Hazaribagh Jheel"),
		TEXT("Sindur Highway Chowk"),
		TEXT("Ichak Bazar"),
		TEXT("Canary Hill"),
		TEXT("Hazaribagh Bus Stand")
	};
	bool bFound = false;
	TargetWaypoint = City->GetLandmarkLocation(RaceCheckpoints[0], bFound);
	if (!bFound) return;

	ActiveJob = EHGFreeRoamJobType::Race;
	StageIndex = 0;
	TargetName = RaceCheckpoints[0];
	RemainingTimerSec = 600.0f;
	CurrentPrompt = TEXT("Hazaribagh Jila Rally (1/6): Sprint to Jhanda Chowk!");
}

void UHGFreeRoamActivitySubsystem::CancelActiveActivity()
{
	ActiveJob = EHGFreeRoamJobType::None;
	CurrentPrompt.Empty();
	RemainingTimerSec = 0.0f;
	UpdateWaypointBeacon(false, FVector::ZeroVector);
}

void UHGFreeRoamActivitySubsystem::UpdateWaypointBeacon(bool bShow, const FVector& Location)
{
	UWorld* World = GetWorld();
	if (!World) return;
	if (!bShow)
	{
		if (WaypointBeaconActor) WaypointBeaconActor->SetActorHiddenInGame(true);
		return;
	}
	if (!WaypointBeaconActor)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		WaypointBeaconActor = World->SpawnActor<AActor>(AActor::StaticClass(), Location, FRotator::ZeroRotator, P);
		if (!WaypointBeaconActor) return;
		UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(WaypointBeaconActor);
		WaypointBeaconActor->SetRootComponent(MeshComp);
		if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
		{
			MeshComp->SetStaticMesh(Cyl);
		}
		if (UMaterialInterface* Amber = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_NeonAmber.MV_NeonAmber")))
		{
			MeshComp->SetMaterial(0, Amber);
		}
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetCastShadow(false);
		MeshComp->SetRelativeScale3D(FVector(1.4f, 1.4f, 18.0f));
		MeshComp->RegisterComponent();
	}
	WaypointBeaconActor->SetActorHiddenInGame(false);
	WaypointBeaconActor->SetActorLocation(Location + FVector(0.0f, 0.0f, 900.0f));
}

void UHGFreeRoamActivitySubsystem::CompleteActivity(int32 CashRewardINR, const FString& BannerMsg)
{
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
	{
		if (AHGPlayerCharacter* PlayerChar = PC->GetPlayerCharacterRef())
		{
			PlayerChar->AddCashINR(CashRewardINR);
		}
		PC->ShowToastBanner(BannerMsg);
	}
	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
		{
			if (USoundWave* Chime = Radio->LoadSoundWaveFromWavFile(TEXT("Audio/SFX_Mission_Chime.wav")))
			{
				UGameplayStatics::PlaySound2D(GetWorld(), Chime, 0.7f);
			}
		}
	}
	ActiveJob = EHGFreeRoamJobType::None;
	CurrentPrompt = BannerMsg;
	RemainingTimerSec = 0.0f;
	UpdateWaypointBeacon(false, FVector::ZeroVector);
}
