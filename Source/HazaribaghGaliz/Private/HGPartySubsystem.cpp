// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPartySubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGCityLoader.h"
#include "HGPartnerAIController.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

void UHGPartySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
}

void UHGPartySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (SwitchTransitionTimer > 0.0f)
	{
		SwitchTransitionTimer = FMath::Max(0.0f, SwitchTransitionTimer - DeltaTime);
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
	FVector Out = Desired;
	if (!World) return Out;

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

	// Brief camera transition (< 0.45 s together, < 2.2 s apart)
	SwitchTransitionTimer = bBypassDistanceCamera ? 0.0f : (bTogether ? 0.35f : 1.65f);
	UE_LOG(LogHG, Log, TEXT("[PARTY] Switched #%d -> %s (together=%d)"), TotalSwitchCount, *NextHero->GetHeroDisplayName(), bTogether ? 1 : 0);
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
	if (RishiPawn.IsValid() && InRishi.bValid)
	{
		RishiPawn->SetActorLocationAndRotation(FindSafeGroundNear(InRishi.Location, RishiPawn.Get()), InRishi.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		RishiPawn->SetVitals(InRishi.Health, InRishi.Armor);
	}
	if (KishuPawn.IsValid())
	{
		if (InKishu.bValid)
		{
			KishuPawn->SetActorLocationAndRotation(FindSafeGroundNear(InKishu.Location, KishuPawn.Get()), InKishu.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
			KishuPawn->SetVitals(InKishu.Health, InKishu.Armor);
		}
		else if (RishiPawn.IsValid())
		{
			// Legacy v1 save migration: place Kishu safely beside Rishi!
			const FVector SafeBeside = FindSafeGroundNear(RishiPawn->GetActorLocation() - RishiPawn->GetActorRightVector() * 210.0f, KishuPawn.Get());
			KishuPawn->SetActorLocationAndRotation(SafeBeside, RishiPawn->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
			KishuPawn->SetVitals(100.0f, 50.0f);
		}
	}
	if (PC && ActiveHeroId != InActiveId)
	{
		FString Ignored;
		TrySwitchHero(PC, Ignored, true);
	}
}
