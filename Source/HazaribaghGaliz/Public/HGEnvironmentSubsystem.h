// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HGTypes.h"
#include "HGEnvironmentSubsystem.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class APostProcessVolume;
class ASkyLight;
class AActor;
class UInstancedStaticMeshComponent;
class UMaterialParameterCollection;

/**
 * Simulator Day/Night Cycle & Dynamic Weather Subsystem.
 * Why: Makes Hazaribagh feel alive over 24 hours—busy markets in daytime/evening,
 *      quiet streets late at night, monsoon rain, and winter fog—and exposes live
 *      controls to the Hackathon Demo Panel.
 * Flow: Ticks sun elevation, fog density, rain streaks, and supplies time-of-day
 *       activity multipliers to TrafficSubsystem and PedestrianSubsystem.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGEnvironmentSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHGEnvironmentSubsystem, STATGROUP_Tickables); }

	// Re-binds DirectionalLight & ExponentialHeightFog after runtime AHGCityLoader spawns them
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Environment")
	void RefreshSceneActors();

	// Time of day in 24-hour decimal hours (0.0 - 24.0)
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Environment")
	void SetTimeOfDay(float NewHours);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Environment")
	float GetTimeOfDay() const { return TimeOfDayHours; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Environment")
	FString GetFormattedTime() const;

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Environment")
	void SetWeather(EHGWeatherType NewWeather);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Environment")
	EHGWeatherType GetWeather() const { return CurrentWeather; }

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Environment")
	void SetTimePaused(bool bPaused) { bTimePaused = bPaused; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Environment")
	bool IsTimePaused() const { return bTimePaused; }

	// Returns true during Bara Bazar shop hours (08:00 - 21:30)
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Environment")
	bool AreMarketsOpen() const;

	// 0.25 late night -> 1.0 daytime -> 1.25 evening market rush
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Environment")
	float GetCityActivityMultiplier() const;

	// Weather speed modifier for AI traffic (slower in heavy rain/fog)
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Environment")
	float GetTrafficWeatherSpeedMultiplier() const;

	// User-adjustable Traffic & Ped density scale from Demo Panel (default 1.0)
	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Demo")
	float DemoTrafficDensityScale = 1.0f;

private:
	void ApplyLightingAndAtmosphere();
	void UpdateComicPostProcess();
	void DrawRainOverlayIfRaining(float DeltaTime);

	// v2.1 retro-future mood: start at 17:09 low golden evening sun (orange/amber light, long shadows, turquoise shade!)
	float TimeOfDayHours = 17.15f;

	// v1.1 anti-flicker: lighting is re-applied only when the clock moved >= 0.02 h (~1.2 game-min,
	// ~0.3 deg of sun). Why: moving the sun EVERY frame invalidates Virtual Shadow Map caches and Lumen
	// lighting each frame -> visible shadow shimmer / "flickering" plus wasted GPU time.
	float LastAppliedHours = -100.0f;
	float DayNightSpeedHoursPerSec = 0.025f; // ~16 min full day cycle
	bool bTimePaused = false;
	EHGWeatherType CurrentWeather = EHGWeatherType::Clear;

	// v1.1: real rain streaks (instanced thin cubes that follow the camera). The old rain used
	// DrawDebugLine, which does not exist in Shipping builds -> no visible rain in the packaged game.
	UPROPERTY(Transient)
	TObjectPtr<AActor> RainHolderActor;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> RainISM;
	TArray<FVector> RainOffsets;

	UPROPERTY(Transient)
	TWeakObjectPtr<ADirectionalLight> SunLightActor;

	UPROPERTY(Transient)
	TWeakObjectPtr<AExponentialHeightFog> HeightFogActor;

	UPROPERTY(Transient)
	TWeakObjectPtr<ASkyLight> SkyLightActor;

	UPROPERTY(Transient)
	TWeakObjectPtr<APostProcessVolume> PostProcessVol;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> VoxelWorldMPC;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> ComicPostProcessMID;
	bool bComicPPBound = false;
	bool bLastComicEnabled = true;
};
