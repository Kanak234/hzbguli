// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGRadioSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGGameInstance.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundWaveProcedural.h"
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

	// Don't cache USoundWaveProcedural if it needs fresh audio queue; queue inside LoadSoundWaveFromWavFile.
	// Note: looping radio re-queues cleanly via OnAudioFinished or single-play PCM.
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
	// Serve decoded PCM from RAM cache when already loaded (avoids disk hits & silent consumed waves).
	if (const FHGDecodedWav* Cached = CachedPcm.Find(RelativePath))
	{
		if (Cached->SampleRate > 0 && Cached->NumChannels > 0 && Cached->PcmData.Num() > 0)
		{
			USoundWaveProcedural* SoundWave = NewObject<USoundWaveProcedural>(GetTransientPackage());
			SoundWave->SetSampleRate(Cached->SampleRate);
			SoundWave->NumChannels = Cached->NumChannels;
			SoundWave->Duration = static_cast<float>(Cached->PcmData.Num()) / (Cached->SampleRate * Cached->NumChannels * 2.0f);
			SoundWave->SoundGroup = SOUNDGROUP_Default;
			SoundWave->QueueAudio(Cached->PcmData.GetData(), Cached->PcmData.Num());
			return SoundWave;
		}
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

	// Proper RIFF/WAVE chunk parser (handles extra metadata chunks cleanly).
	if (RawWav.Num() <= 44 || FMemory::Memcmp(RawWav.GetData(), "RIFF", 4) != 0 || FMemory::Memcmp(RawWav.GetData() + 8, "WAVE", 4) != 0)
	{
		return nullptr;
	}

	uint16 NumChannels = 0;
	uint32 SampleRate = 0;
	uint16 BitsPerSample = 0;
	int32 DataOffset = -1;
	int32 PcmBytes = 0;

	int32 Offset = 12;
	while (Offset + 8 <= RawWav.Num())
	{
		const uint8* ChunkId = RawWav.GetData() + Offset;
		uint32 ChunkSize = 0;
		FMemory::Memcpy(&ChunkSize, RawWav.GetData() + Offset + 4, 4);
		const int32 PayloadOffset = Offset + 8;
		if (PayloadOffset + static_cast<int32>(ChunkSize) > RawWav.Num())
		{
			break;
		}
		if (FMemory::Memcmp(ChunkId, "fmt ", 4) == 0 && ChunkSize >= 16)
		{
			FMemory::Memcpy(&NumChannels, RawWav.GetData() + PayloadOffset + 2, 2);
			FMemory::Memcpy(&SampleRate, RawWav.GetData() + PayloadOffset + 4, 4);
			FMemory::Memcpy(&BitsPerSample, RawWav.GetData() + PayloadOffset + 14, 2);
		}
		else if (FMemory::Memcmp(ChunkId, "data", 4) == 0)
		{
			DataOffset = PayloadOffset;
			PcmBytes = static_cast<int32>(ChunkSize);
			break;
		}
		Offset = PayloadOffset + static_cast<int32>(ChunkSize) + (ChunkSize & 1u);
	}

	if (NumChannels == 0 || SampleRate == 0 || BitsPerSample != 16 || DataOffset < 0 || PcmBytes <= 0)
	{
		return nullptr;
	}

	FHGDecodedWav Entry;
	Entry.SampleRate = SampleRate;
	Entry.NumChannels = NumChannels;
	Entry.PcmData.Append(RawWav.GetData() + DataOffset, PcmBytes);
	const FHGDecodedWav& Stored = CachedPcm.Add(RelativePath, MoveTemp(Entry));

	// v1.2 FIX (BUG-008): Use USoundWaveProcedural instead of ConditionalPostLoad() on a raw USoundWave.
	// Why: UE 5.8 asserts (bIsStreaming || bHasResourceData) in SoundWave.cpp:5260 when a transient
	//      USoundWave has no cooked/compressed bulk data, crashing immediately on phone chimes/horns/radio.
	// Also allocate under TransientPackage so completed sounds GC cleanly during long play sessions.
	USoundWaveProcedural* SoundWave = NewObject<USoundWaveProcedural>(GetTransientPackage());
	SoundWave->SetSampleRate(Stored.SampleRate);
	SoundWave->NumChannels = Stored.NumChannels;
	SoundWave->Duration = static_cast<float>(Stored.PcmData.Num()) / (Stored.SampleRate * Stored.NumChannels * 2.0f);
	SoundWave->SoundGroup = SOUNDGROUP_Default;
	SoundWave->QueueAudio(Stored.PcmData.GetData(), Stored.PcmData.Num());
	return SoundWave;
}
