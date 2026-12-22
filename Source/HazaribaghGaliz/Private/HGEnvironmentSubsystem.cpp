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
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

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
		float Delta = FMath::Abs(TimeOfDayHours - LastAppliedHours);
		Delta = FMath::Min(Delta, 24.0f - Delta); // wrap at midnight
		if (Delta >= 0.02f)
		{
			ApplyLightingAndAtmosphere();
		}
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
	LastAppliedHours = TimeOfDayHours;
	// Convert 24h clock into solar pitch angle (-180 deg midnight -> -90 noon -> 0 sunset)
	const float NormalizedDay = TimeOfDayHours / 24.0f;
	const float SunPitch = (NormalizedDay * 360.0f) - 90.0f;
	const bool bIsDaytime = (TimeOfDayHours >= 6.0f && TimeOfDayHours <= 18.5f);
	// v1.2.1: neon sunset. 1.0 at 18:10, fading out by about 16:30 and 19:50 -> pink/orange sky haze.
	const float Dusk = FMath::Clamp(1.0f - FMath::Abs(TimeOfDayHours - 18.17f) / 1.67f, 0.0f, 1.0f);

	if (SunLightActor.IsValid())
	{
		if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(SunLightActor->GetLightComponent()))
		{
			float Intensity = 380.0f; // Deep indigo moonlight so dark skyline + neon rooflines pop
			FLinearColor Color(0.28f, 0.24f, 0.85f);

			if (bIsDaytime)
			{
				LightComp->SetAtmosphereSunLight(true);
				SunLightActor->SetActorRotation(FRotator(-SunPitch, -45.0f, 0.0f));
				const float DayCurve = FMath::Sin(((TimeOfDayHours - 6.0f) / 12.5f) * PI);
				Intensity = FMath::Lerp(6500.0f, 9200.0f, DayCurve);
				// Balanced warm daylight without washing out voxel grass/buildings to pure white
				Color = FMath::Lerp(FLinearColor(1.0f, 0.66f, 0.38f), FLinearColor(1.0f, 0.94f, 0.86f), DayCurve);
			}
			else
			{
				// High overhead moonlight so walls aren't blasted with harsh sideways shadows at night
				LightComp->SetAtmosphereSunLight(false);
				SunLightActor->SetActorRotation(FRotator(-74.0f, 135.0f, 0.0f));
				Color = FLinearColor(0.28f, 0.24f, 0.85f); // deep indigo 2172 moonlight matching logo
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

			Color = FMath::Lerp(Color, FLinearColor(1.0f, 0.42f, 0.36f), bIsDaytime ? Dusk * 0.7f : 0.0f);
			LightComp->SetIntensity(Intensity);
			LightComp->SetLightColor(Color);
		}
	}

	if (HeightFogActor.IsValid())
	{
		if (UExponentialHeightFogComponent* FogComp = HeightFogActor->GetComponent())
		{
			float Density = 0.00018f;
			FLinearColor FogColor(0.68f, 0.78f, 0.92f);

			if (bIsDaytime)
			{
				// v1.1 2172: faint teal smog haze over the voxel skyline in daytime
				FogColor = FLinearColor(0.55f, 0.72f, 0.78f);
				Density = 0.00035f;
			}
			else
			{
				// v1.1 2172 night: deep violet smog that the cyan/magenta neon glows through
				FogColor = FLinearColor(0.16f, 0.05f, 0.26f);
				Density = 0.0016f;
			}
			FogColor = FMath::Lerp(FogColor, FLinearColor(0.95f, 0.30f, 0.46f), Dusk * 0.8f);
			Density = FMath::Lerp(Density, 0.0020f, Dusk);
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
			// Crisp daylight sky fill without whiteout; deep indigo night matching HG 2172 logo
			SC->SetIntensity(FMath::Lerp(2.60f, 0.95f, NightGlow)); // v1.2.1: 1.85/0.55 left shadows black
		}
	}

	if (PostProcessVol.IsValid())
	{
		// v1.2 anti-flicker + exposure fix: raise DayMid to 9.35 EV so daylight grass/roads/buildings
		// stop washing out white; keep narrow +-0.45 EV window so auto-exposure never pumps.
		const float DayMid = 9.35f, NightMid = 7.5f; // v1.2.1: night/dusk ~0.45 EV brighter, streets were too dark
		const float Mid = FMath::Lerp(DayMid, NightMid, NightGlow);
		FPostProcessSettings& PP = PostProcessVol->Settings;
		PP.AutoExposureMinBrightness = Mid - 0.45f;
		PP.AutoExposureMaxBrightness = Mid + 0.45f;
		PP.bOverride_AutoExposureSpeedUp = true;
		PP.AutoExposureSpeedUp = 0.8f;
		PP.bOverride_AutoExposureSpeedDown = true;
		PP.AutoExposureSpeedDown = 0.6f;

		// v1.2 "2172" grade: crisp neon bloom without blinding road glare, cool indigo shadows
		PP.bOverride_BloomIntensity = true;
		PP.BloomIntensity = FMath::Lerp(0.35f, 0.88f, NightGlow);
		PP.bOverride_SceneFringeIntensity = true;
		PP.SceneFringeIntensity = 0.35f;
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = 0.38f;
		PP.bOverride_ColorGainShadows = true;
		PP.ColorGainShadows = FVector4(0.92f, 0.96f, 1.10f, 1.0f);   // cool teal shadows
		PP.bOverride_ColorGainHighlights = true;
		PP.ColorGainHighlights = FVector4(1.06f, 0.97f, 1.04f, 1.0f); // warm magenta highlights
		PP.bOverride_ColorSaturation = true;
		PP.ColorSaturation = FVector4(1.12f, 1.12f, 1.12f, 1.0f);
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
	UWorld* World = GetWorld();
	const bool bRaining = (CurrentWeather == EHGWeatherType::Rain);
	if (!bRaining)
	{
		if (RainHolderActor) RainHolderActor->SetActorHiddenInGame(true);
		return;
	}
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	if (!PC || !PC->PlayerCameraManager) return;

	// Lazy-create: one holder actor + one ISM with 90 thin 1.3 m streaks (one draw call).
	if (!RainHolderActor)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		RainHolderActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
		if (!RainHolderActor) return;
		USceneComponent* Root = NewObject<USceneComponent>(RainHolderActor);
		RainHolderActor->SetRootComponent(Root);
		Root->RegisterComponent();
		RainISM = NewObject<UInstancedStaticMeshComponent>(RainHolderActor);
		RainISM->SetupAttachment(Root);
		if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))) RainISM->SetStaticMesh(Cube);
		RainISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		RainISM->SetCastShadow(false);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_CharacterBlock.MV_CharacterBlock")))
		{
			if (UMaterialInstanceDynamic* Dyn = RainISM->CreateAndSetMaterialInstanceDynamicFromMaterial(0, Base))
			{
				Dyn->SetVectorParameterValue(TEXT("BlockTint"), FLinearColor(0.55f, 0.75f, 1.0f));
			}
		}
		RainISM->RegisterComponent();
		RainOffsets.Reset();
		for (int32 i = 0; i < 90; ++i)
		{
			const FVector Off(FMath::FRandRange(-1600.f, 1600.f), FMath::FRandRange(-1600.f, 1600.f), FMath::FRandRange(-200.f, 1200.f));
			RainOffsets.Add(Off);
			RainISM->AddInstance(FTransform(FRotator(0.f, 0.f, 8.f), Off, FVector(0.012f, 0.012f, 1.3f)));
		}
	}

	RainHolderActor->SetActorHiddenInGame(false);
	RainHolderActor->SetActorLocation(PC->PlayerCameraManager->GetCameraLocation());
	// Fall at ~12 m/s, wrap back to the top -> continuous rain around the camera
	for (int32 i = 0; i < RainOffsets.Num(); ++i)
	{
		RainOffsets[i].Z -= 1200.0f * DeltaTime;
		if (RainOffsets[i].Z < -250.0f) RainOffsets[i].Z += 1450.0f;
		RainISM->UpdateInstanceTransform(i, FTransform(FRotator(0.f, 0.f, 8.f), RainOffsets[i], FVector(0.012f, 0.012f, 1.3f)),
			false, i == RainOffsets.Num() - 1, true);
	}
}
