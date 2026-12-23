// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Serialization/Archive.h"
#include "HGReelDirector.generated.h"

class ACameraActor;
class AHGVehicleBase;

/**
 * Films trailer shots of the real game by itself. Dev tool: only exists when the game starts with -ReelShots.
 * WHY: a scripted camera gives smooth vertical 1080x1920 footage that no mouse movement can spoil.
 * FLOW: HGPlayerController::BeginPlay spawns it -> each shot warms up, then every frame is written as JPEG into
 *       Saved/Reel/shotNN.mjpeg -> the reel is edited outside the game.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGReelDirector : public AActor
{
	GENERATED_BODY()

public:
	AHGReelDirector();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void BeginShot(int32 Index);
	void UpdateShotCamera(float T01, float DeltaTime);
	AHGVehicleBase* PickVehicle(bool bPolice, const FVector& Near) const;
	void OnFrame(int32 Width, int32 Height, const TArray<FColor>& Bitmap);

	UPROPERTY() TObjectPtr<ACameraActor> Cam;
	TWeakObjectPtr<AHGVehicleBase> Target;
	TUniquePtr<FArchive> Out;
	int32 ShotIndex = -1;
	int32 Frame = 0;          // negative while warming up
	float StartDelay = 4.0f;
	float SmoothYaw = 0.0f;
	int32 SkyIdx = -1;
	bool bCaptureThisFrame = false;
};
