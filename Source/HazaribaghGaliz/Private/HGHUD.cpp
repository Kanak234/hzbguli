// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGHUD.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGFreeRoamActivitySubsystem.h"
#include "HGGameInstance.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPedestrianSubsystem.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGRadioSubsystem.h"
#include "HGStorySubsystem.h"
#include "HGTrafficSubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Kismet/GameplayStatics.h"

void AHGHUD::DrawHUD()
{
	Super::DrawHUD();

	AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayerController());
	if (!PC || !PC->IsInGameplay() || !Canvas)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;

	DrawOSMMinimap(W, H);
	DrawVitalsAndWanted(W, H);
	DrawObjectiveAndTime(W, H);
	DrawDialogueAndVehicle(W, H);
	DrawAITelemetryStrip(W, H);
}

void AHGHUD::DrawOSMMinimap(float ScreenW, float ScreenH)
{
	const float MapSize = 210.0f;
	const float Margin = 24.0f;
	const float MapX = Margin;
	const float MapY = ScreenH - MapSize - Margin;
	const float CenterX = MapX + MapSize * 0.5f;
	const float CenterY = MapY + MapSize * 0.5f;

	// Background panel with orange Hazaribagh border
	DrawRect(FLinearColor(0.05f, 0.07f, 0.11f, 0.88f), MapX, MapY, MapSize, MapSize);
	DrawLine(MapX, MapY, MapX + MapSize, MapY, FLinearColor(1.0f, 0.48f, 0.09f, 0.9f), 2.0f);
	DrawLine(MapX + MapSize, MapY, MapX + MapSize, MapY + MapSize, FLinearColor(1.0f, 0.48f, 0.09f, 0.9f), 2.0f);
	DrawLine(MapX, MapY + MapSize, MapX + MapSize, MapY + MapSize, FLinearColor(1.0f, 0.48f, 0.09f, 0.9f), 2.0f);
	DrawLine(MapX, MapY, MapX, MapY + MapSize, FLinearColor(1.0f, 0.48f, 0.09f, 0.9f), 2.0f);

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (!PlayerPawn || !City) return;

	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	const float WorldRadiusCm = 48000.0f; // 480m view radius on minimap
	const float Scale = (MapSize * 0.5f) / WorldRadiusCm;

	auto WorldToMap = [&](const FVector2D& WorldXY) -> FVector2D
	{
		return FVector2D(
			CenterX + (WorldXY.X - PlayerLoc.X) * Scale,
			CenterY + (WorldXY.Y - PlayerLoc.Y) * Scale
		);
	};

	auto InsideMap = [&](const FVector2D& P) -> bool
	{
		return P.X >= MapX + 2 && P.X <= MapX + MapSize - 2 && P.Y >= MapY + 2 && P.Y <= MapY + MapSize - 2;
	};

	// 1. Draw Forests, Rivers, and Water outlines
	for (const FHGWaterPolygon& Forest : City->GetForestPolygons())
	{
		for (int32 i = 0; i < Forest.Points.Num(); ++i)
		{
			const FVector2D P0 = WorldToMap(Forest.Points[i]);
			const FVector2D P1 = WorldToMap(Forest.Points[(i + 1) % Forest.Points.Num()]);
			if (InsideMap(P0) || InsideMap(P1))
			{
				DrawLine(P0.X, P0.Y, P1.X, P1.Y, FLinearColor(0.16f, 0.54f, 0.24f, 0.85f), 2.0f);
			}
		}
	}
	for (const TArray<FVector2D>& River : City->GetMinimapRivers())
	{
		for (int32 i = 0; i < River.Num() - 1; ++i)
		{
			const FVector2D P0 = WorldToMap(River[i]);
			const FVector2D P1 = WorldToMap(River[i + 1]);
			if (InsideMap(P0) || InsideMap(P1))
			{
				DrawLine(P0.X, P0.Y, P1.X, P1.Y, FLinearColor(0.20f, 0.72f, 0.98f, 0.92f), 2.6f);
			}
		}
	}
	for (const FHGWaterPolygon& Water : City->GetWaterPolygons())
	{
		for (int32 i = 0; i < Water.Points.Num(); ++i)
		{
			const FVector2D P0 = WorldToMap(Water.Points[i]);
			const FVector2D P1 = WorldToMap(Water.Points[(i + 1) % Water.Points.Num()]);
			if (InsideMap(P0) || InsideMap(P1))
			{
				DrawLine(P0.X, P0.Y, P1.X, P1.Y, FLinearColor(0.18f, 0.62f, 0.95f, 0.9f), 2.0f);
			}
		}
	}

	// 2. Draw OSM Road network segments within view (fast AABB culled for 9,399+ district roads)
	const FBox2D ViewBox(FVector2D(PlayerLoc.X - WorldRadiusCm, PlayerLoc.Y - WorldRadiusCm),
	                     FVector2D(PlayerLoc.X + WorldRadiusCm, PlayerLoc.Y + WorldRadiusCm));
	const TArray<TArray<FVector2D>>& MRoads = City->GetMinimapRoads();
	const TArray<FBox2D>& MBounds = City->GetMinimapRoadBounds();
	for (int32 r = 0; r < MRoads.Num(); ++r)
	{
		if (MBounds.IsValidIndex(r) && !ViewBox.Intersect(MBounds[r])) continue;
		const TArray<FVector2D>& Road = MRoads[r];
		for (int32 i = 0; i < Road.Num() - 1; ++i)
		{
			const FVector2D P0 = WorldToMap(Road[i]);
			const FVector2D P1 = WorldToMap(Road[i + 1]);
			if (InsideMap(P0) && InsideMap(P1))
			{
				DrawLine(P0.X, P0.Y, P1.X, P1.Y, FLinearColor(0.62f, 0.68f, 0.78f, 0.85f), 1.4f);
			}
		}
	}

	// 3. Draw Wanted LKP Search Zone & Police Cruisers
	if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
	{
		if (Wanted->GetWantedStars() > 0)
		{
			const FVector2D LkpM = WorldToMap(FVector2D(Wanted->GetLastKnownPosition()));
			const float RadPx = FMath::Clamp(Wanted->GetSearchRadiusCm() * Scale, 8.0f, 80.0f);
			const bool bPursuit = Wanted->GetWantedState() == EHGWantedState::ActivePursuit;
			const FLinearColor ZoneCol = bPursuit ? FLinearColor(0.95f, 0.2f, 0.25f, 0.8f) : FLinearColor(0.25f, 0.55f, 1.0f, 0.75f);
			for (int32 s = 0; s < 16; ++s)
			{
				const float A0 = (TWO_PI * s) / 16.0f;
				const float A1 = (TWO_PI * (s + 1)) / 16.0f;
				const FVector2D Q0 = LkpM + FVector2D(FMath::Cos(A0) * RadPx, FMath::Sin(A0) * RadPx);
				const FVector2D Q1 = LkpM + FVector2D(FMath::Cos(A1) * RadPx, FMath::Sin(A1) * RadPx);
				if (InsideMap(Q0) && InsideMap(Q1)) DrawLine(Q0.X, Q0.Y, Q1.X, Q1.Y, ZoneCol, 1.8f);
			}

			for (const TWeakObjectPtr<AHGVehicleBase>& C : Wanted->GetPoliceCruisers())
			{
				if (!C.IsValid()) continue;
				const FVector2D PM = WorldToMap(FVector2D(C->GetActorLocation()));
				if (InsideMap(PM))
				{
					const bool bFlash = FMath::Fmod(GetWorld()->GetTimeSeconds() * 5.0f, 2.0f) < 1.0f;
					DrawRect(bFlash ? FLinearColor::Red : FLinearColor(0.2f, 0.5f, 1.0f), PM.X - 3, PM.Y - 3, 6, 6);
				}
			}
		}
	}

	// 4. Draw Active Story or Free-Roam Waypoint Blip
	FVector Waypoint = FVector::ZeroVector;
	bool bHasWaypoint = false;
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>(); Story && Story->IsMissionActive())
	{
		Waypoint = Story->GetActiveObjectiveLocation();
		bHasWaypoint = true;
	}
	else if (UHGFreeRoamActivitySubsystem* Act = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>(); Act && Act->GetActiveJobType() != EHGFreeRoamJobType::None)
	{
		Waypoint = Act->GetActivityWaypoint();
		bHasWaypoint = true;
	}
	if (bHasWaypoint)
	{
		FVector2D WM = WorldToMap(FVector2D(Waypoint));
		WM.X = FMath::Clamp(WM.X, MapX + 6, MapX + MapSize - 6);
		WM.Y = FMath::Clamp(WM.Y, MapY + 6, MapY + MapSize - 6);
		DrawRect(FLinearColor(1.0f, 0.55f, 0.1f, 1.0f), WM.X - 4, WM.Y - 4, 8, 8);
	}

	// 5. Player heading arrow at center
	const FVector Fwd = PlayerPawn->GetActorForwardVector().GetSafeNormal2D();
	DrawLine(CenterX, CenterY, CenterX + Fwd.X * 11.0f, CenterY + Fwd.Y * 11.0f, FLinearColor::White, 2.5f);
	DrawRect(FLinearColor(0.2f, 0.95f, 0.45f, 1.0f), CenterX - 3, CenterY - 3, 6, 6);

	// District name caption above minimap
	const FString District = City->GetNearestDistrictName(PlayerLoc);
	DrawText(District, FLinearColor(0.95f, 0.96f, 0.98f), MapX + 6, MapY - 22, nullptr, 1.05f);
}

void AHGHUD::DrawVitalsAndWanted(float ScreenW, float ScreenH)
{
	AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayerController());
	AHGPlayerCharacter* PlayerChar = PC ? PC->GetPlayerCharacterRef() : nullptr;

	const float BoxW = 240.0f;
	const float X = ScreenW - BoxW - 24.0f;
	const float Y = 22.0f;

	DrawRect(FLinearColor(0.05f, 0.07f, 0.11f, 0.85f), X, Y, BoxW, 118.0f);

	// Wanted Stars (1-5)
	int32 Stars = 0;
	EHGWantedState WState = EHGWantedState::Clear;
	if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
	{
		Stars = Wanted->GetWantedStars();
		WState = Wanted->GetWantedState();
	}

	const bool bFlashRed = (WState == EHGWantedState::ActivePursuit) && (FMath::Fmod(GetWorld()->GetTimeSeconds() * 4.5f, 2.0f) < 1.0f);
	FString StarStr;
	for (int32 i = 0; i < 5; ++i)
	{
		StarStr += (i < Stars) ? TEXT("★ ") : TEXT("☆ ");
	}
	const FLinearColor StarCol = (Stars == 0)
		? FLinearColor(0.45f, 0.5f, 0.6f)
		: (bFlashRed ? FLinearColor(1.0f, 0.25f, 0.3f) : FLinearColor(0.35f, 0.65f, 1.0f));
	DrawText(StarStr, StarCol, X + 12, Y + 8, nullptr, 1.45f);

	const float HP = PlayerChar ? PlayerChar->GetHealth() : 100.0f;
	const float Arm = PlayerChar ? PlayerChar->GetArmor() : 50.0f;
	const int32 Cash = PlayerChar ? PlayerChar->GetCashINR() : 2500;
	const FString Weapon = PlayerChar ? PlayerChar->GetEquippedWeaponName() : TEXT("Bijli Stun Carbine");

	// Health bar
	DrawRect(FLinearColor(0.18f, 0.2f, 0.24f), X + 12, Y + 40, BoxW - 24, 10);
	DrawRect(FLinearColor(0.18f, 0.82f, 0.45f), X + 12, Y + 40, (BoxW - 24) * FMath::Clamp(HP / 100.0f, 0.0f, 1.0f), 10);

	// Armor bar
	DrawRect(FLinearColor(0.18f, 0.2f, 0.24f), X + 12, Y + 54, BoxW - 24, 7);
	DrawRect(FLinearColor(0.25f, 0.65f, 1.0f), X + 12, Y + 54, (BoxW - 24) * FMath::Clamp(Arm / 100.0f, 0.0f, 1.0f), 7);

	DrawText(FString::Printf(TEXT("Rs %d"), Cash), FLinearColor(0.4f, 0.95f, 0.55f), X + 12, Y + 68, nullptr, 1.2f);
	DrawText(Weapon, FLinearColor(0.85f, 0.9f, 0.96f), X + 12, Y + 90, nullptr, 0.95f);
}

void AHGHUD::DrawObjectiveAndTime(float ScreenW, float ScreenH)
{
	const float X = 24.0f;
	const float Y = 22.0f;

	FString Header = TEXT("HAZARIBAGH SIMULATOR");
	FString Objective = TEXT("Free Roam | [J] Taxi/Delivery/Race | [E] Talk NPC | [F] Drive | [F8] Demo Panel");

	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>(); Story && Story->IsMissionActive())
	{
		Header = Story->GetCurrentMissionHeader();
		Objective = Story->GetCurrentObjectivePrompt();
	}
	else if (UHGFreeRoamActivitySubsystem* Act = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>(); Act && Act->GetActiveJobType() != EHGFreeRoamJobType::None)
	{
		Header = TEXT("FREE ROAM ACTIVITY");
		Objective = Act->GetActivityPrompt();
	}

	FString EnvInfo = TEXT("09:30 | Clear Sun");
	if (UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		const float H = Env->GetTimeOfDay();
		const bool bIsNight = (H >= 19.0f || H < 6.0f);
		const TCHAR* WStr = (Env->GetWeather() == EHGWeatherType::Rain) ? TEXT("Monsoon Rain")
			: (Env->GetWeather() == EHGWeatherType::Fog ? TEXT("Winter Fog")
				: (bIsNight ? TEXT("Clear Night") : TEXT("Clear Sun")));
		EnvInfo = FString::Printf(TEXT("%s | %s | Markets: %s"), *Env->GetFormattedTime(), WStr,
			Env->AreMarketsOpen() ? TEXT("OPEN") : TEXT("CLOSED"));
	}

	DrawRect(FLinearColor(0.05f, 0.07f, 0.11f, 0.82f), X, Y, 540.0f, 76.0f);
	DrawText(Header + TEXT("   (") + EnvInfo + TEXT(")"), FLinearColor(1.0f, 0.55f, 0.14f), X + 12, Y + 10, nullptr, 1.05f);
	DrawText(Objective, FLinearColor(0.95f, 0.97f, 1.0f), X + 12, Y + 36, nullptr, 1.05f);
}

void AHGHUD::DrawDialogueAndVehicle(float ScreenW, float ScreenH)
{
	AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayerController());
	if (!PC) return;

	// Toast Banner at top-center
	const FString Toast = PC->GetActiveToastBanner();
	if (!Toast.IsEmpty())
	{
		DrawRect(FLinearColor(0.08f, 0.11f, 0.17f, 0.90f), ScreenW * 0.5f - 280.0f, 108.0f, 560.0f, 34.0f);
		DrawText(Toast, FLinearColor(1.0f, 0.78f, 0.25f), ScreenW * 0.5f - 265.0f, 115.0f, nullptr, 1.05f);
	}

	// Vehicle Speedometer + Radio bottom-center
	if (AHGVehicleBase* Veh = Cast<AHGVehicleBase>(PC->GetPawn()))
	{
		const float VX = ScreenW * 0.5f - 170.0f;
		const float VY = ScreenH - 96.0f;
		DrawRect(FLinearColor(0.05f, 0.07f, 0.11f, 0.85f), VX, VY, 340.0f, 64.0f);

		FString RadioTitle = TEXT("Radio Off [R]");
		if (UHGRadioSubsystem* Radio = GetGameInstance()->GetSubsystem<UHGRadioSubsystem>())
		{
			RadioTitle = Radio->GetCurrentStationTitle() + TEXT(" [R]");
		}
		DrawText(FString::Printf(TEXT("%.0f km/h  |  %s"), Veh->GetSpeedKmh(), *Veh->GetVehicleDisplayName()),
			FLinearColor(0.96f, 0.97f, 1.0f), VX + 14, VY + 10, nullptr, 1.15f);
		DrawText(RadioTitle, FLinearColor(1.0f, 0.52f, 0.16f), VX + 14, VY + 36, nullptr, 0.98f);
	}

	// Ollama Hinglish Dialogue Box above bottom-center
	if (GetWorld()->GetTimeSeconds() <= PC->GetDialogueExpireTime() && !PC->GetDialogueLine().IsEmpty())
	{
		const float DX = ScreenW * 0.5f - 320.0f;
		const float DY = ScreenH - 182.0f;
		DrawRect(FLinearColor(0.06f, 0.08f, 0.13f, 0.92f), DX, DY, 640.0f, 74.0f);
		const FString Tag = PC->WasDialogueFromOllama() ? TEXT("Ollama Live Hinglish") : TEXT("Offline Hinglish Fallback");
		DrawText(FString::Printf(TEXT("%s  [%s]"), *PC->GetDialogueSpeaker(), *Tag),
			FLinearColor(1.0f, 0.52f, 0.16f), DX + 14, DY + 8, nullptr, 1.02f);
		DrawText(PC->GetDialogueLine(), FLinearColor(0.95f, 0.96f, 0.98f), DX + 14, DY + 32, nullptr, 1.0f);
	}
}

void AHGHUD::DrawAITelemetryStrip(float ScreenW, float ScreenH)
{
	// Compact live AI telemetry for judges in bottom-center-right (leaves bottom-right corner clear for KP watermark)
	const float X = ScreenW - 430.0f;
	const float Y = ScreenH - 96.0f;

	int32 TrafficCount = 0;
	if (UHGTrafficSubsystem* Traffic = GetWorld()->GetSubsystem<UHGTrafficSubsystem>()) TrafficCount = Traffic->GetActiveTrafficCount();

	int32 PedCount = 0;
	if (UHGPedestrianSubsystem* Ped = GetWorld()->GetSubsystem<UHGPedestrianSubsystem>()) PedCount = Ped->GetActivePedestrianCount();

	FString WantedTxt = TEXT("AI Director: Calm");
	if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
	{
		WantedTxt = Wanted->GetDirectorDecisionSummary();
	}

	FString OllamaTxt = TEXT("Ollama: Offline");
	if (UHGOllamaDialogueSubsystem* Ollama = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>())
	{
		OllamaTxt = TEXT("Ollama: ") + Ollama->GetLastStatusText();
	}

	DrawRect(FLinearColor(0.05f, 0.07f, 0.11f, 0.78f), X, Y, 345.0f, 68.0f);
	DrawText(FString::Printf(TEXT("Traffic AI: %d | StateTree Peds: %d | %s"), TrafficCount, PedCount, *OllamaTxt),
		FLinearColor(0.75f, 0.85f, 0.96f), X + 10, Y + 10, nullptr, 0.88f);
	DrawText(WantedTxt, FLinearColor(1.0f, 0.68f, 0.28f), X + 10, Y + 34, nullptr, 0.88f);
}
