// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPlayerCharacter.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGGameInstance.h"
#include "HGPartySubsystem.h"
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
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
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
	// v1.2.1: without a cap the camera slid across the whole city after fast travel, and the sector streamer
	// (which follows the camera) unloaded the destination again -> "adhoora shehar" for several seconds.
	CameraBoom->CameraLagMaxDistance = 250.0f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// v1.1 NEW: FPP eye camera just in front of the voxel head (head block centre is Z+49 on the capsule).
	// Uses control rotation directly so mouse look = head look. Inactive until [V] switches to FPP.
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(RootComponent);
	FirstPersonCamera->SetRelativeLocation(FVector(18.0f, 0.0f, 54.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetFieldOfView(92.0f);
	FirstPersonCamera->SetAutoActivate(false);

	BuildCharacterMeshRig();
}

void AHGPlayerCharacter::BuildCharacterMeshRig()
{
	// Pure blocky voxel humanoid limbs built exclusively from cubes (zero cylinders or spheres)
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

	JacketTorsoMesh = MakeBlock(TEXT("VoxelTorsoMesh"), RootComponent, FVector(0.0f, 0.0f, 4.0f), FVector(0.26f, 0.44f, 0.56f));
	HeadMesh        = MakeBlock(TEXT("VoxelHeadMesh"),  RootComponent, FVector(0.0f, 0.0f, 49.0f), FVector(0.30f, 0.30f, 0.30f));
	HairCapMesh     = MakeBlock(TEXT("VoxelHairMesh"),  RootComponent, FVector(-1.0f, 0.0f, 66.0f), FVector(0.32f, 0.32f, 0.08f));

	LeftArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftArmPivot"));
	LeftArmPivot->SetupAttachment(RootComponent);
	LeftArmPivot->SetRelativeLocation(FVector(0.0f, -32.0f, 28.0f));
	LeftArmMesh = MakeBlock(TEXT("VoxelLeftArm"), LeftArmPivot, FVector(0.0f, 0.0f, -24.0f), FVector(0.20f, 0.18f, 0.52f));

	RightArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightArmPivot"));
	RightArmPivot->SetupAttachment(RootComponent);
	RightArmPivot->SetRelativeLocation(FVector(0.0f, 32.0f, 28.0f));
	RightArmMesh = MakeBlock(TEXT("VoxelRightArm"), RightArmPivot, FVector(0.0f, 0.0f, -24.0f), FVector(0.20f, 0.18f, 0.52f));

	LeftLegPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftLegPivot"));
	LeftLegPivot->SetupAttachment(RootComponent);
	LeftLegPivot->SetRelativeLocation(FVector(0.0f, -11.0f, -24.0f));
	LeftLegMesh = MakeBlock(TEXT("VoxelLeftLeg"), LeftLegPivot, FVector(0.0f, 0.0f, -31.0f), FVector(0.22f, 0.20f, 0.62f));

	RightLegPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightLegPivot"));
	RightLegPivot->SetupAttachment(RootComponent);
	RightLegPivot->SetRelativeLocation(FVector(0.0f, 11.0f, -24.0f));
	RightLegMesh = MakeBlock(TEXT("VoxelRightLeg"), RightLegPivot, FVector(0.0f, 0.0f, -31.0f), FVector(0.22f, 0.20f, 0.62f));

	StunnerPropMesh = MakeBlock(TEXT("VoxelStunnerProp"), RightArmPivot, FVector(22.0f, 0.0f, -42.0f), FVector(0.46f, 0.10f, 0.12f));

	// Readable blocky voxel face features & shoes (unscaled children on RootComponent/Pivots)
	FaceEyeWhiteL = MakeBlock(TEXT("PlayerEyeWhiteL"), RootComponent, FVector(15.2f, -6.0f, 51.0f), FVector(0.02f, 0.06f, 0.036f));
	FaceEyeWhiteR = MakeBlock(TEXT("PlayerEyeWhiteR"), RootComponent, FVector(15.2f,  6.0f, 51.0f), FVector(0.02f, 0.06f, 0.036f));
	FacePupilL    = MakeBlock(TEXT("PlayerPupilL"),    RootComponent, FVector(15.6f, -5.6f, 51.0f), FVector(0.02f, 0.032f, 0.032f));
	FacePupilR    = MakeBlock(TEXT("PlayerPupilR"),    RootComponent, FVector(15.6f,  5.6f, 51.0f), FVector(0.02f, 0.032f, 0.032f));
	FaceBrowL     = MakeBlock(TEXT("PlayerBrowL"),     RootComponent, FVector(15.5f, -6.0f, 54.8f), FVector(0.02f, 0.066f, 0.018f));
	FaceBrowR     = MakeBlock(TEXT("PlayerBrowR"),     RootComponent, FVector(15.5f,  6.0f, 54.8f), FVector(0.02f, 0.066f, 0.018f));
	FaceNoseMesh  = MakeBlock(TEXT("PlayerNose"),      RootComponent, FVector(16.0f,  0.0f, 47.0f), FVector(0.03f, 0.035f, 0.042f));
	FaceMouthMesh = MakeBlock(TEXT("PlayerMouth"),     RootComponent, FVector(15.4f,  0.0f, 41.8f), FVector(0.02f, 0.088f, 0.020f));
	LeftShoeMesh  = MakeBlock(TEXT("PlayerLeftShoe"),  LeftLegPivot,  FVector(3.0f,   0.0f, -59.0f), FVector(0.28f, 0.21f, 0.10f));
	RightShoeMesh = MakeBlock(TEXT("PlayerRightShoe"), RightLegPivot, FVector(3.0f,   0.0f, -59.0f), FVector(0.28f, 0.21f, 0.10f));

	EmpBeamMesh = MakeBlock(TEXT("EmpBeamMesh"), RootComponent, FVector::ZeroVector, FVector(0.01f));
	EmpBeamMesh->SetUsingAbsoluteLocation(true);
	EmpBeamMesh->SetUsingAbsoluteRotation(true);
	EmpBeamMesh->SetUsingAbsoluteScale(true);
	EmpBeamMesh->SetCastShadow(false);
	EmpBeamMesh->SetVisibility(false);

	MuzzleFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BijliMuzzleFlash"));
	MuzzleFlashLight->SetupAttachment(RightArmPivot);
	MuzzleFlashLight->SetRelativeLocation(FVector(52.0f, 0.0f, -40.0f));
	MuzzleFlashLight->SetLightColor(FLinearColor(0.25f, 0.85f, 1.0f));
	MuzzleFlashLight->SetAttenuationRadius(1100.0f);
	MuzzleFlashLight->SetIntensity(0.0f);
}

void AHGPlayerCharacter::TintVoxelLimb(UStaticMeshComponent* Comp, const FLinearColor& Color)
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

bool AHGPlayerCharacter::IsUsingRealSkeletalRig() const
{
	// Fail if a skeletal mesh is missing OR if any legacy cube body limb is still visible!
	const USkeletalMeshComponent* Skel = GetMesh();
	if (!Skel || !Skel->GetSkeletalMeshAsset() || !Skel->IsVisible())
	{
		return false;
	}
	const bool bAnyCubeVisible =
		(JacketTorsoMesh && JacketTorsoMesh->IsVisible()) ||
		(HeadMesh && HeadMesh->IsVisible()) ||
		(LeftArmMesh && LeftArmMesh->IsVisible()) ||
		(RightArmMesh && RightArmMesh->IsVisible()) ||
		(LeftLegMesh && LeftLegMesh->IsVisible()) ||
		(RightLegMesh && RightLegMesh->IsVisible());
	return !bAnyCubeVisible;
}

void AHGPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// v2.0 Real3D: Load REAL clothed MPFB2 Rishi skeletal mesh (brown skin, face, hair, cobalt jacket, dark jeans, sneakers)!
	// ZERO bare mannequins!
	bool bRealRigLoaded = false;
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		if (USkeletalMesh* HeroMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Real3D/Characters/SK_Rana_Verma/SK_Rana_Verma.SK_Rana_Verma")))
		{
			Skel->SetSkeletalMesh(HeroMesh);
			Skel->SetRelativeLocation(FVector(0.0f, 0.0f, -92.0f));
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
				{ TEXT("M_Rana_Jacket"),   TEXT("/Game/Real3D/Materials/M_Char_RanaJacket.M_Char_RanaJacket") },
				{ TEXT("M_Rana_Tee"),      TEXT("/Game/Real3D/Materials/M_Char_RanaTee.M_Char_RanaTee") },
				{ TEXT("M_Rana_Jeans"),    TEXT("/Game/Real3D/Materials/M_Char_RanaJeans.M_Char_RanaJeans") },
				{ TEXT("M_Char_Belt"),     TEXT("/Game/Real3D/Materials/M_Char_Belt.M_Char_Belt") },
				{ TEXT("M_Char_Shoe"),     TEXT("/Game/Real3D/Materials/M_Char_Shoe.M_Char_Shoe") },
				{ TEXT("M_Char_Sole"),     TEXT("/Game/Real3D/Materials/M_Char_Sole.M_Char_Sole") },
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
			// Attach weapon prop & muzzle flash light to the real skeletal hand bone (hand_r) when available!
			if (Skel->DoesSocketExist(TEXT("hand_r")) || Skel->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE)
			{
				if (StunnerPropMesh)
				{
					StunnerPropMesh->AttachToComponent(Skel, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
					StunnerPropMesh->SetRelativeLocation(FVector(10.0f, 0.0f, 2.0f));
					StunnerPropMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, 0.0f));
					StunnerPropMesh->SetRelativeScale3D(FVector(0.40f, 0.08f, 0.10f));
				}
				if (MuzzleFlashLight)
				{
					MuzzleFlashLight->AttachToComponent(Skel, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
					MuzzleFlashLight->SetRelativeLocation(FVector(36.0f, 0.0f, 4.0f));
				}
			}
			// Load retargeted MPFB animations & immediately start Idle so Rishi NEVER sits in A-pose!
			AnimIdle  = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MM_Idle.RTG_MM_Idle"));
			AnimWalk  = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MF_Unarmed_Walk_Fwd.RTG_MF_Unarmed_Walk_Fwd"));
			AnimJog   = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MF_Unarmed_Jog_Fwd.RTG_MF_Unarmed_Jog_Fwd"));
			AnimJump  = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MM_Jump.RTG_MM_Jump"));
			AnimFall  = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MM_Fall_Loop.RTG_MM_Fall_Loop"));
			AnimDeath = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma/RTG_MM_Death_Front_01.RTG_MM_Death_Front_01"));
			if (AnimIdle)
			{
				Skel->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				Skel->PlayAnimation(AnimIdle, true);
				CurrentPlayedAnim = AnimIdle;
			}
			// Diagnostic log proving exact runtime material slot names & assigned materials!
			for (int32 i = 0; i < Skel->GetNumMaterials(); ++i)
			{
				UMaterialInterface* RM = Skel->GetMaterial(i);
				UE_LOG(LogHG, Log, TEXT("[RANA MAT] slot[%d]='%s' -> '%s'"),
					i, SlotNames.IsValidIndex(i) ? *SlotNames[i].ToString() : TEXT("?"),
					RM ? *RM->GetName() : TEXT("NULL"));
			}
			bRealRigLoaded = true;
		}
	}

	if (bRealRigLoaded)
	{
		// Hide ALL legacy cube body parts so zero voxels ever show on the player!
		UStaticMeshComponent* CubeParts[] = {
			JacketTorsoMesh, HeadMesh, HairCapMesh, LeftArmMesh, RightArmMesh, LeftLegMesh, RightLegMesh,
			FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR, FaceBrowL, FaceBrowR, FaceNoseMesh,
			FaceMouthMesh, LeftShoeMesh, RightShoeMesh
		};
		for (UStaticMeshComponent* C : CubeParts)
		{
			if (C) C->SetVisibility(false, false);
		}
	}
	else
	{
		UE_LOG(LogHG, Error, TEXT("AHGPlayerCharacter: Failed to load Real3D skeletal mesh SKM_Manny_Simple!"));
	}

	// EMP beam: unlit neon cyan
	if (UMaterialInterface* Neon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real3D/Materials/MI_Neon_Cyan.MI_Neon_Cyan")))
	{
		EmpBeamMesh->SetMaterial(0, Neon);
	}
	else if (UMaterialInterface* LegacyNeon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_NeonCyan.MV_NeonCyan")))
	{
		EmpBeamMesh->SetMaterial(0, LegacyNeon);
	}
	TintVoxelLimb(StunnerPropMesh, FLinearColor(0.10f, 0.12f, 0.15f));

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
	if (MuzzleFlashTimer > 0.0f)
	{
		MuzzleFlashTimer -= DeltaTime;
		if (MuzzleFlashLight) MuzzleFlashLight->SetIntensity(MuzzleFlashTimer > 0.0f ? 2800.0f : 0.0f);
		if (MuzzleFlashTimer <= 0.0f && EmpBeamMesh) EmpBeamMesh->SetVisibility(false);
	}

	// Drive real retargeted skeletal animations cleanly from speed & airborne state (NEVER A-pose!)
	const float Speed2D = GetVelocity().Size2D();
	if (USkeletalMeshComponent* Skel = GetMesh(); Skel && CurrentPlayedAnim)
	{
		UAnimSequence* WantAnim = AnimIdle;
		bool bLoop = true;
		if (GetCharacterMovement() && GetCharacterMovement()->IsFalling())
		{
			WantAnim = (GetVelocity().Z > 60.0f && AnimJump) ? AnimJump : (AnimFall ? AnimFall : AnimIdle);
			bLoop = (WantAnim == AnimFall);
		}
		else if (Speed2D > 290.0f && AnimJog) WantAnim = AnimJog;
		else if (Speed2D > 20.0f && AnimWalk) WantAnim = AnimWalk;

		if (WantAnim && WantAnim != CurrentPlayedAnim)
		{
			Skel->PlayAnimation(WantAnim, bLoop);
			CurrentPlayedAnim = WantAnim;
		}
		// Match playback speed proportionally to real ground velocity to prevent foot sliding!
		if (WantAnim == AnimWalk) Skel->SetPlayRate(FMath::Clamp(Speed2D / 165.0f, 0.55f, 1.85f));
		else if (WantAnim == AnimJog) Skel->SetPlayRate(FMath::Clamp(Speed2D / 420.0f, 0.65f, 1.65f));
		else Skel->SetPlayRate(1.0f);
	}
	else
	{
		// Fallback cube pivot swing only if skeletal mesh is missing
		float TargetSwing = 0.0f;
		if (Speed2D > 12.0f)
		{
			WalkAnimPhase += DeltaTime * FMath::Clamp(Speed2D * 0.028f, 4.0f, 12.5f);
			const float Amp = FMath::Clamp(Speed2D / 420.0f, 0.30f, 1.0f) * 38.0f;
			TargetSwing = FMath::Sin(WalkAnimPhase) * Amp;
		}
		else WalkAnimPhase = 0.0f;
		const auto SetPivotPitch = [DeltaTime](USceneComponent* Pivot, float TargetPitch)
		{
			if (!Pivot) return;
			const float NewPitch = FMath::FInterpTo(Pivot->GetRelativeRotation().Pitch, TargetPitch, DeltaTime, 14.0f);
			Pivot->SetRelativeRotation(FRotator(NewPitch, 0.0f, 0.0f));
		};
		SetPivotPitch(LeftLegPivot,  TargetSwing);
		SetPivotPitch(RightLegPivot, -TargetSwing);
		SetPivotPitch(LeftArmPivot,  -TargetSwing * 0.85f);
		SetPivotPitch(RightArmPivot, bUseBijliStunner ? (12.0f + TargetSwing * 0.35f) : (TargetSwing * 0.85f));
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
	// Draw <-> holster. Holstered: gun prop hidden (see Tick), LMB = punch, no gunshot noise for witnesses.
	bUseBijliStunner = !bUseBijliStunner;
}

UCameraComponent* AHGPlayerCharacter::GetActiveViewCamera() const
{
	return (bFirstPersonView && FirstPersonCamera) ? FirstPersonCamera.Get() : FollowCamera.Get();
}

void AHGPlayerCharacter::SetFirstPersonView(bool bFirstPerson)
{
	bFirstPersonView = bFirstPerson;
	if (FollowCamera) FollowCamera->SetActive(!bFirstPerson);
	if (FirstPersonCamera) FirstPersonCamera->SetActive(bFirstPerson);

	// FPP: body faces where you look (classic FPS). TPP: body turns toward movement (GTA style).
	bUseControllerRotationYaw = bFirstPerson;
	GetCharacterMovement()->bOrientRotationToMovement = !bFirstPerson;

	// Real skeletal rig: NEVER unhide legacy cube HeadParts! Hide own mesh in FPP via SetOwnerNoSee.
	if (USkeletalMeshComponent* Skel = GetMesh(); Skel && Skel->GetSkeletalMeshAsset())
	{
		Skel->SetOwnerNoSee(bFirstPerson);
		Skel->SetVisibility(true);
		UStaticMeshComponent* HeadParts[] = { HeadMesh, HairCapMesh, FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR,
			FaceBrowL, FaceBrowR, FaceNoseMesh, FaceMouthMesh };
		for (UStaticMeshComponent* Part : HeadParts)
		{
			if (Part) Part->SetVisibility(false);
		}
	}
	else
	{
		UStaticMeshComponent* HeadParts[] = { HeadMesh, HairCapMesh, FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR,
			FaceBrowL, FaceBrowR, FaceNoseMesh, FaceMouthMesh };
		for (UStaticMeshComponent* Part : HeadParts)
		{
			if (Part) Part->SetVisibility(!bFirstPerson);
		}
	}
}

void AHGPlayerCharacter::PerformPrimaryAttack()
{
	UWorld* World = GetWorld();
	if (!World) return;

	const float Now = World->GetTimeSeconds();
	const float Cooldown = bUseBijliStunner ? 0.35f : 0.45f;
	if (Now - LastAttackTime < Cooldown) return;
	LastAttackTime = Now;

	// v1.1: aim from whichever camera is live (TPP or FPP) so shots go where the crosshair is.
	const UCameraComponent* AimCam = GetActiveViewCamera();
	const FVector Start = AimCam ? AimCam->GetComponentLocation() : GetActorLocation() + FVector(0, 0, 50);
	const FVector Dir = AimCam ? AimCam->GetForwardVector() : GetActorForwardVector();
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
		// v1.1: visible-in-Shipping beam (stretched cube from muzzle to impact, 4 cm thick, 0.14 s)
		if (EmpBeamMesh)
		{
			const FVector Seg = VisualEnd - Muzzle;
			EmpBeamMesh->SetWorldLocationAndRotation(Muzzle + Seg * 0.5f, Seg.Rotation());
			EmpBeamMesh->SetWorldScale3D(FVector(Seg.Size() / 100.0f, 0.04f, 0.04f));
			EmpBeamMesh->SetVisibility(true);
		}
		MuzzleFlashTimer = 0.14f;
		if (MuzzleFlashLight) MuzzleFlashLight->SetIntensity(3200.0f);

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

	// v1.1: if the current story step is "talk to X", X wins whenever he's within 9 m — before, the
	// nearest random pedestrian got the conversation and the mission silently didn't advance.
	FString StoryTalkTarget;
	if (UHGStorySubsystem* StoryForTalk = World->GetSubsystem<UHGStorySubsystem>())
	{
		StoryTalkTarget = StoryForTalk->GetCurrentTalkTargetId();
	}
	if (!StoryTalkTarget.IsEmpty())
	{
		for (AActor* A : Peds)
		{
			AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A);
			if (Ped && !Ped->IsStunned() && Ped->GetNpcId().Equals(StoryTalkTarget, ESearchCase::IgnoreCase) &&
				FVector::DistSquared(GetActorLocation(), Ped->GetActorLocation()) < 900.0f * 900.0f)
			{
				BestNPC = Ped;
				break;
			}
		}
	}

	for (AActor* A : Peds)
	{
		if (BestNPC) break;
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

	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetController()))
	{
		PC->StartNPCDialogue(BestNPC->GetNpcId(), BestNPC->GetDisplayName(), BestNPC->GetNpcRole());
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
	HolsterWeapon(); // v1.1: gun goes away when you get in; press [Q] again after exiting to draw it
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
		bIsKnockedOut = true;
		UWorld* W = GetWorld();
		UHGPartySubsystem* Party = W ? W->GetSubsystem<UHGPartySubsystem>() : nullptr;
		AHGPlayerController* PC = W ? Cast<AHGPlayerController>(UGameplayStatics::GetPlayerController(W, 0)) : nullptr;
		if (Party && PC && !Party->AreBothHeroesDown())
		{
			Party->HandleHeroKnockedOut(this, PC);
			return;
		}
		// Both down (or single-hero mode): respawn cleanly at Jhanda Chowk clinic without gore
		bIsKnockedOut = false;
		RestoreFullHealth();
		if (Party)
		{
			if (AHGPlayerCharacter* Other = Party->GetInactiveHero()) Other->ReviveHero(100.0f);
		}
		if (UHGWantedDirectorSubsystem* Wanted = W ? W->GetSubsystem<UHGWantedDirectorSubsystem>() : nullptr)
		{
			Wanted->ClearWantedLevel();
		}
		if (UHGStorySubsystem* Story = W ? W->GetSubsystem<UHGStorySubsystem>() : nullptr)
		{
			Story->NotifyPlayerKnockedOut();
		}
		if (UHGCityDataSubsystem* City = W ? W->GetSubsystem<UHGCityDataSubsystem>() : nullptr)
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

void AHGPlayerCharacter::ReviveHero(float NewHealth)
{
	bIsKnockedOut = false;
	Health = FMath::Clamp(NewHealth, 1.0f, MaxHealth);
	Armor = FMath::Max(Armor, 25.0f);
}

void AHGPlayerCharacter::SetVitals(float NewHealth, float NewArmor)
{
	Health = FMath::Clamp(NewHealth, 0.0f, MaxHealth);
	Armor = FMath::Clamp(NewArmor, 0.0f, 100.0f);
	bIsKnockedOut = (Health <= 0.0f);
}

void AHGPlayerCharacter::AttachToVehicleAsPassenger(AHGVehicleBase* Vehicle)
{
	if (!Vehicle) return;
	CurrentVehicle = Vehicle;
	HolsterWeapon();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
	AttachToActor(Vehicle, FAttachmentTransformRules::KeepWorldTransform);
}

void AHGPlayerCharacter::DetachFromVehicleAsPassenger(const FVector& ExitLocation)
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	CurrentVehicle.Reset();
	SetActorLocation(ExitLocation, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void AHGPlayerCharacter::ApplyHeroProfile(EHGHeroId InHeroId)
{
	HeroId = InHeroId;
	LoadHeroSkeletalAppearance(InHeroId);
}

void AHGPlayerCharacter::LoadHeroSkeletalAppearance(EHGHeroId InHeroId)
{
	USkeletalMeshComponent* Skel = GetMesh();
	if (!Skel) return;
	const bool bIsKishu = (InHeroId == EHGHeroId::Kishu);
	const TCHAR* MeshPath = bIsKishu
		? TEXT("/Game/Real3D/Characters/SK_Kishu/SK_Kishu.SK_Kishu")
		: TEXT("/Game/Real3D/Characters/SK_Rana_Verma/SK_Rana_Verma.SK_Rana_Verma");
	const TCHAR* AnimBase = bIsKishu
		? TEXT("/Game/Real3D/Characters/Anims/SK_Kishu")
		: TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma");

	if (USkeletalMesh* SM = LoadObject<USkeletalMesh>(nullptr, MeshPath))
	{
		Skel->SetSkeletalMesh(SM);
		Skel->SetRelativeLocation(FVector(0.0f, 0.0f, bIsKishu ? -88.0f : -92.0f));
		Skel->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		Skel->SetVisibility(true);
		Skel->SetCastShadow(true);

		static const TPair<const TCHAR*, const TCHAR*> SlotMats[] = {
			{ TEXT("M_Char_Skin"),     TEXT("/Game/Real3D/Materials/M_Char_Skin.M_Char_Skin") },
			{ TEXT("M_Char_Lips"),     TEXT("/Game/Real3D/Materials/M_Char_Lips.M_Char_Lips") },
			{ TEXT("M_Char_EyeDark"),  TEXT("/Game/Real3D/Materials/M_Char_EyeDark.M_Char_EyeDark") },
			{ TEXT("M_Char_EyeWhite"), TEXT("/Game/Real3D/Materials/M_Char_EyeWhite.M_Char_EyeWhite") },
			{ TEXT("M_Char_Hair"),     TEXT("/Game/Real3D/Materials/M_Char_Hair.M_Char_Hair") },
			{ TEXT("M_Rana_Jacket"),   TEXT("/Game/Real3D/Materials/M_Char_RanaJacket.M_Char_RanaJacket") },
			{ TEXT("M_Rana_Tee"),      TEXT("/Game/Real3D/Materials/M_Char_RanaTee.M_Char_RanaTee") },
			{ TEXT("M_Rana_Jeans"),    TEXT("/Game/Real3D/Materials/M_Char_RanaJeans.M_Char_RanaJeans") },
			{ TEXT("M_Kishu_Jacket"),  TEXT("/Game/Real3D/Materials/M_Char_KishuJacket.M_Char_KishuJacket") },
			{ TEXT("M_Kishu_Tee"),     TEXT("/Game/Real3D/Materials/M_Char_KishuTee.M_Char_KishuTee") },
			{ TEXT("M_Kishu_Cargo"),   TEXT("/Game/Real3D/Materials/M_Char_KishuCargo.M_Char_KishuCargo") },
			{ TEXT("M_Kishu_Wrist"),   TEXT("/Game/Real3D/Materials/M_Char_KishuWrist.M_Char_KishuWrist") },
			{ TEXT("M_Char_Belt"),     TEXT("/Game/Real3D/Materials/M_Char_Belt.M_Char_Belt") },
			{ TEXT("M_Char_Shoe"),     TEXT("/Game/Real3D/Materials/M_Char_Shoe.M_Char_Shoe") },
			{ TEXT("M_Char_Sole"),     TEXT("/Game/Real3D/Materials/M_Char_Sole.M_Char_Sole") },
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

		AnimIdle  = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MM_Idle.RTG_MM_Idle"), AnimBase));
		AnimWalk  = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MF_Unarmed_Walk_Fwd.RTG_MF_Unarmed_Walk_Fwd"), AnimBase));
		AnimJog   = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MF_Unarmed_Jog_Fwd.RTG_MF_Unarmed_Jog_Fwd"), AnimBase));
		AnimJump  = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MM_Jump.RTG_MM_Jump"), AnimBase));
		AnimFall  = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MM_Fall_Loop.RTG_MM_Fall_Loop"), AnimBase));
		AnimDeath = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/RTG_MM_Death_Front_01.RTG_MM_Death_Front_01"), AnimBase));
		if (AnimIdle)
		{
			Skel->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			Skel->PlayAnimation(AnimIdle, true);
			CurrentPlayedAnim = AnimIdle;
		}
		UStaticMeshComponent* CubeParts[] = {
			JacketTorsoMesh, HeadMesh, HairCapMesh, LeftArmMesh, RightArmMesh, LeftLegMesh, RightLegMesh,
			FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR, FaceBrowL, FaceBrowR, FaceNoseMesh,
			FaceMouthMesh, LeftShoeMesh, RightShoeMesh
		};
		for (UStaticMeshComponent* C : CubeParts) { if (C) C->SetVisibility(false, false); }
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
