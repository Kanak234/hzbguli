// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HGUISystem.generated.h"

class UButton;
class UTextBlock;
class UImage;
class UVerticalBox;
class UScrollBox;

/**
 * Shared UMG styling & helper builder for C++-constructed menus.
 * Why: Constructing all UMG menus programmatically in C++ eliminates broken Blueprint
 *      widget binding references and ensures consistent theme across Splash, Menus, and Demo Panel.
 */
namespace HGUIStyle
{
	UButton* MakeStyledButton(UUserWidget* Owner, UVerticalBox* Parent, const FString& Label, const FLinearColor& BgColor = FLinearColor(0.14f, 0.19f, 0.28f, 0.95f));
	UTextBlock* MakeText(UUserWidget* Owner, const FString& Text, int32 FontSize, const FLinearColor& Color = FLinearColor::White);
}

/**
 * Startup Splash Screen displaying the KP Orbit Watermark, Team Wanted Level AI,
 * and © OpenStreetMap contributors (ODbL) attribution.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGSplashWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};

/**
 * In-Game HUD Overlay containing the KP Orbit Watermark (T_KP_LogoMark)
 * pinned small in the bottom-right corner of the screen.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGInGameOverlayWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};

/**
 * Main Menu featuring Free Roam Simulator first, Story Mode (5 Chapters / 28 Missions),
 * Load Game, Settings, and Credits.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void RefreshMenuState();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION() void OnClickFreeRoam();
	UFUNCTION() void OnClickStoryNew();
	UFUNCTION() void OnClickStoryContinue();
	UFUNCTION() void OnClickMissionSelect();
	UFUNCTION() void OnClickLoadSlot1();
	UFUNCTION() void OnClickSettings();
	UFUNCTION() void OnClickCredits();
	UFUNCTION() void OnClickQuit();

	UPROPERTY() TObjectPtr<UTextBlock> StatusSummaryText;
};

/**
 * Pause Menu ([Esc]) with Save/Load Slots, Checkpoint Retry, Demo Panel, and Settings.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGPauseWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION() void OnClickResume();
	UFUNCTION() void OnClickDemoPanel();
	UFUNCTION() void OnClickRetryCheckpoint();
	UFUNCTION() void OnClickSave1();
	UFUNCTION() void OnClickLoad1();
	UFUNCTION() void OnClickSettings();
	UFUNCTION() void OnClickMainMenu();

	UPROPERTY() TObjectPtr<UTextBlock> SaveFeedbackText;
};

/**
 * Settings Menu (Graphics Preset, VSync, Volume, Mouse Sensitivity, Invert Y).
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void LoadFromGameInstance(bool bFromPause);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION() void OnCycleGraphics();
	UFUNCTION() void OnCycleRenderScale();
	UFUNCTION() void OnCycleFpsLimit();
	UFUNCTION() void OnToggleVSync();
	UFUNCTION() void OnCycleVolume();
	UFUNCTION() void OnCycleSens();
	UFUNCTION() void OnToggleInvertY();
	UFUNCTION() void OnToggleComicLook();
	UFUNCTION() void OnClickBack();

	bool bOpenedFromPause = false;
	UPROPERTY() TObjectPtr<UTextBlock> SummaryText;
};

/**
 * Chapter & Mission Select screen listing all 28 Story Missions (11.5h total).
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGMissionSelectWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void PopulateMissions();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION() void OnClickBack();

	UPROPERTY() TObjectPtr<UScrollBox> MissionListBox;
};

/**
 * Helper binding object for dynamic mission selection buttons.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGMissionButtonProxy : public UObject
{
	GENERATED_BODY()
public:
	int32 MissionIndex = 0;
	UPROPERTY() TWeakObjectPtr<APlayerController> OwningPC;

	UFUNCTION()
	void HandleClicked();
};

/**
 * Credits & Legal Attribution screen (ODbL © OpenStreetMap contributors + Team Wanted Level AI).
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGCreditsWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION() void OnClickBack();
};

/**
 * Live Simulator Demo & Debug Panel ([F8]) for HACK CITY AI Judges.
 * Controls Time-of-Day, Weather (Sun/Rain/Fog), Traffic Density, Wanted Stars (0-5),
 * Free-Roam Activities (Auto-Taxi, Delivery, Race), and Ollama Probe.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGDemoPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void RefreshDemoState();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION() void OnTimeDawn();
	UFUNCTION() void OnTimeNoon();
	UFUNCTION() void OnTimeSunset();
	UFUNCTION() void OnTimeNight();
	UFUNCTION() void OnWeatherClear();
	UFUNCTION() void OnWeatherRain();
	UFUNCTION() void OnWeatherFog();
	UFUNCTION() void OnTrafficLow();
	UFUNCTION() void OnTrafficMed();
	UFUNCTION() void OnTrafficHigh();
	UFUNCTION() void OnWanted0();
	UFUNCTION() void OnWanted1();
	UFUNCTION() void OnWanted3();
	UFUNCTION() void OnWanted5();
	UFUNCTION() void OnJobAutoTaxi();
	UFUNCTION() void OnJobDelivery();
	UFUNCTION() void OnJobRace();
	UFUNCTION() void OnProbeOllama();
	UFUNCTION() void OnToggleOllama();
	UFUNCTION() void OnClosePanel();

	UPROPERTY() TObjectPtr<UTextBlock> LiveReadoutText;
};
