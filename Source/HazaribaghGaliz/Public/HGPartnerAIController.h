// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "HGPartnerAIController.generated.h"

class AHGPlayerCharacter;

/**
 * Lightweight AI controller driving the inactive playable hero (Rishi or Kishu).
 * Follows the active hero at a safe side offset, rides along when the active hero drives,
 * never blocks vehicle doors, catches up safely when left behind, and lightly assists against enemies.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGPartnerAIController : public AAIController
{
	GENERATED_BODY()

public:
	AHGPartnerAIController();
	virtual void Tick(float DeltaTime) override;

	void SetPartnerTarget(AHGPlayerCharacter* InLeader) { LeaderHero = InLeader; }
	void SetHoldPosition(bool bHold) { bHoldAtSpot = bHold; }
	void SetPartnerActive(bool bActive) { bPartnerActive = bActive; }

private:
	TWeakObjectPtr<AHGPlayerCharacter> LeaderHero;
	bool bHoldAtSpot = false;
	bool bPartnerActive = true;
	float FireCooldown = 0.0f;
};
