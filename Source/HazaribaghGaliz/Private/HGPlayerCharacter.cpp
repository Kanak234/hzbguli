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
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = 18.0f;
	CameraBoom->ProbeChannel = ECC_Camera;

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
	KishuPonytailMesh = MakeBlock(TEXT("KishuPonytail"), RootComponent, FVector(-17.5f, 0.0f, 48.0f), FVector(0.11f, 0.12f, 0.34f));
	KishuBagMesh      = MakeBlock(TEXT("KishuBag"),      RootComponent, FVector(-16.5f, 10.0f, -6.0f), FVector(0.16f, 0.24f, 0.26f));
	KishuBagStrapMesh = MakeBlock(TEXT("KishuBagStrap"), RootComponent, FVector(0.0f, 0.0f, 8.0f), FVector(0.29f, 0.06f, 0.50f));
	KishuBagStrapMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, 28.0f));
	HairSideLMesh     = MakeBlock(TEXT("HairSideL"),     RootComponent, FVector(-3.0f, -15.5f, 55.0f), FVector(0.26f, 0.04f, 0.18f));
	HairSideRMesh     = MakeBlock(TEXT("HairSideR"),     RootComponent, FVector(-3.0f,  15.5f, 55.0f), FVector(0.26f, 0.04f, 0.18f));
	HairBackMesh      = MakeBlock(TEXT("HairBack"),      RootComponent, FVector(-15.5f, 0.0f, 53.0f),  FVector(0.05f, 0.32f, 0.24f));
	JacketCollarMesh  = MakeBlock(TEXT("JacketCollar"),  RootComponent, FVector(0.0f, 0.0f, 33.5f),    FVector(0.28f, 0.34f, 0.06f));
	JacketStripeMesh  = MakeBlock(TEXT("JacketStripe"),  RootComponent, FVector(13.3f, 0.0f, 4.0f),    FVector(0.02f, 0.05f, 0.54f));
	BeltMesh          = MakeBlock(TEXT("HeroBelt"),      RootComponent, FVector(0.0f, 0.0f, -22.5f),   FVector(0.28f, 0.45f, 0.06f));
	BuckleMesh        = MakeBlock(TEXT("HeroBuckle"),    RootComponent, FVector(14.3f, 0.0f, -22.5f),  FVector(0.02f, 0.09f, 0.06f));
	LeftSoleMesh      = MakeBlock(TEXT("LeftShoeSole"),  LeftLegPivot,  FVector(3.0f, 0.0f, -64.0f),   FVector(0.30f, 0.22f, 0.03f));
	RightSoleMesh     = MakeBlock(TEXT("RightShoeSole"), RightLegPivot, FVector(3.0f, 0.0f, -64.0f),   FVector(0.30f, 0.22f, 0.03f));
	KishuPonytailMesh->SetVisibility(false);
	KishuBagMesh->SetVisibility(false);
	KishuBagStrapMesh->SetVisibility(false);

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

	// v2.1: Soft rim light behind/above the active hero at night so Rishi/Kishu never read as a dark block.
	NightRimLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("NightRimLight"));
	NightRimLight->SetupAttachment(RootComponent);
	NightRimLight->SetRelativeLocation(FVector(-65.0f, 55.0f, 115.0f));
	NightRimLight->SetLightColor(FLinearColor(0.55f, 0.88f, 1.0f));
	NightRimLight->SetAttenuationRadius(420.0f);
	NightRimLight->SetCastShadows(false);
	NightRimLight->SetIntensity(0.0f);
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

	// v2.0 HYBRID ART STYLE (Owner Decision 23 Dec): ALL people use original voxel characters.
	// Never mix voxel people and 3D skeletal people.
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetVisibility(false, false);
		Skel->SetHiddenInGame(true, false);
		Skel->SetComponentTickEnabled(false);
		Skel->SetAnimInstanceClass(nullptr);
	}
	CurrentPlayedAnim = nullptr;
	AnimIdle = AnimWalk = AnimJog = AnimJump = AnimFall = AnimDeath = nullptr;

	// Ensure weapon prop & muzzle flash live on the voxel right-arm pivot
	if (StunnerPropMesh && RightArmPivot)
	{
		StunnerPropMesh->AttachToComponent(RightArmPivot, FAttachmentTransformRules::KeepRelativeTransform);
		StunnerPropMesh->SetRelativeLocation(FVector(22.0f, 0.0f, -42.0f));
		StunnerPropMesh->SetRelativeRotation(FRotator::ZeroRotator);
		StunnerPropMesh->SetRelativeScale3D(FVector(0.46f, 0.10f, 0.12f));
	}
	if (MuzzleFlashLight && RightArmPivot)
	{
		MuzzleFlashLight->AttachToComponent(RightArmPivot, FAttachmentTransformRules::KeepRelativeTransform);
		MuzzleFlashLight->SetRelativeLocation(FVector(52.0f, 0.0f, -40.0f));
	}

	LoadHeroSkeletalAppearance(HeroId);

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

	// v2.1: Soft rim light on the hero at night (prevents Rishi/Kishu from turning into a dark blue block).
	if (NightRimLight)
	{
		float RimIntensity = 0.0f;
		if (const UHGEnvironmentSubsystem* Env = GetWorld() ? GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>() : nullptr)
		{
			const float H = Env->GetTimeOfDay();
			const bool bNight = (H >= 18.2f || H < 6.2f);
			if (bNight && !CurrentVehicle.IsValid() && !bFirstPersonView)
			{
				RimIntensity = 1800.0f;
				NightRimLight->SetLightColor(HeroId == EHGHeroId::Kishu
					? FLinearColor(0.45f, 0.96f, 0.98f)
					: FLinearColor(0.65f, 0.88f, 1.00f));
			}
		}
		NightRimLight->SetIntensity(RimIntensity);
	}

	// v2.1 LOW-POLY COMIC RIG (code-driven idle/walk/run/aim/sit/jump + natural blinking!)
	const float Speed2D = GetVelocity().Size2D();
	const bool bSitting = CurrentVehicle.IsValid();
	const bool bFalling = GetCharacterMovement() && GetCharacterMovement()->IsFalling();
	if (LowPolyRig.IsValid())
	{
		if (StunnerPropMesh) StunnerPropMesh->SetVisibility(false); // LowPolyRig owns LP_Weapon_Bijli!
		LowPolyRig.SetHandPose(bUseBijliStunner ? TEXT("LP_Hand_Grip") : TEXT("LP_Hand"));
		LowPolyRig.UpdatePose(DeltaTime, GetWorld()->GetTimeSeconds(), Speed2D, bSitting, bFalling, bUseBijliStunner, bSitting);
		if (LowPolyRig.HeadRoot) LowPolyRig.HeadRoot->SetVisibility(!bFirstPersonView, true);
		return;
	}

	// Fallback: Code-driven voxel character animation if low-poly assets aren't imported yet
	float TargetLegL = 0.0f, TargetLegR = 0.0f, TargetArmL = 0.0f, TargetArmR = 0.0f;
	if (bSitting)
	{
		TargetLegL = 78.0f;
		TargetLegR = 78.0f;
		TargetArmL = 52.0f;
		TargetArmR = 52.0f;
		WalkAnimPhase = 0.0f;
	}
	else if (GetCharacterMovement() && GetCharacterMovement()->IsFalling())
	{
		TargetLegL = 18.0f;
		TargetLegR = -18.0f;
		TargetArmL = 32.0f;
		TargetArmR = -22.0f;
	}
	else if (Speed2D > 12.0f)
	{
		WalkAnimPhase += DeltaTime * FMath::Clamp(Speed2D * 0.028f, 4.0f, 13.0f);
		const float Amp = FMath::Clamp(Speed2D / 420.0f, 0.30f, 1.05f) * 38.0f;
		const float Swing = FMath::Sin(WalkAnimPhase) * Amp;
		TargetLegL = Swing;
		TargetLegR = -Swing;
		TargetArmL = -Swing * 0.85f;
		TargetArmR = bUseBijliStunner ? (82.0f + Swing * 0.08f) : (Swing * 0.85f);
	}
	else
	{
		// Subtle idle breathing sway so heroes never look frozen
		const float Breathe = FMath::Sin(GetWorld()->GetTimeSeconds() * 2.2f);
		TargetArmL = Breathe * 2.5f - 2.0f;
		TargetArmR = bUseBijliStunner ? 82.0f : (-Breathe * 2.5f + 2.0f);
		WalkAnimPhase = 0.0f;
	}
	const auto SetPivotPitch = [DeltaTime](USceneComponent* Pivot, float TargetPitch)
	{
		if (!Pivot) return;
		const float NewPitch = FMath::FInterpTo(Pivot->GetRelativeRotation().Pitch, TargetPitch, DeltaTime, 14.0f);
		Pivot->SetRelativeRotation(FRotator(NewPitch, 0.0f, 0.0f));
	};
	SetPivotPitch(LeftLegPivot,  TargetLegL);
	SetPivotPitch(RightLegPivot, TargetLegR);
	SetPivotPitch(LeftArmPivot,  TargetArmL);
	SetPivotPitch(RightArmPivot, TargetArmR);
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

	// v2.0 HYBRID: Show voxel head parts in TPP, hide them in FPP
	UStaticMeshComponent* HeadParts[] = { HeadMesh, HairCapMesh, HairSideLMesh, HairSideRMesh, HairBackMesh, KishuPonytailMesh,
		FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR,
		FaceBrowL, FaceBrowR, FaceNoseMesh, FaceMouthMesh };
	for (UStaticMeshComponent* Part : HeadParts)
	{
		if (!Part) continue;
		if (Part == KishuPonytailMesh)
		{
			Part->SetVisibility(!bFirstPerson && (HeroId == EHGHeroId::Kishu));
		}
		else
		{
			Part->SetVisibility(!bFirstPerson);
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
		bool bHandledByMissionCheckpoint = false;
		if (UHGStorySubsystem* Story = W ? W->GetSubsystem<UHGStorySubsystem>() : nullptr)
		{
			bHandledByMissionCheckpoint = Story->IsMissionActive();
			Story->NotifyPlayerKnockedOut();
		}
		if (!bHandledByMissionCheckpoint)
		{
			if (UHGCityDataSubsystem* City = W ? W->GetSubsystem<UHGCityDataSubsystem>() : nullptr)
			{
				bool bFound = false;
				FVector SafeLoc = City->GetLandmarkLocation(TEXT("Jhanda Chowk"), bFound);
				if (bFound)
				{
					FVector OpenLoc = SafeLoc;
					float OpenYaw = GetActorRotation().Yaw;
					UHGStorySubsystem::FindOpenSpotNear(W, SafeLoc, SafeLoc + FVector(1000.0f, 0.0f, 0.0f), this, OpenLoc, OpenYaw, true);
					SetActorLocationAndRotation(OpenLoc, FRotator(0.0f, OpenYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
					if (AController* C = GetController()) C->SetControlRotation(FRotator(-6.0f, OpenYaw, 0.0f));
				}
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

void AHGPlayerCharacter::HideAllLegacyCubeParts()
{
	UStaticMeshComponent* CubeParts[] = {
		JacketTorsoMesh, HeadMesh, HairCapMesh, HairSideLMesh, HairSideRMesh, HairBackMesh,
		JacketCollarMesh, JacketStripeMesh, BeltMesh, BuckleMesh, LeftSoleMesh, RightSoleMesh,
		LeftArmMesh, RightArmMesh, LeftLegMesh, RightLegMesh,
		KishuPonytailMesh, KishuBagMesh, KishuBagStrapMesh, StunnerPropMesh,
		FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR, FaceBrowL, FaceBrowR, FaceNoseMesh,
		FaceMouthMesh, LeftShoeMesh, RightShoeMesh
	};
	for (UStaticMeshComponent* C : CubeParts) { if (C) C->SetVisibility(false, false); }
}

void AHGPlayerCharacter::LoadHeroSkeletalAppearance(EHGHeroId InHeroId)
{
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetVisibility(false, false);
		Skel->SetHiddenInGame(true, false);
	}

	// v2.1 LOW-POLY COMIC HERO (Rishi or Kishu)
	const FHGLowPolySpec Spec = FHGLowPolyRig::MakeHeroSpec(InHeroId);
	LowPolyRig.Build(this, RootComponent, FVector(0.0f, 0.0f, -92.0f), Spec, /*bCreateWeaponSlot*/true);
	if (LowPolyRig.IsValid())
	{
		HideAllLegacyCubeParts();
		if (MuzzleFlashLight && LowPolyRig.WeaponMesh)
		{
			MuzzleFlashLight->AttachToComponent(LowPolyRig.WeaponMesh, FAttachmentTransformRules::KeepRelativeTransform);
			MuzzleFlashLight->SetRelativeLocation(FVector(32.0f, 0.0f, 4.0f));
		}
		if (LowPolyRig.HeadRoot) LowPolyRig.HeadRoot->SetVisibility(!bFirstPersonView, true);
		return;
	}

	// Graceful fallback if low-poly meshes aren't imported yet
	const bool bIsKishu = (InHeroId == EHGHeroId::Kishu);
	// Sun-safe saturated colours so noon light keeps Rishi rich cobalt & Kishu deep teal!
	const FLinearColor JacketCol = bIsKishu ? FLinearColor(0.02f, 0.34f, 0.38f) : FLinearColor(0.03f, 0.14f, 0.62f);
	const FLinearColor CollarCol = JacketCol * 0.65f;
	const FLinearColor StripeCol = bIsKishu ? FLinearColor(0.08f, 0.85f, 0.90f) : FLinearColor(0.88f, 0.92f, 0.98f);
	const FLinearColor PantsCol  = bIsKishu ? FLinearColor(0.11f, 0.14f, 0.09f) : FLinearColor(0.05f, 0.07f, 0.13f);
	const FLinearColor SkinCol   = FLinearColor(0.42f, 0.25f, 0.16f);
	const FLinearColor HairCol   = FLinearColor(0.04f, 0.03f, 0.03f);
	const FLinearColor BagCol    = FLinearColor(0.28f, 0.14f, 0.06f);
	const FLinearColor StrapCol  = FLinearColor(0.14f, 0.07f, 0.03f);
	const FLinearColor BeltCol   = FLinearColor(0.10f, 0.06f, 0.04f);
	const FLinearColor BuckleCol = FLinearColor(0.76f, 0.62f, 0.24f);
	const FLinearColor ShoeCol   = FLinearColor(0.10f, 0.11f, 0.14f);
	const FLinearColor SoleCol   = FLinearColor(0.68f, 0.66f, 0.62f);

	UStaticMeshComponent* CubeParts[] = {
		JacketTorsoMesh, HeadMesh, HairCapMesh, HairSideLMesh, HairSideRMesh, HairBackMesh,
		JacketCollarMesh, JacketStripeMesh, BeltMesh, BuckleMesh, LeftSoleMesh, RightSoleMesh,
		LeftArmMesh, RightArmMesh, LeftLegMesh, RightLegMesh,
		FaceEyeWhiteL, FaceEyeWhiteR, FacePupilL, FacePupilR, FaceBrowL, FaceBrowR, FaceNoseMesh,
		FaceMouthMesh, LeftShoeMesh, RightShoeMesh
	};
	for (UStaticMeshComponent* C : CubeParts) { if (C) C->SetVisibility(true, false); }
	if (JacketTorsoMesh) JacketTorsoMesh->SetRelativeScale3D(bIsKishu ? FVector(0.23f, 0.39f, 0.53f) : FVector(0.26f, 0.44f, 0.56f));
	if (KishuPonytailMesh) KishuPonytailMesh->SetVisibility(bIsKishu && !bFirstPersonView);
	if (KishuBagMesh)      KishuBagMesh->SetVisibility(bIsKishu);
	if (KishuBagStrapMesh) KishuBagStrapMesh->SetVisibility(bIsKishu);

	TintVoxelLimb(JacketTorsoMesh,   JacketCol);
	TintVoxelLimb(LeftArmMesh,       JacketCol);
	TintVoxelLimb(RightArmMesh,      JacketCol);
	TintVoxelLimb(JacketCollarMesh,  CollarCol);
	TintVoxelLimb(JacketStripeMesh,  StripeCol);
	TintVoxelLimb(LeftLegMesh,       PantsCol);
	TintVoxelLimb(RightLegMesh,      PantsCol);
	TintVoxelLimb(BeltMesh,          BeltCol);
	TintVoxelLimb(BuckleMesh,        BuckleCol);
	TintVoxelLimb(HeadMesh,          SkinCol);
	TintVoxelLimb(HairCapMesh,       HairCol);
	TintVoxelLimb(HairSideLMesh,     HairCol);
	TintVoxelLimb(HairSideRMesh,     HairCol);
	TintVoxelLimb(HairBackMesh,      HairCol);
	TintVoxelLimb(KishuPonytailMesh, HairCol);
	TintVoxelLimb(KishuBagMesh,      BagCol);
	TintVoxelLimb(KishuBagStrapMesh, StrapCol);
	TintVoxelLimb(FaceEyeWhiteL,     FLinearColor(0.95f, 0.96f, 0.98f));
	TintVoxelLimb(FaceEyeWhiteR,     FLinearColor(0.95f, 0.96f, 0.98f));
	TintVoxelLimb(FacePupilL,        FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(FacePupilR,        FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(FaceBrowL,         HairCol);
	TintVoxelLimb(FaceBrowR,         HairCol);
	TintVoxelLimb(FaceNoseMesh,      SkinCol * 0.85f);
	TintVoxelLimb(FaceMouthMesh,     bIsKishu ? FLinearColor(0.62f, 0.20f, 0.22f) : FLinearColor(0.40f, 0.19f, 0.15f));
	TintVoxelLimb(LeftShoeMesh,      ShoeCol);
	TintVoxelLimb(RightShoeMesh,     ShoeCol);
	TintVoxelLimb(LeftSoleMesh,      SoleCol);
	TintVoxelLimb(RightSoleMesh,     SoleCol);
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
