// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGUISystem.h"
#include "HGPlayerCharacter.h"
#include "HazaribaghGaliz.h"
#include "HGEnvironmentSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "HGGameInstance.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPlayerController.h"
#include "HGStorySubsystem.h"
#include "HGWantedDirectorSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "Kismet/KismetSystemLibrary.h"

namespace HGUIStyle
{
	UTextBlock* MakeText(UUserWidget* Owner, const FString& Text, int32 FontSize, const FLinearColor& Color)
	{
		UTextBlock* TB = Owner->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TB->SetText(FText::FromString(Text));
		FSlateFontInfo FontInfo = TB->GetFont();
		FontInfo.Size = FontSize;
		TB->SetFont(FontInfo);
		TB->SetColorAndOpacity(FSlateColor(Color));
		TB->SetAutoWrapText(true);
		return TB;
	}

	// v1.2.1: the three developers, in bold. One function so the main menu and the credits always match.
	static void AddDeveloperList(UUserWidget* Owner, UVerticalBox* Box, int32 NameSize)
	{
		auto AddBold = [Owner, Box](const FString& Line, int32 Size, const FLinearColor& Color)
		{
			UTextBlock* TB = MakeText(Owner, Line, Size, Color);
			FSlateFontInfo Font = TB->GetFont();
			Font.TypefaceFontName = TEXT("Bold");
			TB->SetFont(Font);
			Box->AddChildToVerticalBox(TB);
		};
		AddBold(TEXT("DEVELOPERS"), NameSize - 4, FLinearColor(1.0f, 0.48f, 0.10f));
		AddBold(TEXT("Kanak Prabhakar  ·  Roshan  ·  Sheetal"), NameSize, FLinearColor::White);
		AddBold(TEXT("BCA Students, AISECT University"), NameSize - 3, FLinearColor(0.45f, 0.85f, 1.0f));
	}

	UButton* MakeStyledButton(UUserWidget* Owner, UVerticalBox* Parent, const FString& Label, const FLinearColor& BgColor)
	{
		UButton* Btn = Owner->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Btn->SetBackgroundColor(BgColor);
		UTextBlock* TB = MakeText(Owner, Label, 16, FLinearColor::White);
		TB->SetMargin(FMargin(16.0f, 8.0f));
		Btn->AddChild(TB);
		if (Parent)
		{
			Parent->AddChildToVerticalBox(Btn);
		}
		return Btn;
	}
}

// ---------------- Splash Screen ----------------
TSharedRef<SWidget> UHGSplashWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UImage* SplashImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		if (UTexture2D* Tex = GI->GetSplashTexture())
		{
			SplashImg->SetBrushFromTexture(Tex, false);
		}
		else
		{
			SplashImg->SetColorAndOpacity(FLinearColor(0.05f, 0.08f, 0.13f, 1.0f));
		}
	}
	UCanvasPanelSlot* ImgSlot = Root->AddChildToCanvas(SplashImg);
	ImgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	ImgSlot->SetOffsets(FMargin(0));

	// Corner KP Orbit Watermark guarantee even if PNG didn't load
	UImage* LogoImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		if (UTexture2D* Logo = GI->GetKPLogoTexture())
		{
			LogoImg->SetBrushFromTexture(Logo, false);
		}
	}
	UCanvasPanelSlot* LogoSlot = Root->AddChildToCanvas(LogoImg);
	LogoSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
	LogoSlot->SetPosition(FVector2D(-88.0f, -88.0f));
	LogoSlot->SetSize(FVector2D(64.0f, 64.0f));

	return Super::RebuildWidget();
}

// ---------------- HUD Bottom-Right KP Orbit Watermark ----------------
TSharedRef<SWidget> UHGInGameOverlayWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UImage* Watermark = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Watermark->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.78f));
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		if (UTexture2D* Logo = GI->GetKPLogoTexture())
		{
			Watermark->SetBrushFromTexture(Logo, false);
		}
	}
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Watermark);
	CanvasSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
	CanvasSlot->SetPosition(FVector2D(-68.0f, -68.0f));
	CanvasSlot->SetSize(FVector2D(46.0f, 46.0f));

	return Super::RebuildWidget();
}

// ---------------- Main Menu ----------------
TSharedRef<SWidget> UHGMainMenuWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Backdrop->SetBrushColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.86f));
	UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(Backdrop);
	BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	BgSlot->SetOffsets(FMargin(0));

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* BoxSlot = Root->AddChildToCanvas(Box);
	BoxSlot->SetPosition(FVector2D(90.0f, 90.0f));
	BoxSlot->SetSize(FVector2D(520.0f, 780.0f));

	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("HAZARIBAGH GALIZ 2172"), 40, FLinearColor(1.0f, 0.48f, 0.10f)));
	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("HACK CITY AI · Team Wanted Level AI · Neo-Hazaribagh 2172"), 14, FLinearColor(0.75f, 0.82f, 0.92f)));
	StatusSummaryText = HGUIStyle::MakeText(this, TEXT("Ready in Hazaribagh (OSM Road Graph + AI Director)"), 13, FLinearColor(0.45f, 0.90f, 0.65f));
	Box->AddChildToVerticalBox(StatusSummaryText);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("PLAY SIMULATOR / FREE ROAM MODE"), FLinearColor(0.92f, 0.40f, 0.08f, 1.0f))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickFreeRoam);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("STORY MODE (NEW CAMPAIGN · 6 CHAPTERS / 36 MISSIONS)"))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickStoryNew);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CONTINUE STORY"))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickStoryContinue);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CHAPTER & MISSION SELECT (36 MISSIONS)"))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickMissionSelect);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("LOAD SAVE SLOT 1"))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickLoadSlot1);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("SETTINGS (GRAPHICS / AUDIO / CONTROLS)"))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickSettings);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CREDITS & OSM ATTRIBUTION"))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickCredits);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("QUIT TO DESKTOP"), FLinearColor(0.35f, 0.12f, 0.16f, 0.95f))->OnClicked.AddDynamic(this, &UHGMainMenuWidget::OnClickQuit);
	HGUIStyle::AddDeveloperList(this, Box, 18);

	// Bottom-right KP Orbit Watermark + ODbL footer
	UImage* Logo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		if (UTexture2D* Tex = GI->GetKPLogoTexture()) Logo->SetBrushFromTexture(Tex, false);
	}
	UCanvasPanelSlot* LogoSlot = Root->AddChildToCanvas(Logo);
	LogoSlot->SetAnchors(FAnchors(1.0f, 1.0f, 1.0f, 1.0f));
	LogoSlot->SetPosition(FVector2D(-84.0f, -84.0f));
	LogoSlot->SetSize(FVector2D(56.0f, 56.0f));

	UTextBlock* ODbL = HGUIStyle::MakeText(this, TEXT("© 2026 Kanak Prabhakar · Map data © OpenStreetMap contributors (ODbL)"), 12, FLinearColor(0.65f, 0.70f, 0.78f));
	UCanvasPanelSlot* ODbLSlot = Root->AddChildToCanvas(ODbL);
	ODbLSlot->SetAnchors(FAnchors(0.0f, 1.0f, 0.0f, 1.0f));
	ODbLSlot->SetPosition(FVector2D(90.0f, -44.0f));
	ODbLSlot->SetSize(FVector2D(680.0f, 24.0f));

	return Super::RebuildWidget();
}

void UHGMainMenuWidget::RefreshMenuState()
{
	if (StatusSummaryText)
	{
		FString OllamaStatus = TEXT("Probing Ollama...");
		if (UHGOllamaDialogueSubsystem* O = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>())
		{
			OllamaStatus = O->GetLastStatusText();
		}
		StatusSummaryText->SetText(FText::FromString(FString::Printf(TEXT("Ollama NPC Engine: %s"), *OllamaStatus)));
	}
}

void UHGMainMenuWidget::OnClickFreeRoam()
{
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->StartFreeRoamSimulator();
}
void UHGMainMenuWidget::OnClickStoryNew()
{
	// v1.1 GTA-IV flow: new campaign = clean progress + drop into the city; Bhola Chacha phones within a
	// few seconds and the GPS leads to M01. (Old: instant teleport into M01 with a 5 s toast.)
	if (UWorld* World = GetWorld())
	{
		if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>()) Story->ResetCampaignProgress();
	}
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayer()))
	{
		PC->StartFreeRoamSimulator();
		PC->ShowToastBanner(TEXT("Neo-Hazaribagh 2172. Jugaad-Phone pe call aane wala hai..."));
	}
}
void UHGMainMenuWidget::OnClickStoryContinue()
{
	// v1.1: continue = back into the city; the Story Director offers the next unfinished mission
	// (phone call + marker + GPS). Mission Select still jumps straight into any mission.
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayer()))
	{
		PC->StartFreeRoamSimulator();
		PC->ShowToastBanner(TEXT("Story jaari — magenta GPS line follow karo. [T] call dobara suno"));
	}
}
void UHGMainMenuWidget::OnClickMissionSelect()
{
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->OpenMissionSelectMenu();
}
void UHGMainMenuWidget::OnClickLoadSlot1()
{
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		if (GI->LoadGameFromSlotIndex(0))
		{
			if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->StartStoryMode(GI->PendingMissionIndex);
		}
	}
}
void UHGMainMenuWidget::OnClickSettings()
{
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->OpenSettingsMenu(false);
}
void UHGMainMenuWidget::OnClickCredits()
{
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->OpenCreditsMenu();
}
void UHGMainMenuWidget::OnClickQuit()
{
	UKismetSystemLibrary::QuitGame(GetWorld(), GetOwningPlayer(), EQuitPreference::Quit, false);
}

// ---------------- Pause Menu ----------------
TSharedRef<SWidget> UHGPauseWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Bg->SetBrushColor(FLinearColor(0.03f, 0.05f, 0.09f, 0.85f));
	UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(Bg);
	BgSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	BgSlot->SetOffsets(FMargin(0));

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Box);
	CanvasSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	CanvasSlot->SetPosition(FVector2D(-220.0f, -240.0f));
	CanvasSlot->SetSize(FVector2D(440.0f, 480.0f));

	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("PAUSED"), 32, FLinearColor(1.0f, 0.48f, 0.10f)));
	SaveFeedbackText = HGUIStyle::MakeText(this, TEXT("Hazaribagh Galiz"), 14, FLinearColor(0.75f, 0.85f, 0.95f));
	Box->AddChildToVerticalBox(SaveFeedbackText);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("RESUME"), FLinearColor(0.92f, 0.40f, 0.08f, 1.0f))->OnClicked.AddDynamic(this, &UHGPauseWidget::OnClickResume);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("OPEN SIMULATOR DEMO PANEL [F8]"))->OnClicked.AddDynamic(this, &UHGPauseWidget::OnClickDemoPanel);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("RESTART CHECKPOINT"))->OnClicked.AddDynamic(this, &UHGPauseWidget::OnClickRetryCheckpoint);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("SAVE GAME (SLOT 1) [F5]"))->OnClicked.AddDynamic(this, &UHGPauseWidget::OnClickSave1);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("LOAD GAME (SLOT 1)"))->OnClicked.AddDynamic(this, &UHGPauseWidget::OnClickLoad1);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("SETTINGS"))->OnClicked.AddDynamic(this, &UHGPauseWidget::OnClickSettings);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("RETURN TO MAIN MENU"), FLinearColor(0.35f, 0.12f, 0.16f, 0.95f))->OnClicked.AddDynamic(this, &UHGPauseWidget::OnClickMainMenu);

	return Super::RebuildWidget();
}

void UHGPauseWidget::OnClickResume() { if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->TogglePauseMenu(); }
void UHGPauseWidget::OnClickDemoPanel() { if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) { PC->TogglePauseMenu(); PC->ToggleDemoPanel(); } }
void UHGPauseWidget::OnClickRetryCheckpoint()
{
	if (auto* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>()) Story->RetryCurrentCheckpoint();
	if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->TogglePauseMenu();
}
void UHGPauseWidget::OnClickSave1()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		const bool bOk = GI->SaveGameToSlotIndex(0);
		if (SaveFeedbackText) SaveFeedbackText->SetText(FText::FromString(bOk ? TEXT("Saved to Slot 1!") : TEXT("Save failed.")));
	}
}
void UHGPauseWidget::OnClickLoad1()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		const bool bOk = GI->LoadGameFromSlotIndex(0);
		if (SaveFeedbackText) SaveFeedbackText->SetText(FText::FromString(bOk ? TEXT("Loaded Slot 1!") : TEXT("Slot 1 empty.")));
	}
}
void UHGPauseWidget::OnClickSettings() { if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->OpenSettingsMenu(true); }
void UHGPauseWidget::OnClickMainMenu() { if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->ShowMainMenu(); }

// ---------------- Settings ----------------
TSharedRef<SWidget> UHGSettingsWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Bg->SetBrushColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.92f));
	UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(Bg);
	BgSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	BgSlot->SetOffsets(FMargin(0));

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Box);
	CanvasSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
	CanvasSlot->SetPosition(FVector2D(-240.0f, -220.0f));
	CanvasSlot->SetSize(FVector2D(480.0f, 440.0f));

	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("SETTINGS"), 30, FLinearColor(1.0f, 0.48f, 0.10f)));
	SummaryText = HGUIStyle::MakeText(this, TEXT(""), 14, FLinearColor(0.85f, 0.90f, 0.98f));
	Box->AddChildToVerticalBox(SummaryText);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("CYCLE GRAPHICS PRESET (LOW / MED / HIGH / EPIC)"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnCycleGraphics);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CYCLE RENDER SCALE (65% / 75% / 85% / 100%)"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnCycleRenderScale);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CYCLE FPS LIMIT (30 / 60 / 120 / UNCAPPED)"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnCycleFpsLimit);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TOGGLE VSYNC"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnToggleVSync);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CYCLE MASTER & RADIO VOLUME"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnCycleVolume);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CYCLE MOUSE SENSITIVITY"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnCycleSens);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TOGGLE INVERT Y"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnToggleInvertY);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("COMIC LOOK: ON / OFF"))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnToggleComicLook);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("APPLY & BACK"), FLinearColor(0.92f, 0.40f, 0.08f, 1.0f))->OnClicked.AddDynamic(this, &UHGSettingsWidget::OnClickBack);

	return Super::RebuildWidget();
}

void UHGSettingsWidget::LoadFromGameInstance(bool bFromPause)
{
	bOpenedFromPause = bFromPause;
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		static const TCHAR* Names[] = { TEXT("Low"), TEXT("Medium"), TEXT("High (Recommended)"), TEXT("Epic") };
		const int32 Q = FMath::Clamp(GI->UserSettings.GraphicsPreset, 0, 3);
		if (SummaryText)
		{
			const FString FpsStr = (GI->UserSettings.FrameRateLimit > 0)
				? FString::Printf(TEXT("%d"), GI->UserSettings.FrameRateLimit) : TEXT("Uncapped");
			SummaryText->SetText(FText::FromString(FString::Printf(
				TEXT("Graphics: %s | Scale: %.0f%% | FPS Cap: %s | VSync: %s | Comic look: %s | Vol: %.0f%% | Sens: %.1fx | InvY: %s"),
				Names[Q], GI->UserSettings.RenderScalePercent, *FpsStr,
				GI->UserSettings.bVSync ? TEXT("ON") : TEXT("OFF"),
				GI->UserSettings.bComicLook ? TEXT("ON") : TEXT("OFF"),
				GI->UserSettings.MasterVolume * 100.0f,
				GI->UserSettings.MouseSensitivity,
				GI->UserSettings.bInvertY ? TEXT("YES") : TEXT("NO"))));
		}
	}
}

void UHGSettingsWidget::OnCycleGraphics()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		S.GraphicsPreset = (S.GraphicsPreset + 1) % 4;
		S.RenderScalePercent = (S.GraphicsPreset == 0) ? 65.0f : (S.GraphicsPreset == 1 ? 80.0f : 100.0f);
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnCycleRenderScale()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		if (S.RenderScalePercent < 70.0f) S.RenderScalePercent = 75.0f;
		else if (S.RenderScalePercent < 80.0f) S.RenderScalePercent = 85.0f;
		else if (S.RenderScalePercent < 95.0f) S.RenderScalePercent = 100.0f;
		else S.RenderScalePercent = 65.0f;
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnCycleFpsLimit()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		if (S.FrameRateLimit == 30) S.FrameRateLimit = 60;
		else if (S.FrameRateLimit == 60) S.FrameRateLimit = 120;
		else if (S.FrameRateLimit == 120) S.FrameRateLimit = 0;
		else S.FrameRateLimit = 30;
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnToggleVSync()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		S.bVSync = !S.bVSync;
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnCycleVolume()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		S.MasterVolume = (S.MasterVolume > 0.9f) ? 0.35f : (S.MasterVolume > 0.6f ? 1.0f : 0.70f);
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnCycleSens()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		S.MouseSensitivity = (S.MouseSensitivity > 1.4f) ? 0.6f : S.MouseSensitivity + 0.3f;
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnToggleInvertY()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		S.bInvertY = !S.bInvertY;
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnToggleComicLook()
{
	if (auto* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		FHGUserSettingsData S = GI->UserSettings;
		S.bComicLook = !S.bComicLook;
		GI->ApplyAndSaveSettings(S);
		LoadFromGameInstance(bOpenedFromPause);
	}
}
void UHGSettingsWidget::OnClickBack()
{
	if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer()))
	{
		if (bOpenedFromPause) PC->TogglePauseMenu();
		else PC->ShowMainMenu();
	}
}

// ---------------- Mission Select ----------------
void UHGMissionButtonProxy::HandleClicked()
{
	if (AHGPlayerController* PC = Cast<AHGPlayerController>(OwningPC.Get()))
	{
		PC->StartStoryMode(MissionIndex);
	}
}

TSharedRef<SWidget> UHGMissionSelectWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Bg->SetBrushColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.92f));
	UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(Bg);
	BgSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	BgSlot->SetOffsets(FMargin(0));

	UVerticalBox* Header = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* HSlot = Root->AddChildToCanvas(Header);
	HSlot->SetPosition(FVector2D(80, 40));
	HSlot->SetSize(FVector2D(760, 110));
	Header->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("STORY MODE — 6 CHAPTERS / 36 MISSIONS (~15.5 HOURS) · NEO-HAZARIBAGH 2172"), 26, FLinearColor(1.0f, 0.48f, 0.10f)));
	HGUIStyle::MakeStyledButton(this, Header, TEXT("BACK TO MAIN MENU"))->OnClicked.AddDynamic(this, &UHGMissionSelectWidget::OnClickBack);

	MissionListBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	UCanvasPanelSlot* LSlot = Root->AddChildToCanvas(MissionListBox);
	LSlot->SetPosition(FVector2D(80, 165));
	LSlot->SetSize(FVector2D(820, 560));

	return Super::RebuildWidget();
}

void UHGMissionSelectWidget::PopulateMissions()
{
	if (!MissionListBox) return;
	MissionListBox->ClearChildren();

	UHGStorySubsystem* Story = GetWorld() ? GetWorld()->GetSubsystem<UHGStorySubsystem>() : nullptr;
	if (!Story) return;

	const TArray<FHGMissionDef>& Missions = Story->GetMissions();
	for (int32 i = 0; i < Missions.Num(); ++i)
	{
		const FHGMissionDef& M = Missions[i];
		UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Btn->SetBackgroundColor(FLinearColor(0.12f, 0.16f, 0.24f, 0.95f));
		UTextBlock* TB = HGUIStyle::MakeText(this, FString::Printf(
			TEXT("Ch%d | %s: %s (~%d min, Rs %d) — %s"),
			M.Chapter, *M.Id, *M.Title, M.EstimatedMinutes, M.RewardINR, *M.StartLandmark), 14, FLinearColor::White);
		TB->SetMargin(FMargin(12, 6));
		Btn->AddChild(TB);

		UHGMissionButtonProxy* Proxy = NewObject<UHGMissionButtonProxy>(this);
		Proxy->MissionIndex = i;
		Proxy->OwningPC = GetOwningPlayer();
		Btn->OnClicked.AddDynamic(Proxy, &UHGMissionButtonProxy::HandleClicked);

		MissionListBox->AddChild(Btn);
	}
}

void UHGMissionSelectWidget::OnClickBack()
{
	if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->ShowMainMenu();
}

// ---------------- Credits ----------------
TSharedRef<SWidget> UHGCreditsWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UBorder* Bg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Bg->SetBrushColor(FLinearColor(0.04f, 0.06f, 0.10f, 0.94f));
	UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(Bg);
	BgSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	BgSlot->SetOffsets(FMargin(0));

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Box);
	CanvasSlot->SetPosition(FVector2D(100, 100));
	CanvasSlot->SetSize(FVector2D(760, 580));

	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("CREDITS & LICENSES"), 32, FLinearColor(1.0f, 0.48f, 0.10f)));
	HGUIStyle::AddDeveloperList(this, Box, 24);
	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("Special Thanks: Sachin"), 20, FLinearColor(0.95f, 0.85f, 0.45f)));
	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("Team Wanted Level AI — HACK CITY AI"), 16));
	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("Engine: Unreal Engine 5.8 (Nanite, Lumen, World Partition, Chaos Vehicles, StateTree, LiDAR Point Cloud)"), 15));
	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("Map & Road Graph Data: © OpenStreetMap contributors — Open Database License (ODbL 1.0)"), 16, FLinearColor(0.45f, 0.85f, 1.0f)));
	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("All characters, factions (Koyla Combine, DRISHTI), vehicles, radio stations, and audio are 100% original fictional works."), 15));
	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("All characters are fictional."), 16, FLinearColor(0.95f, 0.85f, 0.45f)));
	HGUIStyle::MakeStyledButton(this, Box, TEXT("BACK"))->OnClicked.AddDynamic(this, &UHGCreditsWidget::OnClickBack);

	return Super::RebuildWidget();
}

void UHGCreditsWidget::OnClickBack()
{
	if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->ShowMainMenu();
}

// ---------------- Hackathon Simulator Demo Panel [F8] ----------------
TSharedRef<SWidget> UHGDemoPanelWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrushColor(FLinearColor(0.04f, 0.06f, 0.11f, 0.92f));
	UCanvasPanelSlot* PSlot = Root->AddChildToCanvas(Panel);
	PSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 0.0f));
	PSlot->SetPosition(FVector2D(-420.0f, 155.0f));
	PSlot->SetSize(FVector2D(396.0f, 560.0f));

	// v1.2.1: scrollable, the lower buttons used to run off the bottom of the screen
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Panel->SetContent(Scroll);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Scroll->AddChild(Box);

	Box->AddChildToVerticalBox(HGUIStyle::MakeText(this, TEXT("SIMULATOR DEMO PANEL [F8]"), 18, FLinearColor(1.0f, 0.48f, 0.10f)));
	LiveReadoutText = HGUIStyle::MakeText(this, TEXT(""), 12, FLinearColor(0.75f, 0.90f, 0.98f));
	Box->AddChildToVerticalBox(LiveReadoutText);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("TIME: 06:00 DAWN"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnTimeDawn);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TIME: 12:00 NOON"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnTimeNoon);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TIME: 18:00 EVENING RUSH"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnTimeSunset);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TIME: 23:00 LATE NIGHT"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnTimeNight);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("WEATHER: CLEAR SUN"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnWeatherClear);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("WEATHER: MONSOON RAIN"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnWeatherRain);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("WEATHER: WINTER FOG"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnWeatherFog);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("TRAFFIC DENSITY: 0.5x | 1.0x | 2.0x -> 0.5x"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnTrafficLow);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TRAFFIC DENSITY: 1.0x (NORMAL)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnTrafficMed);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TRAFFIC DENSITY: 2.0x (HEAVY)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnTrafficHigh);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("WANTED: CLEAR (0 STARS)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnWanted0);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("WANTED: 1 STAR (PATROL)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnWanted1);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("WANTED: 3 STARS (ROADBLOCKS)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnWanted3);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("WANTED: 5 STARS (LOCKDOWN)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnWanted5);

	HGUIStyle::MakeStyledButton(this, Box, TEXT("START AUTO-TAXI JOB"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnJobAutoTaxi);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("START BARA BAZAR DELIVERY"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnJobDelivery);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("START HAZARIBAGH STREET RACE"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnJobRace);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("TOGGLE OPTIONAL OLLAMA (DEMO ONLY, OFF DEFAULT)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnToggleOllama);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("RE-PROBE OLLAMA (localhost:11434)"))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnProbeOllama);
	HGUIStyle::MakeStyledButton(this, Box, TEXT("CLOSE [F8]"), FLinearColor(0.35f, 0.14f, 0.18f, 1.0f))->OnClicked.AddDynamic(this, &UHGDemoPanelWidget::OnClosePanel);

	return Super::RebuildWidget();
}

void UHGDemoPanelWidget::RefreshDemoState()
{
	if (!LiveReadoutText || !GetWorld()) return;
	auto* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>();
	auto* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>();
	auto* Ollama = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>();

	const FString Info = FString::Printf(TEXT("Time: %s | Stars: %d | Roadblocks: %d | Ollama: %s"),
		Env ? *Env->GetFormattedTime() : TEXT("--:--"),
		Wanted ? Wanted->GetWantedStars() : 0,
		Wanted ? Wanted->GetActiveRoadblockCount() : 0,
		Ollama ? *Ollama->GetLastStatusText() : TEXT("N/A"));
	LiveReadoutText->SetText(FText::FromString(Info));
}

void UHGDemoPanelWidget::OnTimeDawn()   { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->SetTimeOfDay(6.0f); RefreshDemoState(); }
void UHGDemoPanelWidget::OnTimeNoon()   { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->SetTimeOfDay(12.5f); RefreshDemoState(); }
void UHGDemoPanelWidget::OnTimeSunset() { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->SetTimeOfDay(18.0f); RefreshDemoState(); }
void UHGDemoPanelWidget::OnTimeNight()  { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->SetTimeOfDay(23.0f); RefreshDemoState(); }
void UHGDemoPanelWidget::OnWeatherClear() { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->SetWeather(EHGWeatherType::Clear); RefreshDemoState(); }
void UHGDemoPanelWidget::OnWeatherRain()  { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->SetWeather(EHGWeatherType::Rain); RefreshDemoState(); }
void UHGDemoPanelWidget::OnWeatherFog()   { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->SetWeather(EHGWeatherType::Fog); RefreshDemoState(); }
void UHGDemoPanelWidget::OnTrafficLow()   { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->DemoTrafficDensityScale = 0.5f; RefreshDemoState(); }
void UHGDemoPanelWidget::OnTrafficMed()   { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->DemoTrafficDensityScale = 1.0f; RefreshDemoState(); }
void UHGDemoPanelWidget::OnTrafficHigh()  { if (auto* E = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>()) E->DemoTrafficDensityScale = 2.0f; RefreshDemoState(); }
void UHGDemoPanelWidget::OnWanted0() { if (auto* W = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>()) W->ClearWantedLevel(); RefreshDemoState(); }
void UHGDemoPanelWidget::OnWanted1() { if (auto* W = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>()) W->ForceWantedStars(1); RefreshDemoState(); }
void UHGDemoPanelWidget::OnWanted3() { if (auto* W = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>()) W->ForceWantedStars(3); RefreshDemoState(); }
void UHGDemoPanelWidget::OnWanted5() { if (auto* W = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>()) W->ForceWantedStars(5); RefreshDemoState(); }
void UHGDemoPanelWidget::OnJobAutoTaxi() { if (auto* A = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>()) A->StartAutoTaxiJob(); }
void UHGDemoPanelWidget::OnJobDelivery() { if (auto* A = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>()) A->StartDeliveryJob(); }
void UHGDemoPanelWidget::OnJobRace()     { if (auto* A = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>()) A->StartStreetRace(); }
void UHGDemoPanelWidget::OnProbeOllama() { if (auto* O = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>()) O->ProbeOllamaAsync(); RefreshDemoState(); }
void UHGDemoPanelWidget::OnToggleOllama() { if (auto* O = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>()) O->SetOllamaEnabled(!O->IsOllamaEnabled()); RefreshDemoState(); }
void UHGDemoPanelWidget::OnClosePanel()  { if (auto* PC = Cast<AHGPlayerController>(GetOwningPlayer())) PC->ToggleDemoPanel(); }
