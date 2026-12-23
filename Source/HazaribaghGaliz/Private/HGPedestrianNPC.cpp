// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPedestrianNPC.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGPlayerCharacter.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Components/StateTreeAIComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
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
	GetCapsuleComponent()->SetNotifyRigidBodyCollision(true);
	// Block player walking bumps solidly, but overlap Chaos Vehicle hulls so AI cars & bikes never launch 70 deg off pedestrian capsules
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
	GetCapsuleComponent()->SetGenerateOverlapEvents(true);
	GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &AHGPedestrianNPC::OnNpcCapsuleHit);
	GetCapsuleComponent()->OnComponentBeginOverlap.AddDynamic(this, &AHGPedestrianNPC::OnNpcBeginOverlap);

	// Firm stance so walking into NPCs never slides/shoves them effortlessly across the street
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 195.0f;
	Move->bOrientRotationToMovement = true;
	Move->bEnablePhysicsInteraction = false;
	Move->PushForceFactor = 0.0f;
	Move->InitialPushForceFactor = 0.0f;
	Move->TouchForceFactor = 0.0f;
	Move->Mass = 95.0f;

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

	// Crisp voxel face features + gender-distinct silhouette accessories + footwear
	FaceEyeWhiteL = MakeBlock(TEXT("NpcEyeWhiteL"), RootComponent, FVector(14.2f, -5.6f, 48.0f), FVector(0.02f, 0.056f, 0.034f));
	FaceEyeWhiteR = MakeBlock(TEXT("NpcEyeWhiteR"), RootComponent, FVector(14.2f,  5.6f, 48.0f), FVector(0.02f, 0.056f, 0.034f));
	FacePupilL    = MakeBlock(TEXT("NpcPupilL"),    RootComponent, FVector(14.6f, -5.2f, 48.0f), FVector(0.02f, 0.030f, 0.030f));
	FacePupilR    = MakeBlock(TEXT("NpcPupilR"),    RootComponent, FVector(14.6f,  5.2f, 48.0f), FVector(0.02f, 0.030f, 0.030f));
	FaceBrowL     = MakeBlock(TEXT("NpcBrowL"),     RootComponent, FVector(14.5f, -5.6f, 51.6f), FVector(0.02f, 0.062f, 0.016f));
	FaceBrowR     = MakeBlock(TEXT("NpcBrowR"),     RootComponent, FVector(14.5f,  5.6f, 51.6f), FVector(0.02f, 0.062f, 0.016f));
	FaceNoseMesh  = MakeBlock(TEXT("NpcNose"),      RootComponent, FVector(15.0f,  0.0f, 44.2f), FVector(0.03f, 0.032f, 0.040f));
	FaceMouthMesh = MakeBlock(TEXT("NpcMouth"),     RootComponent, FVector(14.4f,  0.0f, 39.2f), FVector(0.02f, 0.080f, 0.018f));
	FaceMustacheMesh = MakeBlock(TEXT("NpcMustache"), RootComponent, FVector(14.8f, 0.0f, 41.2f), FVector(0.024f, 0.11f, 0.020f));
	FaceBindiMesh    = MakeBlock(TEXT("NpcBindi"),    RootComponent, FVector(14.6f, 0.0f, 52.8f), FVector(0.022f, 0.024f, 0.024f));

	HairBackBraidMesh = MakeBlock(TEXT("NpcHairBackBraid"), RootComponent, FVector(-15.5f, 0.0f, 34.0f), FVector(0.10f, 0.24f, 0.40f));
	DupattaSashMesh   = MakeBlock(TEXT("NpcDupattaSash"),   RootComponent, FVector(12.2f, -4.0f, 4.0f),  FVector(0.04f, 0.14f, 0.56f));
	LeftShoeMesh      = MakeBlock(TEXT("NpcLeftShoe"),      LeftLegPivot,  FVector(2.8f, 0.0f, -57.0f), FVector(0.25f, 0.19f, 0.10f));
	RightShoeMesh     = MakeBlock(TEXT("NpcRightShoe"),     RightLegPivot, FVector(2.8f, 0.0f, -57.0f), FVector(0.25f, 0.19f, 0.10f));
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
	// Detect female vs male silhouette from named NPCs cleanly, and alternate ~50/50 for city civilians
	const FString LowerName = DisplayName.ToLower();
	const uint32 Hash = GetTypeHash(NpcId) ^ GetTypeHash(DisplayName);
	if (LowerName.Contains(TEXT("naina")) || LowerName.Contains(TEXT("sunita")) || LowerName.Contains(TEXT("meena")) ||
		LowerName.Contains(TEXT("radha")) || LowerName.Contains(TEXT("priya")) || LowerName.Contains(TEXT("kavita")) ||
		LowerName.Contains(TEXT("anjali")) || LowerName.Contains(TEXT("seema")) || LowerName.Contains(TEXT("pooja")))
	{
		bIsFemale = true;
	}
	else if (Faction == EHGFaction::Civilian)
	{
		bIsFemale = ((Hash % 2) == 1);
	}
	else
	{
		bIsFemale = false;
	}

	FLinearColor ShirtCol(0.24f, 0.56f, 0.72f);
	FLinearColor PantsCol(0.14f, 0.16f, 0.22f);
	FLinearColor CapCol(0.07f, 0.06f, 0.05f);
	FLinearColor SkinCol(0.74f, 0.52f, 0.36f);
	FLinearColor SashCol(0.95f, 0.80f, 0.25f);

	if (Faction == EHGFaction::Police)
	{
		ShirtCol = FLinearColor(0.56f, 0.45f, 0.24f);
		PantsCol = FLinearColor(0.46f, 0.37f, 0.20f);
		CapCol   = FLinearColor(0.10f, 0.14f, 0.24f);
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
		ShirtCol = FLinearColor(0.84f, 0.54f, 0.14f);
		PantsCol = FLinearColor(0.88f, 0.84f, 0.72f);
	}
	else if (bIsFemale)
	{
		// Distinct female Indian attire (Saree / Salwar-Kurta + contrasting Dupatta drape)
		switch (Hash % 5)
		{
		case 0: ShirtCol = FLinearColor(0.86f, 0.18f, 0.46f); PantsCol = FLinearColor(0.78f, 0.14f, 0.38f); SashCol = FLinearColor(0.98f, 0.82f, 0.28f); break;
		case 1: ShirtCol = FLinearColor(0.10f, 0.62f, 0.64f); PantsCol = FLinearColor(0.08f, 0.50f, 0.52f); SashCol = FLinearColor(0.96f, 0.62f, 0.18f); break;
		case 2: ShirtCol = FLinearColor(0.88f, 0.36f, 0.14f); PantsCol = FLinearColor(0.72f, 0.16f, 0.14f); SashCol = FLinearColor(0.96f, 0.90f, 0.62f); break;
		case 3: ShirtCol = FLinearColor(0.20f, 0.58f, 0.34f); PantsCol = FLinearColor(0.14f, 0.46f, 0.26f); SashCol = FLinearColor(0.94f, 0.34f, 0.48f); break;
		default: ShirtCol = FLinearColor(0.46f, 0.24f, 0.68f); PantsCol = FLinearColor(0.38f, 0.18f, 0.56f); SashCol = FLinearColor(0.96f, 0.84f, 0.40f); break;
		}
		if ((Hash % 3) == 1) SkinCol = FLinearColor(0.66f, 0.45f, 0.31f);
	}
	else
	{
		// Distinct male attire (kurta / collar shirt / trousers / school uniform)
		switch (Hash % 4)
		{
		case 0: ShirtCol = FLinearColor(0.92f, 0.88f, 0.76f); PantsCol = FLinearColor(0.16f, 0.26f, 0.44f); break;
		case 1: ShirtCol = FLinearColor(0.94f, 0.96f, 0.98f); PantsCol = FLinearColor(0.08f, 0.14f, 0.32f); break;
		case 2: ShirtCol = FLinearColor(0.90f, 0.46f, 0.12f); PantsCol = FLinearColor(0.16f, 0.16f, 0.18f); break;
		default: ShirtCol = FLinearColor(0.28f, 0.58f, 0.38f); PantsCol = FLinearColor(0.18f, 0.18f, 0.22f); break;
		}
		if ((Hash % 3) == 1) SkinCol = FLinearColor(0.60f, 0.40f, 0.26f);
	}

	// Adjust torso silhouette proportions & gender-specific accessories
	if (TorsoMesh)
	{
		TorsoMesh->SetRelativeScale3D(bIsFemale ? FVector(0.21f, 0.36f, 0.53f) : FVector(0.25f, 0.44f, 0.55f));
	}

	// v2.0 Real3D: Replace ALL bare mannequins with REAL clothed MPFB2 Indian NPCs!
	// Female -> draped magenta saree with gold border, blouse, hair bun & bindi.
	// Male   -> saffron long kurta, cream pyjama, brown shoes, hair & face.
	bool bRealNpcLoaded = false;
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		const TCHAR* MeshPath = bIsFemale
			? TEXT("/Game/Real3D/Characters/SK_NPC_Saree/SK_NPC_Saree.SK_NPC_Saree")
			: TEXT("/Game/Real3D/Characters/SK_NPC_Kurta/SK_NPC_Kurta.SK_NPC_Kurta");
		if (USkeletalMesh* SM = LoadObject<USkeletalMesh>(nullptr, MeshPath))
		{
			Skel->SetSkeletalMesh(SM);
			Skel->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
			Skel->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
			Skel->SetVisibility(true);
			Skel->SetCastShadow(true);
			Skel->SetAnimInstanceClass(nullptr);
			// Assign every real PBR material explicitly by slot name so ZERO grey default clay ever shows!
			static const TPair<const TCHAR*, const TCHAR*> SlotMats[] = {
				{ TEXT("M_Char_Skin"),     TEXT("/Game/Real3D/Materials/M_Char_Skin.M_Char_Skin") },
				{ TEXT("M_Char_Lips"),     TEXT("/Game/Real3D/Materials/M_Char_Lips.M_Char_Lips") },
				{ TEXT("M_Char_EyeDark"),  TEXT("/Game/Real3D/Materials/M_Char_EyeDark.M_Char_EyeDark") },
				{ TEXT("M_Char_EyeWhite"), TEXT("/Game/Real3D/Materials/M_Char_EyeWhite.M_Char_EyeWhite") },
				{ TEXT("M_Char_Hair"),     TEXT("/Game/Real3D/Materials/M_Char_Hair.M_Char_Hair") },
				{ TEXT("M_Char_Bindi"),    TEXT("/Game/Real3D/Materials/M_Char_Bindi.M_Char_Bindi") },
				{ TEXT("M_Char_Sandal"),   TEXT("/Game/Real3D/Materials/M_Char_Sandal.M_Char_Sandal") },
				{ TEXT("M_Char_SoleDark"), TEXT("/Game/Real3D/Materials/M_Char_SoleDark.M_Char_SoleDark") },
				{ TEXT("M_Kurta_Saffron"), TEXT("/Game/Real3D/Materials/M_Char_Kurta.M_Char_Kurta") },
				{ TEXT("M_Kurta_Pyjama"),  TEXT("/Game/Real3D/Materials/M_Char_Pyjama.M_Char_Pyjama") },
				{ TEXT("M_Saree_Magenta"), TEXT("/Game/Real3D/Materials/M_Char_Saree.M_Char_Saree") },
				{ TEXT("M_Saree_Gold"),    TEXT("/Game/Real3D/Materials/M_Char_SareeGold.M_Char_SareeGold") },
				{ TEXT("M_Saree_Blouse"),  TEXT("/Game/Real3D/Materials/M_Char_Blouse.M_Char_Blouse") },
			};
			const TArray<FName> SlotNames = Skel->GetMaterialSlotNames();
			for (int32 i = 0; i < SlotNames.Num(); ++i)
			{
				const FString SN = SlotNames[i].ToString();
				for (const auto& KV : SlotMats)
				{
					if (SN.Contains(KV.Key))
					{
						if (UMaterialInterface* MI = LoadObject<UMaterialInterface>(nullptr, KV.Value))
						{
							Skel->SetMaterial(i, MI);
						}
						break;
					}
				}
			}
			const TCHAR* AnimBase = bIsFemale
				? TEXT("/Game/Real3D/Characters/Anims/SK_NPC_Saree")
				: TEXT("/Game/Real3D/Characters/Anims/SK_NPC_Kurta");
			AnimIdle  = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MM_Idle.RTG_MM_Idle"), AnimBase));
			AnimWalk  = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MF_Unarmed_Walk_Fwd.RTG_MF_Unarmed_Walk_Fwd"), AnimBase));
			AnimJog   = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MF_Unarmed_Jog_Fwd.RTG_MF_Unarmed_Jog_Fwd"), AnimBase));
			AnimDeath = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MM_Death_Front_01.RTG_MM_Death_Front_01"), AnimBase));
			if (AnimIdle)
			{
				Skel->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				Skel->PlayAnimation(AnimIdle, true);
				CurrentPlayedAnim = AnimIdle;
			}
			bRealNpcLoaded = true;
		}
	}

	if (bRealNpcLoaded)
	{
		UStaticMeshComponent* CubeParts[] = {
			TorsoMesh, HeadMesh, HairOrCapMesh, LeftArmMesh, RightArmMesh, LeftLegMesh, RightLegMesh,
			FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR, FaceBrowL, FaceBrowR, FaceNoseMesh,
			FaceMouthMesh, FaceMustacheMesh, FaceBindiMesh, HairBackBraidMesh, DupattaSashMesh,
			LeftShoeMesh, RightShoeMesh
		};
		for (UStaticMeshComponent* C : CubeParts)
		{
			if (C) C->SetVisibility(false, false);
		}
		return;
	}

	const bool bShowMustache = (!bIsFemale) && ((Faction == EHGFaction::Police) || (Hash % 3 != 0));
	if (FaceMustacheMesh) FaceMustacheMesh->SetVisibility(bShowMustache);
	if (FaceBindiMesh) FaceBindiMesh->SetVisibility(bIsFemale);
	if (HairBackBraidMesh) HairBackBraidMesh->SetVisibility(bIsFemale);
	if (DupattaSashMesh) DupattaSashMesh->SetVisibility(bIsFemale);

	TintVoxelLimb(TorsoMesh,         ShirtCol);
	TintVoxelLimb(LeftArmMesh,       ShirtCol);
	TintVoxelLimb(RightArmMesh,      ShirtCol);
	TintVoxelLimb(LeftLegMesh,       PantsCol);
	TintVoxelLimb(RightLegMesh,      PantsCol);
	TintVoxelLimb(HeadMesh,          SkinCol);
	TintVoxelLimb(HairOrCapMesh,     CapCol);
	TintVoxelLimb(HairBackBraidMesh, CapCol);
	TintVoxelLimb(DupattaSashMesh,   SashCol);
	TintVoxelLimb(FaceEyeWhiteL,     FLinearColor(0.95f, 0.96f, 0.98f));
	TintVoxelLimb(FaceEyeWhiteR,     FLinearColor(0.95f, 0.96f, 0.98f));
	TintVoxelLimb(FacePupilL,        FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(FacePupilR,        FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(FaceBrowL,         FLinearColor(0.06f, 0.05f, 0.05f));
	TintVoxelLimb(FaceBrowR,         FLinearColor(0.06f, 0.05f, 0.05f));
	TintVoxelLimb(FaceNoseMesh,      SkinCol * 0.85f);
	TintVoxelLimb(FaceMouthMesh,     bIsFemale ? FLinearColor(0.76f, 0.22f, 0.26f) : FLinearColor(0.48f, 0.22f, 0.18f));
	TintVoxelLimb(FaceMustacheMesh,  FLinearColor(0.06f, 0.05f, 0.05f));
	TintVoxelLimb(FaceBindiMesh,     FLinearColor(0.88f, 0.08f, 0.10f));
	TintVoxelLimb(LeftShoeMesh,      FLinearColor(0.06f, 0.06f, 0.07f));
	TintVoxelLimb(RightShoeMesh,     FLinearColor(0.06f, 0.06f, 0.07f));
}

void AHGPedestrianNPC::OnNpcCapsuleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (!OtherActor || OtherActor == this || RoutineState == EHGPedRoutineState::Stunned) return;

	if (AHGPlayerCharacter* PlayerChar = Cast<AHGPlayerCharacter>(OtherActor))
	{
		// Stand firm against walking/running bumps so the player cannot effortlessly shove NPCs away
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->Velocity = FVector::ZeroVector;
		}
		const FVector Deflect = (PlayerChar->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 110.0f;
		PlayerChar->LaunchCharacter(FVector(Deflect.X, Deflect.Y, 20.0f), false, false);
	}
	else if (AHGVehicleBase* Veh = Cast<AHGVehicleBase>(OtherActor))
	{
		if (Veh->GetSpeedKmh() > 14.0f)
		{
			HandleVehicleContact(Veh);
		}
	}
}

void AHGPedestrianNPC::HandleVehicleContact(AHGVehicleBase* Veh)
{
	if (Veh->HasPlayerDriver())
	{
		// Only the player's own driving can knock somebody down (and be reported as a crime)
		ApplyStunDamage(110.0f, Cast<AActor>(Veh->GetController()));
		return;
	}
	// v1.2.1: AI traffic never knocks people down. WHY: once traffic really started moving, everybody crossing
	// the road ended up lying on it. The person hops sideways out of the lane instead and walks on.
	const FVector Side = SideAwayFrom(Veh);
	LaunchCharacter(Side * 420.0f + FVector(0.0f, 0.0f, 130.0f), true, true);
	if (Faction == EHGFaction::Civilian)
	{
		DangerOrigin = GetActorLocation() - Side * 400.0f;   // flee keeps going sideways, not along the lane
		RoutineState = EHGPedRoutineState::FleeDanger;
		StateTimer = 1.2f;
		GetCharacterMovement()->MaxWalkSpeed = 320.0f;
	}
}

FVector AHGPedestrianNPC::SideAwayFrom(const AHGVehicleBase* Veh) const
{
	// Unit vector across the vehicle's lane, on the side where this person already is
	const FVector Right = Veh->GetActorRightVector().GetSafeNormal2D();
	const float SideSign = FVector::DotProduct(GetActorLocation() - Veh->GetActorLocation(), Right) >= 0.0f ? 1.0f : -1.0f;
	return Right * SideSign;
}

void AHGPedestrianNPC::SetStrollAxis(const FVector& RoadDir)
{
	StrollAxis = RoadDir.GetSafeNormal2D();
	PickNextStrollTarget();
}

void AHGPedestrianNPC::OnNpcBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || RoutineState == EHGPedRoutineState::Stunned) return;
	if (AHGVehicleBase* Veh = Cast<AHGVehicleBase>(OtherActor))
	{
		if (Veh->GetSpeedKmh() > 14.0f)
		{
			HandleVehicleContact(Veh);
		}
		else if (Faction == EHGFaction::Civilian)
		{
			AlertDanger(Veh->GetActorLocation());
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

	// Real retargeted MPFB skeletal animation driven by speed (Idle / Walk / Jog, zero A-pose sliding!)
	const float Speed2D = GetVelocity().Size2D();
	if (USkeletalMeshComponent* Skel = GetMesh(); Skel && CurrentPlayedAnim)
	{
		UAnimSequence* WantAnim = AnimIdle;
		if (Speed2D > 240.0f && AnimJog) WantAnim = AnimJog;
		else if (Speed2D > 16.0f && AnimWalk) WantAnim = AnimWalk;
		if (WantAnim && WantAnim != CurrentPlayedAnim)
		{
			Skel->PlayAnimation(WantAnim, true);
			CurrentPlayedAnim = WantAnim;
		}
		if (WantAnim == AnimWalk) Skel->SetPlayRate(FMath::Clamp(Speed2D / 155.0f, 0.5f, 1.8f));
		else if (WantAnim == AnimJog) Skel->SetPlayRate(FMath::Clamp(Speed2D / 380.0f, 0.6f, 1.6f));
		else Skel->SetPlayRate(1.0f);
	}
	else
	{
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
		// Step 6 living world: notice approaching cars/autos and sidestep out of the lane!
		static constexpr float DodgeCheckRadiusSq = 650.0f * 650.0f;
		if (FMath::Fmod(StateTimer + WalkAnimPhase, 0.35f) < DeltaTime)
		{
			TArray<AActor*> NearbyVehicles;
			UGameplayStatics::GetAllActorsOfClass(GetWorld(), AHGVehicleBase::StaticClass(), NearbyVehicles);
			for (AActor* VA : NearbyVehicles)
			{
				const AHGVehicleBase* V = Cast<AHGVehicleBase>(VA);
				if (!V || V->GetVelocity().SizeSquared2D() < 330.0f * 330.0f) continue; // > ~12 km/h
				if (FVector::DistSquared2D(GetActorLocation(), V->GetActorLocation()) < DodgeCheckRadiusSq)
				{
					const FVector ToPed = (GetActorLocation() - V->GetActorLocation()).GetSafeNormal2D();
					if (FVector::DotProduct(V->GetActorForwardVector().GetSafeNormal2D(), ToPed) > 0.35f)
					{
						// v1.2.1: step sideways out of the lane. Running straight away from the car kept them in front of it.
						DangerOrigin = GetActorLocation() - SideAwayFrom(V) * 400.0f;
						RoutineState = EHGPedRoutineState::FleeDanger;
						StateTimer = 1.6f;
						GetCharacterMovement()->MaxWalkSpeed = 320.0f;
						break;
					}
				}
			}
		}
		if (RoutineState == EHGPedRoutineState::FleeDanger) break;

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
	const float Radius = FMath::FRandRange(400.0f, 1800.0f);
	if (!StrollAxis.IsNearlyZero())
	{
		// v1.2.1: street walkers go up and down their own footpath. Random targets sent them across the traffic.
		MoveTarget = HomeLocation + StrollAxis * (FMath::RandBool() ? Radius : -Radius);
		return;
	}
	const float Angle = FMath::FRandRange(0.0f, TWO_PI);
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
		// v1.2.1: lie on the back ON the ground. Before, the body turned around its centre and floated ~70 cm up.
		SetActorRotation(FRotator(85.0f, GetActorRotation().Yaw, 0.0f));
		AddActorWorldOffset(FVector(0.0f, 0.0f, 18.0f - GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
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
