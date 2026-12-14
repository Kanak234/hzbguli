// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGEnvironmentSubsystem.h"
#include "HazaribaghGaliz.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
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
			SunLightActor->SetActorRotation(FRotator(-SunPitch, -45.0f, 0.0f));

			float Intensity = 3500.0f; // Moonlight baseline calibrated for EV100 8-12
			FLinearColor Color(0.55f, 0.68f, 1.0f);

			if (bIsDaytime)
			{
				const float DayCurve = FMath::Sin(((TimeOfDayHours - 6.0f) / 12.5f) * PI);
				Intensity = FMath::Lerp(19000.0f, 36000.0f, DayCurve);
				// Warm golden sunrise/sunset transitioning to crisp midday sun
				Color = FMath::Lerp(FLinearColor(1.0f, 0.74f, 0.48f), FLinearColor(1.0f, 0.96f, 0.88f), DayCurve);
			}

			if (CurrentWeather == EHGWeatherType::Rain)
			{
				Intensity *= 0.45f;
				Color = FMath::Lerp(Color, FLinearColor(0.62f, 0.70f, 0.82f), 0.55f);
			}
			else if (CurrentWeather == EHGWeatherType::Fog)
			{
				Intensity *= 0.60f;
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
			float Density = 0.008f;
			FLinearColor FogColor(0.68f, 0.78f, 0.92f);

			if (!bIsDaytime)
			{
				FogColor = FLinearColor(0.08f, 0.11f, 0.18f);
				Density = 0.012f;
			}
			if (CurrentWeather == EHGWeatherType::Rain)
			{
				Density = 0.024f;
				FogColor = bIsDaytime ? FLinearColor(0.45f, 0.52f, 0.60f) : FLinearColor(0.06f, 0.08f, 0.13f);
			}
			else if (CurrentWeather == EHGWeatherType::Fog)
			{
				Density = 0.065f;
				FogColor = bIsDaytime ? FLinearColor(0.76f, 0.80f, 0.84f) : FLinearColor(0.14f, 0.17f, 0.22f);
			}

			FogComp->SetFogDensity(Density);
			FogComp->SetFogInscatteringColor(FogColor);
		}
	}

	// Drive emissive windows, streetlamps & shop signs cleanly across sunset/night (17:30 -> 06:30)
	if (!VoxelWorldMPC)
	{
		VoxelWorldMPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/Voxel/MPC_VoxelWorld.MPC_VoxelWorld"));
	}
	if (VoxelWorldMPC && GetWorld())
	{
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
		UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), VoxelWorldMPC, TEXT("NightGlow"), FMath::Clamp(NightGlow, 0.0f, 1.0f));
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
