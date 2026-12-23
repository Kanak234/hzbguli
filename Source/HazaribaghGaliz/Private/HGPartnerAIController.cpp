// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPartnerAIController.h"
#include "HGPlayerCharacter.h"
#include "HGPedestrianNPC.h"
#include "HGStorySubsystem.h"
#include "HGVehicleBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

AHGPartnerAIController::AHGPartnerAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AHGPartnerAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bPartnerActive) return;

	AHGPlayerCharacter* SelfHero = Cast<AHGPlayerCharacter>(GetPawn());
	AHGPlayerCharacter* Leader = LeaderHero.Get();
	if (!SelfHero || !Leader || SelfHero == Leader || SelfHero->IsKnockedOut())
	{
		return;
	}

	// If leader is driving a vehicle, ride silently alongside (hide/attach so partner never blocks doors!)
	if (AHGVehicleBase* Veh = Leader->GetCurrentVehicle())
	{
		if (SelfHero->GetCurrentVehicle() != Veh)
		{
			SelfHero->AttachToVehicleAsPassenger(Veh);
		}
		return;
	}
	else if (SelfHero->GetCurrentVehicle() != nullptr)
	{
		// Leader exited -> step out cleanly to the left side of the vehicle (opposite exit door!)
		const FVector ExitSpot = Leader->GetActorLocation() - Leader->GetActorRightVector() * 240.0f;
		SelfHero->DetachFromVehicleAsPassenger(ExitSpot);
	}

	if (bHoldAtSpot) return;

	// Safe follow offset (behind + left of leader so NEVER blocks doorways or car passenger doors)
	const FVector DesiredPos = Leader->GetActorLocation()
		- Leader->GetActorForwardVector() * 240.0f
		- Leader->GetActorRightVector() * 190.0f;
	const float Dist2D = FVector::Dist2D(SelfHero->GetActorLocation(), DesiredPos);

	// Safe catch-up ONLY when partner is far behind AND neither partner nor destination is visible in camera view!
	if (Dist2D > 4500.0f)
	{
		bool bSafeOutOfView = (SelfHero->GetActorLocation().Z < -200.0f) || (Dist2D > 9500.0f);
		if (!bSafeOutOfView)
		{
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
			{
				FVector CamLoc;
				FRotator CamRot;
				PC->GetPlayerViewPoint(CamLoc, CamRot);
				const FVector CamFwd = CamRot.Vector().GetSafeNormal();
				const FVector ToPartner = (SelfHero->GetActorLocation() - CamLoc).GetSafeNormal();
				const FVector ToDest = (DesiredPos - CamLoc).GetSafeNormal();
				// Require BOTH old position and new catch-up spot to be outside the camera forward cone
				if (FVector::DotProduct(CamFwd, ToPartner) < 0.25f && FVector::DotProduct(CamFwd, ToDest) < 0.25f)
				{
					bSafeOutOfView = true;
				}
			}
			else
			{
				bSafeOutOfView = true;
			}
		}

		if (bSafeOutOfView)
		{
			FVector SafeSpot = DesiredPos;
			FHitResult Hit;
			FCollisionQueryParams QP;
			QP.AddIgnoredActor(SelfHero);
			QP.AddIgnoredActor(Leader);
			if (GetWorld()->LineTraceSingleByChannel(Hit, SafeSpot + FVector(0, 0, 500.0f), SafeSpot - FVector(0, 0, 800.0f), ECC_WorldStatic, QP))
			{
				SafeSpot.Z = Hit.ImpactPoint.Z + 96.0f;
			}
			else
			{
				SafeSpot.Z = Leader->GetActorLocation().Z;
			}
			SelfHero->SetActorLocation(SafeSpot, false, nullptr, ETeleportType::TeleportPhysics);
			return;
		}
	}
	if (Dist2D > 200.0f)
	{
		const FVector Dir = (DesiredPos - SelfHero->GetActorLocation()).GetSafeNormal2D();
		if (UCharacterMovementComponent* CM = SelfHero->GetCharacterMovement())
		{
			CM->MaxWalkSpeed = (Dist2D > 900.0f) ? 620.0f : 390.0f;
		}
		SelfHero->AddMovementInput(Dir, FMath::Clamp(Dist2D / 400.0f, 0.35f, 1.0f));
	}

	// Light non-lethal assist against nearby hostile Syndicate/Cartel NPCs (strict LOS check, prefer Story stage enemies!)
	FireCooldown = FMath::Max(0.0f, FireCooldown - DeltaTime);
	if (FireCooldown <= 0.0f && GetWorld())
	{
		TArray<AHGPedestrianNPC*> Candidates;
		if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
		{
			for (const TWeakObjectPtr<AHGPedestrianNPC>& E : Story->GetStageEnemies())
			{
				if (E.IsValid()) Candidates.Add(E.Get());
			}
		}
		if (Candidates.Num() == 0)
		{
			TArray<AActor*> NPCs;
			UGameplayStatics::GetAllActorsOfClass(GetWorld(), AHGPedestrianNPC::StaticClass(), NPCs);
			for (AActor* A : NPCs)
			{
				if (AHGPedestrianNPC* P = Cast<AHGPedestrianNPC>(A)) Candidates.Add(P);
			}
		}

		const FVector EyePos = SelfHero->GetActorLocation() + FVector(0.0f, 0.0f, 55.0f);
		for (AHGPedestrianNPC* Ped : Candidates)
		{
			if (!Ped || Ped->IsStunned()) continue;
			const EHGFaction Fac = Ped->GetFaction();
			if (Fac != EHGFaction::Syndicate && Fac != EHGFaction::Cartel) continue;
			if (FVector::DistSquared2D(SelfHero->GetActorLocation(), Ped->GetActorLocation()) >= 1600.0f * 1600.0f) continue;

			// Strict visibility line-of-sight trace before firing stun!
			FHitResult Hit;
			FCollisionQueryParams QP(SCENE_QUERY_STAT(HGPartnerLOS), false);
			QP.AddIgnoredActor(SelfHero);
			QP.AddIgnoredActor(Leader);
			QP.AddIgnoredActor(Ped);
			const FVector TargetEye = Ped->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
			if (GetWorld()->LineTraceSingleByChannel(Hit, EyePos, TargetEye, ECC_Visibility, QP))
			{
				continue; // Blocked by wall/prop — do NOT stun through walls!
			}

			Ped->ApplyStunDamage(24.0f, SelfHero);
			FireCooldown = 1.6f;
			break;
		}
	}
}
