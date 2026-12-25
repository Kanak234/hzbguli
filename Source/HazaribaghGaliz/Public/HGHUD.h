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
	void DrawFullWorldMap(float ScreenW, float ScreenH);

	// ---------------- v1.1 story guidance HUD ----------------
	// WHY: "Story kaise aage badh raha hai kisi ko samajh nahi aata." GTA-IV gives a GPS line, a
	//      waypoint icon in the world, phone calls and clear mission text. These draw all of that.
	// FLOW: DrawHUD() -> UpdateGpsRoute() (A* re-plan every 2 s) -> minimap route + turn hint,
	//       DrawWorldObjectiveMarkers() (projected 3D icons + distance / edge arrow),
	//       DrawPhoneCall() (Jugaad-Phone overlay), DrawMissionCard() (big title card).
	void UpdateGpsRoute(const FVector& PlayerLoc, const FVector& Target, bool bHasTarget);
	void DrawWorldObjectiveMarkers(float ScreenW, float ScreenH);
	void DrawPhoneCall(float ScreenW, float ScreenH);
	void DrawMissionCard(float ScreenW, float ScreenH);
	FString BuildTurnHint(const FVector& PlayerLoc) const;
	bool GetGuidanceTarget(FVector& OutTarget, FString& OutLabel, FLinearColor& OutColor) const;

	TArray<FVector> GpsRoute;          // world-space polyline: player -> road graph -> target
	FVector GpsRouteTarget = FVector::ZeroVector;
	float GpsReplanTimer = 0.0f;
	float LastHudTime = 0.0f;

	// v2.1 HUD cleanup: mission box stays expanded for 5s, then collapses to one clean top line
	FString LastObjectivePrompt;
	float ObjectiveChangedTimeSec = -100.0f;
};
