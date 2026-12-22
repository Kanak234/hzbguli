// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGGameInstance.h"
#include "HazaribaghGaliz.h"
#include "HGStorySubsystem.h"
#include "HGPlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameUserSettings.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"

void UHGGameInstance::Init()
{
	Super::Init();

	// Load KP Orbit Watermark and Splash artwork directly from staged Content/Data/ (or project Data/)
	// Why: Guarantees branding assets appear cleanly in both Editor and Packaged Shipping builds.
	KPLogoTexture = LoadPNGFromDataDir(TEXT("T_KP_LogoMark.png"));
	SplashTexture = LoadPNGFromDataDir(TEXT("T_Splash_Hazaribagh.png"));

	// Load persisted settings from slot 99 if present
	if (UGameplayStatics::DoesSaveGameExist(TEXT("HG_Settings"), 0))
	{
		if (UHGSaveGame* SettingsSave = Cast<UHGSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("HG_Settings"), 0)))
		{
			UserSettings = SettingsSave->Settings;
			// v1.1 migration: saves from v1.0 had VSync off (tearing = perceived flicker). Turn it on once.
			if (UserSettings.SettingsVersion < 2)
			{
				UserSettings.bVSync = true;
				UserSettings.SettingsVersion = 2;
			}
		}
	}
	UserSettings.SettingsVersion = 2;
	ApplyAndSaveSettings(UserSettings);
}

FString UHGGameInstance::GetSlotName(int32 SlotIndex) const
{
	return FString::Printf(TEXT("HG_SaveSlot_%d"), FMath::Clamp(SlotIndex, 0, 2));
}

bool UHGGameInstance::SaveGameToSlotIndex(int32 SlotIndex)
{
	UHGSaveGame* SaveObj = Cast<UHGSaveGame>(UGameplayStatics::CreateSaveGameObject(UHGSaveGame::StaticClass()));
	if (!SaveObj)
	{
		return false;
	}

	// Pull live progress from StorySubsystem and PlayerCharacter if world exists
	if (UWorld* World = GetWorld())
	{
		if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>())
		{
			PendingMissionIndex = Story->GetCurrentMissionIndex();
			PendingStageIndex = Story->GetCurrentStageIndex();
			CompletedMissionIds = Story->GetCompletedMissionIds();
		}
		if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
		{
			SaveObj->PlayerLocation = Pawn->GetActorLocation();
			SaveObj->PlayerRotation = Pawn->GetActorRotation();
			if (AHGPlayerCharacter* HGPlayer = Cast<AHGPlayerCharacter>(Pawn))
			{
				PlayerCashINR = HGPlayer->GetCashINR();
			}
		}
	}

	SaveObj->SaveTimestamp = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M"));
	SaveObj->CurrentMissionIndex = PendingMissionIndex;
	SaveObj->CurrentStageIndex = PendingStageIndex;
	SaveObj->CompletedMissionIds = CompletedMissionIds;
	SaveObj->PlayerCashINR = PlayerCashINR;
	SaveObj->Settings = UserSettings;

	const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveObj, GetSlotName(SlotIndex), 0);
	UE_LOG(LogHG, Log, TEXT("SaveGame slot %d -> %s (Mission %d)"), SlotIndex, bSaved ? TEXT("OK") : TEXT("FAIL"), PendingMissionIndex + 1);
	return bSaved;
}

bool UHGGameInstance::LoadGameFromSlotIndex(int32 SlotIndex)
{
	const FString SlotName = GetSlotName(SlotIndex);
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return false;
	}

	UHGSaveGame* Loaded = Cast<UHGSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Loaded)
	{
		return false;
	}

	PendingMissionIndex = Loaded->CurrentMissionIndex;
	PendingStageIndex = Loaded->CurrentStageIndex;
	CompletedMissionIds = Loaded->CompletedMissionIds;
	PlayerCashINR = Loaded->PlayerCashINR;
	PendingLoadLocation = Loaded->PlayerLocation;
	PendingLoadRotation = Loaded->PlayerRotation;
	bHasPendingLoadTransform = true;
	bHasStartedGame = true;

	// Apply immediately if already inside active gameplay world
	if (UWorld* World = GetWorld())
	{
		if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>())
		{
			Story->StartMissionByIndex(PendingMissionIndex, PendingStageIndex);
		}
		if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
		{
			Pawn->SetActorLocationAndRotation(PendingLoadLocation, PendingLoadRotation, false, nullptr, ETeleportType::TeleportPhysics);
			if (AHGPlayerCharacter* HGPlayer = Cast<AHGPlayerCharacter>(Pawn))
			{
				HGPlayer->SetCashINR(PlayerCashINR);
			}
		}
	}
	return true;
}

bool UHGGameInstance::DoesSaveSlotExist(int32 SlotIndex) const
{
	return UGameplayStatics::DoesSaveGameExist(GetSlotName(SlotIndex), 0);
}

FString UHGGameInstance::GetSaveSlotSummary(int32 SlotIndex) const
{
	const FString SlotName = GetSlotName(SlotIndex);
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return TEXT("Empty Slot");
	}
	if (UHGSaveGame* Loaded = Cast<UHGSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)))
	{
		return FString::Printf(TEXT("Mission %d/36 | Rs %d | %s"),
			Loaded->CurrentMissionIndex + 1, Loaded->PlayerCashINR, *Loaded->SaveTimestamp);
	}
	return TEXT("Saved Game");
}

void UHGGameInstance::ApplyAndSaveSettings(const FHGUserSettingsData& NewSettings)
{
	UserSettings = NewSettings;

	if (UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const int32 Q = FMath::Clamp(UserSettings.GraphicsPreset, 0, 3);
		GUS->SetOverallScalabilityLevel(Q);
		if (GUS->ScalabilityQuality.ResolutionQuality < 50.0f)
		{
			GUS->ScalabilityQuality.ResolutionQuality = 100.0f;
		}
		GUS->SetVSyncEnabled(UserSettings.bVSync);
		GUS->SetFrameRateLimit(60.0f);
		GUS->ApplySettings(false);
	}

	if (UHGSaveGame* SettingsSave = Cast<UHGSaveGame>(UGameplayStatics::CreateSaveGameObject(UHGSaveGame::StaticClass())))
	{
		SettingsSave->Settings = UserSettings;
		UGameplayStatics::SaveGameToSlot(SettingsSave, TEXT("HG_Settings"), 0);
	}
}

UTexture2D* UHGGameInstance::LoadPNGFromDataDir(const FString& RelativeFileName)
{
	TArray<FString> CandidatePaths;
	CandidatePaths.Add(FPaths::ProjectContentDir() / TEXT("Data") / RelativeFileName);
	CandidatePaths.Add(FPaths::ProjectDir() / TEXT("Data") / RelativeFileName);

	TArray<uint8> RawBytes;
	FString FoundPath;
	for (const FString& Path : CandidatePaths)
	{
		if (FFileHelper::LoadFileToArray(RawBytes, *Path))
		{
			FoundPath = Path;
			break;
		}
	}
	if (RawBytes.Num() == 0)
	{
		UE_LOG(LogHG, Warning, TEXT("Could not load PNG %s from Data directories."), *RelativeFileName);
		return nullptr;
	}

	IImageWrapperModule& ImgMod = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
	TSharedPtr<IImageWrapper> Wrapper = ImgMod.CreateImageWrapper(EImageFormat::PNG);
	if (!Wrapper.IsValid() || !Wrapper->SetCompressed(RawBytes.GetData(), RawBytes.Num()))
	{
		return nullptr;
	}

	TArray<uint8> UncompressedBGRA;
	if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, UncompressedBGRA))
	{
		return nullptr;
	}

	const int32 W = Wrapper->GetWidth();
	const int32 H = Wrapper->GetHeight();
	UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
	{
		return nullptr;
	}

	void* TexData = Tex->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(TexData, UncompressedBGRA.GetData(), UncompressedBGRA.Num());
	Tex->GetPlatformData()->Mips[0].BulkData.Unlock();
	Tex->SRGB = true;
	Tex->UpdateResource();

	UE_LOG(LogHG, Log, TEXT("Loaded branding texture %s (%dx%d)"), *FoundPath, W, H);
	return Tex;
}
