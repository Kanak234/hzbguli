// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGGameInstance.h"
#include "HazaribaghGaliz.h"
#include "HGStorySubsystem.h"
#include "HGPartySubsystem.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameUserSettings.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformMemory.h"
#include "HAL/IConsoleManager.h"
#include "TextureResource.h"

void UHGGameInstance::Init()
{
	Super::Init();

	// Load KP Orbit Watermark and Splash artwork directly from staged Content/Data/ (or project Data/)
	// Why: Guarantees branding assets appear cleanly in both Editor and Packaged Shipping builds.
	KPLogoTexture = LoadPNGFromDataDir(TEXT("T_KP_LogoMark.png"));
	SplashTexture = LoadPNGFromDataDir(TEXT("T_Splash_Hazaribagh.png"));

	// Load persisted settings from slot 99 if present; otherwise auto-detect preset for this PC!
	if (UGameplayStatics::DoesSaveGameExist(TEXT("HG_Settings"), 0))
	{
		if (UHGSaveGame* SettingsSave = Cast<UHGSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("HG_Settings"), 0)))
		{
			UserSettings = SettingsSave->Settings;
			if (UserSettings.SettingsVersion < 2)
			{
				UserSettings.bVSync = true;
				UserSettings.SettingsVersion = 2;
			}
			if (UserSettings.SettingsVersion < 3)
			{
				// v1.2 migration: Ollama OFF by default; clamp render scale cleanly.
				UserSettings.bEnableOllama = false;
				if (UserSettings.RenderScalePercent < 55.0f || UserSettings.RenderScalePercent > 100.0f)
				{
					UserSettings.RenderScalePercent = (UserSettings.GraphicsPreset == 0) ? 65.0f : (UserSettings.GraphicsPreset == 1 ? 80.0f : 100.0f);
				}
				UserSettings.SettingsVersion = 3;
			}
		}
	}
	else
	{
		// First launch auto-detect based on physical RAM & GPU adapter.
		const FPlatformMemoryStats Mem = FPlatformMemory::GetStats();
		const float RamGB = static_cast<float>(Mem.TotalPhysical) / (1024.0f * 1024.0f * 1024.0f);
		const FString GpuName = FPlatformMisc::GetPrimaryGPUBrand();
		const bool bIntegrated = GpuName.Contains(TEXT("Intel")) || GpuName.Contains(TEXT("UHD")) ||
			GpuName.Contains(TEXT("Iris")) || GpuName.Contains(TEXT("Radeon(TM) Graphics")) || RamGB < 10.0f;
		if (bIntegrated)
		{
			UserSettings.GraphicsPreset = 0;
			UserSettings.RenderScalePercent = 65.0f;
			UserSettings.FrameRateLimit = 30;
		}
		else if (RamGB < 15.0f)
		{
			UserSettings.GraphicsPreset = 1;
			UserSettings.RenderScalePercent = 80.0f;
			UserSettings.FrameRateLimit = 60;
		}
		else
		{
			UserSettings.GraphicsPreset = 2;
			UserSettings.RenderScalePercent = 100.0f;
			UserSettings.FrameRateLimit = 60;
		}
		UserSettings.bEnableOllama = false;
		UserSettings.bVSync = true;
		UserSettings.SettingsVersion = 3;
		UE_LOG(LogHG, Log, TEXT("First-launch auto-detect: RAM=%.1fGB GPU=%s -> Preset=%d Scale=%.0f%% FPS=%d"),
			RamGB, *GpuName, UserSettings.GraphicsPreset, UserSettings.RenderScalePercent, UserSettings.FrameRateLimit);
	}
	UserSettings.SettingsVersion = 3;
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

	SaveObj->SaveVersion = 2;
	SaveObj->SaveTimestamp = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M"));
	SaveObj->CurrentMissionIndex = PendingMissionIndex;
	SaveObj->CurrentStageIndex = PendingStageIndex;
	SaveObj->CompletedMissionIds = CompletedMissionIds;
	SaveObj->PlayerCashINR = PlayerCashINR;
	SaveObj->Settings = UserSettings;
	if (UWorld* W = GetWorld())
	{
		if (UHGPartySubsystem* Party = W->GetSubsystem<UHGPartySubsystem>())
		{
			Party->SavePartyStateTo(SaveObj->ActiveHeroId, SaveObj->RishiState, SaveObj->KishuState);
		}
	}

	const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveObj, GetSlotName(SlotIndex), 0);
	UE_LOG(LogHG, Log, TEXT("SaveGame v2 slot %d -> %s (Mission %d, ActiveHero=%d)"),
		SlotIndex, bSaved ? TEXT("OK") : TEXT("FAIL"), PendingMissionIndex + 1, (int32)SaveObj->ActiveHeroId);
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

	// Legacy v1 save compatibility: if RishiState wasn't populated, seed it from PlayerLocation/Rotation!
	FHGHeroSaveData RishiLoad = Loaded->RishiState;
	FHGHeroSaveData KishuLoad = Loaded->KishuState;
	EHGHeroId TargetActive = (Loaded->SaveVersion >= 2) ? Loaded->ActiveHeroId : EHGHeroId::Rishi;
	if (!RishiLoad.bValid)
	{
		RishiLoad.bValid = true;
		RishiLoad.Location = Loaded->PlayerLocation;
		RishiLoad.Rotation = Loaded->PlayerRotation;
		RishiLoad.Health = 100.0f;
		RishiLoad.Armor = 50.0f;
	}

	// Apply immediately if already inside active gameplay world
	if (UWorld* World = GetWorld())
	{
		if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>())
		{
			Story->StartMissionByIndex(PendingMissionIndex, PendingStageIndex);
		}
		if (UHGPartySubsystem* Party = World->GetSubsystem<UHGPartySubsystem>())
		{
			AHGPlayerController* PC = Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(World, 0));
			Party->ApplyPartyStateFrom(TargetActive, RishiLoad, KishuLoad, PC);
			if (AHGPlayerCharacter* ActiveH = Party->GetActiveHero())
			{
				ActiveH->SetCashINR(PlayerCashINR);
			}
		}
		else if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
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
	UserSettings.GraphicsPreset = FMath::Clamp(UserSettings.GraphicsPreset, 0, 3);
	UserSettings.RenderScalePercent = FMath::Clamp(UserSettings.RenderScalePercent, 60.0f, 100.0f);

	if (UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const int32 Q = UserSettings.GraphicsPreset;
		GUS->SetOverallScalabilityLevel(Q);
		// v1.2 FIX: Respect user/preset RenderScale (60..100%) instead of forcing 100% when <50%.
		GUS->ScalabilityQuality.ResolutionQuality = UserSettings.RenderScalePercent;
		GUS->SetVSyncEnabled(UserSettings.bVSync);
		GUS->SetFrameRateLimit(static_cast<float>(UserSettings.FrameRateLimit));
		GUS->ApplySettings(false);

		// Explicitly toggle Lumen, VSM, Volumetric Fog, and ScreenPercentage for real Low-end wins.
		if (IConsoleVariable* CVarSP = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
		{
			CVarSP->Set(UserSettings.RenderScalePercent, ECVF_SetByGameSetting);
		}
		if (IConsoleVariable* CVarGI = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod")))
		{
			CVarGI->Set(Q >= 2 ? 1 : 0, ECVF_SetByGameSetting);
		}
		if (IConsoleVariable* CVarRefl = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ReflectionMethod")))
		{
			CVarRefl->Set(Q >= 2 ? 1 : (Q == 1 ? 2 : 0), ECVF_SetByGameSetting);
		}
		if (IConsoleVariable* CVarVSM = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable")))
		{
			CVarVSM->Set(Q >= 2 ? 1 : 0, ECVF_SetByGameSetting);
		}
		if (IConsoleVariable* CVarVFog = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VolumetricFog")))
		{
			CVarVFog->Set(Q >= 2 ? 1 : 0, ECVF_SetByGameSetting);
		}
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
