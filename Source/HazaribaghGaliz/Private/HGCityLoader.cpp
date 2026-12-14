// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGCityLoader.h"
#include "HazaribaghGaliz.h"
#include "HGEnvironmentSubsystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "LidarPointCloud.h"
#include "LidarPointCloudActor.h"
#include "LidarPointCloudComponent.h"

AHGCityLoader::AHGCityLoader()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AHGCityLoader::BeginPlay()
{
	Super::BeginPlay();
	BuildRuntimeCityWorld();
}

void AHGCityLoader::BuildRuntimeCityWorld()
{
	if (bBuilt || !GetWorld())
	{
		return;
	}
	bBuilt = true;

	// 1. Spawn all Hazaribagh OSM city StaticMeshActors with solid collision (except skyline)
	SpawnCityMesh(TEXT("/Game/City/Meshes/SM_HazaribaghTerrain.SM_HazaribaghTerrain"),     TEXT("Runtime_HazaribaghTerrain"),   true,  true);
	SpawnCityMesh(TEXT("/Game/City/Meshes/SM_HazaribaghRoads.SM_HazaribaghRoads"),         TEXT("Runtime_HazaribaghRoads"),     true,  false);
	SpawnCityMesh(TEXT("/Game/City/Meshes/SM_HazaribaghBuildings.SM_HazaribaghBuildings"), TEXT("Runtime_HazaribaghBuildings"), true,  true);
	SpawnCityMesh(TEXT("/Game/City/Meshes/SM_HazaribaghJheel.SM_HazaribaghJheel"),         TEXT("Runtime_HazaribaghJheel"),     true,  false);
	SpawnCityMesh(TEXT("/Game/City/Meshes/SM_LandmarkDetails.SM_LandmarkDetails"),       TEXT("Runtime_LandmarkDetails"),     true,  true);

	// 2. Spawn distant LiDAR Point Cloud skyline (NoCollision background only)
	if (ULidarPointCloud* Cloud = LoadObject<ULidarPointCloud>(nullptr, TEXT("/Game/City/PC_HazaribaghSkyline.PC_HazaribaghSkyline")))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ALidarPointCloudActor* CloudActor = GetWorld()->SpawnActor<ALidarPointCloudActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			CloudActor->SetPointCloud(Cloud);
			CloudActor->SetActorEnableCollision(false);
			if (ULidarPointCloudComponent* Comp = CloudActor->GetPointCloudComponent())
			{
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
	}

	// 3. Spawn Sun, SkyAtmosphere, SkyLight, Fog, VolumetricCloud, and EV100-clamped PostProcessVolume
	SpawnAtmosphereAndLighting();

	// 4. Link spawned DirectionalLight & ExponentialHeightFog into HGEnvironmentSubsystem
	if (UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->RefreshSceneActors();
	}

	UE_LOG(LogHG, Log, TEXT("AHGCityLoader populated Hazaribagh city meshes, collision, lighting, and EV100 exposure."));
}

void AHGCityLoader::SpawnCityMesh(const TCHAR* AssetPath, const FString& Label, bool bSolidCollision, bool bCastShadow)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, AssetPath);
	if (!Mesh)
	{
		UE_LOG(LogHG, Error, TEXT("AHGCityLoader failed to load StaticMesh: %s"), AssetPath);
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* Actor = GetWorld()->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Actor)
	{
		return;
	}

	Actor->SetMobility(EComponentMobility::Movable);
	if (UStaticMeshComponent* SMC = Actor->GetStaticMeshComponent())
	{
		SMC->SetMobility(EComponentMobility::Movable);
		SMC->SetStaticMesh(Mesh);
		SMC->SetCastShadow(bCastShadow);
		SMC->SetCollisionEnabled(bSolidCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		SMC->SetCollisionProfileName(bSolidCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	}
	UGameplayStatics::FinishSpawningActor(Actor, FTransform::Identity);
#if WITH_EDITOR
	Actor->SetActorLabel(Label);
#endif
}

void AHGCityLoader::SpawnAtmosphereAndLighting()
{
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Directional Sun Light (physical lux scale matching EV100 8-12 exposure)
	TArray<AActor*> Existing;
	UGameplayStatics::GetAllActorsOfClass(World, ADirectionalLight::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 6000), FRotator(-38.0f, -45.0f, 0.0f), Params))
		{
			if (UDirectionalLightComponent* LC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				LC->SetMobility(EComponentMobility::Movable);
				LC->SetIntensity(32000.0f);
				LC->SetLightColor(FLinearColor(1.0f, 0.94f, 0.86f));
				LC->SetAtmosphereSunLight(true);
			}
		}
	}

	// SkyAtmosphere
	UGameplayStatics::GetAllActorsOfClass(World, ASkyAtmosphere::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	// Real-Time Capture SkyLight
	UGameplayStatics::GetAllActorsOfClass(World, ASkyLight::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 5000), FRotator::ZeroRotator, Params))
		{
			if (USkyLightComponent* SC = Sky->GetLightComponent())
			{
				SC->SetMobility(EComponentMobility::Movable);
				SC->bRealTimeCapture = true;
				SC->SetIntensity(1.5f);
				SC->RecaptureSky();
			}
		}
	}

	// Exponential Height Fog
	UGameplayStatics::GetAllActorsOfClass(World, AExponentialHeightFog::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 200), FRotator::ZeroRotator, Params))
		{
			if (UExponentialHeightFogComponent* FC = Fog->GetComponent())
			{
				FC->SetFogDensity(0.006f);
				FC->SetFogHeightFalloff(0.2f);
			}
		}
	}

	// Volumetric Clouds
	UGameplayStatics::GetAllActorsOfClass(World, AVolumetricCloud::StaticClass(), Existing);
	if (Existing.Num() == 0)
	{
		World->SpawnActor<AVolumetricCloud>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	// Unbound PostProcessVolume locking Auto Exposure EV100 between 8.0 and 12.0 (prevents blown-out white screen)
	UGameplayStatics::GetAllActorsOfClass(World, APostProcessVolume::StaticClass(), Existing);
	APostProcessVolume* PPV = Existing.Num() > 0
		? Cast<APostProcessVolume>(Existing[0])
		: World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (PPV)
	{
		PPV->bUnbound = true;
		PPV->Settings.bOverride_AutoExposureMethod = true;
		PPV->Settings.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
		PPV->Settings.bOverride_AutoExposureMinBrightness = true;
		PPV->Settings.AutoExposureMinBrightness = 8.0f;
		PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
		PPV->Settings.AutoExposureMaxBrightness = 12.0f;
	}
}
