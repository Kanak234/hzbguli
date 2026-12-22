// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGRadioSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGGameInstance.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void UHGRadioSubsystem::CycleStation(UWorld* WorldContext)
{
	const uint8 NextVal = (static_cast<uint8>(CurrentStation) + 1) % 4;
	SetStation(WorldContext, static_cast<EHGRadioStation>(NextVal));
}

void UHGRadioSubsystem::StopRadio()
{
	if (ActiveAudioComp)
	{
		ActiveAudioComp->Stop();
		ActiveAudioComp = nullptr;
	}
	CurrentStation = EHGRadioStation::Off;
}

void UHGRadioSubsystem::SetStation(UWorld* WorldContext, EHGRadioStation NewStation)
{
	StopRadio();
	CurrentStation = NewStation;

	if (CurrentStation == EHGRadioStation::Off || !WorldContext)
	{
		return;
	}

	FString FileRel;
	switch (CurrentStation)
	{
	case EHGRadioStation::JheelFM:    FileRel = TEXT("Audio/Radio_JheelFM.wav"); break;
	case EHGRadioStation::GaliBeats:  FileRel = TEXT("Audio/Radio_GaliBeats.wav"); break;
	case EHGRadioStation::CanaryRock: FileRel = TEXT("Audio/Radio_CanaryRock.wav"); break;
	default: return;
	}

	USoundWave* Wave = LoadSoundWaveFromWavFile(FileRel);
	if (!Wave)
	{
		return;
	}

	float Vol = 0.7f;
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		Vol = GI->UserSettings.MasterVolume * GI->UserSettings.RadioVolume;
	}

	Wave->bLooping = true;
	ActiveAudioComp = UGameplayStatics::SpawnSound2D(WorldContext, Wave, FMath::Clamp(Vol, 0.0f, 1.0f));
}

FString UHGRadioSubsystem::GetCurrentStationTitle() const
{
	switch (CurrentStation)
	{
	case EHGRadioStation::JheelFM:    return TEXT("91.4 Jheel NeuroFM"); // v1.1 2172 rebrand
	case EHGRadioStation::GaliBeats:  return TEXT("104.2 Gali Synthwave");
	case EHGRadioStation::CanaryRock: return TEXT("88.8 Canary Chrome Rock");
	default:                          return TEXT("Radio Off");
	}
}

FString UHGRadioSubsystem::GetCurrentTrackSubtitle() const
{
	switch (CurrentStation)
	{
	case EHGRadioStation::JheelFM:    return TEXT("Naina live: \"Combine Ka Kaccha Chittha\" + neon lo-fi (pirate netcast)");
	case EHGRadioStation::GaliBeats:  return TEXT("MC Hazaribagh: \"2172 Gali Mein Bhaukal\" (Original Synthwave)");
	case EHGRadioStation::CanaryRock: return TEXT("Canary Echoes: \"Relay Tower Overdrive\" (Original Riff)");
	default:                          return TEXT("");
	}
}

USoundWave* UHGRadioSubsystem::LoadSoundWaveFromWavFile(const FString& RelativePath)
{
	if (TObjectPtr<USoundWave>* Found = CachedWaves.Find(RelativePath))
	{
		return *Found;
	}

	TArray<FString> Candidates;
	Candidates.Add(FPaths::ProjectContentDir() / TEXT("Data") / RelativePath);
	Candidates.Add(FPaths::ProjectDir() / TEXT("Data") / RelativePath);

	TArray<uint8> RawWav;
	for (const FString& Path : Candidates)
	{
		if (FFileHelper::LoadFileToArray(RawWav, *Path))
		{
			break;
		}
	}

	// Minimal PCM WAV parser (44-byte RIFF/WAVE header, 16-bit mono/stereo)
	if (RawWav.Num() <= 44)
	{
		return nullptr;
	}

	const uint16 NumChannels = *reinterpret_cast<const uint16*>(&RawWav[22]);
	const uint32 SampleRate = *reinterpret_cast<const uint32*>(&RawWav[24]);
	const uint16 BitsPerSample = *reinterpret_cast<const uint16*>(&RawWav[34]);
	const int32 DataOffset = 44;
	const int32 PcmBytes = RawWav.Num() - DataOffset;
	if (NumChannels == 0 || SampleRate == 0 || BitsPerSample != 16 || PcmBytes <= 0)
	{
		return nullptr;
	}

	USoundWave* SoundWave = NewObject<USoundWave>(this);
	SoundWave->LoadingBehavior = ESoundWaveLoadingBehavior::ForceInline;
	SoundWave->SetSampleRate(SampleRate);
	SoundWave->NumChannels = NumChannels;
	SoundWave->Duration = static_cast<float>(PcmBytes) / (SampleRate * NumChannels * 2.0f);
	SoundWave->RawPCMDataSize = PcmBytes;
	SoundWave->RawPCMData = static_cast<uint8*>(FMemory::Malloc(PcmBytes));
	FMemory::Memcpy(SoundWave->RawPCMData, RawWav.GetData() + DataOffset, PcmBytes);
	SoundWave->SoundGroup = SOUNDGROUP_Default;
	// Resolve LoadingBehavior and FSoundWaveProxy on GameThread so AudioMixer workers never assert IsInGameThread()
	SoundWave->SetFlags(RF_NeedPostLoad);
	SoundWave->ConditionalPostLoad();

	CachedWaves.Add(RelativePath, SoundWave);
	return SoundWave;
}
