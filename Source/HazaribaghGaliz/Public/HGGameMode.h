// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HGGameMode.generated.h"

/**
 * Primary GameMode for Hazaribagh Galiz.
 * Why: Binds AHGPlayerCharacter, AHGPlayerController, and AHGHUD, and spawns
 *      starter Chaos Vehicles at Bus Stand / Jhanda Chowk / Boddom Bazar Garage so
 *      every vehicle type is immediately accessible in Free Roam Simulator mode.
 * Flow: Engine instantiates GameMode -> BeginPlay() places starter vehicles and moves
 *       player to Hazaribagh Bus Stand / Jhanda Chowk plaza.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHGGameMode();
	virtual void BeginPlay() override;
};
