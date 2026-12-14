// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPlayerCharacter.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGGameInstance.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPedestrianNPC.h"
#include "HGPedestrianSubsystem.h"
#include "HGPlayerController.h"
#include "HGRadioSubsystem.h"
#include "HGStorySubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

AHGPlayerCharacter::AHGPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(38.0f, 92.0f);
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	Move->JumpZVelocity = 480.0f;
	Move->AirControl = 0.35f;
	Move->MaxWalkSpeed = 420.0f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 340.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 45.0f, 75.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.0f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	BuildCharacterMeshRig();
}

void AHGPlayerCharacter::BuildCharacterMeshRig()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));

	JacketTorsoMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JacketTorsoMesh"));
	JacketTorsoMesh->SetupAttachment(RootComponent);
	JacketTorsoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	JacketTorsoMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -8.0f));
	JacketTorsoMesh->SetRelativeScale3D(FVector(0.52f, 0.38f, 0.96f));
	if (CylFinder.Succeeded()) JacketTorsoMesh->SetStaticMesh(CylFinder.Object);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(RootComponent);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	HeadMesh->SetRelativeScale3D(FVector(0.34f, 0.34f, 0.36f));
	if (SphereFinder.Succeeded()) HeadMesh->SetStaticMesh(SphereFinder.Object);

	StunnerPropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StunnerPropMesh"));
	StunnerPropMesh->SetupAttachment(RootComponent);
	StunnerPropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StunnerPropMesh->SetRelativeLocation(FVector(36.0f, 24.0f, 18.0f));
	StunnerPropMesh->SetRelativeScale3D(FVector(0.45f, 0.08f, 0.12f));
	if (CubeFinder.Succeeded()) StunnerPropMesh->SetStaticMesh(CubeFinder.Object);
}

void AHGPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (JacketTorsoMesh)
	{
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Bldg_Slate.M_Bldg_Slate")))
		{
			JacketTorsoMesh->SetMaterial(0, Mat);
		}
	}
	if (HeadMesh)
	{
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Bldg_Cream.M_Bldg_Cream")))
		{
			HeadMesh->SetMaterial(0, Mat);
		}
	}
	if (StunnerPropMesh)
	{
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Road.M_Road")))
		{
			StunnerPropMesh->SetMaterial(0, Mat);
		}
	}
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		CashINR = GI->PlayerCashINR;
	}
}

void AHGPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (StunnerPropMesh)
	{
		StunnerPropMesh->SetVisibility(bUseBijliStunner && !CurrentVehicle.IsValid());
	}
}

void AHGPlayerCharacter::MoveInput(const FVector2D& Axis)
{
	if (!Controller || Axis.IsNearlyZero()) return;

	const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	const FVector ForwardDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardDir, Axis.Y);
	AddMovementInput(RightDir, Axis.X);
}

void AHGPlayerCharacter::LookInput(const FVector2D& Axis)
{
	float Sens = 1.0f;
	float Invert = 1.0f;
	if (const UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		Sens = GI->UserSettings.MouseSensitivity;
		Invert = GI->UserSettings.bInvertY ? -1.0f : 1.0f;
	}
	AddControllerYawInput(Axis.X * Sens);
	AddControllerPitchInput(Axis.Y * Sens * Invert);
}

void AHGPlayerCharacter::SetSprinting(bool bSprint)
{
	GetCharacterMovement()->MaxWalkSpeed = bSprint ? 680.0f : 420.0f;
}

void AHGPlayerCharacter::ToggleWeapon()
{
	bUseBijliStunner = !bUseBijliStunner;
}

void AHGPlayerCharacter::PerformPrimaryAttack()
{
	UWorld* World = GetWorld();
	if (!World) return;

	const float Now = World->GetTimeSeconds();
	const float Cooldown = bUseBijliStunner ? 0.35f : 0.45f;
	if (Now - LastAttackTime < Cooldown) return;
	LastAttackTime = Now;

	const FVector Start = FollowCamera ? FollowCamera->GetComponentLocation() : GetActorLocation() + FVector(0, 0, 50);
	const FVector Dir = FollowCamera ? FollowCamera->GetForwardVector() : GetActorForwardVector();
	const float Range = bUseBijliStunner ? 3600.0f : 230.0f;
	const FVector End = Start + Dir * Range;

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params);

	if (bUseBijliStunner)
	{
		const FVector Muzzle = GetActorLocation() + GetActorForwardVector() * 45.0f + FVector(0, 0, 22.0f);
		const FVector VisualEnd = bHit ? Hit.ImpactPoint : End;
		DrawDebugLine(World, Muzzle, VisualEnd, FColor(70, 210, 255), false, 0.14f, 0, 3.0f);

		if (UGameInstance* GI = GetGameInstance())
		{
			if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
			{
				if (USoundWave* Zap = Radio->LoadSoundWaveFromWavFile(TEXT("Audio/SFX_Bijli_Stun.wav")))
				{
					UGameplayStatics::PlaySoundAtLocation(this, Zap, Muzzle, 0.65f);
				}
			}
		}

		// Discharge alerts nearby pedestrians & Wanted Director
		if (UHGPedestrianSubsystem* PedSys = World->GetSubsystem<UHGPedestrianSubsystem>())
		{
			PedSys->BroadcastDangerPanic(GetActorLocation(), 2500.0f);
		}
		if (UHGWantedDirectorSubsystem* Wanted = World->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ReportCrime(TEXT("Bijli Stunner Discharge"), GetActorLocation(), this, 1);
		}
	}

	if (bHit && Hit.GetActor())
	{
		if (AHGPedestrianNPC* NPC = Cast<AHGPedestrianNPC>(Hit.GetActor()))
		{
			NPC->ApplyStunDamage(bUseBijliStunner ? 55.0f : 40.0f, this);
			if (!bUseBijliStunner)
			{
				if (UGameInstance* GI = GetGameInstance())
				{
					if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
					{
						if (USoundWave* HitSfx = Radio->LoadSoundWaveFromWavFile(TEXT("Audio/SFX_Melee_Hit.wav")))
						{
							UGameplayStatics::PlaySoundAtLocation(this, HitSfx, Hit.ImpactPoint, 0.7f);
						}
					}
				}
			}
		}
	}
}

void AHGPlayerCharacter::TryInteractOrTalk()
{
	UWorld* World = GetWorld();
	if (!World) return;

	TArray<AActor*> Peds;
	UGameplayStatics::GetAllActorsOfClass(World, AHGPedestrianNPC::StaticClass(), Peds);

	AHGPedestrianNPC* BestNPC = nullptr;
	float BestDistSq = 600.0f * 600.0f;
	for (AActor* A : Peds)
	{
		AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A);
		if (!Ped || Ped->IsStunned()) continue;
		const float D2 = FVector::DistSquared(GetActorLocation(), Ped->GetActorLocation());
		if (D2 < BestDistSq)
		{
			BestDistSq = D2;
			BestNPC = Ped;
		}
	}

	if (!BestNPC)
	{
		if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetController()))
		{
			PC->ShowToastBanner(TEXT("No Hazaribagh NPC nearby to talk to."));
		}
		return;
	}

	// Notify StorySubsystem in case current mission stage is TalkNPC
	if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>())
	{
		Story->NotifyTalkedToNPC(BestNPC->GetNpcId());
	}

	// Trigger async Ollama Hinglish reply (never blocks Game Thread)
	FString District = TEXT("Hazaribagh");
	if (UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
	{
		District = City->GetNearestDistrictName(GetActorLocation());
	}
	int32 Stars = 0;
	if (UHGWantedDirectorSubsystem* Wanted = World->GetSubsystem<UHGWantedDirectorSubsystem>())
	{
		Stars = Wanted->GetWantedStars();
	}
	int32 Hour = 10;
	if (UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Hour = FMath::FloorToInt(Env->GetTimeOfDay());
	}

	if (UHGOllamaDialogueSubsystem* Ollama = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>())
	{
		if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetController()))
		{
			PC->ShowToastBanner(FString::Printf(TEXT("Asking %s..."), *BestNPC->GetDisplayName()));
		}
		Ollama->RequestNPCDialogue(BestNPC->GetNpcId(), BestNPC->GetDisplayName(), BestNPC->GetNpcRole(),
			TEXT("Bhai, Hazaribagh ka kya haal hai abhi?"), District, Stars, Hour);
	}
}

void AHGPlayerCharacter::TryEnterNearestVehicle()
{
	UWorld* World = GetWorld();
	if (!World) return;

	TArray<AActor*> Vehicles;
	UGameplayStatics::GetAllActorsOfClass(World, AHGVehicleBase::StaticClass(), Vehicles);

	AHGVehicleBase* BestVeh = nullptr;
	float BestDistSq = 480.0f * 480.0f;
	for (AActor* A : Vehicles)
	{
		AHGVehicleBase* V = Cast<AHGVehicleBase>(A);
		if (!V || V->HasPlayerDriver()) continue;
		const float D2 = FVector::DistSquared(GetActorLocation(), V->GetActorLocation());
		if (D2 < BestDistSq)
		{
			BestDistSq = D2;
			BestVeh = V;
		}
	}

	if (BestVeh)
	{
		BestVeh->TryEnterVehicle(this);
	}
}

void AHGPlayerCharacter::OnEnteredVehicle(AHGVehicleBase* Vehicle)
{
	CurrentVehicle = Vehicle;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
	AttachToActor(Vehicle, FAttachmentTransformRules::KeepWorldTransform);
}

void AHGPlayerCharacter::OnExitedVehicle(const FVector& ExitLocation)
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	CurrentVehicle.Reset();
	SetActorLocation(ExitLocation, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void AHGPlayerCharacter::ApplyPlayerDamage(float Amount)
{
	if (Armor > 0.0f)
	{
		const float Absorbed = FMath::Min(Armor, Amount * 0.65f);
		Armor -= Absorbed;
		Amount -= Absorbed;
	}
	Health = FMath::Max(0.0f, Health - Amount);

	if (Health <= 0.0f)
	{
		// Respawn cleanly at Jhanda Chowk / Boddom Bazar clinic without gore
		RestoreFullHealth();
		if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ClearWantedLevel();
		}
		if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
		{
			Story->NotifyPlayerKnockedOut();
		}
		if (UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
		{
			bool bFound = false;
			FVector SafeLoc = City->GetLandmarkLocation(TEXT("Jhanda Chowk"), bFound);
			if (bFound)
			{
				SetActorLocation(SafeLoc + FVector(0, 0, 120), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
}

void AHGPlayerCharacter::RestoreFullHealth()
{
	Health = MaxHealth;
	Armor = 50.0f;
}

void AHGPlayerCharacter::AddCashINR(int32 DeltaINR)
{
	CashINR = FMath::Max(0, CashINR + DeltaINR);
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		GI->PlayerCashINR = CashINR;
	}
}
