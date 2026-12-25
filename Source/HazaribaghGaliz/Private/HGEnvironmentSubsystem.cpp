// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGEnvironmentSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGGameInstance.h"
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
		// v2.1: Evening lasts longer (0.45x clock speed from 15:45 to 18:30) while day & night continue cycling!
		const bool bEveningHold = (TimeOfDayHours >= 15.75f && TimeOfDayHours <= 18.50f);
		const float SpeedMul = bEveningHold ? 0.45f : 1.0f;
		TimeOfDayHours = FMath::Fmod(TimeOfDayHours + DeltaTime * DayNightSpeedHoursPerSec * SpeedMul, 24.0f);
		float Delta = FMath::Abs(TimeOfDayHours - LastAppliedHours);
		Delta = FMath::Min(Delta, 24.0f - Delta); // wrap at midnight
		if (Delta >= 0.02f)
		{
			ApplyLightingAndAtmosphere();
		}
	}

	UpdateComicPostProcess();
	DrawRainOverlayIfRaining(DeltaTime);
}

void UHGEnvironmentSubsystem::UpdateComicPostProcess()
{
	UWorld* World = GetWorld();
	if (!World || !PostProcessVol.IsValid()) return;

	if (!bComicPPBound)
	{
		if (UMaterialInterface* ComicMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real3D/PostProcess/M_ComicPostProcess.M_ComicPostProcess")))
		{
			ComicPostProcessMID = UMaterialInstanceDynamic::Create(ComicMat, this);
			if (ComicPostProcessMID)
			{
				PostProcessVol->Settings.AddBlendable(ComicPostProcessMID, 1.0f);
				bComicPPBound = true;
				bLastComicEnabled = !true; // force initial write
			}
		}
		else
		{
			bComicPPBound = true; // don't spam LoadObject every frame if asset isn't imported yet
			return;
		}
	}

	bool bWantComic = true;
	if (const UHGGameInstance* GI = Cast<UHGGameInstance>(World->GetGameInstance()))
	{
		bWantComic = GI->UserSettings.bComicLook;
	}
	if (ComicPostProcessMID)
	{
		if (bWantComic != bLastComicEnabled)
		{
			ComicPostProcessMID->SetScalarParameterValue(TEXT("ComicEnabled"), bWantComic ? 1.0f : 0.0f);
			bLastComicEnabled = bWantComic;
		}
		// Drive 3 retro-future colour palettes continuously from time of day (morning / evening / night)
		const float H = TimeOfDayHours;
		float wNight = 0.0f;
		if (H >= 18.85f || H <= 5.45f) wNight = 1.0f;
		else if (H > 17.75f && H < 18.85f) wNight = (H - 17.75f) / 1.10f;
		else if (H > 5.45f && H < 6.45f) wNight = 1.0f - (H - 5.45f);

		const float wEvening = FMath::Clamp(1.0f - FMath::Abs(H - 16.95f) / 1.85f, 0.0f, 1.0f) * (1.0f - wNight * 0.7f);
		const float wMorning = FMath::Clamp(1.0f - wEvening - wNight, 0.0f, 1.0f);

		ComicPostProcessMID->SetScalarParameterValue(TEXT("PaletteMorning"), wMorning);
		ComicPostProcessMID->SetScalarParameterValue(TEXT("PaletteEvening"), wEvening);
		ComicPostProcessMID->SetScalarParameterValue(TEXT("PaletteNight"),   wNight);
	}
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
	const bool bIsDaytime = (TimeOfDayHours >= 5.75f && TimeOfDayHours <= 18.45f);
	// v2.0 Sunset band: peaks at 17:45 (pink / orange / violet sky & warm walls vs purple shadows)
	const float Dusk = FMath::Clamp(1.0f - FMath::Abs(TimeOfDayHours - 17.75f) / 1.15f, 0.0f, 1.0f);

	if (SunLightActor.IsValid())
	{
		if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(SunLightActor->GetLightComponent()))
		{
			// v2.0 Night: dim cool indigo moonlight so neon signs, shopfronts & streetlamps are the main light!
			float Intensity = 38.0f;
			FLinearColor Color(0.26f, 0.30f, 0.78f);

			if (bIsDaytime)
			{
				const float DayFrac = FMath::Clamp((TimeOfDayHours - 5.75f) / 12.70f, 0.0f, 1.0f);
				const float DayCurve = FMath::Sin(DayFrac * PI);
				// Balanced solar arc: warm golden-pink low angle at sunset (16 deg) & crisp sunny noon (62 deg)
				const float ElevDeg = FMath::Lerp(16.0f, 62.0f, DayCurve);
				const float SunYaw = FMath::Lerp(-110.0f, 36.0f, DayFrac);
				LightComp->SetAtmosphereSunLight(true);
				SunLightActor->SetActorRotation(FRotator(-ElevDeg, SunYaw, 0.0f));
				Intensity = FMath::Lerp(4300.0f, 6400.0f, DayCurve);
				Color = FMath::Lerp(FLinearColor(1.0f, 0.62f, 0.42f), FLinearColor(1.0f, 0.94f, 0.86f), FMath::Pow(DayCurve, 0.65f));
				Color = FMath::Lerp(Color, FLinearColor(1.0f, 0.56f, 0.52f), Dusk * 0.58f);
			}
			else
			{
				LightComp->SetAtmosphereSunLight(false);
				SunLightActor->SetActorRotation(FRotator(-58.0f, 140.0f, 0.0f));
				Intensity = 68.0f;
				Color = FLinearColor(0.32f, 0.38f, 0.88f);
			}

			if (CurrentWeather == EHGWeatherType::Rain)
			{
				Intensity *= bIsDaytime ? 0.65f : 0.75f;
				Color = FMath::Lerp(Color, FLinearColor(0.48f, 0.56f, 0.82f), 0.45f);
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
			float Density = 0.00024f;
			FLinearColor FogColor(0.58f, 0.78f, 0.98f);

			if (bIsDaytime)
			{
				FogColor = FLinearColor(0.58f, 0.78f, 0.96f);
				Density = 0.00032f;
			}
			else
			{
				// Rich indigo-violet night horizon so sky is NEVER pitch black!
				FogColor = FLinearColor(0.18f, 0.14f, 0.44f);
				Density = 0.0032f;
			}
			// Pink / orange / violet sunset sky haze + subtle indigo-violet night horizon glow (never pure black sky!)
			FogColor = FMath::Lerp(FogColor, FLinearColor(1.0f, 0.46f, 0.74f), Dusk * 0.94f);
			Density = FMath::Lerp(Density, 0.0034f, Dusk);
			if (CurrentWeather == EHGWeatherType::Rain)
			{
				Density = bIsDaytime ? 0.0018f : 0.0036f;
				FogColor = bIsDaytime ? FLinearColor(0.48f, 0.58f, 0.70f) : FLinearColor(0.20f, 0.16f, 0.48f);
			}
			else if (CurrentWeather == EHGWeatherType::Fog)
			{
				Density = 0.045f;
				FogColor = bIsDaytime ? FLinearColor(0.76f, 0.80f, 0.84f) : FLinearColor(0.18f, 0.20f, 0.36f);
			}

			FogComp->SetFogDensity(Density);
			FogComp->SetFogInscatteringColor(FogColor);
			FogComp->SetFogMaxOpacity(bIsDaytime ? 0.85f : 0.94f);
		}
	}

	// Drive emissive windows, streetlamps, SkyLight fill & Auto Exposure dynamically across day/sunset/night
	float NightGlow = 0.0f;
	if (TimeOfDayHours >= 18.65f || TimeOfDayHours <= 5.5f)
	{
		NightGlow = 1.0f;
	}
	else if (TimeOfDayHours > 17.1f && TimeOfDayHours < 18.65f)
	{
		NightGlow = (TimeOfDayHours - 17.1f) / 1.55f;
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
			// v2.1: Slightly lifted moody night sky & bounce so streets, shops & Rishi read clearly (08_neon_night fix!)
			const float BaseSky = FMath::Lerp(7.40f, 2.35f, NightGlow);
			SC->SetIntensity(FMath::Lerp(BaseSky, 7.60f, Dusk * (1.0f - NightGlow * 0.10f)));
			FLinearColor SkyTint = FMath::Lerp(FLinearColor(0.92f, 0.95f, 1.0f), FLinearColor(0.40f, 0.48f, 0.92f), NightGlow);
			SkyTint = FMath::Lerp(SkyTint, FLinearColor(1.0f, 0.56f, 0.74f), Dusk * 0.82f);
			SC->SetLightColor(SkyTint);
			SC->bLowerHemisphereIsBlack = true;
			FLinearColor BounceCol = FMath::Lerp(FLinearColor(0.50f, 0.52f, 0.56f), FLinearColor(0.11f, 0.14f, 0.28f), NightGlow);
			BounceCol = FMath::Lerp(BounceCol, FLinearColor(0.36f, 0.24f, 0.34f), Dusk * 0.85f);
			SC->SetLowerHemisphereColor(BounceCol);
		}
	}

	if (PostProcessVol.IsValid())
	{
		// v2.0 EV100 exposure: tight clamp (+/-0.15 EV) so night stays moody & readable without blowing out white/yellow!
		const float DayMid = 10.05f, DuskMid = 8.95f, NightMid = 7.75f;
		const float BaseMid = FMath::Lerp(DayMid, NightMid, NightGlow);
		const float Mid = FMath::Lerp(BaseMid, DuskMid, Dusk);
		FPostProcessSettings& PP = PostProcessVol->Settings;
		PP.AutoExposureMinBrightness = Mid - 0.15f;
		PP.AutoExposureMaxBrightness = Mid + 0.15f;
		PP.bOverride_AutoExposureSpeedUp = true;
		PP.AutoExposureSpeedUp = 2.0f;
		PP.bOverride_AutoExposureSpeedDown = true;
		PP.AutoExposureSpeedDown = 1.8f;

		PP.bOverride_BloomIntensity = true;
		PP.BloomIntensity = FMath::Lerp(0.24f, 0.65f, NightGlow);
		PP.bOverride_SceneFringeIntensity = true;
		PP.SceneFringeIntensity = FMath::Lerp(0.04f, 0.12f, NightGlow);
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = FMath::Lerp(0.12f, 0.36f, NightGlow);
		PP.bOverride_ColorGainShadows = true;
		const FVector4 DaySh(1.06f, 1.07f, 1.12f, 1.0f);
		const FVector4 DuskSh(1.04f, 0.84f, 1.24f, 1.0f);
		const FVector4 NightSh(0.84f, 0.86f, 1.26f, 1.0f);
		const FVector4 ShCol = FMath::Lerp(FMath::Lerp(DaySh, DuskSh, Dusk), NightSh, NightGlow * (1.0f - Dusk * 0.5f));
		PP.ColorGainShadows = ShCol;
		PP.bOverride_ColorOffsetShadows = true;
		const FVector4 DayOff(0.068f, 0.070f, 0.082f, 0.0f);
		const FVector4 DuskOff(0.038f, 0.024f, 0.054f, 0.0f);
		const FVector4 NightOff(0.042f, 0.046f, 0.074f, 0.0f);
		PP.ColorOffsetShadows = FMath::Lerp(FMath::Lerp(DayOff, DuskOff, Dusk), NightOff, NightGlow * (1.0f - Dusk * 0.45f));
		PP.bOverride_ColorGainHighlights = true;
		PP.ColorGainHighlights = FMath::Lerp(FVector4(1.02f, 1.00f, 0.97f, 1.0f), FVector4(1.08f, 0.90f, 1.04f, 1.0f), FMath::Max(Dusk * 0.85f, NightGlow));
		PP.bOverride_ColorSaturation = true;
		PP.ColorSaturation = FVector4(1.04f, 1.04f, 1.06f, 1.0f);
	}

	if (!VoxelWorldMPC)
	{
		VoxelWorldMPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/Voxel/MPC_VoxelWorld.MPC_VoxelWorld"));
	}
	if (VoxelWorldMPC && GetWorld())
	{
		UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), VoxelWorldMPC, TEXT("NightGlow"), NightGlow);
	}
	// v2.0 Real3D MPC: drives neon sign intensity, road wetness puddle sheen, and sunset grade smoothly!
	if (UMaterialParameterCollection* R3DMpc = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Real3D/Materials/MPC_Real3DWorld.MPC_Real3DWorld")))
	{
		if (GetWorld())
		{
			const float Wetness = (CurrentWeather == EHGWeatherType::Rain) ? 1.0f : (Dusk * 0.15f);
			UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), R3DMpc, TEXT("NightGlow"), FMath::Max(NightGlow * 1.45f, Dusk * 0.75f));
			UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), R3DMpc, TEXT("Wetness"), Wetness);
			UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), R3DMpc, TEXT("SunsetFactor"), Dusk);
		}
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
		if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))) RainISM->SetStaticMesh(Cyl);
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
