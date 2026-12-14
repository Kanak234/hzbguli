// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "HGHUD.generated.h"

/**
 * Custom Canvas HUD rendering the real-time Hazaribagh OSM Vector Minimap,
 * Wanted Level Stars & LKP search radius, Player vitals, Vehicle telemetry,
 * Mission/Activity prompts, Ollama Hinglish subtitles, and Live AI Telemetry.
 * Why: Drawing the OSM road network and police blips via UCanvas keeps minimap updates
 *      razor-fast (zero Slate widget churn per frame) for solid 60 FPS performance.
 * Flow: Called every frame by Unreal's HUD pass when AHGPlayerController::IsInGameplay() is true.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawOSMMinimap(float ScreenW, float ScreenH);
	void DrawVitalsAndWanted(float ScreenW, float ScreenH);
	void DrawObjectiveAndTime(float ScreenW, float ScreenH);
	void DrawDialogueAndVehicle(float ScreenW, float ScreenH);
	void DrawAITelemetryStrip(float ScreenW, float ScreenH);
};
