// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGEnvironmentSubsystem.h"
#include "HazaribaghGaliz.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "DrawDebugHelpers.h"

void UHGEnvironmentSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	VoxelWorldMPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/Voxel/MPC_VoxelWorld.MPC_VoxelWorld"));
	RefreshSceneActors();
}

void UHGEnvironmentSubsystem::RefreshSceneActors()
{
	UWorld* World = GetWorld();
	if (!World) return;

	TArray<AActor*> FoundLights;
	UGameplayStatics::GetAllActorsOfClass(World, ADirectionalLight::StaticClass(), FoundLights);
	if (FoundLights.Num() > 0)
	{
		SunLightActor = Cast<ADirectionalLight>(FoundLights[0]);
	}

	TArray<AActor*> FoundFogs;
	UGameplayStatics::GetAllActorsOfClass(World, AExponentialHeightFog::StaticClass(), FoundFogs);
	if (FoundFogs.Num() > 0)
	{
		HeightFogActor = Cast<AExponentialHeightFog>(FoundFogs[0]);
	}

	TArray<AActor*> FoundSkies;
	UGameplayStatics::GetAllActorsOfClass(World, ASkyLight::StaticClass(), FoundSkies);
	if (FoundSkies.Num() > 0)
	{
		SkyLightActor = Cast<ASkyLight>(FoundSkies[0]);
	}

	TArray<AActor*> FoundPPVs;
	UGameplayStatics::GetAllActorsOfClass(World, APostProcessVolume::StaticClass(), FoundPPVs);
	if (FoundPPVs.Num() > 0)
	{
		PostProcessVol = Cast<APostProcessVolume>(FoundPPVs[0]);
	}

	ApplyLightingAndAtmosphere();
}

void UHGEnvironmentSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bTimePaused)
	{
		TimeOfDayHours = FMath::Fmod(TimeOfDayHours + DeltaTime * DayNightSpeedHoursPerSec, 24.0f);
		ApplyLightingAndAtmosphere();
	}

	DrawRainOverlayIfRaining(DeltaTime);
}

void UHGEnvironmentSubsystem::SetTimeOfDay(float NewHours)
{
	TimeOfDayHours = FMath::Fmod(FMath::Max(0.0f, NewHours), 24.0f);
	ApplyLightingAndAtmosphere();
}

FString UHGEnvironmentSubsystem::GetFormattedTime() const
{
	const int32 Hour = FMath::FloorToInt(TimeOfDayHours) % 24;
	const int32 Min = FMath::FloorToInt((TimeOfDayHours - Hour) * 60.0f) % 60;
	return FString::Printf(TEXT("%02d:%02d"), Hour, Min);
}

void UHGEnvironmentSubsystem::SetWeather(EHGWeatherType NewWeather)
{
	CurrentWeather = NewWeather;
	ApplyLightingAndAtmosphere();
}

bool UHGEnvironmentSubsystem::AreMarketsOpen() const
{
	return TimeOfDayHours >= 8.0f && TimeOfDayHours <= 21.5f;
}

float UHGEnvironmentSubsystem::GetCityActivityMultiplier() const
{
	// Evening market rush in Bara Bazar (17:00 - 21:00)
	if (TimeOfDayHours >= 17.0f && TimeOfDayHours <= 21.0f)
	{
		return 1.25f;
	}
	// Normal daytime
	if (TimeOfDayHours >= 7.5f && TimeOfDayHours < 17.0f)
	{
		return 1.0f;
	}
	// Late night quiet Hazaribagh streets
	if (TimeOfDayHours >= 23.0f || TimeOfDayHours < 5.5f)
	{
		return 0.25f;
	}
	return 0.6f;
}

float UHGEnvironmentSubsystem::GetTrafficWeatherSpeedMultiplier() const
{
	switch (CurrentWeather)
	{
	case EHGWeatherType::Rain: return 0.78f;
	case EHGWeatherType::Fog:  return 0.70f;
	default:                   return 1.0f;
	}
}

void UHGEnvironmentSubsystem::ApplyLightingAndAtmosphere()
{
	// Convert 24h clock into solar pitch angle (-180 deg midnight -> -90 noon -> 0 sunset)
	const float NormalizedDay = TimeOfDayHours / 24.0f;
	const float SunPitch = (NormalizedDay * 360.0f) - 90.0f;
	const bool bIsDaytime = (TimeOfDayHours >= 6.0f && TimeOfDayHours <= 18.5f);

	if (SunLightActor.IsValid())
	{
		if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(SunLightActor->GetLightComponent()))
		{
			float Intensity = 6500.0f; // Crisp silver-blue moonlight calibrated so night streets are bright and readable without looking like noon
			FLinearColor Color(0.56f, 0.72f, 1.0f);

			if (bIsDaytime)
			{
				LightComp->SetAtmosphereSunLight(true);
				SunLightActor->SetActorRotation(FRotator(-SunPitch, -45.0f, 0.0f));
				const float DayCurve = FMath::Sin(((TimeOfDayHours - 6.0f) / 12.5f) * PI);
				Intensity = FMath::Lerp(19000.0f, 36000.0f, DayCurve);
				// Warm golden sunrise/sunset transitioning to crisp midday sun
				Color = FMath::Lerp(FLinearColor(1.0f, 0.74f, 0.48f), FLinearColor(1.0f, 0.96f, 0.88f), DayCurve);
			}
			else
			{
				// Disable SkyAtmosphere daytime sun scatter at night so the sky turns deep indigo night-blue while downward moonlight illuminates streets
				LightComp->SetAtmosphereSunLight(false);
				SunLightActor->SetActorRotation(FRotator(-48.0f, 135.0f, 0.0f));
			}

			if (CurrentWeather == EHGWeatherType::Rain)
			{
				Intensity *= 0.65f;
				Color = FMath::Lerp(Color, FLinearColor(0.62f, 0.70f, 0.82f), 0.55f);
			}
			else if (CurrentWeather == EHGWeatherType::Fog)
			{
				Intensity *= 0.75f;
				Color = FMath::Lerp(Color, FLinearColor(0.82f, 0.85f, 0.90f), 0.50f);
			}

			LightComp->SetIntensity(Intensity);
			LightComp->SetLightColor(Color);
		}
	}

	if (HeightFogActor.IsValid())
	{
		if (UExponentialHeightFogComponent* FogComp = HeightFogActor->GetComponent())
		{
			float Density = 0.004f;
			FLinearColor FogColor(0.68f, 0.78f, 0.92f);

			if (!bIsDaytime)
			{
				FogColor = FLinearColor(0.16f, 0.24f, 0.42f);
				Density = 0.006f;
			}
			if (CurrentWeather == EHGWeatherType::Rain)
			{
				Density = 0.018f;
				FogColor = bIsDaytime ? FLinearColor(0.45f, 0.52f, 0.60f) : FLinearColor(0.12f, 0.16f, 0.26f);
			}
			else if (CurrentWeather == EHGWeatherType::Fog)
			{
				Density = 0.045f;
				FogColor = bIsDaytime ? FLinearColor(0.76f, 0.80f, 0.84f) : FLinearColor(0.20f, 0.26f, 0.36f);
			}

			FogComp->SetFogDensity(Density);
			FogComp->SetFogInscatteringColor(FogColor);
		}
	}

	// Drive emissive windows, streetlamps, SkyLight fill & Auto Exposure dynamically across day/sunset/night
	float NightGlow = 0.0f;
	if (TimeOfDayHours >= 18.25f || TimeOfDayHours <= 5.5f)
	{
		NightGlow = 1.0f;
	}
	else if (TimeOfDayHours > 17.0f && TimeOfDayHours < 18.25f)
	{
		NightGlow = (TimeOfDayHours - 17.0f) / 1.25f;
	}
	else if (TimeOfDayHours > 5.5f && TimeOfDayHours < 6.5f)
	{
		NightGlow = 1.0f - (TimeOfDayHours - 5.5f);
	}
	NightGlow = FMath::Clamp(NightGlow, 0.0f, 1.0f);

	if (SkyLightActor.IsValid())
	{
		if (USkyLightComponent* SC = SkyLightActor->GetLightComponent())
		{
			// Raise ambient sky fill at night so roads, buildings, and characters stay crisp instead of pitch black
			SC->SetIntensity(FMath::Lerp(1.80f, 4.40f, NightGlow));
		}
	}

	if (PostProcessVol.IsValid())
	{
		// Adapt EV100 smoothly from bright daylight (8-12) down to atmospheric readable night (6.2-10.5)
		PostProcessVol->Settings.AutoExposureMinBrightness = FMath::Lerp(8.0f, 6.2f, NightGlow);
		PostProcessVol->Settings.AutoExposureMaxBrightness = FMath::Lerp(12.0f, 10.5f, NightGlow);
	}

	if (!VoxelWorldMPC)
	{
		VoxelWorldMPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/Voxel/MPC_VoxelWorld.MPC_VoxelWorld"));
	}
	if (VoxelWorldMPC && GetWorld())
	{
		UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), VoxelWorldMPC, TEXT("NightGlow"), NightGlow);
	}
}

void UHGEnvironmentSubsystem::DrawRainOverlayIfRaining(float DeltaTime)
{
	if (CurrentWeather != EHGWeatherType::Rain)
	{
		return;
	}
	UWorld* World = GetWorld();
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!World || !PlayerPawn)
	{
		return;
	}

	// Lightweight atmospheric rain streaks around the active player camera (zero GC pressure)
	const FVector Center = PlayerPawn->GetActorLocation();
	for (int32 i = 0; i < 48; ++i)
	{
		const float Rx = FMath::FRandRange(-1600.0f, 1600.0f);
		const float Ry = FMath::FRandRange(-1600.0f, 1600.0f);
		const float Rz = FMath::FRandRange(100.0f, 1200.0f);
		const FVector Top = Center + FVector(Rx, Ry, Rz);
		const FVector Bot = Top + FVector(-25.0f, 0.0f, -135.0f);
		DrawDebugLine(World, Top, Bot, FColor(175, 205, 235, 160), false, 0.05f, 0, 1.1f);
	}
}
