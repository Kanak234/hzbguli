// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "HGCityBuilderCommandlet.generated.h"

/**
 * Editor Commandlet (-run=HGCityBuilder) that procedurally constructs the entire
 * Hazaribagh city UE 5.8 environment from Data/hazaribagh_osm.json:
 * - Nanite-enabled Terrain (with Canary Hill), OSM Roads, Buildings + Galiyaan Infill,
 *   Hazaribagh Jheel water, and hand-detailed Landmark architecture.
 * - Imports 5 rigged Chaos Vehicle glTFs into /Game/Vehicles/.
 * - Imports distant LiDAR skyline point cloud (/Game/City/PC_HazaribaghSkyline).
 * - Generates and saves World Partition map /Game/Maps/HazaribaghCity.
 *
 * Why: Guarantees reproducible, zero-copyright, Nanite+Lumen+WorldPartition-ready .uasset/.umap files.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGCityBuilderCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UHGCityBuilderCommandlet();
	virtual int32 Main(const FString& Params) override;
};
