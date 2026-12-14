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
	// Pure blocky voxel humanoid limbs (head, cap/hair, torso, pivoting arms & legs)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CubeAsset = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;

	auto MakeBlock = [this, CubeAsset](const TCHAR* Name, USceneComponent* Parent, const FVector& RelLoc, const FVector& Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetRelativeLocation(RelLoc);
		Comp->SetRelativeScale3D(Scale);
		if (CubeAsset) Comp->SetStaticMesh(CubeAsset);
		return Comp;
	};

	TorsoMesh     = MakeBlock(TEXT("VoxelNpcTorso"), RootComponent, FVector(0.0f, 0.0f, 2.0f), FVector(0.24f, 0.42f, 0.54f));
	HeadMesh      = MakeBlock(TEXT("VoxelNpcHead"),  RootComponent, FVector(0.0f, 0.0f, 46.0f), FVector(0.28f, 0.28f, 0.28f));
	HairOrCapMesh = MakeBlock(TEXT("VoxelNpcCap"),   RootComponent, FVector(0.0f, 0.0f, 62.0f), FVector(0.30f, 0.30f, 0.08f));

	LeftArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NpcLeftArmPivot"));
	LeftArmPivot->SetupAttachment(RootComponent);
	LeftArmPivot->SetRelativeLocation(FVector(0.0f, -30.0f, 24.0f));
	LeftArmMesh = MakeBlock(TEXT("VoxelNpcLeftArm"), LeftArmPivot, FVector(0.0f, 0.0f, -22.0f), FVector(0.18f, 0.16f, 0.48f));

	RightArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NpcRightArmPivot"));
	RightArmPivot->SetupAttachment(RootComponent);
	RightArmPivot->SetRelativeLocation(FVector(0.0f, 30.0f, 24.0f));
	RightArmMesh = MakeBlock(TEXT("VoxelNpcRightArm"), RightArmPivot, FVector(0.0f, 0.0f, -22.0f), FVector(0.18f, 0.16f, 0.48f));

	LeftLegPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NpcLeftLegPivot"));
	LeftLegPivot->SetupAttachment(RootComponent);
	LeftLegPivot->SetRelativeLocation(FVector(0.0f, -10.0f, -24.0f));
	LeftLegMesh = MakeBlock(TEXT("VoxelNpcLeftLeg"), LeftLegPivot, FVector(0.0f, 0.0f, -30.0f), FVector(0.20f, 0.18f, 0.60f));

	RightLegPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NpcRightLegPivot"));
	RightLegPivot->SetupAttachment(RootComponent);
	RightLegPivot->SetRelativeLocation(FVector(0.0f, 10.0f, -24.0f));
	RightLegMesh = MakeBlock(TEXT("VoxelNpcRightLeg"), RightLegPivot, FVector(0.0f, 0.0f, -30.0f), FVector(0.20f, 0.18f, 0.60f));
}

void AHGPedestrianNPC::TintVoxelLimb(UStaticMeshComponent* Comp, const FLinearColor& Color)
{
	if (!Comp) return;
	if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_CharacterBlock.MV_CharacterBlock")))
	{
		if (UMaterialInstanceDynamic* Dyn = Comp->CreateAndSetMaterialInstanceDynamicFromMaterial(0, BaseMat))
		{
			Dyn->SetVectorParameterValue(TEXT("BlockTint"), Color);
		}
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
	// Varied traditional & everyday Hazaribagh clothing colors:
	// Police khaki, Syndicate dark crimson, Cartel violet, Shopkeeper saffron, Civilian kurta/saree/uniform
	FLinearColor ShirtCol(0.24f, 0.56f, 0.72f);
	FLinearColor PantsCol(0.14f, 0.16f, 0.22f);
	FLinearColor CapCol(0.08f, 0.07f, 0.06f);
	FLinearColor SkinCol(0.74f, 0.52f, 0.36f);

	const uint32 Hash = GetTypeHash(NpcId) ^ GetTypeHash(DisplayName);
	if (Faction == EHGFaction::Police)
	{
		ShirtCol = FLinearColor(0.56f, 0.45f, 0.24f); // Jharkhand Police Khaki
		PantsCol = FLinearColor(0.46f, 0.37f, 0.20f);
		CapCol   = FLinearColor(0.10f, 0.14f, 0.24f); // Peak cap
	}
	else if (Faction == EHGFaction::Syndicate)
	{
		ShirtCol = FLinearColor(0.58f, 0.12f, 0.12f);
		PantsCol = FLinearColor(0.10f, 0.10f, 0.12f);
		CapCol   = FLinearColor(0.42f, 0.08f, 0.08f);
	}
	else if (Faction == EHGFaction::Cartel)
	{
		ShirtCol = FLinearColor(0.26f, 0.16f, 0.44f);
		PantsCol = FLinearColor(0.10f, 0.10f, 0.14f);
	}
	else if (Faction == EHGFaction::Shopkeeper)
	{
		ShirtCol = FLinearColor(0.84f, 0.54f, 0.14f); // Mustard kurta
		PantsCol = FLinearColor(0.88f, 0.84f, 0.72f); // Cream pajama/dhoti
	}
	else
	{
		switch (Hash % 6)
		{
		case 0: // Crisp white/cream kurta + blue denim
			ShirtCol = FLinearColor(0.92f, 0.88f, 0.76f); PantsCol = FLinearColor(0.16f, 0.26f, 0.44f); break;
		case 1: // Vibrant Magenta/Rose Saree drape
			ShirtCol = FLinearColor(0.84f, 0.20f, 0.46f); PantsCol = FLinearColor(0.76f, 0.16f, 0.38f); break;
		case 2: // School uniform (crisp white shirt + navy trousers/skirt)
			ShirtCol = FLinearColor(0.94f, 0.96f, 0.98f); PantsCol = FLinearColor(0.08f, 0.14f, 0.32f); break;
		case 3: // Saffron kurta + dark pants
			ShirtCol = FLinearColor(0.92f, 0.46f, 0.12f); PantsCol = FLinearColor(0.16f, 0.16f, 0.18f); break;
		case 4: // Turquoise saree / check shirt
			ShirtCol = FLinearColor(0.12f, 0.64f, 0.66f); PantsCol = FLinearColor(0.10f, 0.52f, 0.54f); break;
		default: // Mint-green shirt + charcoal pants
			ShirtCol = FLinearColor(0.32f, 0.72f, 0.42f); PantsCol = FLinearColor(0.18f, 0.18f, 0.22f); break;
		}
		if ((Hash % 3) == 1) SkinCol = FLinearColor(0.62f, 0.42f, 0.28f);
	}

	TintVoxelLimb(TorsoMesh,     ShirtCol);
	TintVoxelLimb(LeftArmMesh,   ShirtCol);
	TintVoxelLimb(RightArmMesh,  ShirtCol);
	TintVoxelLimb(LeftLegMesh,   PantsCol);
	TintVoxelLimb(RightLegMesh,  PantsCol);
	TintVoxelLimb(HeadMesh,      SkinCol);
	TintVoxelLimb(HairOrCapMesh, CapCol);
}

void AHGPedestrianNPC::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (RoutineState == EHGPedRoutineState::Stunned)
	{
		return;
	}

	// Blocky limb walk/flee swing animation
	const float Speed2D = GetVelocity().Size2D();
	float TargetSwing = 0.0f;
	if (Speed2D > 10.0f)
	{
		WalkAnimPhase += DeltaTime * FMath::Clamp(Speed2D * 0.032f, 4.0f, 12.0f);
		const float Amp = FMath::Clamp(Speed2D / 280.0f, 0.35f, 1.0f) * 35.0f;
		TargetSwing = FMath::Sin(WalkAnimPhase) * Amp;
	}
	auto SetSwing = [DeltaTime](USceneComponent* Pivot, float TargetPitch)
	{
		if (!Pivot) return;
		const float P = FMath::FInterpTo(Pivot->GetRelativeRotation().Pitch, TargetPitch, DeltaTime, 12.0f);
		Pivot->SetRelativeRotation(FRotator(P, 0.0f, 0.0f));
	};
	SetSwing(LeftLegPivot,  TargetSwing);
	SetSwing(RightLegPivot, -TargetSwing);
	SetSwing(LeftArmPivot,  -TargetSwing * 0.85f);
	SetSwing(RightArmPivot, TargetSwing * 0.85f);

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
