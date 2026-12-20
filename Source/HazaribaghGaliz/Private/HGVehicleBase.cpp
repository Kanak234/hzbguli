// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGVehicleBase.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGPlayerCharacter.h"
#include "HGPlayerController.h"
#include "HGRadioSubsystem.h"
#include "HGWantedDirectorSubsystem.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

UHGVehicleWheel::UHGVehicleWheel()
{
	AxleType = EAxleType::Rear;
	WheelRadius = 35.0f;
	WheelWidth = 20.0f;
	FrictionForceMultiplier = 1.25f;
	CorneringStiffness = 520.0f;
	MaxSteerAngle = 0.0f;
	bAffectedByEngine = true;
	bAffectedBySteering = false;
	bAffectedByBrake = true;
	bAffectedByHandbrake = true;
	SuspensionMaxRaise = 10.0f;
	SuspensionMaxDrop = 10.0f;
	SuspensionDampingRatio = 0.72f;
	SpringRate = 280.0f;
	SpringPreload = 50.0f;
}

UHGVehicleSteerWheel::UHGVehicleSteerWheel()
{
	AxleType = EAxleType::Front;
	MaxSteerAngle = 32.0f;
	bAffectedBySteering = true;
	bAffectedByHandbrake = false;
}

UHGWheel_AutoR::UHGWheel_AutoR()
{
	WheelRadius = 28.0f; WheelWidth = 20.0f;
	FrictionForceMultiplier = 1.05f; CorneringStiffness = 420.0f;
	SpringRate = 360.0f; SpringPreload = 55.0f; SuspensionMaxRaise = 8.0f; SuspensionMaxDrop = 8.0f;
	SuspensionDampingRatio = 0.82f;
}
UHGWheel_AutoF::UHGWheel_AutoF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 28.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_BikeR::UHGWheel_BikeR()
{
	WheelRadius = 30.0f; WheelWidth = 24.0f;
	FrictionForceMultiplier = 0.92f; CorneringStiffness = 340.0f;
	SpringRate = 540.0f; SpringPreload = 80.0f; SuspensionMaxRaise = 6.0f; SuspensionMaxDrop = 6.0f;
	SuspensionDampingRatio = 0.88f;
}
UHGWheel_BikeF::UHGWheel_BikeF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 20.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_SUVR::UHGWheel_SUVR()
{
	WheelRadius = 38.0f; WheelWidth = 26.0f;
	SpringRate = 520.0f; SpringPreload = 90.0f; SuspensionMaxRaise = 10.0f; SuspensionMaxDrop = 10.0f;
	SuspensionDampingRatio = 0.74f;
}
UHGWheel_SUVF::UHGWheel_SUVF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 32.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_BusR::UHGWheel_BusR()
{
	WheelRadius = 52.0f; WheelWidth = 34.0f;
	SpringRate = 1400.0f; SpringPreload = 220.0f; SuspensionMaxRaise = 12.0f; SuspensionMaxDrop = 12.0f;
	SuspensionDampingRatio = 0.78f;
}
UHGWheel_BusF::UHGWheel_BusF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 28.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
}

AHGVehicleBase::AHGVehicleBase()
{
	PrimaryActorTick.bCanEverTick = true;

	// v1.1.1 safety: the car body must NEVER be turned by the mouse/camera. APawn defaults can make a
	// possessed pawn copy the controller yaw; on a physics car that teleports the chassis every frame
	// (spinning in place). Only the wheels/physics steer the car; the camera uses control rotation alone.
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// Setup Chaos vehicle skeletal mesh physics collision
	if (USkeletalMeshComponent* SkelMesh = GetMesh())
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> DefaultVehSkel(
			TEXT("/Game/Vehicles/SK_AutoRickshaw/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw.SK_AutoRickshaw"));
		if (DefaultVehSkel.Succeeded())
		{
			SkelMesh->SetSkeletalMesh(DefaultVehSkel.Object);
		}
		SkelMesh->SetSimulatePhysics(true);
		SkelMesh->SetCollisionProfileName(TEXT("Vehicle"));
		SkelMesh->SetNotifyRigidBodyCollision(true);
		SkelMesh->OnComponentHit.AddDynamic(this, &AHGVehicleBase::OnVehicleHit);
		// v1.1: Characters must never "step up" onto a car body. Why: the CharacterMovement step-up let
		// the player/NPC capsule climb a bumper, and the car then appeared to fall onto the character.
		SkelMesh->CanCharacterStepUpOn = ECB_No;
	}

	// Seed default Chaos torque, steering, and wheel setups in constructor before initial physics registration
	if (UChaosWheeledVehicleMovementComponent* MoveComp = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		// CRITICAL: Allow AI Traffic & Police Chaos vehicles to drive cleanly without a PlayerController possessing them!
		MoveComp->SetRequiresControllerForInputs(false);
		MoveComp->bReverseAsBrake = true;
		MoveComp->Mass = 1200.0f;
		MoveComp->EngineSetup.MaxTorque = 550.0f;
		MoveComp->EngineSetup.MaxRPM = 6000.0f;
		MoveComp->EngineSetup.EngineIdleRPM = 900.0f;

		FRichCurve* TorqueData = MoveComp->EngineSetup.TorqueCurve.GetRichCurve();
		TorqueData->AddKey(0.0f, 0.55f);
		TorqueData->AddKey(2700.0f, 1.0f);
		TorqueData->AddKey(4800.0f, 0.85f);
		TorqueData->AddKey(6000.0f, 0.45f);

		FRichCurve* SteerData = MoveComp->SteeringSetup.SteeringCurve.GetRichCurve();
		SteerData->AddKey(0.0f, 1.0f);
		SteerData->AddKey(25.0f, 0.78f);
		SteerData->AddKey(70.0f, 0.42f);
		SteerData->AddKey(120.0f, 0.28f);

		MoveComp->WheelSetups.SetNum(4);
		const FName BoneNames[4] = { TEXT("Wheel_FL"), TEXT("Wheel_FR"), TEXT("Wheel_RL"), TEXT("Wheel_RR") };
		for (int32 i = 0; i < 4; ++i)
		{
			MoveComp->WheelSetups[i].WheelClass = (i < 2) ? UHGVehicleSteerWheel::StaticClass() : UHGVehicleWheel::StaticClass();
			MoveComp->WheelSetups[i].BoneName = BoneNames[i];
		}
	}

	// Third-person chase camera mounted behind vehicle
	// v1.1 FIX (camera under the car): the arm PIVOT now sits ~1.5 m above the chassis root instead of
	// at road level. Why: the spring-arm collision probe starts at its pivot; at Z~0 it began inside the
	// road voxel blocks, immediately "hit" them and collapsed the camera to the pivot = under the car.
	// Inherit pitch/roll OFF so a bumpy road or a nose-dive never swings the camera below the ground.
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	SpringArm->TargetArmLength = 520.0f;
	SpringArm->SocketOffset = FVector(0.0f, 0.0f, 40.0f);
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->bInheritPitch = true;   // pitch comes from the (clamped) control rotation only
	SpringArm->bInheritRoll = false;   // never roll the camera with the chassis
	SpringArm->bDoCollisionTest = true;
	SpringArm->ProbeSize = 16.0f;
	SpringArm->ProbeChannel = ECC_Camera;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 8.0f;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraRotationLagSpeed = 10.0f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	ChaseCamera->bUsePawnControlRotation = false;

	// v1.1 NEW: First-person cockpit camera at the driver's eye. Starts inactive (TPP default).
	// Rotation is driven manually in UpdatePlayerCameraRig() as "vehicle heading + mouse look offset",
	// so steering turns the view with the car (control rotation alone would leave the view behind).
	CockpitCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CockpitCamera"));
	CockpitCamera->SetupAttachment(RootComponent);
	CockpitCamera->SetRelativeLocation(FVector(30.0f, 0.0f, 135.0f));
	CockpitCamera->bUsePawnControlRotation = false;
	CockpitCamera->SetFieldOfView(95.0f);
	CockpitCamera->SetAutoActivate(false);

	// Police strobe lights (activated only on PoliceCruiser)
	PoliceBeaconRed = CreateDefaultSubobject<UPointLightComponent>(TEXT("PoliceBeaconRed"));
	PoliceBeaconRed->SetupAttachment(RootComponent);
	PoliceBeaconRed->SetRelativeLocation(FVector(0.0f, -22.0f, 175.0f));
	PoliceBeaconRed->SetLightColor(FLinearColor(1.0f, 0.08f, 0.08f));
	PoliceBeaconRed->SetIntensity(0.0f);
	PoliceBeaconRed->SetAttenuationRadius(1400.0f);

	PoliceBeaconBlue = CreateDefaultSubobject<UPointLightComponent>(TEXT("PoliceBeaconBlue"));
	PoliceBeaconBlue->SetupAttachment(RootComponent);
	PoliceBeaconBlue->SetRelativeLocation(FVector(0.0f, 22.0f, 175.0f));
	PoliceBeaconBlue->SetLightColor(FLinearColor(0.08f, 0.35f, 1.0f));
	PoliceBeaconBlue->SetIntensity(0.0f);
	PoliceBeaconBlue->SetAttenuationRadius(1400.0f);

	// Optional stylized fallback mesh (hidden whenever SK_* mesh loads cleanly)
	FallbackBodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FallbackBodyMesh"));
	FallbackBodyMesh->SetupAttachment(RootComponent);
	FallbackBodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CubeAsset = CubeMesh.Succeeded() ? CubeMesh.Object : nullptr;
	if (CubeAsset)
	{
		FallbackBodyMesh->SetStaticMesh(CubeAsset);
	}
	FallbackBodyMesh->SetVisibility(false);

	// Forward headlight beam projector for dusk & night driving visibility
	HeadlightSpot = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightSpot"));
	HeadlightSpot->SetupAttachment(RootComponent);
	HeadlightSpot->SetRelativeLocation(FVector(155.0f, 0.0f, 75.0f));
	HeadlightSpot->SetRelativeRotation(FRotator(-8.0f, 0.0f, 0.0f));
	HeadlightSpot->SetLightColor(FLinearColor(1.0f, 0.94f, 0.80f));
	HeadlightSpot->SetIntensity(0.0f);
	HeadlightSpot->SetAttenuationRadius(3400.0f);
	HeadlightSpot->SetOuterConeAngle(36.0f);
	HeadlightSpot->SetInnerConeAngle(18.0f);
	HeadlightSpot->SetCastShadows(false);

	auto MakeVehBlock = [this, CubeAsset](const TCHAR* Name, USceneComponent* Parent, const FVector& RelLoc, const FVector& Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->BodyInstance.bAutoWeld = false;
		Comp->SetSimulatePhysics(false);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetRelativeLocation(RelLoc);
		Comp->SetRelativeScale3D(Scale);
		if (CubeAsset) Comp->SetStaticMesh(CubeAsset);
		return Comp;
	};

	// Visible vehicle seats, steering control, headlight/taillight bars & seated voxel driver
	DriverSeatMesh      = MakeVehBlock(TEXT("VehDriverSeat"),      RootComponent, FVector(28.0f, 0.0f, 54.0f),  FVector(0.46f, 0.44f, 0.22f));
	PassengerSeatMesh   = MakeVehBlock(TEXT("VehPassengerSeat"),   RootComponent, FVector(-52.0f, 0.0f, 54.0f), FVector(0.44f, 0.96f, 0.22f));
	SteeringControlMesh = MakeVehBlock(TEXT("VehSteeringControl"), RootComponent, FVector(58.0f, 0.0f, 80.0f),  FVector(0.08f, 0.42f, 0.14f));
	HeadlightBarMesh    = MakeVehBlock(TEXT("VehHeadlightBar"),    RootComponent, FVector(122.0f, 0.0f, 64.0f), FVector(0.06f, 0.72f, 0.10f));
	TaillightBarMesh    = MakeVehBlock(TEXT("VehTaillightBar"),    RootComponent, FVector(-122.0f, 0.0f, 64.0f), FVector(0.06f, 0.76f, 0.10f));

	DriverRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VehDriverRoot"));
	DriverRoot->SetupAttachment(RootComponent);
	DriverRoot->SetRelativeLocation(FVector(28.0f, 0.0f, 70.0f));

	DriverTorsoMesh = MakeVehBlock(TEXT("VehDriverTorso"), DriverRoot, FVector(0.0f, 0.0f, 20.0f),  FVector(0.24f, 0.42f, 0.48f));
	DriverHeadMesh  = MakeVehBlock(TEXT("VehDriverHead"),  DriverRoot, FVector(0.0f, 0.0f, 56.0f),  FVector(0.28f, 0.28f, 0.28f));
	DriverCapMesh   = MakeVehBlock(TEXT("VehDriverCap"),   DriverRoot, FVector(-1.0f, 0.0f, 72.0f), FVector(0.30f, 0.30f, 0.08f));
	DriverArmsMesh  = MakeVehBlock(TEXT("VehDriverArms"),  DriverRoot, FVector(22.0f, 0.0f, 30.0f), FVector(0.36f, 0.48f, 0.14f));
}

void AHGVehicleBase::BeginPlay()
{
	Super::BeginPlay();
	ConfigureVehicleKind(VehicleKind);
	UpdateDriverAndLightVisuals();
}

void AHGVehicleBase::UpdateDriverAndLightVisuals()
{
	const int32 DriverState = HasPlayerDriver() ? 2 : ((bIsTrafficAI || bIsPoliceAI || bIsFixedRouteBus) ? 1 : 0);
	float NightFactor = 0.0f;
	if (const UHGEnvironmentSubsystem* Env = GetWorld() ? GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>() : nullptr)
	{
		const float H = Env->GetTimeOfDay();
		if (H >= 18.0f || H <= 6.0f) NightFactor = 1.0f;
		else if (H > 17.0f) NightFactor = (H - 17.0f);
	}
	const int32 LightState = (DriverState > 0 && NightFactor > 0.1f) ? 1 : 0;
	if (DriverState == CachedDriverVisState && LightState == CachedNightLightState)
	{
		return;
	}
	CachedDriverVisState = DriverState;
	CachedNightLightState = LightState;

	if (DriverRoot)
	{
		DriverRoot->SetVisibility(DriverState > 0, true);
		// v1.1: the propagate above would re-show the head in FPP -> keep it hidden for the player's own view.
		if (bFirstPersonView && DriverState == 2)
		{
			if (DriverHeadMesh) DriverHeadMesh->SetVisibility(false);
			if (DriverCapMesh) DriverCapMesh->SetVisibility(false);
		}
	}

	auto TintMesh = [](UStaticMeshComponent* Comp, const FLinearColor& Col)
	{
		if (!Comp) return;
		if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_CharacterBlock.MV_CharacterBlock")))
		{
			if (UMaterialInstanceDynamic* Dyn = Comp->CreateAndSetMaterialInstanceDynamicFromMaterial(0, BaseMat))
			{
				Dyn->SetVectorParameterValue(TEXT("BlockTint"), Col);
			}
		}
	};

	TintMesh(DriverSeatMesh, FLinearColor(0.14f, 0.12f, 0.11f));
	TintMesh(PassengerSeatMesh, FLinearColor(0.18f, 0.14f, 0.12f));
	TintMesh(SteeringControlMesh, FLinearColor(0.08f, 0.08f, 0.09f));

	if (DriverState > 0)
	{
		FLinearColor ShirtCol(0.18f, 0.42f, 0.48f);
		FLinearColor CapCol(0.08f, 0.07f, 0.06f);
		const FLinearColor SkinCol(0.75f, 0.54f, 0.38f);
		if (DriverState == 2)
		{
			ShirtCol = FLinearColor(0.14f, 0.34f, 0.64f);
			CapCol   = FLinearColor(0.07f, 0.06f, 0.05f);
		}
		else if (VehicleKind == EHGVehicleKind::PoliceCruiser || bIsPoliceAI)
		{
			ShirtCol = FLinearColor(0.56f, 0.45f, 0.24f);
			CapCol   = FLinearColor(0.10f, 0.14f, 0.24f);
		}
		else if (VehicleKind == EHGVehicleKind::AutoRickshaw)
		{
			ShirtCol = FLinearColor(0.32f, 0.46f, 0.22f);
		}
		else if (VehicleKind == EHGVehicleKind::Bus)
		{
			ShirtCol = FLinearColor(0.86f, 0.86f, 0.90f);
		}
		TintMesh(DriverTorsoMesh, ShirtCol);
		TintMesh(DriverArmsMesh, ShirtCol);
		TintMesh(DriverHeadMesh, SkinCol);
		TintMesh(DriverCapMesh, CapCol);
	}

	if (HeadlightSpot)
	{
		HeadlightSpot->SetIntensity(LightState ? 11000.0f : 0.0f);
	}
	TintMesh(HeadlightBarMesh, LightState ? FLinearColor(1.0f, 0.96f, 0.72f) : FLinearColor(0.72f, 0.74f, 0.78f));
	TintMesh(TaillightBarMesh, LightState ? FLinearColor(1.0f, 0.12f, 0.10f) : FLinearColor(0.45f, 0.08f, 0.08f));
}

void AHGVehicleBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateDriverAndLightVisuals();

	// Alternate red/blue police roof strobes when siren is active
	if (bSirenActive)
	{
		SirenFlashTimer += DeltaTime * 7.0f;
		const bool bRedPhase = FMath::Sin(SirenFlashTimer) > 0.0f;
		PoliceBeaconRed->SetIntensity(bRedPhase ? 18000.0f : 0.0f);
		PoliceBeaconBlue->SetIntensity(bRedPhase ? 0.0f : 18000.0f);
	}

	// v1.1: Player camera upkeep (chase recentre + cockpit look). Only matters while the player drives.
	if (HasPlayerDriver())
	{
		UpdatePlayerCameraRig(DeltaTime);
	}

	const FRotator CurRot = GetActorRotation();
	const FVector Loc = GetActorLocation();

	// Anti-roll / anti-pitch stabilizer.
	// v1.1 FIX (cars spinning / jittering): the old code TELEPORTED the rotation back to +-12 deg every
	// frame once tilt passed 14 deg. A per-frame teleport fights the Chaos solver, so cars wobbled,
	// lost grip and spun in circles. Now: (1) above 18 deg we only damp roll/pitch angular velocity
	// (physics-friendly), (2) a hard snap happens only in a genuine near-flip (> 40 deg).
	const float AbsPitch = FMath::Abs(CurRot.Pitch);
	const float AbsRoll = FMath::Abs(CurRot.Roll);
	if (AbsPitch > 18.0f || AbsRoll > 18.0f)
	{
		if (USkeletalMeshComponent* Skel = GetMesh())
		{
			if (Skel->IsSimulatingPhysics())
			{
				const FVector WorldAng = Skel->GetPhysicsAngularVelocityInDegrees();
				const FVector LocalAng = GetActorTransform().InverseTransformVectorNoScale(WorldAng);
				// keep yaw rate (steering), damp roll (X) and pitch (Y) spin
				const FVector SafeWorldAng = GetActorTransform().TransformVectorNoScale(FVector(LocalAng.X * 0.35f, LocalAng.Y * 0.35f, LocalAng.Z));
				Skel->SetPhysicsAngularVelocityInDegrees(SafeWorldAng);
			}
		}
		if (AbsPitch > 40.0f || AbsRoll > 40.0f)
		{
			const FRotator StabilizedRot(FMath::Clamp(CurRot.Pitch, -15.0f, 15.0f), CurRot.Yaw, FMath::Clamp(CurRot.Roll, -15.0f, 15.0f));
			SetActorRotation(StabilizedRot, ETeleportType::TeleportPhysics);
		}
	}

	// Auto-righting recovery onto the nearest road lane if flipped or knocked airborne.
	const float UpZ = GetActorUpVector().Z;
	const bool bOutOfBoundsZ = (Loc.Z > 140.0f || Loc.Z < -25.0f);

	if (UpZ < 0.85f || bOutOfBoundsZ)
	{
		FlipAccumSec += DeltaTime;
		const float TriggerTime = bOutOfBoundsZ ? 0.8f : 2.0f;
		if (FlipAccumSec >= TriggerTime)
		{
			RecoveryRetryTimer -= DeltaTime;
			if (RecoveryRetryTimer <= 0.0f)
			{
				FVector SafeLoc;
				float SafeYaw = CurRot.Yaw;
				if (FindSafeRecoverySpot(Loc, SafeLoc, SafeYaw))
				{
					ResetPhysicsUprightZeroVelocity(SafeLoc, SafeYaw);
					RecoveryRetryTimer = 0.0f;
				}
				else
				{
					// Every candidate spot is occupied (player standing there / other car). Wait and retry
					// instead of teleporting onto someone.
					RecoveryRetryTimer = 1.0f;
				}
			}
		}
	}
	else
	{
		FlipAccumSec = 0.0f;
		RecoveryRetryTimer = 0.0f;
	}
}

bool AHGVehicleBase::IsSpotClearForVehicle(const FVector& SpotLoc) const
{
	UWorld* World = GetWorld();
	if (!World) return false;

	// Rule 1: never within 7 m of the player pawn (on foot OR in another car).
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		if (PlayerPawn != this && FVector::DistSquared2D(PlayerPawn->GetActorLocation(), SpotLoc) < 700.0f * 700.0f)
		{
			return false;
		}
	}

	// Rule 2: no pawn or vehicle body inside a 3.2 m sphere at chassis height.
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjParams.AddObjectTypesToQuery(ECC_Vehicle);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGVehRecoveryOverlap), false, this);
	World->OverlapMultiByObjectType(Overlaps, SpotLoc + FVector(0.0f, 0.0f, 90.0f), FQuat::Identity, ObjParams,
		FCollisionShape::MakeSphere(320.0f), QP);
	for (const FOverlapResult& O : Overlaps)
	{
		if (O.GetActor() && O.GetActor() != this)
		{
			return false;
		}
	}
	return true;
}

bool AHGVehicleBase::FindSafeRecoverySpot(const FVector& FromLoc, FVector& OutLoc, float& OutYaw) const
{
	UWorld* World = GetWorld();
	const UHGCityDataSubsystem* City = World ? World->GetSubsystem<UHGCityDataSubsystem>() : nullptr;
	if (!World)
	{
		return false;
	}

	// Candidate list: nearest road node + its neighbours (each with left-lane offset), then the car's own
	// XY. The first candidate that passes IsSpotClearForVehicle() wins.
	TArray<TPair<FVector, float>> Candidates;
	if (City)
	{
		const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
		const TArray<FHGRoadEdge>& Edges = City->GetRoadEdges();
		const int32 NearestNode = City->FindNearestRoadNode(FromLoc);
		if (Nodes.IsValidIndex(NearestNode))
		{
			const FHGRoadNode& N = Nodes[NearestNode];
			for (int32 EIdx : N.OutgoingEdgeIndices)
			{
				if (!Edges.IsValidIndex(EIdx)) continue;
				const int32 NextN = Edges[EIdx].ToNodeIdx;
				if (!Nodes.IsValidIndex(NextN)) continue;
				const FVector SegDir = (Nodes[NextN].Location - N.Location).GetSafeNormal2D();
				// Indian LEFT-hand lane: UE is X-forward / Y-right, so "left" of SegDir is (Dir.Y, -Dir.X).
				const FVector LeftLane(SegDir.Y, -SegDir.X, 0.0f);
				const float Yaw = SegDir.Rotation().Yaw;
				Candidates.Emplace(N.Location + LeftLane * 160.0f + SegDir * 600.0f, Yaw);
				Candidates.Emplace(FMath::Lerp(N.Location, Nodes[NextN].Location, 0.5f) + LeftLane * 160.0f, Yaw);
				if (Candidates.Num() >= 8) break;
			}
		}
	}
	Candidates.Emplace(FVector(FromLoc.X, FromLoc.Y, 0.0f), GetActorRotation().Yaw);

	FCollisionQueryParams QP(SCENE_QUERY_STAT(HGVehRecoveryGround), false, this);
	for (const TPair<FVector, float>& C : Candidates)
	{
		FVector Spot = C.Key;
		FHitResult GroundHit;
		if (World->LineTraceSingleByChannel(GroundHit, FVector(Spot.X, Spot.Y, 600.0f), FVector(Spot.X, Spot.Y, -300.0f), ECC_WorldStatic, QP))
		{
			// Reject rooftops / building blocks: street level is ~Z 0 in the flat voxel city.
			if (GroundHit.ImpactPoint.Z > 15.0f) continue;
			Spot.Z = GroundHit.ImpactPoint.Z + 2.0f;
		}
		else
		{
			Spot.Z = 2.0f;
		}
		if (IsSpotClearForVehicle(Spot))
		{
			OutLoc = Spot;
			OutYaw = C.Value;
			return true;
		}
	}
	return false;
}

void AHGVehicleBase::UpdatePlayerCameraRig(float DeltaTime)
{
	TimeSinceLookInputSec += DeltaTime;
	AController* PC = GetController();
	if (!PC) return;

	if (bFirstPersonView)
	{
		// Cockpit: view = vehicle heading (yaw only, no chassis roll) + mouse look offset.
		// When the player stops looking around, the offset eases back to straight ahead.
		if (TimeSinceLookInputSec > 1.5f)
		{
			CockpitLookOffset = FMath::RInterpTo(CockpitLookOffset, FRotator::ZeroRotator, DeltaTime, 2.5f);
		}
		if (CockpitCamera)
		{
			const FRotator Heading(GetActorRotation().Pitch * 0.5f, GetActorRotation().Yaw, 0.0f);
			CockpitCamera->SetWorldRotation(Heading + CockpitLookOffset);
		}
		return;
	}

	// Chase cam: GTA-style auto recentre behind the car once the player stops moving the mouse and
	// the car is actually driving. Pitch eases to a pleasant -12 deg (looking slightly DOWN at the car).
	if (TimeSinceLookInputSec > 1.2f && GetSpeedKmh() > 8.0f)
	{
		const FRotator Cur = PC->GetControlRotation();
		const FRotator Desired(-12.0f, GetActorRotation().Yaw, 0.0f);
		PC->SetControlRotation(FMath::RInterpTo(Cur, Desired, DeltaTime, 2.2f));
	}
}

void AHGVehicleBase::SetFirstPersonView(bool bFirstPerson)
{
	bFirstPersonView = bFirstPerson;
	CockpitLookOffset = FRotator::ZeroRotator;
	if (ChaseCamera) ChaseCamera->SetActive(!bFirstPerson);
	if (CockpitCamera) CockpitCamera->SetActive(bFirstPerson);

	// Hide the seated driver's head/cap in FPP so the cockpit camera never looks through our own head.
	const bool bShowHead = !bFirstPerson;
	if (DriverHeadMesh) DriverHeadMesh->SetVisibility(bShowHead && DriverRoot && DriverRoot->IsVisible());
	if (DriverCapMesh) DriverCapMesh->SetVisibility(bShowHead && DriverRoot && DriverRoot->IsVisible());
}

void AHGVehicleBase::AddCockpitLook(float YawDelta, float PitchDelta)
{
	TimeSinceLookInputSec = 0.0f;
	CockpitLookOffset.Yaw = FMath::Clamp(CockpitLookOffset.Yaw + YawDelta, -120.0f, 120.0f);
	CockpitLookOffset.Pitch = FMath::Clamp(CockpitLookOffset.Pitch + PitchDelta, -35.0f, 25.0f);
}

void AHGVehicleBase::SnapChaseCameraBehind(AController* InController)
{
	TimeSinceLookInputSec = 10.0f;
	if (InController)
	{
		InController->SetControlRotation(FRotator(-12.0f, GetActorRotation().Yaw, 0.0f));
	}
}

void AHGVehicleBase::ResetPhysicsUprightZeroVelocity(const FVector& WorldLoc, float YawDeg)
{
	SetActorLocationAndRotation(WorldLoc, FRotator(0.0f, YawDeg, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetSimulatePhysics(true);
		Skel->WakeAllRigidBodies();
		Skel->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Skel->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}
	SetDriveInputs(0.0f, 0.0f, 1.0f, true);
	FlipAccumSec = 0.0f;
}

void AHGVehicleBase::ConfigureVehicleKind(EHGVehicleKind InKind)
{
	VehicleKind = InKind;

	FString AssetPath;
	float ChassisMass = 1200.0f;
	float MaxTorque = 550.0f;
	float MaxRPM = 6000.0f;
	float MaxSteer = 42.0f;
	float WheelRad = 34.0f;
	FVector WheelOffsetF(125.0f, 75.0f, 34.0f);
	FVector WheelOffsetR(-125.0f, 75.0f, 34.0f);
	FVector FallbackScale(2.8f, 1.6f, 1.2f);

	switch (VehicleKind)
	{
	case EHGVehicleKind::AutoRickshaw:
		AssetPath = TEXT("/Game/Vehicles/SK_AutoRickshaw/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw.SK_AutoRickshaw");
		ChassisMass = 1100.0f;
		MaxTorque = 480.0f;
		MaxRPM = 5600.0f;
		MaxSteer = 42.0f; // Tight galiyaan turning radius without rollover
		WheelRad = 26.0f;
		WheelOffsetF = FVector(105.0f, 18.0f, 26.0f);
		WheelOffsetR = FVector(-95.0f, 65.0f, 26.0f);
		FallbackScale = FVector(2.3f, 1.35f, 1.5f);
		SpringArm->TargetArmLength = 440.0f;
		break;

	case EHGVehicleKind::Bike:
		AssetPath = TEXT("/Game/Vehicles/SK_Bike/SK_Bike/SkeletalMeshes/SK_Bike.SK_Bike");
		ChassisMass = 750.0f;
		MaxTorque = 260.0f;
		MaxRPM = 8200.0f;
		MaxSteer = 36.0f;
		WheelRad = 30.0f;
		WheelOffsetF = FVector(88.0f, 18.0f, 30.0f);
		WheelOffsetR = FVector(-88.0f, 18.0f, 30.0f);
		FallbackScale = FVector(1.9f, 0.55f, 1.0f);
		SpringArm->TargetArmLength = 390.0f;
		break;

	case EHGVehicleKind::SUV:
		AssetPath = TEXT("/Game/Vehicles/SK_DamodarSUV/SK_DamodarSUV/SkeletalMeshes/SK_DamodarSUV.SK_DamodarSUV");
		ChassisMass = 2200.0f;
		MaxTorque = 840.0f;
		MaxRPM = 6400.0f;
		MaxSteer = 38.0f;
		WheelRad = 38.0f;
		WheelOffsetF = FVector(142.0f, 82.0f, 38.0f);
		WheelOffsetR = FVector(-142.0f, 82.0f, 38.0f);
		FallbackScale = FVector(3.8f, 1.85f, 1.55f);
		SpringArm->TargetArmLength = 540.0f;
		break;

	case EHGVehicleKind::PoliceCruiser:
		AssetPath = TEXT("/Game/Vehicles/SK_PoliceCruiser/SK_PoliceCruiser/SkeletalMeshes/SK_PoliceCruiser.SK_PoliceCruiser");
		ChassisMass = 2300.0f;
		MaxTorque = 960.0f; // Interceptor pursuit tuning
		MaxRPM = 6800.0f;
		MaxSteer = 38.0f;
		WheelRad = 38.0f;
		WheelOffsetF = FVector(142.0f, 82.0f, 38.0f);
		WheelOffsetR = FVector(-142.0f, 82.0f, 38.0f);
		FallbackScale = FVector(3.8f, 1.85f, 1.55f);
		SpringArm->TargetArmLength = 540.0f;
		break;

	case EHGVehicleKind::Bus:
		AssetPath = TEXT("/Game/Vehicles/SK_JheelBus/SK_JheelBus/SkeletalMeshes/SK_JheelBus.SK_JheelBus");
		ChassisMass = 7500.0f;
		MaxTorque = 1850.0f;
		MaxRPM = 3600.0f;
		MaxSteer = 32.0f;
		WheelRad = 52.0f;
		WheelOffsetF = FVector(285.0f, 108.0f, 52.0f);
		WheelOffsetR = FVector(-285.0f, 108.0f, 52.0f);
		FallbackScale = FVector(8.2f, 2.4f, 2.7f);
		SpringArm->TargetArmLength = 880.0f;
		break;
	}

	// v1.1: Chase-camera pivot height per body (roof height + margin) so the probe always starts in open
	// air above the vehicle. Bus is tall, bike is low. Flow: used by SpringArm every frame.
	{
		float PivotZ = 150.0f;
		float SocketZ = 40.0f;
		if (VehicleKind == EHGVehicleKind::Bike) { PivotZ = 130.0f; SocketZ = 35.0f; }
		else if (VehicleKind == EHGVehicleKind::AutoRickshaw) { PivotZ = 165.0f; SocketZ = 35.0f; }
		else if (VehicleKind == EHGVehicleKind::Bus) { PivotZ = 300.0f; SocketZ = 70.0f; }
		SpringArm->SetRelativeLocation(FVector(0.0f, 0.0f, PivotZ));
		SpringArm->SocketOffset = FVector(0.0f, 0.0f, SocketZ);
	}

	// Position interior seats, steering control, driver seat pose, and headlight/taillight bars per vehicle archetype
	auto SetupSeatAndLights = [this](const FVector& SeatLoc, const FVector& PassLoc, bool bHasPass, const FVector& SteerLoc,
		const FVector& DriverLoc, const FVector& HeadLoc, const FVector& TailLoc, float BarWidthScale)
	{
		if (DriverSeatMesh) DriverSeatMesh->SetRelativeLocation(SeatLoc);
		if (PassengerSeatMesh)
		{
			PassengerSeatMesh->SetVisibility(bHasPass);
			PassengerSeatMesh->SetRelativeLocation(PassLoc);
		}
		if (SteeringControlMesh) SteeringControlMesh->SetRelativeLocation(SteerLoc);
		if (DriverRoot) DriverRoot->SetRelativeLocation(DriverLoc);
		if (HeadlightBarMesh)
		{
			HeadlightBarMesh->SetRelativeLocation(HeadLoc);
			HeadlightBarMesh->SetRelativeScale3D(FVector(0.06f, BarWidthScale, 0.10f));
		}
		if (TaillightBarMesh)
		{
			TaillightBarMesh->SetRelativeLocation(TailLoc);
			TaillightBarMesh->SetRelativeScale3D(FVector(0.06f, BarWidthScale, 0.10f));
		}
		if (HeadlightSpot) HeadlightSpot->SetRelativeLocation(HeadLoc + FVector(12.0f, 0.0f, 8.0f));
	};

	switch (VehicleKind)
	{
	case EHGVehicleKind::AutoRickshaw:
		SetupSeatAndLights(FVector(36, 0, 56), FVector(-54, 0, 56), true, FVector(64, 0, 82), FVector(34, 0, 68), FVector(118, 0, 58), FVector(-118, 0, 58), 0.62f);
		break;
	case EHGVehicleKind::Bike:
		SetupSeatAndLights(FVector(-16, 0, 74), FVector(-52, 0, 74), false, FVector(38, 0, 96), FVector(-12, 0, 82), FVector(92, 0, 80), FVector(-94, 0, 76), 0.22f);
		break;
	case EHGVehicleKind::Bus:
		SetupSeatAndLights(FVector(310, 64, 102), FVector(80, 0, 102), true, FVector(342, 64, 128), FVector(310, 64, 114), FVector(388, 0, 92), FVector(-388, 0, 92), 1.35f);
		break;
	default: // SUV & PoliceCruiser (Indian right-hand drive +Y driver side)
		SetupSeatAndLights(FVector(16, 32, 62), FVector(-64, 0, 62), true, FVector(46, 32, 86), FVector(16, 32, 74), FVector(168, 0, 66), FVector(-168, 0, 66), 0.92f);
		break;
	}

	// v1.1: FPP cockpit camera = seated driver's eye (driver head block sits +56 above DriverRoot).
	// +12 forward so the camera is just in front of the (hidden in FPP) head block, never inside it.
	if (CockpitCamera && DriverRoot)
	{
		CockpitCamera->SetRelativeLocation(DriverRoot->GetRelativeLocation() + FVector(12.0f, 0.0f, 60.0f));
	}

	if (USkeletalMesh* LoadedSkel = LoadObject<USkeletalMesh>(nullptr, *AssetPath))
	{
		GetMesh()->SetSkeletalMesh(LoadedSkel);
		GetMesh()->SetSimulatePhysics(true);
		GetMesh()->SetCenterOfMass(FVector::ZeroVector); // Prevent double-stacking with Chaos CenterOfMassOverride
		GetMesh()->SetAngularDamping(5.2f);
		GetMesh()->SetLinearDamping(0.28f);
		FallbackBodyMesh->SetVisibility(false);
	}
	else
	{
		FallbackBodyMesh->SetWorldScale3D(FallbackScale);
		FallbackBodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, FallbackScale.Z * 50.0f + 20.0f));
		FallbackBodyMesh->SetVisibility(true);
	}

	// Configure Chaos Wheeled Vehicle Movement component with exact per-kind wheel radii & anti-roll tuning
	if (UChaosWheeledVehicleMovementComponent* MoveComp = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		MoveComp->SetRequiresControllerForInputs(false);
		MoveComp->bReverseAsBrake = true;
		MoveComp->SetSleeping(false);
		MoveComp->bEnableCenterOfMassOverride = true;
		MoveComp->CenterOfMassOverride = (VehicleKind == EHGVehicleKind::Bike) ? FVector(0.0f, 0.0f, -8.0f) : FVector(0.0f, 0.0f, 8.0f);
		MoveComp->InertiaTensorScale = (VehicleKind == EHGVehicleKind::Bike) ? FVector(7.5f, 9.5f, 1.0f) : FVector(3.8f, 4.5f, 1.0f);
		MoveComp->Mass = ChassisMass;
		MoveComp->EngineSetup.MaxTorque = MaxTorque;
		MoveComp->EngineSetup.MaxRPM = MaxRPM;
		MoveComp->EngineSetup.EngineIdleRPM = 900.0f;

		FRichCurve* TorqueData = MoveComp->EngineSetup.TorqueCurve.GetRichCurve();
		TorqueData->Reset();
		TorqueData->AddKey(0.0f, 0.55f);
		TorqueData->AddKey(MaxRPM * 0.45f, 1.0f);
		TorqueData->AddKey(MaxRPM * 0.80f, 0.85f);
		TorqueData->AddKey(MaxRPM, 0.45f);

		FRichCurve* SteerData = MoveComp->SteeringSetup.SteeringCurve.GetRichCurve();
		SteerData->Reset();
		SteerData->AddKey(0.0f, 1.0f);
		SteerData->AddKey(25.0f, 0.78f);
		SteerData->AddKey(70.0f, 0.42f);
		SteerData->AddKey(120.0f, 0.28f);

		// v1.1: Suspension raycasts ignore Pawns. Why: wheels were "driving up" onto the player / police
		// constable capsules, lifting the chassis so it toppled onto the character. Pawns are still hit
		// by the chassis body itself (normal collisions), only the wheel traces skip them.
		MoveComp->WheelTraceCollisionResponses.SetResponse(ECC_Pawn, ECR_Ignore);

		MoveComp->DifferentialSetup.DifferentialType = EVehicleDifferential::AllWheelDrive;
		MoveComp->TransmissionSetup.bUseAutomaticGears = true;

		TSubclassOf<UChaosVehicleWheel> FrontWheelCls = UHGWheel_AutoF::StaticClass();
		TSubclassOf<UChaosVehicleWheel> RearWheelCls = UHGWheel_AutoR::StaticClass();
		if (VehicleKind == EHGVehicleKind::Bike)
		{
			FrontWheelCls = UHGWheel_BikeF::StaticClass(); RearWheelCls = UHGWheel_BikeR::StaticClass();
		}
		else if (VehicleKind == EHGVehicleKind::SUV || VehicleKind == EHGVehicleKind::PoliceCruiser)
		{
			FrontWheelCls = UHGWheel_SUVF::StaticClass(); RearWheelCls = UHGWheel_SUVR::StaticClass();
		}
		else if (VehicleKind == EHGVehicleKind::Bus)
		{
			FrontWheelCls = UHGWheel_BusF::StaticClass(); RearWheelCls = UHGWheel_BusR::StaticClass();
		}

		// Configure 4 wheel slots mapped to standard glTF bones
		MoveComp->WheelSetups.SetNum(4);
		const FName BoneNames[4] = { TEXT("Wheel_FL"), TEXT("Wheel_FR"), TEXT("Wheel_RL"), TEXT("Wheel_RR") };

		for (int32 i = 0; i < 4; ++i)
		{
			FChaosWheelSetup& Setup = MoveComp->WheelSetups[i];
			Setup.WheelClass = (i < 2) ? FrontWheelCls : RearWheelCls;
			Setup.BoneName = BoneNames[i];
			Setup.AdditionalOffset = FVector::ZeroVector;
		}
		MoveComp->RecreatePhysicsState();
	}

	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetSimulatePhysics(true);
		Skel->WakeAllRigidBodies();
		Skel->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Skel->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}
}

FString AHGVehicleBase::GetVehicleDisplayName() const
{
	switch (VehicleKind)
	{
	case EHGVehicleKind::AutoRickshaw:  return TEXT("Bhaukal Auto-Rickshaw");
	case EHGVehicleKind::Bike:          return TEXT("Gali 150 Bike");
	case EHGVehicleKind::SUV:           return TEXT("Damodar Cruiser SUV");
	case EHGVehicleKind::PoliceCruiser: return TEXT("Hazaribagh Police Cruiser");
	case EHGVehicleKind::Bus:           return TEXT("Jheel Express Bus");
	default:                            return TEXT("Vehicle");
	}
}

float AHGVehicleBase::GetSpeedKmh() const
{
	if (const UChaosVehicleMovementComponent* MoveComp = GetVehicleMovementComponent())
	{
		return FMath::Abs(MoveComp->GetForwardSpeed()) * 0.036f; // cm/s -> km/h
	}
	return FMath::Abs(GetVelocity().Size()) * 0.036f;
}

bool AHGVehicleBase::TryEnterVehicle(AHGPlayerCharacter* Driver)
{
	if (!Driver || CurrentDriver.IsValid())
	{
		return false;
	}

	const bool bWasOccupiedByAI = (bIsTrafficAI || bIsPoliceAI) && !CurrentDriver.IsValid();
	bIsTrafficAI = false;

	CurrentDriver = Driver;
	CachedDriverVisState = -1;
	UpdateDriverAndLightVisuals();
	Driver->OnEnteredVehicle(this);

	if (AHGPlayerController* PC = Cast<AHGPlayerController>(Driver->GetController()))
	{
		PC->PossessVehicle(this);
	}

	// Report vehicle theft if commandeering a city/police vehicle in public
	if (bWasOccupiedByAI)
	{
		if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ReportCrime(TEXT("Vehicle Theft"), GetActorLocation(), Driver, bIsPoliceAI ? 2 : 1);
		}
	}

	return true;
}

void AHGVehicleBase::ExitVehicle()
{
	if (!CurrentDriver.IsValid())
	{
		return;
	}

	AHGPlayerCharacter* Driver = CurrentDriver.Get();
	CurrentDriver.Reset();
	SetDriveInputs(0.0f, 0.0f, 1.0f, true);
	CachedDriverVisState = -1;
	UpdateDriverAndLightVisuals();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
		{
			Radio->StopRadio();
		}
	}

	const float ExitSideDist = (VehicleKind == EHGVehicleKind::Bus) ? 235.0f : 185.0f;
	FVector ExitLoc = GetActorLocation() + GetActorRightVector() * ExitSideDist;
	FHitResult GroundHit;
	FCollisionQueryParams QP;
	QP.AddIgnoredActor(this);
	QP.AddIgnoredActor(Driver);
	if (GetWorld() && GetWorld()->LineTraceSingleByChannel(GroundHit, ExitLoc + FVector(0, 0, 300.0f), ExitLoc - FVector(0, 0, 400.0f), ECC_WorldStatic, QP))
	{
		ExitLoc.Z = GroundHit.ImpactPoint.Z + 96.0f;
	}
	else
	{
		ExitLoc.Z = GetActorLocation().Z + 96.0f;
	}
	Driver->OnExitedVehicle(ExitLoc);

	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetController()))
	{
		PC->PossessPlayerCharacter(Driver);
	}
}

void AHGVehicleBase::SetDriveInputs(float Throttle, float Steering, float Brake, bool bHandbrake)
{
	if (UChaosVehicleMovementComponent* MoveComp = GetVehicleMovementComponent())
	{
		MoveComp->SetRequiresControllerForInputs(false);
		if (FMath::Abs(Throttle) > 0.02f)
		{
			MoveComp->SetSleeping(false);
		}
		MoveComp->SetThrottleInput(FMath::Clamp(Throttle, -1.0f, 1.0f));
		MoveComp->SetSteeringInput(FMath::Clamp(Steering, -1.0f, 1.0f));
		MoveComp->SetBrakeInput(FMath::Clamp(Brake, 0.0f, 1.0f));
		MoveComp->SetHandbrakeInput(bHandbrake);
	}
}

void AHGVehicleBase::SoundHorn()
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (Now - LastHornTime < 0.75f)
	{
		return;
	}
	LastHornTime = Now;

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
		{
			const FString HornFile = (VehicleKind == EHGVehicleKind::AutoRickshaw || VehicleKind == EHGVehicleKind::Bike)
				? TEXT("Audio/SFX_Horn_Auto.wav")
				: TEXT("Audio/SFX_Horn_Car.wav");
			if (USoundWave* Wave = Radio->LoadSoundWaveFromWavFile(HornFile))
			{
				UGameplayStatics::PlaySoundAtLocation(this, Wave, GetActorLocation(), 0.75f);
			}
		}
	}
}

void AHGVehicleBase::SetSirenActive(bool bActive)
{
	bSirenActive = bActive && (VehicleKind == EHGVehicleKind::PoliceCruiser);
	if (!bSirenActive)
	{
		PoliceBeaconRed->SetIntensity(0.0f);
		PoliceBeaconBlue->SetIntensity(0.0f);
	}
}

void AHGVehicleBase::OnVehicleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (!HasPlayerDriver() || !OtherActor || OtherActor == this)
	{
		return;
	}

	const float ImpactMag = NormalImpulse.Size();
	const float Now = GetWorld()->GetTimeSeconds();
	if (ImpactMag > 45000.0f && (Now - LastCrashCrimeTime) > 3.5f)
	{
		LastCrashCrimeTime = Now;
		if (OtherActor->IsA(AHGVehicleBase::StaticClass()) || OtherActor->IsA(ACharacter::StaticClass()))
		{
			if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
			{
				Wanted->ReportCrime(TEXT("Reckless Crash"), GetActorLocation(), CurrentDriver.Get(), 1);
			}
		}
	}
}
