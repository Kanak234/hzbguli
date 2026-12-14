// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HGCityLoader.generated.h"

class UStaticMesh;
class UMaterialInterface;
class ALidarPointCloudActor;

/**
 * Runtime City & Atmosphere Loader Actor.
 * Why: World Partition levels do not rely on saved external actors when packaged without
 *      __ExternalActors__; spawning all Hazaribagh OSM StaticMeshes, collision, LiDAR
 *      skyline (NoCollision), Sun, SkyAtmosphere, SkyLight, VolumetricCloud, Fog, and
 *      fixed EV100 PostProcessVolume at BeginPlay guarantees a 100% deterministic city.
 * Flow: Spawned by AHGGameMode::BeginPlay() -> spawns city meshes & atmosphere -> calls
 *       UHGEnvironmentSubsystem::RefreshSceneActors() so Day/Night & Weather drive them.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGCityLoader : public AActor
{
	GENERATED_BODY()

public:
	AHGCityLoader();

	// Populates the world synchronously so line-traces in HGGameMode succeed immediately
	void BuildRuntimeCityWorld();

protected:
	virtual void BeginPlay() override;

private:
	void SpawnCityMesh(const TCHAR* AssetPath, const FString& Label, bool bSolidCollision, bool bCastShadow);
	void SpawnAtmosphereAndLighting();

	bool bBuilt = false;
};
