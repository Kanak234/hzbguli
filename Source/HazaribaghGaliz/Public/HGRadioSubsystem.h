// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HGTypes.h"
#include "HGRadioSubsystem.generated.h"

class UAudioComponent;
class USoundWave;

/**
 * Original in-vehicle radio station manager for Hazaribagh Galiz.
 * Why: Adds authentic open-world atmosphere while driving autos, bikes, cars, or buses.
 * Flow: Triggered by player pressing [R] inside AHGVehicleBase or exiting vehicle.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGRadioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Radio")
	void CycleStation(UWorld* WorldContext);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Radio")
	void StopRadio();

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Radio")
	void SetStation(UWorld* WorldContext, EHGRadioStation NewStation);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Radio")
	EHGRadioStation GetCurrentStation() const { return CurrentStation; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Radio")
	FString GetCurrentStationTitle() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Radio")
	FString GetCurrentTrackSubtitle() const;

	// Helper to load WAV files generated in Data/Audio/ at runtime if not yet cooked as SoundWave
	USoundWave* LoadSoundWaveFromWavFile(const FString& RelativePath);

private:
	EHGRadioStation CurrentStation = EHGRadioStation::Off;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveAudioComp = nullptr;

	// Cached raw 16-bit PCM bytes so repeated horn/chime/radio plays avoid disk I/O and
	// hand out a fresh USoundWaveProcedural (consumed queues would otherwise play silently on reuse).
	struct FHGDecodedWav
	{
		uint32 SampleRate = 0;
		uint16 NumChannels = 0;
		TArray<uint8> PcmData;
	};
	TMap<FString, FHGDecodedWav> CachedPcm;
};
