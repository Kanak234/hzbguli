// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "HGAssetFixCommandlet.generated.h"

/**
 * Editor Commandlet (-run=HGAssetFix) that permanently fixes and saves:
 *  1. SK_AutoRickshaw_PhysicsAsset (single Root-anchored collision box clearing Z=0 by 42 cm),
 *     bound directly to /Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw.
 *  2. Real PBR material slots + bUsedWithSkeletalMesh flags on SK_Rana_Verma, SK_NPC_Kurta, SK_NPC_Saree.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGAssetFixCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UHGAssetFixCommandlet();
	virtual int32 Main(const FString& Params) override;
};
