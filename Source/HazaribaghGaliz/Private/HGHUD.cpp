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
#include "HGPartySubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Kismet/GameplayStatics.h"

void AHGHUD::DrawHUD()
{
	Super::DrawHUD();

#if !UE_BUILD_SHIPPING
	if (!bShowHUD)
	{
		return;
	}
#endif

	AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayerController());
	if (!PC || !PC->IsInGameplay() || !Canvas)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;

	DrawWorldObjectiveMarkers(W, H); // v1.1 first, so panels draw on top of the 3D markers
	DrawOSMMinimap(W, H);
	DrawVitalsAndWanted(W, H);
	DrawObjectiveAndTime(W, H);
	DrawDialogueAndVehicle(W, H);
	DrawAITelemetryStrip(W, H);
	DrawPhoneCall(W, H);
	DrawMissionCard(W, H);
	if (PC->IsWorldMapOpen())
	{
		DrawFullWorldMap(W, H);
	}

	// v1.1: tiny crosshair while the EMP pistol is drawn or in FPP (helps aiming)
	if (AHGPlayerCharacter* PCChar = PC->GetPlayerCharacterRef(); PCChar && PC->GetPawn() == PCChar && (PCChar->IsWeaponDrawn() || PCChar->IsFirstPersonView()))
	{
		const FLinearColor CH(0.1f, 0.95f, 1.0f, 0.9f);
		DrawLine(W * 0.5f - 8, H * 0.5f, W * 0.5f - 3, H * 0.5f, CH, 2.0f);
		DrawLine(W * 0.5f + 3, H * 0.5f, W * 0.5f + 8, H * 0.5f, CH, 2.0f);
		DrawLine(W * 0.5f, H * 0.5f - 8, W * 0.5f, H * 0.5f - 3, CH, 2.0f);
		DrawLine(W * 0.5f, H * 0.5f + 3, W * 0.5f, H * 0.5f + 8, CH, 2.0f);
	}
}

bool AHGHUD::GetGuidanceTarget(FVector& OutTarget, FString& OutLabel, FLinearColor& OutColor) const
{
	// Priority: active story objective -> next mission marker -> free-roam job waypoint
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		if (Story->IsMissionActive())
		{
			OutTarget = Story->GetActiveObjectiveLocation();
			OutLabel = Story->GetCurrentObjectivePrompt();
			OutColor = FLinearColor(1.0f, 0.75f, 0.10f); // yellow = current objective
			return true;
		}
	}
	if (UHGFreeRoamActivitySubsystem* Act = GetWorld()->GetSubsystem<UHGFreeRoamActivitySubsystem>(); Act && Act->GetActiveJobType() != EHGFreeRoamJobType::None)
	{
		OutTarget = Act->GetActivityWaypoint();
		OutLabel = Act->GetActivityPrompt();
		OutColor = FLinearColor(0.2f, 1.0f, 0.5f); // green = side job
		return true;
	}
	if (const AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayerController()))
	{
		if (PC->GetCustomGpsTarget(OutTarget, OutLabel))
		{
			OutColor = FLinearColor(0.10f, 0.95f, 1.0f); // cyan = custom GPS pin from [M] map or NPC directions
			return true;
		}
	}
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		FString Contact;
		if (Story->GetMissionStartMarker(OutTarget, OutLabel, Contact))
		{
			OutLabel = FString::Printf(TEXT("MISSION: %s  (%s)"), *OutLabel, *Contact);
			OutColor = FLinearColor(1.0f, 0.15f, 0.80f); // magenta = story mission start
			return true;
		}
	}
	return false;
}

void AHGHUD::UpdateGpsRoute(const FVector& PlayerLoc, const FVector& Target, bool bHasTarget)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Dt = FMath::Clamp(Now - LastHudTime, 0.0f, 0.5f);
	LastHudTime = Now;

	if (!bHasTarget)
	{
		GpsRoute.Reset();
		return;
	}

	// Re-plan every 2 s, immediately if the target moved, or if the player strayed 40 m off the line.
	GpsReplanTimer -= Dt;
	bool bReplan = GpsReplanTimer <= 0.0f || FVector::DistSquared2D(Target, GpsRouteTarget) > 1500.0f * 1500.0f || GpsRoute.Num() == 0;
	if (!bReplan && GpsRoute.Num() > 0)
	{
		float MinD2 = BIG_NUMBER;
		for (int32 i = 0; i < FMath::Min(GpsRoute.Num(), 6); ++i) MinD2 = FMath::Min(MinD2, FVector::DistSquared2D(GpsRoute[i], PlayerLoc));
		bReplan = MinD2 > 4000.0f * 4000.0f;
	}
	if (!bReplan)
	{
		// Trim points we've already passed so the line starts at the player
		while (GpsRoute.Num() > 1 && FVector::DistSquared2D(GpsRoute[0], PlayerLoc) < 1500.0f * 1500.0f) GpsRoute.RemoveAt(0);
		return;
	}

	GpsReplanTimer = 2.0f;
	GpsRouteTarget = Target;
	GpsRoute.Reset();
	UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>();
	if (City && City->IsCityDataLoaded())
	{
		const int32 StartN = City->FindNearestRoadNode(PlayerLoc);
		const int32 GoalN = City->FindNearestRoadNode(Target);
		TArray<int32> Path;
		if (City->FindRoadPathAStar(StartN, GoalN, Path))
		{
			const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
			for (int32 Idx : Path)
			{
				if (Nodes.IsValidIndex(Idx)) GpsRoute.Add(Nodes[Idx].Location);
			}
		}
	}
	GpsRoute.Add(Target); // last leg off the road straight to the objective
}

FString AHGHUD::BuildTurnHint(const FVector& PlayerLoc) const
{
	// Find the first bend sharper than 35 deg along the route and describe it in Hinglish.
	if (GpsRoute.Num() < 3) return TEXT("seedha chalo");
	float Along = FVector::Dist2D(PlayerLoc, GpsRoute[0]);
	for (int32 i = 1; i < GpsRoute.Num() - 1; ++i)
	{
		const FVector In = (GpsRoute[i] - GpsRoute[i - 1]).GetSafeNormal2D();
		const FVector Out = (GpsRoute[i + 1] - GpsRoute[i]).GetSafeNormal2D();
		Along += FVector::Dist2D(GpsRoute[i - 1], GpsRoute[i]);
		const float Dot = FVector::DotProduct(In, Out);
		if (Dot < 0.82f) // > ~35 deg
		{
			const float CrossZ = In.X * Out.Y - In.Y * Out.X; // UE: +X fwd, +Y right -> positive = RIGHT turn
			const int32 Meters = FMath::RoundToInt(Along / 100.0f / 10.0f) * 10;
			if (Dot < -0.5f) return FString::Printf(TEXT("%d m baad U-turn"), Meters);
			return FString::Printf(TEXT("%d m baad %s mudo"), Meters, CrossZ > 0.0f ? TEXT("RIGHT") : TEXT("LEFT"));
		}
		if (Along > 120000.0f) break;
	}
	return TEXT("seedha chalo");
}

void AHGHUD::DrawWorldObjectiveMarkers(float ScreenW, float ScreenH)
{
	APlayerController* PC = GetOwningPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!PC || !PlayerPawn) return;

	FVector Target;
	FString Label;
	FLinearColor Col;
	if (GetGuidanceTarget(Target, Label, Col))
	{
		const FVector MarkerWorld(Target.X, Target.Y, 350.0f);
		const float DistM = FVector::Dist(PlayerPawn->GetActorLocation(), MarkerWorld) / 100.0f;
		const FString DistStr = DistM >= 1000.0f ? FString::Printf(TEXT("%.1f km"), DistM / 1000.0f) : FString::Printf(TEXT("%.0f m"), DistM);

		FVector2D ScreenPos;
		const bool bOnScreen = PC->ProjectWorldLocationToScreen(MarkerWorld, ScreenPos, true) &&
			ScreenPos.X > 30 && ScreenPos.X < ScreenW - 30 && ScreenPos.Y > 30 && ScreenPos.Y < ScreenH - 30;

		// Is the target behind the camera?
		FVector CamLoc; FRotator CamRot;
		PC->GetPlayerViewPoint(CamLoc, CamRot);
		const bool bBehind = FVector::DotProduct(CamRot.Vector(), (MarkerWorld - CamLoc).GetSafeNormal()) < 0.0f;

		if (bOnScreen && !bBehind)
		{
			// Diamond icon + distance
			const float R = 11.0f;
			DrawLine(ScreenPos.X, ScreenPos.Y - R, ScreenPos.X + R, ScreenPos.Y, Col, 3.0f);
			DrawLine(ScreenPos.X + R, ScreenPos.Y, ScreenPos.X, ScreenPos.Y + R, Col, 3.0f);
			DrawLine(ScreenPos.X, ScreenPos.Y + R, ScreenPos.X - R, ScreenPos.Y, Col, 3.0f);
			DrawLine(ScreenPos.X - R, ScreenPos.Y, ScreenPos.X, ScreenPos.Y - R, Col, 3.0f);
			DrawText(DistStr, FLinearColor::White, ScreenPos.X - 18, ScreenPos.Y + 14, nullptr, 0.95f);
		}
		else
		{
			// Edge arrow pointing toward the target (works even when it's behind you)
			const FVector ToT = (MarkerWorld - CamLoc).GetSafeNormal2D();
			const FVector CamFwd = CamRot.Vector().GetSafeNormal2D();
			const FVector CamRight = FRotationMatrix(FRotator(0.0f, CamRot.Yaw, 0.0f)).GetUnitAxis(EAxis::Y);
			const float Ang = FMath::Atan2(FVector::DotProduct(ToT, CamRight), FVector::DotProduct(ToT, CamFwd)); // 0 = ahead, +right
			const FVector2D Center(ScreenW * 0.5f, ScreenH * 0.5f);
			const FVector2D Dir(FMath::Sin(Ang), -FMath::Cos(Ang));
			const float Rad = FMath::Min(ScreenW, ScreenH) * 0.42f;
			const FVector2D Tip = Center + Dir * Rad;
			const FVector2D Perp(-Dir.Y, Dir.X);
			const FVector2D B1 = Tip - Dir * 22.0f + Perp * 12.0f;
			const FVector2D B2 = Tip - Dir * 22.0f - Perp * 12.0f;
			DrawLine(Tip.X, Tip.Y, B1.X, B1.Y, Col, 4.0f);
			DrawLine(Tip.X, Tip.Y, B2.X, B2.Y, Col, 4.0f);
			DrawLine(B1.X, B1.Y, B2.X, B2.Y, Col, 4.0f);
			DrawText(DistStr, FLinearColor::White, Tip.X - 18 - Dir.X * 40.0f, Tip.Y - 8 - Dir.Y * 40.0f, nullptr, 0.9f);
		}
	}

	// Red markers over every remaining mission enemy
	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		TArray<FVector> Enemies;
		Story->GetActiveEnemyLocations(Enemies);
		for (const FVector& E : Enemies)
		{
			FVector2D SP;
			if (PC->ProjectWorldLocationToScreen(E + FVector(0, 0, 130.0f), SP, true))
			{
				DrawRect(FLinearColor(1.0f, 0.15f, 0.2f, 0.95f), SP.X - 5, SP.Y - 5, 10, 10);
			}
		}
	}
}

void AHGHUD::DrawPhoneCall(float ScreenW, float ScreenH)
{
	UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>();
	if (!Story || !Story->IsPhoneCallActive()) return;

	// Word-wrap the current line first so the card height always fits all rows + footer cleanly.
	const FString Line = Story->GetPhoneCurrentLine();
	TArray<FString> Words;
	Line.ParseIntoArray(Words, TEXT(" "));
	TArray<FString> WrappedLines;
	FString Row;
	for (const FString& Wd : Words)
	{
		if (!Row.IsEmpty() && Row.Len() + 1 + Wd.Len() > 38)
		{
			WrappedLines.Add(Row);
			Row.Reset();
		}
		Row += (Row.IsEmpty() ? TEXT("") : TEXT(" ")) + Wd;
	}
	if (!Row.IsEmpty()) WrappedLines.Add(Row);
	if (WrappedLines.Num() == 0) WrappedLines.Add(TEXT(""));

	// Jugaad-Phone: slim neon phone on the right edge, auto-sized height, larger readable text!
	const float PW = 360.0f;
	const float LineH = 26.0f;
	const float PH = 72.0f + WrappedLines.Num() * LineH + 38.0f;
	const float PX = ScreenW - PW - 24.0f;
	const float PY = ScreenH * 0.5f - PH * 0.5f;
	DrawRect(FLinearColor(0.02f, 0.02f, 0.06f, 0.94f), PX, PY, PW, PH);
	DrawLine(PX, PY, PX + PW, PY, FLinearColor(1.0f, 0.15f, 0.8f), 3.0f);
	DrawLine(PX, PY + PH, PX + PW, PY + PH, FLinearColor(0.1f, 0.95f, 1.0f), 2.5f);
	DrawText(TEXT("JUGAAD-PHONE  ·  INCOMING"), FLinearColor(0.1f, 0.95f, 1.0f), PX + 14, PY + 10, nullptr, 1.02f);
	DrawText(Story->GetPhoneCaller(), FLinearColor(1.0f, 0.3f, 0.85f), PX + 14, PY + 34, nullptr, 1.42f);

	float RowY = PY + 70.0f;
	for (const FString& WLine : WrappedLines)
	{
		DrawText(WLine, FLinearColor(0.95f, 0.96f, 1.0f), PX + 14, RowY, nullptr, 1.12f);
		RowY += LineH;
	}
	DrawText(TEXT("[T] dobara suno"), FLinearColor(0.75f, 0.82f, 0.92f), PX + 14, PY + PH - 28.0f, nullptr, 0.96f);
}

void AHGHUD::DrawMissionCard(float ScreenW, float ScreenH)
{
	UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>();
	if (!Story || !Story->IsMissionCardVisible() || Story->IsPhoneCallActive()) return;

	const float CW = 680.0f, CH = 136.0f;
	const float CX = ScreenW * 0.5f - CW * 0.5f;
	const float CY = ScreenH * 0.14f;
	DrawRect(FLinearColor(0.02f, 0.02f, 0.06f, 0.92f), CX, CY, CW, CH);
	DrawRect(FLinearColor(1.0f, 0.15f, 0.8f, 0.95f), CX, CY, 6.0f, CH);
	DrawText(Story->GetMissionCardTitle(), FLinearColor(1.0f, 0.82f, 0.25f), CX + 22, CY + 12, nullptr, 1.58f);

	TArray<FString> Paras;
	Story->GetMissionCardBody().ParseIntoArray(Paras, TEXT("\n"));
	float RowY = CY + 54.0f;
	for (const FString& Para : Paras)
	{
		TArray<FString> Words;
		Para.ParseIntoArray(Words, TEXT(" "));
		FString Row;
		for (const FString& Wd : Words)
		{
			if (Row.Len() + Wd.Len() > 62)
			{
				DrawText(Row, FLinearColor(0.95f, 0.96f, 1.0f), CX + 22, RowY, nullptr, 1.15f);
				RowY += 26.0f;
				Row.Reset();
			}
			Row += (Row.IsEmpty() ? TEXT("") : TEXT(" ")) + Wd;
		}
		if (!Row.IsEmpty()) { DrawText(Row, FLinearColor(0.95f, 0.96f, 1.0f), CX + 22, RowY, nullptr, 1.15f); RowY += 26.0f; }
		if (RowY > CY + CH - 10.0f) break;
	}
}

void AHGHUD::DrawOSMMinimap(float ScreenW, float ScreenH)
{
	const float MapSize = 210.0f;
	const float Margin = 24.0f;
	const float MapX = Margin;
	const float MapY = ScreenH - MapSize - Margin;
	const float CenterX = MapX + MapSize * 0.5f;
	const float CenterY = MapY + MapSize * 0.5f;

	// v1.1 "Hazaribagh Galiz 2172" look: dark glass panel with neon cyan frame + magenta corner ticks
	const FLinearColor FrameCyan(0.10f, 0.95f, 1.0f, 0.95f);
	const FLinearColor TickMagenta(1.0f, 0.18f, 0.78f, 1.0f);
	DrawRect(FLinearColor(0.03f, 0.03f, 0.08f, 0.90f), MapX, MapY, MapSize, MapSize);
	DrawLine(MapX, MapY, MapX + MapSize, MapY, FrameCyan, 2.0f);
	DrawLine(MapX + MapSize, MapY, MapX + MapSize, MapY + MapSize, FrameCyan, 2.0f);
	DrawLine(MapX, MapY + MapSize, MapX + MapSize, MapY + MapSize, FrameCyan, 2.0f);
	DrawLine(MapX, MapY, MapX, MapY + MapSize, FrameCyan, 2.0f);
	DrawLine(MapX, MapY, MapX + 26, MapY, TickMagenta, 4.0f);
	DrawLine(MapX + MapSize - 26, MapY + MapSize, MapX + MapSize, MapY + MapSize, TickMagenta, 4.0f);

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

	// 4. v1.1 GPS: magenta route line along the road graph + target blip (clamped to the map edge)
	FVector Waypoint;
	FString WaypointLabel;
	FLinearColor WaypointCol;
	const bool bHasWaypoint = GetGuidanceTarget(Waypoint, WaypointLabel, WaypointCol);
	UpdateGpsRoute(PlayerLoc, Waypoint, bHasWaypoint);
	if (bHasWaypoint)
	{
		const FLinearColor RouteCol(1.0f, 0.15f, 0.80f, 0.95f);
		FVector2D Prev = FVector2D(CenterX, CenterY);
		for (const FVector& P : GpsRoute)
		{
			const FVector2D Cur = WorldToMap(FVector2D(P));
			if (InsideMap(Prev) && InsideMap(Cur))
			{
				DrawLine(Prev.X, Prev.Y, Cur.X, Cur.Y, RouteCol, 3.6f);
			}
			Prev = Cur;
		}

		FVector2D WM = WorldToMap(FVector2D(Waypoint));
		const bool bOffMap = !InsideMap(WM);
		WM.X = FMath::Clamp(WM.X, MapX + 7, MapX + MapSize - 7);
		WM.Y = FMath::Clamp(WM.Y, MapY + 7, MapY + MapSize - 7);
		const bool bPulse = FMath::Fmod(GetWorld()->GetTimeSeconds() * 2.0f, 2.0f) < 1.3f;
		DrawRect(WaypointCol, WM.X - 5, WM.Y - 5, 10, 10);
		if (bOffMap && bPulse) DrawRect(FLinearColor::White, WM.X - 2, WM.Y - 2, 4, 4);

		// Distance + Hinglish turn hint under the minimap
		const float DistM = FVector::Dist2D(PlayerLoc, Waypoint) / 100.0f;
		const FString DistStr = DistM >= 1000.0f ? FString::Printf(TEXT("%.1f km"), DistM / 1000.0f) : FString::Printf(TEXT("%.0f m"), DistM);
		DrawRect(FLinearColor(0.03f, 0.03f, 0.08f, 0.88f), MapX, MapY + MapSize + 2, MapSize, 20);
		DrawText(FString::Printf(TEXT("GPS %s  %s"), *DistStr, *BuildTurnHint(PlayerLoc)), RouteCol, MapX + 6, MapY + MapSize + 4, nullptr, 0.85f);
	}

	// Mission targets (enemies) as red dots
	if (UHGStorySubsystem* StoryDots = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		TArray<FVector> Enemies;
		StoryDots->GetActiveEnemyLocations(Enemies);
		for (const FVector& E : Enemies)
		{
			const FVector2D EM = WorldToMap(FVector2D(E));
			if (InsideMap(EM)) DrawRect(FLinearColor(1.0f, 0.2f, 0.2f), EM.X - 3, EM.Y - 3, 6, 6);
		}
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
	const FString Weapon = PlayerChar ? PlayerChar->GetEquippedWeaponName() : TEXT("Haath (holstered)");

	// Health bar
	DrawRect(FLinearColor(0.18f, 0.2f, 0.24f), X + 12, Y + 40, BoxW - 24, 10);
	DrawRect(FLinearColor(0.18f, 0.82f, 0.45f), X + 12, Y + 40, (BoxW - 24) * FMath::Clamp(HP / 100.0f, 0.0f, 1.0f), 10);

	// Armor bar
	DrawRect(FLinearColor(0.18f, 0.2f, 0.24f), X + 12, Y + 54, BoxW - 24, 7);
	DrawRect(FLinearColor(0.25f, 0.65f, 1.0f), X + 12, Y + 54, (BoxW - 24) * FMath::Clamp(Arm / 100.0f, 0.0f, 1.0f), 7);

	DrawText(FString::Printf(TEXT("Rs %d"), Cash), FLinearColor(0.4f, 0.95f, 0.55f), X + 12, Y + 68, nullptr, 1.2f);
	DrawText(Weapon, FLinearColor(0.85f, 0.9f, 0.96f), X + 12, Y + 90, nullptr, 0.95f);

	// v2.0 §6A: Dual-Hero Party Status (Rishi & Kishu) with magenta/cyan active highlight + [Tab] hint
	if (UHGPartySubsystem* Party = GetWorld() ? GetWorld()->GetSubsystem<UHGPartySubsystem>() : nullptr)
	{
		const float PY = Y + 126.0f;
		const float CardW = (BoxW - 6.0f) * 0.5f;
		const float CardH = 44.0f;
		auto DrawHeroMini = [&](int32 Idx, EHGHeroId HId, const TCHAR* Name, const FLinearColor& Accent)
		{
			const float CX = X + Idx * (CardW + 6.0f);
			const bool bActive = (Party->GetActiveHeroId() == HId);
			const AHGPlayerCharacter* Hero = Party->GetHeroPawn(HId);
			const float Hhp = Hero ? Hero->GetHealth() : 100.0f;
			const bool bDown = Hero && Hero->IsKnockedOut();

			DrawRect(FLinearColor(0.05f, 0.06f, 0.10f, bActive ? 0.94f : 0.68f), CX, PY, CardW, CardH);
			// Active accent border bar
			DrawRect(bActive ? Accent : FLinearColor(0.28f, 0.32f, 0.40f, 0.7f), CX, PY, CardW, bActive ? 3.5f : 1.5f);
			const FLinearColor PortraitCol = bDown ? FLinearColor(0.75f, 0.18f, 0.18f) : Accent;
			DrawRect(PortraitCol * 0.85f, CX + 6, PY + 8, 26, 26);
			DrawText(HId == EHGHeroId::Rishi ? TEXT("R") : TEXT("K"), FLinearColor::White, CX + 13, PY + 11, nullptr, 1.15f);
			DrawText(Name, bActive ? FLinearColor::White : FLinearColor(0.72f, 0.76f, 0.84f), CX + 38, PY + 6, nullptr, 0.98f);
			// Mini health bar
			DrawRect(FLinearColor(0.16f, 0.18f, 0.24f), CX + 38, PY + 25, CardW - 46, 6);
			DrawRect(bDown ? FLinearColor(0.95f, 0.22f, 0.22f) : Accent, CX + 38, PY + 25, (CardW - 46) * FMath::Clamp(Hhp / 100.0f, 0.0f, 1.0f), 6);
		};
		DrawHeroMini(0, EHGHeroId::Rishi, TEXT("RISHI"), FLinearColor(0.96f, 0.24f, 0.68f)); // Magenta
		DrawHeroMini(1, EHGHeroId::Kishu, TEXT("KISHU"), FLinearColor(0.14f, 0.88f, 0.98f)); // Cyan
		DrawText(TEXT("[Tab] Switch Hero"), FLinearColor(0.84f, 0.88f, 0.96f, 0.9f), X + 58, PY + CardH + 4, nullptr, 0.85f);
	}
}

void AHGHUD::DrawObjectiveAndTime(float ScreenW, float ScreenH)
{
	const float X = 24.0f;
	const float Y = 22.0f;

	FString Header = TEXT("HAZARIBAGH GALIZ 2172");
	FString Objective = TEXT("Free Roam | [J] Jobs | [E] Talk | [F] Drive | [Q] Gun | [V] FPP/TPP | [T] Phone | [F8] Demo");

	if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>(); Story && Story->IsMissionActive())
	{
		Header = Story->GetCurrentMissionHeader() + TEXT("  ·  ") + Story->GetStageProgressText();
		Objective = Story->GetCurrentObjectivePrompt();
	}
	else if (UHGStorySubsystem* StoryIdle = GetWorld()->GetSubsystem<UHGStorySubsystem>())
	{
		FVector MLoc; FString MLabel, MContact;
		if (StoryIdle->GetMissionStartMarker(MLoc, MLabel, MContact))
		{
			Header = TEXT("HAZARIBAGH GALIZ 2172  ·  STORY");
			Objective = StoryIdle->GetCurrentObjectivePrompt();
		}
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

	// v2.1: Show full mission box for 5 seconds when objective changes, then collapse to ONE crisp line at top!
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (Objective != LastObjectivePrompt)
	{
		LastObjectivePrompt = Objective;
		ObjectiveChangedTimeSec = Now;
	}
	const bool bExpanded = (Now - ObjectiveChangedTimeSec) < 5.0f;

	if (bExpanded)
	{
		const float BoxW = FMath::Min(ScreenW - 320.0f, FMath::Max(760.0f, static_cast<float>(Objective.Len()) * 9.6f + 56.0f));
		DrawRect(FLinearColor(0.03f, 0.03f, 0.08f, 0.88f), X, Y, BoxW, 86.0f);
		DrawRect(FLinearColor(1.0f, 0.15f, 0.8f, 0.95f), X, Y, 5.0f, 86.0f);
		DrawText(Header + TEXT("   (") + EnvInfo + TEXT(")"), FLinearColor(0.1f, 0.95f, 1.0f), X + 14, Y + 10, nullptr, 1.18f);
		DrawText(Objective, FLinearColor(0.95f, 0.97f, 1.0f), X + 14, Y + 42, nullptr, 1.18f);
	}
	else
	{
		// Clean word-safe single line (never cuts mid-word like "follo")
		FString ShortLine = Objective;
		if (ShortLine.Len() > 118)
		{
			int32 CutIdx = 118;
			ShortLine.Left(118).FindLastChar(TEXT(' '), CutIdx);
			if (CutIdx < 40) CutIdx = 118;
			ShortLine = ShortLine.Left(CutIdx) + TEXT("...");
		}
		const float BoxW = FMath::Min(ScreenW - 340.0f, FMath::Max(400.0f, static_cast<float>(ShortLine.Len()) * 8.4f + 36.0f));
		DrawRect(FLinearColor(0.03f, 0.03f, 0.08f, 0.80f), X, Y, BoxW, 38.0f);
		DrawRect(FLinearColor(1.0f, 0.15f, 0.8f, 0.95f), X, Y, 4.0f, 38.0f);
		DrawText(ShortLine, FLinearColor(0.95f, 0.97f, 1.0f), X + 12, Y + 9, nullptr, 1.08f);
	}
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

	// v2.1: Phone box and talk box are NEVER shown together!
	const UHGStorySubsystem* StoryChk = GetWorld() ? GetWorld()->GetSubsystem<UHGStorySubsystem>() : nullptr;
	const bool bPhoneActive = (StoryChk && StoryChk->IsPhoneCallActive());

	// Built-in Hinglish Dialogue Box above bottom-center (with 4 reply choices, larger readable text!)
	if (!bPhoneActive && GetWorld()->GetTimeSeconds() <= PC->GetDialogueExpireTime() && !PC->GetDialogueLine().IsEmpty())
	{
		const float DX = ScreenW * 0.5f - 400.0f;
		const float DY = ScreenH - 224.0f;
		DrawRect(FLinearColor(0.05f, 0.07f, 0.13f, 0.95f), DX, DY, 800.0f, 112.0f);
		DrawRect(FLinearColor(0.10f, 0.95f, 1.0f, 0.95f), DX, DY, 5.0f, 112.0f);
		DrawText(PC->GetDialogueSpeaker(), FLinearColor(1.0f, 0.62f, 0.18f), DX + 16, DY + 10, nullptr, 1.24f);
		DrawText(PC->GetDialogueLine(), FLinearColor(0.95f, 0.96f, 0.98f), DX + 16, DY + 40, nullptr, 1.15f);
		DrawText(TEXT("[1] Greet   [2] Ask Work   [3] Ask Directions (GPS)   [4] Ask News"),
			FLinearColor(0.15f, 0.92f, 1.0f), DX + 16, DY + 76, nullptr, 1.02f);
	}
}

void AHGHUD::DrawAITelemetryStrip(float ScreenW, float ScreenH)
{
	// Step 4: NEVER show "Ollama Offline" to normal players — keep Ollama status strictly inside [F8] Demo Panel.
	const float X = ScreenW - 410.0f;
	const float Y = ScreenH - 96.0f;

	int32 TrafficCount = 0;
	if (UHGTrafficSubsystem* Traffic = GetWorld()->GetSubsystem<UHGTrafficSubsystem>()) TrafficCount = Traffic->GetActiveTrafficCount();

	int32 PedCount = 0;
	if (UHGPedestrianSubsystem* Ped = GetWorld()->GetSubsystem<UHGPedestrianSubsystem>()) PedCount = Ped->GetActivePedestrianCount();

	FString WantedTxt = TEXT("City calm. No active alerts.");
	if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
	{
		WantedTxt = Wanted->GetDirectorDecisionSummary();
	}

	DrawRect(FLinearColor(0.05f, 0.07f, 0.11f, 0.78f), X, Y, 325.0f, 68.0f);
	DrawText(FString::Printf(TEXT("Traffic: %d | Crowd: %d | [M] Map"), TrafficCount, PedCount),
		FLinearColor(0.75f, 0.85f, 0.96f), X + 10, Y + 10, nullptr, 0.90f);
	DrawText(WantedTxt, FLinearColor(1.0f, 0.68f, 0.28f), X + 10, Y + 34, nullptr, 0.88f);
}

void AHGHUD::DrawFullWorldMap(float ScreenW, float ScreenH)
{
	AHGPlayerController* PC = Cast<AHGPlayerController>(GetOwningPlayerController());
	UHGCityDataSubsystem* City = GetWorld() ? GetWorld()->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!PC || !City) return;

	// Full-screen dim backdrop + bordered interactive map viewport
	DrawRect(FLinearColor(0.01f, 0.01f, 0.04f, 0.92f), 0, 0, ScreenW, ScreenH);
	const float MapW = FMath::Max(400.0f, ScreenW - 120.0f);
	const float MapH = FMath::Max(300.0f, ScreenH - 160.0f);
	const float MapX = (ScreenW - MapW) * 0.5f;
	const float MapY = (ScreenH - MapH) * 0.5f;
	DrawRect(FLinearColor(0.06f, 0.07f, 0.14f, 0.98f), MapX, MapY, MapW, MapH);
	DrawLine(MapX, MapY, MapX + MapW, MapY, FLinearColor(0.10f, 0.95f, 1.0f), 2.5f);
	DrawLine(MapX, MapY + MapH, MapX + MapW, MapY + MapH, FLinearColor(1.0f, 0.15f, 0.80f), 2.5f);
	DrawLine(MapX, MapY, MapX, MapY + MapH, FLinearColor(0.10f, 0.95f, 1.0f), 2.0f);
	DrawLine(MapX + MapW, MapY, MapX + MapW, MapY + MapH, FLinearColor(1.0f, 0.15f, 0.80f), 2.0f);

	const FVector2D CenterCm = PC->GetWorldMapCenterCm();
	const float Zoom = FMath::Max(PC->GetWorldMapZoom(), 0.15f);
	const float CmPerPx = 650.0f / Zoom;
	const float HalfWorldX = (MapW * 0.5f) * CmPerPx;
	const float HalfWorldY = (MapH * 0.5f) * CmPerPx;
	const FBox2D ViewBox(CenterCm - FVector2D(HalfWorldX, HalfWorldY), CenterCm + FVector2D(HalfWorldX, HalfWorldY));

	auto ToPx = [&](const FVector2D& W2D) -> FVector2D
	{
		return FVector2D(
			MapX + MapW * 0.5f + (W2D.X - CenterCm.X) / CmPerPx,
			MapY + MapH * 0.5f + (W2D.Y - CenterCm.Y) / CmPerPx);
	};
	auto InMap = [&](const FVector2D& P) -> bool
	{
		return P.X >= MapX && P.X <= MapX + MapW && P.Y >= MapY && P.Y <= MapY + MapH;
	};

	// Forests
	for (const FHGWaterPolygon& Poly : City->GetForestPolygons())
	{
		if (Poly.Points.Num() < 2) continue;
		const FVector2D C = ToPx(Poly.Points[0]);
		if (!InMap(C)) continue;
		for (int32 i = 0; i < Poly.Points.Num(); ++i)
		{
			const FVector2D A = ToPx(Poly.Points[i]);
			const FVector2D B = ToPx(Poly.Points[(i + 1) % Poly.Points.Num()]);
			if (InMap(A) && InMap(B)) DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.14f, 0.42f, 0.22f, 0.7f), 1.5f);
		}
	}

	// Water polygons (Jheel & dams)
	for (const FHGWaterPolygon& Poly : City->GetWaterPolygons())
	{
		for (int32 i = 0; i < Poly.Points.Num(); ++i)
		{
			const FVector2D A = ToPx(Poly.Points[i]);
			const FVector2D B = ToPx(Poly.Points[(i + 1) % Poly.Points.Num()]);
			if (InMap(A) && InMap(B)) DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.15f, 0.65f, 1.0f, 0.9f), 2.5f);
		}
	}

	// Rivers
	for (const TArray<FVector2D>& Riv : City->GetMinimapRivers())
	{
		for (int32 i = 1; i < Riv.Num(); ++i)
		{
			const FVector2D A = ToPx(Riv[i - 1]), B = ToPx(Riv[i]);
			if (InMap(A) && InMap(B)) DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.12f, 0.55f, 0.92f, 0.85f), 2.0f);
		}
	}

	// OSM Roads (AABB-culled)
	const TArray<TArray<FVector2D>>& Roads = City->GetMinimapRoads();
	const TArray<FBox2D>& Bounds = City->GetMinimapRoadBounds();
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		if (Bounds.IsValidIndex(r) && !ViewBox.Intersect(Bounds[r])) continue;
		const TArray<FVector2D>& Poly = Roads[r];
		for (int32 i = 1; i < Poly.Num(); ++i)
		{
			const FVector2D A = ToPx(Poly[i - 1]), B = ToPx(Poly[i]);
			if (InMap(A) && InMap(B)) DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.58f, 0.64f, 0.78f, 0.75f), 1.3f);
		}
	}

	// Active A* GPS route line
	for (int32 i = 1; i < GpsRoute.Num(); ++i)
	{
		const FVector2D A = ToPx(FVector2D(GpsRoute[i - 1].X, GpsRoute[i - 1].Y));
		const FVector2D B = ToPx(FVector2D(GpsRoute[i].X, GpsRoute[i].Y));
		if (InMap(A) && InMap(B)) DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(1.0f, 0.22f, 0.85f, 0.95f), 3.0f);
	}

	// Landmark markers + names
	for (const FHGLandmark& Lm : City->GetLandmarks())
	{
		const FVector2D P = ToPx(FVector2D(Lm.Location.X, Lm.Location.Y));
		if (!InMap(P)) continue;
		DrawRect(FLinearColor(1.0f, 0.78f, 0.16f, 0.95f), P.X - 4, P.Y - 4, 8, 8);
		DrawText(Lm.Name, FLinearColor(0.98f, 0.92f, 0.72f), P.X + 8, P.Y - 7, nullptr, 0.88f);
	}

	// Custom GPS pin
	FVector GpsLoc; FString GpsLbl;
	if (PC->GetCustomGpsTarget(GpsLoc, GpsLbl))
	{
		const FVector2D GP = ToPx(FVector2D(GpsLoc.X, GpsLoc.Y));
		if (InMap(GP))
		{
			DrawRect(FLinearColor(0.10f, 0.95f, 1.0f, 1.0f), GP.X - 6, GP.Y - 6, 12, 12);
			DrawText(TEXT("GPS: ") + GpsLbl, FLinearColor(0.10f, 0.95f, 1.0f), GP.X + 10, GP.Y - 8, nullptr, 0.92f);
		}
	}

	// Player indicator
	if (APawn* P = PC->GetPawn())
	{
		const FVector2D PP = ToPx(FVector2D(P->GetActorLocation().X, P->GetActorLocation().Y));
		if (InMap(PP))
		{
			DrawRect(FLinearColor(0.2f, 1.0f, 0.4f, 1.0f), PP.X - 6, PP.Y - 6, 12, 12);
			DrawText(TEXT("YOU"), FLinearColor(0.2f, 1.0f, 0.4f), PP.X + 9, PP.Y - 8, nullptr, 0.9f);
		}
	}

	// Header & Footer controls bar
	DrawText(FString::Printf(TEXT("HAZARIBAGH 2172 — FULL MAP   (Zoom %.2fx)   © OpenStreetMap contributors"), Zoom),
		FLinearColor(0.10f, 0.95f, 1.0f), MapX, MapY - 36, nullptr, 1.25f);
	DrawText(TEXT("[WASD / Arrows / Right-Drag] Pan   |   [Wheel / +/-] Zoom   |   [Left-Click] Set GPS   |   [Enter] Fast Travel to Landmark   |   [M / Esc] Close"),
		FLinearColor(0.88f, 0.92f, 0.98f), MapX, MapY + MapH + 14, nullptr, 0.95f);
}
