// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPedestrianNPC.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGPlayerCharacter.h"
#include "HGWantedDirectorSubsystem.h"
#include "Components/StateTreeAIComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "AIController.h"

AHGPedestrianNPC::AHGPedestrianNPC()
{
	PrimaryActorTick.bCanEverTick = true;

	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	GetCapsuleComponent()->InitCapsuleSize(34.0f, 88.0f);
	GetCharacterMovement()->MaxWalkSpeed = 195.0f;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	// StateTree AI Component for hierarchical daily/panic/combat state management
	StateTreeComp = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeComp"));
	StateTreeComp->SetStartLogicAutomatically(false);

	BuildVisualBodyParts();
}

void AHGPedestrianNPC::BuildVisualBodyParts()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	TorsoMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorsoMesh"));
	TorsoMesh->SetupAttachment(RootComponent);
	TorsoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TorsoMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));
	TorsoMesh->SetRelativeScale3D(FVector(0.48f, 0.34f, 0.92f));
	if (CylFinder.Succeeded())
	{
		TorsoMesh->SetStaticMesh(CylFinder.Object);
	}

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(RootComponent);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 56.0f));
	HeadMesh->SetRelativeScale3D(FVector(0.32f, 0.32f, 0.35f));
	if (SphereFinder.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereFinder.Object);
	}
}

void AHGPedestrianNPC::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();
	ApplyFactionOutfitColor();
	PickNextStrollTarget();
}

void AHGPedestrianNPC::InitializeNPC(EHGFaction InFaction, const FString& InNpcId, const FString& InDisplayName, const FString& InRole)
{
	Faction = InFaction;
	NpcId = InNpcId;
	DisplayName = InDisplayName;
	NpcRole = InRole;
	HomeLocation = GetActorLocation();

	if (Faction == EHGFaction::Shopkeeper)
	{
		RoutineState = EHGPedRoutineState::ShopkeeperStand;
	}
	else if (Faction == EHGFaction::Police || Faction == EHGFaction::Syndicate || Faction == EHGFaction::Cartel)
	{
		RoutineState = EHGPedRoutineState::CombatPursuit;
		GetCharacterMovement()->MaxWalkSpeed = 320.0f;
	}
	else
	{
		RoutineState = EHGPedRoutineState::Stroll;
		GetCharacterMovement()->MaxWalkSpeed = 190.0f;
	}

	ApplyFactionOutfitColor();
	PickNextStrollTarget();
}

void AHGPedestrianNPC::ApplyFactionOutfitColor()
{
	const TCHAR* MatPath = TEXT("/Game/City/Materials/M_Bldg_Slate.M_Bldg_Slate");
	switch (Faction)
	{
	case EHGFaction::Police:     MatPath = TEXT("/Game/City/Materials/M_Bldg_Cream.M_Bldg_Cream"); break;
	case EHGFaction::Syndicate:  MatPath = TEXT("/Game/City/Materials/M_Bldg_Terracotta.M_Bldg_Terracotta"); break;
	case EHGFaction::Cartel:     MatPath = TEXT("/Game/City/Materials/M_JheelWater.M_JheelWater"); break;
	case EHGFaction::Shopkeeper: MatPath = TEXT("/Game/City/Materials/M_Bldg_Ochre.M_Bldg_Ochre"); break;
	default:
	{
		const uint32 H = GetTypeHash(NpcId) % 3;
		if (H == 0) MatPath = TEXT("/Game/City/Materials/M_Bldg_Slate.M_Bldg_Slate");
		else if (H == 1) MatPath = TEXT("/Game/City/Materials/M_Bldg_Terracotta.M_Bldg_Terracotta");
		else MatPath = TEXT("/Game/City/Materials/M_Bldg_Ochre.M_Bldg_Ochre");
		break;
	}
	}

	if (TorsoMesh)
	{
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, MatPath))
		{
			TorsoMesh->SetMaterial(0, Mat);
		}
	}
	if (HeadMesh)
	{
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Bldg_Cream.M_Bldg_Cream")))
		{
			HeadMesh->SetMaterial(0, Mat);
		}
	}
}

void AHGPedestrianNPC::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (RoutineState == EHGPedRoutineState::Stunned)
	{
		return;
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	const UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>();
	const bool bMarketsOpen = Env ? Env->AreMarketsOpen() : true;

	switch (RoutineState)
	{
	case EHGPedRoutineState::ShopkeeperStand:
		// Shopkeepers stand neatly at their Bara Bazar stall when markets are open, idle at night
		if (!bMarketsOpen)
		{
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
		}
		else
		{
			SetActorHiddenInGame(false);
			SetActorEnableCollision(true);
			if (PlayerPawn && FVector::DistSquared2D(GetActorLocation(), PlayerPawn->GetActorLocation()) < 650.0f * 650.0f)
			{
				const FRotator LookRot = (PlayerPawn->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation();
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), LookRot, DeltaTime, 6.0f));
			}
		}
		break;

	case EHGPedRoutineState::Stroll:
	case EHGPedRoutineState::LakesideIdle:
	{
		StateTimer -= DeltaTime;
		const FVector ToTarget = (MoveTarget - GetActorLocation()).GetSafeNormal2D();
		if (FVector::DistSquared2D(GetActorLocation(), MoveTarget) > 150.0f * 150.0f && StateTimer > 0.0f)
		{
			AddMovementInput(ToTarget, 0.85f);
		}
		else
		{
			PickNextStrollTarget();
		}
		break;
	}

	case EHGPedRoutineState::FleeDanger:
	{
		StateTimer -= DeltaTime;
		const FVector AwayDir = (GetActorLocation() - DangerOrigin).GetSafeNormal2D();
		AddMovementInput(AwayDir, 1.0f);
		if (StateTimer <= 0.0f)
		{
			GetCharacterMovement()->MaxWalkSpeed = 190.0f;
			RoutineState = (Faction == EHGFaction::Shopkeeper) ? EHGPedRoutineState::ShopkeeperStand : EHGPedRoutineState::Stroll;
			PickNextStrollTarget();
		}
		break;
	}

	case EHGPedRoutineState::CombatPursuit:
	{
		if (!PlayerPawn) break;
		const float Dist = FVector::Dist2D(GetActorLocation(), PlayerPawn->GetActorLocation());
		if (Dist < 5500.0f)
		{
			const FVector Dir = (PlayerPawn->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (Dist > 165.0f)
			{
				AddMovementInput(Dir, 1.0f);
			}
			else
			{
				AttackCooldown -= DeltaTime;
				if (AttackCooldown <= 0.0f)
				{
					AttackCooldown = 1.4f;
					if (AHGPlayerCharacter* PlayerChar = Cast<AHGPlayerCharacter>(PlayerPawn))
					{
						PlayerChar->ApplyPlayerDamage(Faction == EHGFaction::Police ? 8.0f : 10.0f);
					}
				}
			}
		}
		else
		{
			PickNextStrollTarget();
			AddMovementInput((MoveTarget - GetActorLocation()).GetSafeNormal2D(), 0.5f);
		}
		break;
	}

	default:
		break;
	}
}

void AHGPedestrianNPC::PickNextStrollTarget()
{
	StateTimer = FMath::FRandRange(5.0f, 10.0f);
	const float Angle = FMath::FRandRange(0.0f, TWO_PI);
	const float Radius = FMath::FRandRange(400.0f, 1800.0f);
	MoveTarget = HomeLocation + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0f);
}

void AHGPedestrianNPC::ApplyStunDamage(float DamageAmount, AActor* Attacker)
{
	if (RoutineState == EHGPedRoutineState::Stunned)
	{
		return;
	}

	Health -= DamageAmount;
	if (Faction == EHGFaction::Civilian || Faction == EHGFaction::Shopkeeper)
	{
		if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ReportCrime(TEXT("Assault"), GetActorLocation(), Attacker, 1);
		}
	}

	if (Health <= 0.0f)
	{
		RoutineState = EHGPedRoutineState::Stunned;
		GetCharacterMovement()->DisableMovement();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// Non-gory dazed slump pose
		SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 85.0f));
		SetLifeSpan(10.0f);
	}
	else if (Faction == EHGFaction::Civilian)
	{
		AlertDanger(Attacker ? Attacker->GetActorLocation() : GetActorLocation());
	}
	else
	{
		RoutineState = EHGPedRoutineState::CombatPursuit;
	}
}

void AHGPedestrianNPC::AlertDanger(const FVector& DangerLocation)
{
	if (RoutineState == EHGPedRoutineState::Stunned || Faction == EHGFaction::Police || Faction == EHGFaction::Syndicate)
	{
		return;
	}
	RoutineState = EHGPedRoutineState::FleeDanger;
	DangerOrigin = DangerLocation;
	StateTimer = 6.5f;
	GetCharacterMovement()->MaxWalkSpeed = 420.0f;
}
