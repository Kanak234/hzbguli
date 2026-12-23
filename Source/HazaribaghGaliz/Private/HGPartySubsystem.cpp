// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPartySubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityLoader.h"
#include "HGPartnerAIController.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGStorySubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Camera/CameraActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"

void UHGPartySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
}

void UHGPartySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// v2.0 FINAL_FIX: Retry deferred save-load party restore until both hero pawns exist & TrySwitchHero succeeds
	if (bPendingLoadParty)
	{
		AHGPlayerController* LPC = PendingLoadPC.Get();
		if (RishiPawn.IsValid() && KishuPawn.IsValid() && LPC)
		{
			if (PendingLoadRishi.bValid)
			{
				RishiPawn->SetActorLocationAndRotation(FindSafeGroundNear(PendingLoadRishi.Location, RishiPawn.Get()), PendingLoadRishi.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
				RishiPawn->SetVitals(PendingLoadRishi.Health, PendingLoadRishi.Armor);
				PendingLoadRishi.bValid = false;
			}
			if (PendingLoadKishu.bValid)
			{
				KishuPawn->SetActorLocationAndRotation(FindSafeGroundNear(PendingLoadKishu.Location, KishuPawn.Get()), PendingLoadKishu.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
				KishuPawn->SetVitals(PendingLoadKishu.Health, PendingLoadKishu.Armor);
				PendingLoadKishu.bValid = false;
			}
			if (ActiveHeroId == PendingLoadActiveId)
			{
				bPendingLoadParty = false;
				LPC->SetCachedHeroPawn(GetActiveHero());
				LPC->SetViewTargetWithBlend(GetActiveHero(), 0.0f);
			}
			else
			{
				FString Reason;
				if (TrySwitchHero(LPC, Reason, true))
				{
					bPendingLoadParty = false;
					UE_LOG(LogHG, Log, TEXT("[PARTY] Deferred save-load hero switch succeeded -> %s"), *GetActiveHero()->GetHeroDisplayName());
				}
				else if (--PendingLoadRetriesLeft <= 0)
				{
					bPendingLoadParty = false;
					UE_LOG(LogHG, Warning, TEXT("[PARTY] Save-load hero switch to %s FAILED after retries: %s (syncing HUD/camera to active hero %s)"),
						(PendingLoadActiveId == EHGHeroId::Kishu) ? TEXT("Kishu") : TEXT("Rishi"),
						*Reason, *GetActiveHero()->GetHeroDisplayName());
					LPC->SetCachedHeroPawn(GetActiveHero());
					LPC->SetViewTargetWithBlend(GetActiveHero(), 0.0f);
				}
			}
		}
		else if (--PendingLoadRetriesLeft <= 0)
		{
			bPendingLoadParty = false;
			UE_LOG(LogHG, Warning, TEXT("[PARTY] Save-load aborted: hero pawns not ready (Rishi=%d Kishu=%d PC=%d)"),
				RishiPawn.IsValid() ? 1 : 0, KishuPawn.IsValid() ? 1 : 0, LPC ? 1 : 0);
		}
	}

	if (SwitchTransitionTimer > 0.0f)
	{
		SwitchTransitionTimer = FMath::Max(0.0f, SwitchTransitionTimer - DeltaTime);
		if (bFarCamArcActive && SwitchCamActor.IsValid() && SwitchCamPC.IsValid())
		{
			const float T = 1.0f - (SwitchTransitionTimer / FMath::Max(0.01f, SwitchTransitionDuration));
			// 3-stage cinematic arc (< 2.0 s total): rise up -> move across city -> drop smoothly onto new hero!
			const float ArcHeight = FMath::Clamp(FVector::Dist2D(FarCamStart, FarCamEnd) * 0.42f, 2200.0f, 11000.0f);
			FVector CamPos;
			FVector LookPos;
			if (T < 0.30f)
			{
				const float E = FMath::InterpEaseOut(0.0f, 1.0f, T / 0.30f, 2.0f);
				CamPos = FarCamStart + FVector(0.0f, 0.0f, ArcHeight * E);
				LookPos = FarCamLookStart;
			}
			else if (T < 0.72f)
			{
				const float E = FMath::InterpEaseInOut(0.0f, 1.0f, (T - 0.30f) / 0.42f, 2.0f);
				CamPos = FMath::Lerp(FarCamStart, FarCamEnd, E) + FVector(0.0f, 0.0f, ArcHeight);
				LookPos = FMath::Lerp(FarCamLookStart, FarCamLookEnd, E);
			}
			else
			{
				const float E = FMath::InterpEaseIn(0.0f, 1.0f, (T - 0.72f) / 0.28f, 2.0f);
				CamPos = FarCamEnd + FVector(0.0f, 0.0f, ArcHeight * (1.0f - E));
				LookPos = FarCamLookEnd;
			}
			SwitchCamActor->SetActorLocationAndRotation(CamPos, UKismetMathLibrary::FindLookAtRotation(CamPos, LookPos));
			if (SwitchTransitionTimer <= 0.0f)
			{
				bFarCamArcActive = false;
				if (SwitchCamFinalTarget.IsValid())
				{
					SwitchCamPC->SetViewTargetWithBlend(SwitchCamFinalTarget.Get(), 0.22f);
				}
			}
		}
	}
}

AHGPlayerCharacter* UHGPartySubsystem::GetHeroPawn(EHGHeroId HeroId) const
{
	return (HeroId == EHGHeroId::Rishi) ? RishiPawn.Get() : KishuPawn.Get();
}

AHGPlayerCharacter* UHGPartySubsystem::GetActiveHero() const
{
	return GetHeroPawn(ActiveHeroId);
}

AHGPlayerCharacter* UHGPartySubsystem::GetInactiveHero() const
{
	return GetHeroPawn((ActiveHeroId == EHGHeroId::Rishi) ? EHGHeroId::Kishu : EHGHeroId::Rishi);
}

bool UHGPartySubsystem::AreHeroesTogether() const
{
	const AHGPlayerCharacter* R = RishiPawn.Get();
	const AHGPlayerCharacter* K = KishuPawn.Get();
	if (!R || !K) return true;
	return FVector::Dist2D(R->GetActorLocation(), K->GetActorLocation()) <= 6000.0f; // 60 m
}

bool UHGPartySubsystem::AreBothHeroesDown() const
{
	const AHGPlayerCharacter* R = RishiPawn.Get();
	const AHGPlayerCharacter* K = KishuPawn.Get();
	return R && K && R->IsKnockedOut() && K->IsKnockedOut();
}

void UHGPartySubsystem::SetScriptedSwitchBlocked(bool bBlocked, const FString& Reason)
{
	bScriptedBlocked = bBlocked;
	ScriptedBlockReason = Reason;
}

FVector UHGPartySubsystem::FindSafeGroundNear(const FVector& Desired, AActor* IgnoreActor) const
{
	UWorld* World = GetWorld();
	if (!World) return Desired;

	FVector SafeLoc = Desired;
	float SafeYaw = IgnoreActor ? IgnoreActor->GetActorRotation().Yaw : 0.0f;
	const FVector FaceTarget = Desired + (IgnoreActor ? IgnoreActor->GetActorForwardVector() * 1000.0f : FVector(1000.0f, 0.0f, 0.0f));
	if (UHGStorySubsystem::FindOpenSpotNear(World, Desired, FaceTarget, IgnoreActor, SafeLoc, SafeYaw, false))
	{
		return SafeLoc;
	}

	FVector Out = Desired;
	FHitResult Hit;
	FCollisionQueryParams QP;
	if (IgnoreActor) QP.AddIgnoredActor(IgnoreActor);
	if (RishiPawn.IsValid()) QP.AddIgnoredActor(RishiPawn.Get());
	if (KishuPawn.IsValid()) QP.AddIgnoredActor(KishuPawn.Get());
	if (World->LineTraceSingleByChannel(Hit, Desired + FVector(0, 0, 500.0f), Desired - FVector(0, 0, 900.0f), ECC_WorldStatic, QP))
	{
		Out.Z = Hit.ImpactPoint.Z + 96.0f;
	}
	else if (Out.Z < 92.0f)
	{
		Out.Z = 96.0f;
	}
	return Out;
}

void UHGPartySubsystem::EnsurePartyInitialized(AHGPlayerController* PC, AHGPlayerCharacter* InitialRishi)
{
	UWorld* World = GetWorld();
	if (!World || !InitialRishi) return;

	if (!RishiPawn.IsValid())
	{
		RishiPawn = InitialRishi;
		InitialRishi->ApplyHeroProfile(EHGHeroId::Rishi);
		ActiveHeroId = EHGHeroId::Rishi;
	}

	if (!KishuPawn.IsValid())
	{
		const FVector SpawnLoc = FindSafeGroundNear(
			InitialRishi->GetActorLocation() - InitialRishi->GetActorRightVector() * 210.0f - InitialRishi->GetActorForwardVector() * 140.0f,
			InitialRishi);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AHGPlayerCharacter* SpawnedKishu = World->SpawnActor<AHGPlayerCharacter>(
			AHGPlayerCharacter::StaticClass(), SpawnLoc, InitialRishi->GetActorRotation(), SP);
		if (SpawnedKishu)
		{
			SpawnedKishu->ApplyHeroProfile(EHGHeroId::Kishu);
			KishuPawn = SpawnedKishu;

			if (!PartnerAI.IsValid())
			{
				PartnerAI = World->SpawnActor<AHGPartnerAIController>(AHGPartnerAIController::StaticClass());
			}
			if (PartnerAI.IsValid())
			{
				PartnerAI->Possess(SpawnedKishu);
				PartnerAI->SetPartnerTarget(InitialRishi);
				PartnerAI->SetPartnerActive(true);
			}
			UE_LOG(LogHG, Display, TEXT("[PARTY] Spawned partner hero Kishu at %s"), *SpawnLoc.ToCompactString());
		}
	}
}

bool UHGPartySubsystem::TrySwitchHero(AHGPlayerController* PC, FString& OutBlockedReason, bool bBypassDistanceCamera)
{
	if (!PC) { OutBlockedReason = TEXT("No controller"); return false; }
	if (bScriptedBlocked)
	{
		OutBlockedReason = ScriptedBlockReason.IsEmpty() ? TEXT("Switch locked during mission beat") : ScriptedBlockReason;
		return false;
	}

	AHGPlayerCharacter* CurHero = GetActiveHero();
	AHGPlayerCharacter* NextHero = GetInactiveHero();
	if (!CurHero || !NextHero)
	{
		OutBlockedReason = TEXT("Partner unavailable");
		return false;
	}
	if (NextHero->IsKnockedOut())
	{
		OutBlockedReason = FString::Printf(TEXT("%s knocked out — revive pehle!"), *NextHero->GetHeroDisplayName());
		return false;
	}
	if (CurHero->GetCharacterMovement() && CurHero->GetCharacterMovement()->IsFalling() && !CurHero->GetCurrentVehicle())
	{
		OutBlockedReason = TEXT("Cannot switch while falling");
		return false;
	}

	const bool bTogether = AreHeroesTogether();
	UHGWantedDirectorSubsystem* Wanted = GetWorld() ? GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>() : nullptr;
	if (Wanted && !bTogether)
	{
		if (ActiveHeroId == EHGHeroId::Rishi) StoredRishiWanted = Wanted->GetWantedStars();
		else StoredKishuWanted = Wanted->GetWantedStars();
	}

	// Ensure destination city chunk streams BEFORE control returns (never drop hero through ground!)
	if (!bTogether)
	{
		if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(GetWorld(), AHGCityLoader::StaticClass())))
		{
			Loader->ForceStreamAroundLocation(NextHero->GetActorLocation());
		}
		if (!NextHero->GetCurrentVehicle())
		{
			NextHero->SetActorLocation(FindSafeGroundNear(NextHero->GetActorLocation(), NextHero), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	// Swap active hero ID and hand off PartnerAI cleanly
	const EHGHeroId NewId = (ActiveHeroId == EHGHeroId::Rishi) ? EHGHeroId::Kishu : EHGHeroId::Rishi;
	ActiveHeroId = NewId;
	TotalSwitchCount++;

	if (!PartnerAI.IsValid() && GetWorld())
	{
		PartnerAI = GetWorld()->SpawnActor<AHGPartnerAIController>(AHGPartnerAIController::StaticClass());
	}

	// In-vehicle swap: both ride together; if active hero drives, new hero takes the wheel cleanly!
	if (AHGVehicleBase* SharedVeh = CurHero->GetCurrentVehicle())
	{
		SharedVeh->SwapDriverSilent(CurHero, NextHero);
		if (PartnerAI.IsValid())
		{
			PartnerAI->Possess(CurHero);
			PartnerAI->SetPartnerTarget(NextHero);
			PartnerAI->SetPartnerActive(true);
		}
		PC->SetCachedHeroPawn(NextHero);
		PC->PossessVehicle(SharedVeh);
	}
	else
	{
		if (PartnerAI.IsValid())
		{
			PartnerAI->UnPossess();
		}
		PC->SetCachedHeroPawn(NextHero);
		PC->PossessPlayerCharacter(NextHero);
		if (PartnerAI.IsValid())
		{
			PartnerAI->Possess(CurHero);
			PartnerAI->SetPartnerTarget(NextHero);
			PartnerAI->SetPartnerActive(true);
		}
	}

	if (Wanted && !bTogether)
	{
		Wanted->SetWantedStarsForHeroSwitch((NewId == EHGHeroId::Rishi) ? StoredRishiWanted : StoredKishuWanted);
	}

	// Real rise -> move -> drop camera blend when heroes are >= 60 m apart!
	const FVector OldCamLoc = CurHero->GetActorLocation() - CurHero->GetActorForwardVector() * 420.0f + FVector(0.0f, 0.0f, 210.0f);
	const FVector OldLook = CurHero->GetActorLocation() + FVector(0.0f, 0.0f, 95.0f);
	AActor* NewTargetActor = NextHero->GetCurrentVehicle() ? static_cast<AActor*>(NextHero->GetCurrentVehicle()) : static_cast<AActor*>(NextHero);
	const FVector NewCamLoc = NextHero->GetActorLocation() - NextHero->GetActorForwardVector() * 420.0f + FVector(0.0f, 0.0f, 210.0f);
	const FVector NewLook = NextHero->GetActorLocation() + FVector(0.0f, 0.0f, 95.0f);

	if (!bBypassDistanceCamera && !bTogether && GetWorld())
	{
		if (!SwitchCamActor.IsValid())
		{
			SwitchCamActor = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), OldCamLoc, UKismetMathLibrary::FindLookAtRotation(OldCamLoc, OldLook));
		}
		if (SwitchCamActor.IsValid())
		{
			bFarCamArcActive = true;
			FarCamStart = OldCamLoc;
			FarCamEnd = NewCamLoc;
			FarCamLookStart = OldLook;
			FarCamLookEnd = NewLook;
			SwitchCamPC = PC;
			SwitchCamFinalTarget = NewTargetActor;
			SwitchTransitionDuration = 1.90f;
			SwitchTransitionTimer = 1.90f;
			SwitchCamActor->SetActorLocationAndRotation(OldCamLoc, UKismetMathLibrary::FindLookAtRotation(OldCamLoc, OldLook));
			PC->SetViewTargetWithBlend(SwitchCamActor.Get(), 0.0f);
		}
	}
	else
	{
		bFarCamArcActive = false;
		SwitchTransitionDuration = bBypassDistanceCamera ? 0.0f : 0.35f;
		SwitchTransitionTimer = SwitchTransitionDuration;
	}
	UE_LOG(LogHG, Log, TEXT("[PARTY] Switched #%d -> %s (together=%d farArc=%d)"), TotalSwitchCount, *NextHero->GetHeroDisplayName(), bTogether ? 1 : 0, bFarCamArcActive ? 1 : 0);
	return true;
}

void UHGPartySubsystem::HandleHeroKnockedOut(AHGPlayerCharacter* DownHero, AHGPlayerController* PC)
{
	if (!DownHero || !PC) return;
	if (AreBothHeroesDown())
	{
		PC->ShowToastBanner(TEXT("Dono heroes knocked out! Respawning at Hospital..."));
		if (RishiPawn.IsValid()) RishiPawn->ReviveHero(100.0f);
		if (KishuPawn.IsValid()) KishuPawn->ReviveHero(100.0f);
		return;
	}
	if (DownHero == GetActiveHero())
	{
		FString Reason;
		if (TrySwitchHero(PC, Reason, false))
		{
			PC->ShowToastBanner(FString::Printf(TEXT("%s down! Switched to %s — help them up!"),
				*DownHero->GetHeroDisplayName(), *GetActiveHero()->GetHeroDisplayName()));
		}
	}
}

void UHGPartySubsystem::SavePartyStateTo(EHGHeroId& OutActiveId, FHGHeroSaveData& OutRishi, FHGHeroSaveData& OutKishu) const
{
	OutActiveId = ActiveHeroId;
	auto Fill = [](const AHGPlayerCharacter* H, FHGHeroSaveData& Out) {
		if (!H) return;
		Out.bValid = true;
		Out.Health = H->GetHealth();
		Out.Armor = H->GetArmor();
		Out.Location = H->GetActorLocation();
		Out.Rotation = H->GetActorRotation();
		Out.bWeaponDrawn = H->IsWeaponDrawn();
	};
	Fill(RishiPawn.Get(), OutRishi);
	Fill(KishuPawn.Get(), OutKishu);
}

void UHGPartySubsystem::ApplyPartyStateFrom(EHGHeroId InActiveId, const FHGHeroSaveData& InRishi, const FHGHeroSaveData& InKishu, AHGPlayerController* PC)
{
	// Wait until BOTH hero pawns exist before switching!
	if (!RishiPawn.IsValid() || !KishuPawn.IsValid())
	{
		if (PC && PC->GetPlayerCharacterRef())
		{
			EnsurePartyInitialized(PC, PC->GetPlayerCharacterRef());
		}
	}
	if (!RishiPawn.IsValid() || !KishuPawn.IsValid())
	{
		bPendingLoadParty = true;
		PendingLoadActiveId = InActiveId;
		PendingLoadRishi = InRishi;
		PendingLoadKishu = InKishu;
		PendingLoadPC = PC;
		PendingLoadRetriesLeft = 30;
		UE_LOG(LogHG, Warning, TEXT("[PARTY] ApplyPartyStateFrom deferred: waiting for both hero pawns (Rishi=%d Kishu=%d)"),
			RishiPawn.IsValid() ? 1 : 0, KishuPawn.IsValid() ? 1 : 0);
		return;
	}

	if (InRishi.bValid)
	{
		RishiPawn->SetActorLocationAndRotation(FindSafeGroundNear(InRishi.Location, RishiPawn.Get()), InRishi.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		RishiPawn->SetVitals(InRishi.Health, InRishi.Armor);
	}
	if (InKishu.bValid)
	{
		KishuPawn->SetActorLocationAndRotation(FindSafeGroundNear(InKishu.Location, KishuPawn.Get()), InKishu.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		KishuPawn->SetVitals(InKishu.Health, InKishu.Armor);
	}
	else
	{
		// Legacy v1 save migration: place Kishu safely beside Rishi!
		const FVector SafeBeside = FindSafeGroundNear(RishiPawn->GetActorLocation() - RishiPawn->GetActorRightVector() * 210.0f, KishuPawn.Get());
		KishuPawn->SetActorLocationAndRotation(SafeBeside, RishiPawn->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		KishuPawn->SetVitals(100.0f, 50.0f);
	}

	if (PC)
	{
		if (ActiveHeroId != InActiveId)
		{
			FString Reason;
			if (!TrySwitchHero(PC, Reason, true))
			{
				bPendingLoadParty = true;
				PendingLoadActiveId = InActiveId;
				PendingLoadRishi = InRishi;
				PendingLoadKishu = InKishu;
				PendingLoadPC = PC;
				PendingLoadRetriesLeft = 12;
				UE_LOG(LogHG, Warning, TEXT("[PARTY] ApplyPartyStateFrom: TrySwitchHero failed (%s) — retrying for 12 ticks"), *Reason);
			}
		}
		else
		{
			bPendingLoadParty = false;
		}
		// Keep HUD, camera, and active hero strictly in agreement!
		if (AHGPlayerCharacter* Act = GetActiveHero())
		{
			PC->SetCachedHeroPawn(Act);
			AActor* Target = Act->GetCurrentVehicle() ? static_cast<AActor*>(Act->GetCurrentVehicle()) : static_cast<AActor*>(Act);
			PC->SetViewTargetWithBlend(Target, 0.0f);
		}
	}
}
