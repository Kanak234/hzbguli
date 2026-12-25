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
	// Base rear wheel aligned with UE 5.8 TP_VehicleAdvSportsWheelRear & Chaos defaults.
	// Why: old values (Friction 1.25, CorneringStiffness 520) caused severe understeer and slipping.
	AxleType = EAxleType::Rear;
	WheelRadius = 38.0f;
	WheelWidth = 26.0f;
	FrictionForceMultiplier = 3.4f;
	CorneringStiffness = 1100.0f;
	MaxSteerAngle = 0.0f;
	MaxBrakeTorque = 3800.0f;
	MaxHandBrakeTorque = 6000.0f;
	bAffectedByEngine = true;
	bAffectedBySteering = false;
	bAffectedByBrake = true;
	bAffectedByHandbrake = true;
	SuspensionMaxRaise = 10.0f;
	SuspensionMaxDrop = 10.0f;
	SuspensionDampingRatio = 0.65f;
	SpringRate = 280.0f;
	SpringPreload = 50.0f;
	SlipThreshold = 100.0f;
	SkidThreshold = 100.0f;
}

UHGVehicleSteerWheel::UHGVehicleSteerWheel()
{
	AxleType = EAxleType::Front;
	FrictionForceMultiplier = 3.0f;
	CorneringStiffness = 1050.0f;
	MaxSteerAngle = 40.0f;
	MaxBrakeTorque = 4500.0f;
	bAffectedBySteering = true;
	bAffectedByHandbrake = false;
}

UHGWheel_AutoR::UHGWheel_AutoR()
{
	WheelRadius = 28.0f; WheelWidth = 22.0f;
	FrictionForceMultiplier = 3.2f; CorneringStiffness = 1000.0f;
	MaxBrakeTorque = 3200.0f; MaxHandBrakeTorque = 4800.0f;
	SpringRate = 320.0f; SpringPreload = 50.0f; SuspensionMaxRaise = 8.0f; SuspensionMaxDrop = 8.0f;
	SuspensionDampingRatio = 0.70f;
}
UHGWheel_AutoF::UHGWheel_AutoF()
{
	AxleType = EAxleType::Front;
	FrictionForceMultiplier = 2.9f; CorneringStiffness = 980.0f;
	MaxSteerAngle = 40.0f; MaxBrakeTorque = 3800.0f;
	bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_BikeR::UHGWheel_BikeR()
{
	WheelRadius = 30.0f; WheelWidth = 24.0f;
	FrictionForceMultiplier = 3.1f; CorneringStiffness = 980.0f;
	MaxBrakeTorque = 2800.0f; MaxHandBrakeTorque = 4200.0f;
	SpringRate = 360.0f; SpringPreload = 55.0f; SuspensionMaxRaise = 6.0f; SuspensionMaxDrop = 6.0f;
	SuspensionDampingRatio = 0.72f;
}
UHGWheel_BikeF::UHGWheel_BikeF()
{
	AxleType = EAxleType::Front;
	FrictionForceMultiplier = 2.8f; CorneringStiffness = 950.0f;
	MaxSteerAngle = 36.0f; MaxBrakeTorque = 3200.0f;
	bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_SUVR::UHGWheel_SUVR()
{
	WheelRadius = 38.0f; WheelWidth = 28.0f;
	FrictionForceMultiplier = 3.6f; CorneringStiffness = 1150.0f;
	MaxBrakeTorque = 4800.0f; MaxHandBrakeTorque = 7000.0f;
	SpringRate = 480.0f; SpringPreload = 85.0f; SuspensionMaxRaise = 10.0f; SuspensionMaxDrop = 10.0f;
	SuspensionDampingRatio = 0.68f;
}
UHGWheel_SUVF::UHGWheel_SUVF()
{
	AxleType = EAxleType::Front;
	FrictionForceMultiplier = 3.1f; CorneringStiffness = 1100.0f;
	MaxSteerAngle = 38.0f; MaxBrakeTorque = 5500.0f;
	bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_BusR::UHGWheel_BusR()
{
	WheelRadius = 52.0f; WheelWidth = 36.0f;
	FrictionForceMultiplier = 3.8f; CorneringStiffness = 1200.0f;
	MaxBrakeTorque = 9500.0f; MaxHandBrakeTorque = 12000.0f;
	SpringRate = 1200.0f; SpringPreload = 190.0f; SuspensionMaxRaise = 12.0f; SuspensionMaxDrop = 12.0f;
	SuspensionDampingRatio = 0.72f;
}
UHGWheel_BusF::UHGWheel_BusF()
{
	AxleType = EAxleType::Front;
	FrictionForceMultiplier = 3.3f; CorneringStiffness = 1150.0f;
	MaxSteerAngle = 34.0f; MaxBrakeTorque = 11000.0f;
	bAffectedBySteering = true; bAffectedByHandbrake = false;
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
			TEXT("/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw.SK_AutoRickshaw"));
		if (DefaultVehSkel.Succeeded())
		{
			SkelMesh->SetSkeletalMesh(DefaultVehSkel.Object);
		}
		SkelMesh->SetSimulatePhysics(true);
		SkelMesh->SetCollisionProfileName(TEXT("Vehicle"));
		// Step 3: ensure players and chase cameras collide solidly with cars instead of passing through.
		SkelMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		SkelMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		SkelMesh->SetNotifyRigidBodyCollision(true);
		SkelMesh->OnComponentHit.AddDynamic(this, &AHGVehicleBase::OnVehicleHit);
		// v1.1: Characters must never "step up" onto a car body. Why: the CharacterMovement step-up let
		// the player/NPC capsule climb a bumper, and the car then appeared to fall onto the character.
		SkelMesh->CanCharacterStepUpOn = ECB_No;
	}

	// Seed default Chaos torque, steering, and wheel setups in constructor before initial physics registration
	if (UChaosWheeledVehicleMovementComponent* MoveComp = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		// Match UE 5.8 TP_VehicleAdvSportsCar baseline setup in constructor.
		MoveComp->SetRequiresControllerForInputs(false);
		MoveComp->bReverseAsBrake = true;
		MoveComp->bThrottleAsBrake = true;
		MoveComp->bLegacyWheelFrictionPosition = true;
		MoveComp->DragCoefficient = 0.31f;
		MoveComp->Mass = 1200.0f;
		MoveComp->EngineSetup.MaxTorque = 650.0f;
		MoveComp->EngineSetup.MaxRPM = 6500.0f;
		MoveComp->EngineSetup.EngineIdleRPM = 900.0f;
		MoveComp->EngineSetup.EngineBrakeEffect = 0.18f;
		MoveComp->EngineSetup.EngineRevUpMOI = 5.0f;
		MoveComp->EngineSetup.EngineRevDownRate = 600.0f;

		MoveComp->TransmissionSetup.bUseAutomaticGears = true;
		MoveComp->TransmissionSetup.bUseAutoReverse = true;
		MoveComp->TransmissionSetup.FinalRatio = 2.81f;
		MoveComp->TransmissionSetup.ChangeUpRPM = 5500.0f;
		MoveComp->TransmissionSetup.ChangeDownRPM = 2000.0f;
		MoveComp->TransmissionSetup.GearChangeTime = 0.2f;
		MoveComp->TransmissionSetup.TransmissionEfficiency = 0.9f;
		MoveComp->TransmissionSetup.ForwardGearRatios = { 4.25f, 2.52f, 1.66f, 1.22f, 1.0f };
		MoveComp->TransmissionSetup.ReverseGearRatios = { 4.04f };

		MoveComp->SteeringSetup.SteeringType = ESteeringType::Ackermann;
		MoveComp->SteeringSetup.AngleRatio = 0.7f;

		FRichCurve* TorqueData = MoveComp->EngineSetup.TorqueCurve.GetRichCurve();
		TorqueData->AddKey(0.0f, 0.70f);
		TorqueData->AddKey(2700.0f, 1.0f);
		TorqueData->AddKey(5000.0f, 0.88f);
		TorqueData->AddKey(6500.0f, 0.50f);

		FRichCurve* SteerData = MoveComp->SteeringSetup.SteeringCurve.GetRichCurve();
		SteerData->AddKey(0.0f, 1.0f);
		SteerData->AddKey(30.0f, 0.85f);
		SteerData->AddKey(75.0f, 0.52f);
		SteerData->AddKey(130.0f, 0.34f);

		MoveComp->WheelSetups.SetNum(4);
		const FName BoneNames[4] = { TEXT("Wheel_FL"), TEXT("Wheel_FR"), TEXT("Wheel_RL"), TEXT("Wheel_RR") };
		for (int32 i = 0; i < 4; ++i)
		{
			MoveComp->WheelSetups[i].WheelClass = (i < 2) ? UHGWheel_AutoF::StaticClass() : UHGWheel_AutoR::StaticClass();
			MoveComp->WheelSetups[i].BoneName = BoneNames[i];
			MoveComp->WheelSetups[i].AdditionalOffset = FVector::ZeroVector;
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
	// Only configures physics once: if spawned via SpawnConfiguredVehicle(), VehicleKind is already set.
	ConfigureVehicleKind(VehicleKind);
	BuildAutoOccupants();
	UpdateDriverAndLightVisuals();
}

// WHAT: One colour helper for every seated-person block.
// WHY:  The driver, his limbs and the passengers all use the same voxel character material.
// FLOW: BuildAutoOccupants() + UpdateDriverAndLightVisuals() -> here -> "BlockTint" parameter.
static void HGTintOccupantBlock(UStaticMeshComponent* Comp, const FLinearColor& Col)
{
	if (!Comp) return;
	if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_CharacterBlock.MV_CharacterBlock")))
	{
		if (UMaterialInstanceDynamic* Dyn = Comp->CreateAndSetMaterialInstanceDynamicFromMaterial(0, BaseMat))
		{
			Dyn->SetVectorParameterValue(TEXT("BlockTint"), Col);
		}
	}
}

// Box = centre + size in cm. No collision and no weld, so the occupants cannot disturb vehicle physics.
static UStaticMeshComponent* HGAddOccupantBox(USceneComponent* Parent, UStaticMesh* Cube, const FVector& Center, const FVector& SizeCm,
	const FLinearColor& Col, const FRotator& Rot = FRotator::ZeroRotator)
{
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Parent->GetOwner());
	Comp->SetupAttachment(Parent);
	Comp->BodyInstance.bAutoWeld = false;
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetCanEverAffectNavigation(false);
	Comp->SetCastShadow(false); // small parts sit under the canopy; saves shadow draw calls
	Comp->SetStaticMesh(Cube);
	Comp->SetRelativeLocationAndRotation(Center, Rot);
	Comp->SetRelativeScale3D(SizeCm / 100.0f);
	Comp->RegisterComponent();
	HGTintOccupantBlock(Comp, Col);
	return Comp;
}

// Limb = a box stretched between two joints (shoulder->hand, hip->knee, knee->foot).
static UStaticMeshComponent* HGAddOccupantLimb(USceneComponent* Parent, UStaticMesh* Cube, const FVector& From, const FVector& To,
	float Thick, const FLinearColor& Col)
{
	const FVector Dir = To - From;
	return HGAddOccupantBox(Parent, Cube, (From + To) * 0.5f, FVector(Dir.Size(), Thick, Thick), Col, Dir.Rotation());
}

USceneComponent* AHGVehicleBase::AddSeatedPerson(float SideY, const FLinearColor& Shirt, const FLinearColor& Pant)
{
	UStaticMesh* Cube = DriverTorsoMesh ? DriverTorsoMesh->GetStaticMesh() : nullptr;
	if (!Cube) return nullptr;
	const FLinearColor Skin(0.42f, 0.25f, 0.16f); // same skin tone as the playable heroes
	const FLinearColor Hair(0.04f, 0.03f, 0.03f);

	// Root = hips on the rear bench (seat top Z=69), facing forward.
	USceneComponent* Seat = NewObject<USceneComponent>(this);
	Seat->SetupAttachment(RootComponent);
	Seat->SetRelativeLocation(FVector(-64.0f, SideY, 69.0f));
	Seat->RegisterComponent();

	HGAddOccupantBox(Seat, Cube, FVector(0.0f, 0.0f, 24.0f), FVector(22.0f, 34.0f, 48.0f), Shirt);
	HGAddOccupantBox(Seat, Cube, FVector(0.0f, 0.0f, 61.0f), FVector(26.0f, 26.0f, 26.0f), Skin);
	HGAddOccupantBox(Seat, Cube, FVector(-2.0f, 0.0f, 76.0f), FVector(28.0f, 28.0f, 7.0f), Hair);
	for (const float Side : { -1.0f, 1.0f })
	{
		HGAddOccupantLimb(Seat, Cube, FVector(2.0f, Side * 21.0f, 43.0f), FVector(26.0f, Side * 14.0f, 17.0f), 8.0f, Shirt);
		HGAddOccupantLimb(Seat, Cube, FVector(4.0f, Side * 9.0f, 7.0f), FVector(44.0f, Side * 9.0f, 7.0f), 13.0f, Pant);
		HGAddOccupantLimb(Seat, Cube, FVector(40.0f, Side * 9.0f, 8.0f), FVector(40.0f, Side * 9.0f, -35.0f), 12.0f, Pant);
	}
	return Seat;
}

AHGPlayerCharacter* AHGVehicleBase::FindRidingPartner() const
{
	// FLOW: AHGPartnerAIController attaches the partner (hidden) to the leader's vehicle -> found here.
	if (!CurrentDriver.IsValid()) return nullptr;
	TArray<AActor*> Riders;
	GetAttachedActors(Riders);
	for (AActor* Rider : Riders)
	{
		AHGPlayerCharacter* Hero = Cast<AHGPlayerCharacter>(Rider);
		if (Hero && Hero != CurrentDriver.Get() && Hero->GetCurrentVehicle() == this) return Hero;
	}
	return nullptr;
}

void AHGVehicleBase::ShowPartnerInRearSeat(const AHGPlayerCharacter* Partner)
{
	const bool bRishi = Partner && Partner->GetHeroId() == EHGHeroId::Rishi;
	const bool bKishu = Partner && Partner->GetHeroId() == EHGHeroId::Kishu;
	UStaticMesh* Cube = DriverTorsoMesh ? DriverTorsoMesh->GetStaticMesh() : nullptr;

	if (bRishi && !PartnerRishiRoot)
	{
		PartnerRishiRoot = NewObject<USceneComponent>(this);
		PartnerRishiRoot->SetupAttachment(RootComponent);
		PartnerRishiRoot->SetRelativeLocation(FVector(-64.0f, -28.0f, 69.0f));
		PartnerRishiRoot->RegisterComponent();

		FHGLowPolySpec RSpec = FHGLowPolyRig::MakeHeroSpec(EHGHeroId::Rishi);
		RSpec.HeightScale = 0.86f;
		LowPolyPartnerRishiRig.Build(this, PartnerRishiRoot, FVector(0.0f, 0.0f, -64.0f), RSpec, false);
		if (LowPolyPartnerRishiRig.IsValid())
		{
			LowPolyPartnerRishiRig.ApplyStaticSeatedPose(false);
		}
		else if (Cube)
		{
			PartnerRishiRoot->DestroyComponent();
			PartnerRishiRoot = AddSeatedPerson(-28.0f, FLinearColor(0.03f, 0.14f, 0.62f), FLinearColor(0.05f, 0.07f, 0.13f));
			if (PartnerRishiRoot)
			{
				HGAddOccupantBox(PartnerRishiRoot, Cube, FVector(11.5f, 0.0f, 24.0f), FVector(2.0f, 6.0f, 46.0f), FLinearColor(0.88f, 0.92f, 0.98f));
			}
		}
	}
	if (bKishu && !PartnerKishuRoot)
	{
		PartnerKishuRoot = NewObject<USceneComponent>(this);
		PartnerKishuRoot->SetupAttachment(RootComponent);
		PartnerKishuRoot->SetRelativeLocation(FVector(-64.0f, -28.0f, 69.0f));
		PartnerKishuRoot->RegisterComponent();

		FHGLowPolySpec KSpec = FHGLowPolyRig::MakeHeroSpec(EHGHeroId::Kishu);
		KSpec.HeightScale = 0.84f;
		LowPolyPartnerKishuRig.Build(this, PartnerKishuRoot, FVector(0.0f, 0.0f, -64.0f), KSpec, false);
		if (LowPolyPartnerKishuRig.IsValid())
		{
			LowPolyPartnerKishuRig.ApplyStaticSeatedPose(false);
		}
		else if (Cube)
		{
			PartnerKishuRoot->DestroyComponent();
			PartnerKishuRoot = AddSeatedPerson(-28.0f, FLinearColor(0.02f, 0.34f, 0.38f), FLinearColor(0.11f, 0.14f, 0.09f));
			if (PartnerKishuRoot)
			{
				HGAddOccupantBox(PartnerKishuRoot, Cube, FVector(11.5f, 0.0f, 24.0f), FVector(2.0f, 6.0f, 46.0f), FLinearColor(0.08f, 0.85f, 0.90f));
				HGAddOccupantBox(PartnerKishuRoot, Cube, FVector(-15.0f, 0.0f, 56.0f), FVector(6.0f, 9.0f, 34.0f), FLinearColor(0.04f, 0.03f, 0.03f));
				HGAddOccupantLimb(PartnerKishuRoot, Cube, FVector(12.5f, -14.0f, 46.0f), FVector(12.5f, 14.0f, 6.0f), 4.0f, FLinearColor(0.14f, 0.07f, 0.03f));
			}
		}
	}
	if (PartnerRishiRoot) PartnerRishiRoot->SetVisibility(bRishi, true);
	if (PartnerKishuRoot) PartnerKishuRoot->SetVisibility(bKishu, true);
}

void AHGVehicleBase::BuildAutoOccupants()
{
	if (VehicleKind != EHGVehicleKind::AutoRickshaw || !DriverRoot || !DriverTorsoMesh || AutoPassengerRoots.Num() > 0)
	{
		return;
	}
	UStaticMesh* Cube = DriverTorsoMesh->GetStaticMesh();
	if (!Cube) return;

	// Build crisp low-poly AI auto-wala seated on driver seat (Z=72, handlebar grips X=65 Y=±33 Z=102, roof ribs Z=165).
	const FHGLowPolySpec DriverSpec = FHGLowPolyRig::MakeDriverSpec(GetUniqueID(), true);
	LowPolyDriverRig.Build(this, DriverRoot, FVector(0.0f, 0.0f, -64.0f), DriverSpec, false);
	if (LowPolyDriverRig.IsValid())
	{
		LowPolyDriverRig.ApplyStaticSeatedPose(true);
		CachedDriverHeroKind = 0;
		DriverTorsoMesh->SetVisibility(false);
		if (DriverHeadMesh) DriverHeadMesh->SetVisibility(false);
		if (DriverCapMesh) DriverCapMesh->SetVisibility(false);
		if (DriverArmsMesh) DriverArmsMesh->SetVisibility(false);
	}
	else
	{
		DriverTorsoMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 24.0f));
		DriverHeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 61.0f));
		DriverHeadMesh->SetRelativeScale3D(FVector(0.26f, 0.26f, 0.26f));
		DriverCapMesh->SetRelativeLocation(FVector(-1.0f, 0.0f, 77.0f));
		DriverCapMesh->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.07f));
		const FLinearColor DriverShirt(0.50f, 0.38f, 0.18f);
		const FLinearColor DriverPant(0.10f, 0.11f, 0.15f);
		for (const float Side : { -1.0f, 1.0f })
		{
			AutoDriverArmParts.Add(HGAddOccupantLimb(DriverRoot, Cube, FVector(4.0f, Side * 25.0f, 42.0f), FVector(47.0f, Side * 33.0f, 31.0f), 9.0f, DriverShirt));
			AutoDriverLegParts.Add(HGAddOccupantLimb(DriverRoot, Cube, FVector(4.0f, Side * 12.0f, 7.0f), FVector(42.0f, Side * 14.0f, 7.0f), 13.0f, DriverPant));
			AutoDriverLegParts.Add(HGAddOccupantLimb(DriverRoot, Cube, FVector(38.0f, Side * 14.0f, 8.0f), FVector(38.0f, Side * 14.0f, -38.0f), 12.0f, DriverPant));
		}
	}

	// Every auto carries one or two diverse low-poly sawari seated on rear bench (Z=69).
	FRandomStream Rand(static_cast<int32>(GetUniqueID()) * 7919 + 17);
	const int32 PassengerCount = Rand.RandRange(1, 2);
	const float FirstSide = Rand.RandRange(0, 1) == 0 ? -1.0f : 1.0f;
	for (int32 i = 0; i < PassengerCount; ++i)
	{
		const float SideY = (i == 0 ? FirstSide : -FirstSide) * 28.0f;
		USceneComponent* Seat = NewObject<USceneComponent>(this);
		Seat->SetupAttachment(RootComponent);
		Seat->SetRelativeLocation(FVector(-64.0f, SideY, 69.0f));
		Seat->RegisterComponent();

		FHGLowPolyRig PassRig;
		const FHGLowPolySpec PSpec = FHGLowPolyRig::MakeDriverSpec(GetUniqueID() * 31 + i * 17, false);
		PassRig.Build(this, Seat, FVector(0.0f, 0.0f, -64.0f), PSpec, false);
		if (PassRig.IsValid())
		{
			PassRig.ApplyStaticSeatedPose(false);
			LowPolyPassengerRigs.Add(PassRig);
			AutoPassengerRoots.Add(Seat);
		}
		else
		{
			Seat->DestroyComponent();
			const FLinearColor Shirts[] = {
				FLinearColor(0.62f, 0.16f, 0.12f), FLinearColor(0.80f, 0.76f, 0.66f), FLinearColor(0.12f, 0.30f, 0.52f),
				FLinearColor(0.74f, 0.42f, 0.08f), FLinearColor(0.36f, 0.12f, 0.36f), FLinearColor(0.10f, 0.40f, 0.34f) };
			const FLinearColor Pants[] = {
				FLinearColor(0.08f, 0.10f, 0.18f), FLinearColor(0.30f, 0.24f, 0.16f), FLinearColor(0.12f, 0.12f, 0.12f) };
			if (USceneComponent* VSeat = AddSeatedPerson(SideY, Shirts[Rand.RandRange(0, UE_ARRAY_COUNT(Shirts) - 1)], Pants[Rand.RandRange(0, UE_ARRAY_COUNT(Pants) - 1)]))
			{
				AutoPassengerRoots.Add(VSeat);
			}
		}
	}
}

bool AHGVehicleBase::IsSeatedDriverVisible() const
{
	if (!DriverRoot || !DriverRoot->IsVisible()) return false;
	if (LowPolyDriverRig.IsValid() && LowPolyDriverRig.TorsoMesh && LowPolyDriverRig.TorsoMesh->IsVisible()) return true;
	return DriverTorsoMesh && DriverTorsoMesh->IsVisible();
}

int32 AHGVehicleBase::GetVisiblePassengerCount() const
{
	int32 Count = 0;
	for (const USceneComponent* Seat : AutoPassengerRoots)
	{
		if (Seat && Seat->IsVisible()) ++Count;
	}
	return Count;
}

bool AHGVehicleBase::HasValidLowPolyDriverRig() const
{
	return LowPolyDriverRig.IsValid();
}

bool AHGVehicleBase::IsAnyLegacyDriverMeshVisible() const
{
	if (DriverTorsoMesh && DriverTorsoMesh->IsVisible()) return true;
	if (DriverHeadMesh && DriverHeadMesh->IsVisible()) return true;
	if (DriverCapMesh && DriverCapMesh->IsVisible()) return true;
	if (DriverArmsMesh && DriverArmsMesh->IsVisible()) return true;
	for (const UStaticMeshComponent* Arm : AutoDriverArmParts)
	{
		if (Arm && Arm->IsVisible()) return true;
	}
	for (const UStaticMeshComponent* Leg : AutoDriverLegParts)
	{
		if (Leg && Leg->IsVisible()) return true;
	}
	return false;
}

bool AHGVehicleBase::IsLowPolyDriverHeadVisible() const
{
	return LowPolyDriverRig.IsValid() && LowPolyDriverRig.HeadRoot && LowPolyDriverRig.HeadRoot->IsVisible();
}

bool AHGVehicleBase::IsDriverSeatMeshVisible() const
{
	return DriverSeatMesh && DriverSeatMesh->IsVisible();
}

AHGVehicleBase* AHGVehicleBase::SpawnConfiguredVehicle(UWorld* World, const FTransform& Transform, EHGVehicleKind InKind,
	ESpawnActorCollisionHandlingMethod Handling)
{
	if (!World) return nullptr;
	// Deferred spawn sets VehicleKind BEFORE BeginPlay(), avoiding double RecreatePhysicsState().
	// Calling ConfigureVehicleKind() right after FinishSpawning guarantees configuration even in
	// headless test worlds where BeginPlay may not fire automatically; the guard makes BeginPlay a no-op.
	AHGVehicleBase* Veh = World->SpawnActorDeferred<AHGVehicleBase>(
		AHGVehicleBase::StaticClass(), Transform, nullptr, nullptr, Handling);
	if (Veh)
	{
		Veh->VehicleKind = InKind;
		Veh->FinishSpawning(Transform);
		Veh->ConfigureVehicleKind(InKind);
		Veh->BuildAutoOccupants();
		Veh->UpdateDriverAndLightVisuals();
	}
	return Veh;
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
	// v2.0.1: only the auto shows its riding partner; the lookup runs only while the player is driving one.
	const AHGPlayerCharacter* Partner = (DriverState == 2 && VehicleKind == EHGVehicleKind::AutoRickshaw) ? FindRidingPartner() : nullptr;
	const int32 PartnerState = !Partner ? 0 : (Partner->GetHeroId() == EHGHeroId::Kishu ? 2 : 1);
	if (DriverState == CachedDriverVisState && LightState == CachedNightLightState && PartnerState == CachedPartnerState)
	{
		return;
	}
	CachedDriverVisState = DriverState;
	CachedNightLightState = LightState;
	CachedPartnerState = PartnerState;

	if (VehicleKind == EHGVehicleKind::AutoRickshaw)
	{
		if (AutoPassengerRoots.Num() == 0)
		{
			BuildAutoOccupants();
		}
		// v2.0 Real3D: Hero Auto-Rickshaw has real pleated seats, handlebar, headlights, taillights,
		// and neon trim baked into SK_AutoRickshaw_V2. Hide ALL legacy cube vehicle overlay blocks!
		if (DriverSeatMesh) DriverSeatMesh->SetVisibility(false);
		if (PassengerSeatMesh) PassengerSeatMesh->SetVisibility(false);
		if (SteeringControlMesh) SteeringControlMesh->SetVisibility(false);
		if (HeadlightBarMesh) HeadlightBarMesh->SetVisibility(false);
		if (TaillightBarMesh) TaillightBarMesh->SetVisibility(false);
		if (HeadlightSpot) HeadlightSpot->SetIntensity(LightState ? 14000.0f : 0.0f);

		// v2.0.1 FIX: people must NOT be hidden with the old vehicle cubes (that left every auto empty).
		// DriverState: 0 = parked/empty, 1 = AI auto-wala, 2 = player is driving.
		if (DriverRoot)
		{
			DriverRoot->SetVisibility(DriverState > 0, true);
			if (DriverArmsMesh) DriverArmsMesh->SetVisibility(false);

			// Swap low-poly driver appearance cleanly between AI auto-wala, Rishi, and Kishu!
			const int32 WantKind = (DriverState == 2)
				? ((CurrentDriver.IsValid() && CurrentDriver->GetHeroId() == EHGHeroId::Kishu) ? 2 : 1)
				: 0;
			if (DriverState > 0 && WantKind != CachedDriverHeroKind)
			{
				FHGLowPolySpec DSpec = (WantKind == 2) ? FHGLowPolyRig::MakeHeroSpec(EHGHeroId::Kishu)
					: ((WantKind == 1) ? FHGLowPolyRig::MakeHeroSpec(EHGHeroId::Rishi)
						: FHGLowPolyRig::MakeDriverSpec(GetUniqueID(), true));
				DSpec.HeightScale = (WantKind == 2) ? 0.86f : 0.90f;
				LowPolyDriverRig.Build(this, DriverRoot, FVector(0.0f, 0.0f, -64.0f), DSpec, false);
				if (LowPolyDriverRig.IsValid())
				{
					LowPolyDriverRig.ApplyStaticSeatedPose(true);
					CachedDriverHeroKind = WantKind;
				}
			}
			if (LowPolyDriverRig.IsValid())
			{
				if (DriverTorsoMesh) DriverTorsoMesh->SetVisibility(false);
				if (DriverHeadMesh) DriverHeadMesh->SetVisibility(false);
				if (DriverCapMesh) DriverCapMesh->SetVisibility(false);
				if (DriverArmsMesh) DriverArmsMesh->SetVisibility(false);
				for (UStaticMeshComponent* Arm : AutoDriverArmParts) if (Arm) Arm->SetVisibility(false);
				for (UStaticMeshComponent* Leg : AutoDriverLegParts) if (Leg) Leg->SetVisibility(false);
				LowPolyDriverRig.SetVisibility(DriverState > 0);
				if (LowPolyDriverRig.HeadRoot) LowPolyDriverRig.HeadRoot->SetVisibility(!(bFirstPersonView && DriverState == 2), true);
			}
			else if (bFirstPersonView && DriverState == 2)
			{
				if (DriverHeadMesh) DriverHeadMesh->SetVisibility(false);
				if (DriverCapMesh) DriverCapMesh->SetVisibility(false);
			}
		}
		// Sawari ride only with an AI auto-wala; if the player takes the auto, the rear seat is free.
		for (USceneComponent* Seat : AutoPassengerRoots)
		{
			if (Seat) Seat->SetVisibility(DriverState == 1, true);
		}
		// Kishu (or Rishi, after a hero switch) sits in the back while the other one drives.
		ShowPartnerInRearSeat(Partner);
		if (DriverState > 0 && !LowPolyDriverRig.IsValid())
		{
			// AI auto-wala wears khaki; the player wears the active hero's own jacket (Rishi blue, Kishu teal).
			FLinearColor AutoShirt(0.50f, 0.38f, 0.18f);
			if (DriverState == 2)
			{
				const bool bKishuDrives = CurrentDriver.IsValid() && CurrentDriver->GetHeroId() == EHGHeroId::Kishu;
				AutoShirt = bKishuDrives ? FLinearColor(0.02f, 0.34f, 0.38f) : FLinearColor(0.03f, 0.14f, 0.62f);
			}
			HGTintOccupantBlock(DriverTorsoMesh, AutoShirt);
			for (UStaticMeshComponent* Arm : AutoDriverArmParts) HGTintOccupantBlock(Arm, AutoShirt);
			HGTintOccupantBlock(DriverHeadMesh, FLinearColor(0.42f, 0.25f, 0.16f));
			HGTintOccupantBlock(DriverCapMesh, FLinearColor(0.08f, 0.07f, 0.06f));
		}
		return;
	}

	if (VehicleKind == EHGVehicleKind::Bike && DriverSeatMesh)
	{
		// Real3D bike already has its own moulded seat; never show the legacy cube seat.
		DriverSeatMesh->SetVisibility(false);
	}

	if (DriverRoot)
	{
		DriverRoot->SetVisibility(DriverState > 0, true);
		const int32 WantKind = (DriverState == 2)
			? ((CurrentDriver.IsValid() && CurrentDriver->GetHeroId() == EHGHeroId::Kishu) ? 2 : 1)
			: 0;
		if (DriverState > 0 && WantKind != CachedDriverHeroKind)
		{
			FHGLowPolySpec DSpec = (WantKind == 2) ? FHGLowPolyRig::MakeHeroSpec(EHGHeroId::Kishu)
				: ((WantKind == 1) ? FHGLowPolyRig::MakeHeroSpec(EHGHeroId::Rishi)
					: FHGLowPolyRig::MakeDriverSpec(GetUniqueID(), false));
			DSpec.HeightScale = (VehicleKind == EHGVehicleKind::Bike) ? 0.94f : 0.88f;
			LowPolyDriverRig.Build(this, DriverRoot, FVector(0.0f, 0.0f, -64.0f), DSpec, false);
			if (LowPolyDriverRig.IsValid())
			{
				LowPolyDriverRig.ApplyStaticSeatedPose(true);
				CachedDriverHeroKind = WantKind;
			}
		}
		if (LowPolyDriverRig.IsValid())
		{
			if (DriverTorsoMesh) DriverTorsoMesh->SetVisibility(false);
			if (DriverHeadMesh) DriverHeadMesh->SetVisibility(false);
			if (DriverCapMesh) DriverCapMesh->SetVisibility(false);
			if (DriverArmsMesh) DriverArmsMesh->SetVisibility(false);
			for (UStaticMeshComponent* Arm : AutoDriverArmParts) if (Arm) Arm->SetVisibility(false);
			for (UStaticMeshComponent* Leg : AutoDriverLegParts) if (Leg) Leg->SetVisibility(false);
			LowPolyDriverRig.SetVisibility(DriverState > 0);
			if (LowPolyDriverRig.HeadRoot) LowPolyDriverRig.HeadRoot->SetVisibility(!(bFirstPersonView && DriverState == 2), true);
		}
		else if (bFirstPersonView && DriverState == 2)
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

	// Skip Chaos anti-roll / damping / recovery when driven kinematically by traffic/police follower.
	if (bKinematicAIMode)
	{
		return;
	}

	// Match UE 5.8 TP_VehicleAdvPawn: 0.0 angular damping on ground so steering turns crisply,
	// 3.0 only when airborne to prevent wild flips.
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		if (UChaosWheeledVehicleMovementComponent* MoveComp = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
		{
			const bool bOnGround = MoveComp->IsMovingOnGround();
			Skel->SetAngularDamping(bOnGround ? 0.0f : 3.0f);
		}
	}

	// v1.2: Per-frame player longitudinal state machine (Forward / Brake / StopHold / Reverse) + smooth steering.
	if (bPlayerDriveActive || HasPlayerDriver())
	{
		UpdatePlayerDriveControls(DeltaTime);
	}

	// v1.1: Player camera upkeep (chase recentre + cockpit look). Only matters while the player drives.
	if (HasPlayerDriver())
	{
		UpdatePlayerCameraRig(DeltaTime);
	}

	const FRotator CurRot = GetActorRotation();
	const FVector Loc = GetActorLocation();

	// Hard speed cap for AutoRickshaw near 62 km/h so circles/downhills never hit ~114 km/h
	if (VehicleKind == EHGVehicleKind::AutoRickshaw && !bKinematicAIMode)
	{
		if (USkeletalMeshComponent* Skel = GetMesh(); Skel && Skel->IsSimulatingPhysics())
		{
			const FVector Vel = Skel->GetPhysicsLinearVelocity();
			const float MaxCmPerSec = 62.0f / 0.036f; // ~1722 cm/s
			const float HorizSq = Vel.X * Vel.X + Vel.Y * Vel.Y;
			if (HorizSq > MaxCmPerSec * MaxCmPerSec)
			{
				const float Scale = MaxCmPerSec / FMath::Sqrt(HorizSq);
				Skel->SetPhysicsLinearVelocity(FVector(Vel.X * Scale, Vel.Y * Scale, Vel.Z));
			}
		}
	}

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

	// Hide the seated driver's head in FPP so the cockpit camera never looks through our own head,
	// and never re-show legacy voxel driver blocks when LowPolyDriverRig is active.
	const bool bDriverVis = DriverRoot && DriverRoot->IsVisible();
	const bool bShowHead = !bFirstPerson && bDriverVis;
	if (LowPolyDriverRig.IsValid())
	{
		if (DriverTorsoMesh) DriverTorsoMesh->SetVisibility(false);
		if (DriverHeadMesh) DriverHeadMesh->SetVisibility(false);
		if (DriverCapMesh) DriverCapMesh->SetVisibility(false);
		if (DriverArmsMesh) DriverArmsMesh->SetVisibility(false);
		for (UStaticMeshComponent* Arm : AutoDriverArmParts) if (Arm) Arm->SetVisibility(false);
		for (UStaticMeshComponent* Leg : AutoDriverLegParts) if (Leg) Leg->SetVisibility(false);
		if (LowPolyDriverRig.HeadRoot) LowPolyDriverRig.HeadRoot->SetVisibility(bShowHead, true);
	}
	else
	{
		if (DriverHeadMesh) DriverHeadMesh->SetVisibility(bShowHead);
		if (DriverCapMesh) DriverCapMesh->SetVisibility(bShowHead);
	}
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
	const bool bWasKinematic = bKinematicAIMode;
	if (!bWasKinematic)
	{
		SetActorLocationAndRotation(WorldLoc, FRotator(0.0f, YawDeg, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		if (USkeletalMeshComponent* Skel = GetMesh())
		{
			Skel->SetSimulatePhysics(true);
			Skel->WakeAllRigidBodies();
			Skel->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Skel->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}
	}
	else
	{
		SetActorLocationAndRotation(WorldLoc, FRotator(0.0f, YawDeg, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	// v1.2 FIX: With bReverseAsBrake=true, parked cars must hold Brake=0 + Handbrake=true.
	// The old Brake=1.0 engaged reverse gear and fought the handbrake.
	DriveState = EHGVehicleDriveState::StoppedHold;
	ReverseHoldTimer = 0.0f;
	DesiredDriveAxis = 0.0f;
	DesiredSteerAxis = 0.0f;
	SmoothedSteer = 0.0f;
	bDesiredHandbrake = true;
	SetDriveInputs(0.0f, 0.0f, 0.0f, true);
	FlipAccumSec = 0.0f;
}

void AHGVehicleBase::ConfigureVehicleKind(EHGVehicleKind InKind)
{
	// v1.2 FIX: Avoid rebuilding Chaos physics twice per spawn when already configured for this kind.
	if (bHasConfiguredPhysics && ConfiguredPhysicsKind == InKind)
	{
		return;
	}
	bHasConfiguredPhysics = true;
	ConfiguredPhysicsKind = InKind;
	ConfigureCallCount++;
	VehicleKind = InKind;

	// Wheel bone positions live in the imported glTF SkeletalMeshes (Wheel_FL/FR/RL/RR).
	// These values are actively applied to WheelSetups, wheel classes, and transmission below.
	FString AssetPath;
	float ChassisMass = 1200.0f;
	float MaxTorque = 650.0f;
	float MaxRPM = 6500.0f;
	float FinalRatio = 2.81f;
	float DragCoeff = 0.31f;
	float MaxSteerDeg = 40.0f;
	float FrontWheelRad = 38.0f;
	float RearWheelRad = 38.0f;
	FVector CoMOverride(0.0f, 0.0f, 20.0f);
	FVector InertiaScale(1.8f, 1.8f, 1.0f);
	FVector FallbackScale(2.8f, 1.6f, 1.2f);
	TSubclassOf<UChaosVehicleWheel> FrontWheelCls = UHGWheel_AutoF::StaticClass();
	TSubclassOf<UChaosVehicleWheel> RearWheelCls = UHGWheel_AutoR::StaticClass();

	switch (VehicleKind)
	{
	case EHGVehicleKind::AutoRickshaw:
		AssetPath = TEXT("/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw.SK_AutoRickshaw");
		ChassisMass = 950.0f;
		MaxTorque = 360.0f;
		MaxRPM = 4800.0f;
		FinalRatio = 4.20f;
		DragCoeff = 0.65f;
		MaxSteerDeg = 40.0f; // Tight galiyaan turning radius
		FrontWheelRad = 28.0f;
		RearWheelRad = 28.0f;
		// Forward-biased low CoM keeps front wheels firmly planted even under launch torque!
		CoMOverride = FVector(18.0f, 0.0f, 15.0f);
		InertiaScale = FVector(2.2f, 2.4f, 1.1f);
		FallbackScale = FVector(2.3f, 1.35f, 1.5f);
		FrontWheelCls = UHGWheel_AutoF::StaticClass();
		RearWheelCls = UHGWheel_AutoR::StaticClass();
		SpringArm->TargetArmLength = 440.0f;
		break;

	case EHGVehicleKind::Bike:
		AssetPath = TEXT("/Game/Vehicles/SK_Bike/SK_Bike/SkeletalMeshes/SK_Bike.SK_Bike");
		ChassisMass = 650.0f;
		MaxTorque = 420.0f;
		MaxRPM = 8200.0f;
		FinalRatio = 3.10f;
		DragCoeff = 0.28f;
		MaxSteerDeg = 36.0f;
		FrontWheelRad = 30.0f;
		RearWheelRad = 30.0f;
		CoMOverride = FVector(0.0f, 0.0f, 12.0f);
		InertiaScale = FVector(2.2f, 2.2f, 1.0f);
		FallbackScale = FVector(1.9f, 0.55f, 1.0f);
		FrontWheelCls = UHGWheel_BikeF::StaticClass();
		RearWheelCls = UHGWheel_BikeR::StaticClass();
		SpringArm->TargetArmLength = 390.0f;
		break;

	case EHGVehicleKind::SUV:
		AssetPath = TEXT("/Game/Vehicles/SK_DamodarSUV/SK_DamodarSUV/SkeletalMeshes/SK_DamodarSUV.SK_DamodarSUV");
		ChassisMass = 1850.0f;
		MaxTorque = 920.0f;
		MaxRPM = 6600.0f;
		FinalRatio = 2.81f;
		DragCoeff = 0.34f;
		MaxSteerDeg = 38.0f;
		FrontWheelRad = 38.0f;
		RearWheelRad = 38.0f;
		CoMOverride = FVector(0.0f, 0.0f, 24.0f);
		InertiaScale = FVector(1.8f, 1.8f, 1.0f);
		FallbackScale = FVector(3.8f, 1.85f, 1.55f);
		FrontWheelCls = UHGWheel_SUVF::StaticClass();
		RearWheelCls = UHGWheel_SUVR::StaticClass();
		SpringArm->TargetArmLength = 540.0f;
		break;

	case EHGVehicleKind::PoliceCruiser:
		AssetPath = TEXT("/Game/Vehicles/SK_PoliceCruiser/SK_PoliceCruiser/SkeletalMeshes/SK_PoliceCruiser.SK_PoliceCruiser");
		ChassisMass = 1850.0f;
		MaxTorque = 1050.0f; // Interceptor pursuit tuning
		MaxRPM = 7000.0f;
		FinalRatio = 2.81f;
		DragCoeff = 0.31f;
		MaxSteerDeg = 38.0f;
		FrontWheelRad = 38.0f;
		RearWheelRad = 38.0f;
		CoMOverride = FVector(0.0f, 0.0f, 24.0f);
		InertiaScale = FVector(1.8f, 1.8f, 1.0f);
		FallbackScale = FVector(3.8f, 1.85f, 1.55f);
		FrontWheelCls = UHGWheel_SUVF::StaticClass();
		RearWheelCls = UHGWheel_SUVR::StaticClass();
		SpringArm->TargetArmLength = 540.0f;
		break;

	case EHGVehicleKind::Bus:
		AssetPath = TEXT("/Game/Vehicles/SK_JheelBus/SK_JheelBus/SkeletalMeshes/SK_JheelBus.SK_JheelBus");
		ChassisMass = 6500.0f;
		MaxTorque = 2400.0f;
		MaxRPM = 4000.0f;
		FinalRatio = 3.40f;
		DragCoeff = 0.45f;
		MaxSteerDeg = 34.0f;
		FrontWheelRad = 52.0f;
		RearWheelRad = 52.0f;
		CoMOverride = FVector(0.0f, 0.0f, 35.0f);
		InertiaScale = FVector(1.9f, 1.9f, 1.0f);
		FallbackScale = FVector(8.2f, 2.4f, 2.7f);
		FrontWheelCls = UHGWheel_BusF::StaticClass();
		RearWheelCls = UHGWheel_BusR::StaticClass();
		SpringArm->TargetArmLength = 880.0f;
		break;
	}

	// v1.1: Chase-camera pivot height per body (roof height + margin) so the probe always starts in open
	// air above the vehicle. Bus is tall, bike is low. Flow: used by SpringArm every frame.
	{
		// v1.2.1 FIX: pivot sits ABOVE the roof. With a wall behind the car the arm shrinks to this point;
		// it used to be inside the cabin, so the roof filled the whole screen.
		float PivotZ = 235.0f;
		float SocketZ = 30.0f;
		if (VehicleKind == EHGVehicleKind::Bike) { PivotZ = 200.0f; }
		else if (VehicleKind == EHGVehicleKind::AutoRickshaw) { PivotZ = 250.0f; }
		else if (VehicleKind == EHGVehicleKind::PoliceCruiser) { PivotZ = 260.0f; }
		else if (VehicleKind == EHGVehicleKind::Bus) { PivotZ = 380.0f; SocketZ = 60.0f; }
		// After a teleport the lagging camera must not fly across the city (streaming follows the camera)
		SpringArm->CameraLagMaxDistance = 250.0f;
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
		SetupSeatAndLights(FVector(36, 0, 56), FVector(-54, 0, 56), true, FVector(64, 0, 82), FVector(18, 0, 72), FVector(118, 0, 58), FVector(-118, 0, 58), 0.62f);
		break;
	case EHGVehicleKind::Bike:
		SetupSeatAndLights(FVector(-16, 0, 74), FVector(-52, 0, 74), false, FVector(38, 0, 96), FVector(-12, 0, 82), FVector(92, 0, 80), FVector(-94, 0, 76), 0.22f);
		if (DriverSeatMesh) DriverSeatMesh->SetVisibility(false);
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
		// v2.0.1: the auto driver moved back onto the real seat; keep the FPP view exactly where it was in v2.0.
		if (VehicleKind == EHGVehicleKind::AutoRickshaw) CockpitCamera->SetRelativeLocation(FVector(46.0f, 0.0f, 128.0f));
	}

	if (USkeletalMesh* LoadedSkel = LoadObject<USkeletalMesh>(nullptr, *AssetPath))
	{
		GetMesh()->SetSkeletalMesh(LoadedSkel);
		// Uses permanently saved SK_AutoRickshaw_PhysicsAsset (built via -run=HGAssetFix, Root box MinZ=42cm).
		GetMesh()->SetSimulatePhysics(true);
		GetMesh()->SetCenterOfMass(FVector::ZeroVector); // Prevent double-stacking with Chaos CenterOfMassOverride
		// Match UE 5.8 TP_VehicleAdvPawn: 0.0 angular damping on ground (3.0 airborne in Tick).
		GetMesh()->SetAngularDamping(0.0f);
		GetMesh()->SetLinearDamping(0.05f);
		FallbackBodyMesh->SetVisibility(false);
	}
	else
	{
		FallbackBodyMesh->SetWorldScale3D(FallbackScale);
		FallbackBodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, FallbackScale.Z * 50.0f + 20.0f));
		FallbackBodyMesh->SetVisibility(true);
	}

	// Configure Chaos Wheeled Vehicle Movement component aligned with UE 5.8 TP_VehicleAdvSportsCar.
	if (UChaosWheeledVehicleMovementComponent* MoveComp = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		MoveComp->SetRequiresControllerForInputs(false);
		MoveComp->bReverseAsBrake = true;
		MoveComp->bThrottleAsBrake = true;
		MoveComp->bLegacyWheelFrictionPosition = true;
		MoveComp->DragCoefficient = DragCoeff;
		MoveComp->SetSleeping(false);
		MoveComp->bEnableCenterOfMassOverride = true;
		MoveComp->CenterOfMassOverride = CoMOverride;
		MoveComp->InertiaTensorScale = InertiaScale;
		MoveComp->Mass = ChassisMass;

		MoveComp->EngineSetup.MaxTorque = MaxTorque;
		MoveComp->EngineSetup.MaxRPM = MaxRPM;
		MoveComp->EngineSetup.EngineIdleRPM = 900.0f;
		MoveComp->EngineSetup.EngineBrakeEffect = 0.18f;
		MoveComp->EngineSetup.EngineRevUpMOI = 5.0f;
		MoveComp->EngineSetup.EngineRevDownRate = 600.0f;

		FRichCurve* TorqueData = MoveComp->EngineSetup.TorqueCurve.GetRichCurve();
		TorqueData->Reset();
		TorqueData->AddKey(0.0f, 0.70f);
		TorqueData->AddKey(MaxRPM * 0.42f, 1.0f);
		TorqueData->AddKey(MaxRPM * 0.80f, 0.88f);
		TorqueData->AddKey(MaxRPM, 0.50f);

		MoveComp->SteeringSetup.SteeringType = ESteeringType::Ackermann;
		MoveComp->SteeringSetup.AngleRatio = 0.7f;

		FRichCurve* SteerData = MoveComp->SteeringSetup.SteeringCurve.GetRichCurve();
		SteerData->Reset();
		SteerData->AddKey(0.0f, 1.0f);
		SteerData->AddKey(30.0f, 0.85f);
		SteerData->AddKey(75.0f, 0.52f);
		SteerData->AddKey(130.0f, 0.34f);

		// Suspension raycasts ignore Pawns so wheels never climb character capsules.
		MoveComp->WheelTraceCollisionResponses.SetResponse(ECC_Pawn, ECR_Ignore);

		MoveComp->DifferentialSetup.DifferentialType = EVehicleDifferential::AllWheelDrive;
		MoveComp->DifferentialSetup.FrontRearSplit = 0.5f;

		MoveComp->TransmissionSetup.bUseAutomaticGears = true;
		MoveComp->TransmissionSetup.bUseAutoReverse = true;
		MoveComp->TransmissionSetup.FinalRatio = FinalRatio;
		MoveComp->TransmissionSetup.ChangeUpRPM = MaxRPM * 0.82f;
		MoveComp->TransmissionSetup.ChangeDownRPM = MaxRPM * 0.32f;
		MoveComp->TransmissionSetup.GearChangeTime = 0.2f;
		MoveComp->TransmissionSetup.TransmissionEfficiency = 0.9f;
		MoveComp->TransmissionSetup.ForwardGearRatios = { 4.25f, 2.52f, 1.66f, 1.22f, 1.0f };
		MoveComp->TransmissionSetup.ReverseGearRatios = { 4.04f };

		// Apply MaxSteerDeg & wheel radii directly to wheel class CDOs so they are always active.
		if (UChaosVehicleWheel* FrontCDO = FrontWheelCls ? FrontWheelCls->GetDefaultObject<UChaosVehicleWheel>() : nullptr)
		{
			FrontCDO->MaxSteerAngle = MaxSteerDeg;
			FrontCDO->WheelRadius = FrontWheelRad;
		}
		if (UChaosVehicleWheel* RearCDO = RearWheelCls ? RearWheelCls->GetDefaultObject<UChaosVehicleWheel>() : nullptr)
		{
			RearCDO->WheelRadius = RearWheelRad;
		}

		// Configure 4 wheel slots mapped to standard glTF bones (Wheel_FL/FR/RL/RR).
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

float AHGVehicleBase::GetSignedForwardSpeedKmh() const
{
	if (bKinematicAIMode)
	{
		return KinematicSpeedKmh;
	}
	if (const UChaosVehicleMovementComponent* MoveComp = GetVehicleMovementComponent())
	{
		return MoveComp->GetForwardSpeed() * 0.036f; // cm/s -> km/h (negative = reversing)
	}
	return FVector::DotProduct(GetVelocity(), GetActorForwardVector()) * 0.036f;
}

float AHGVehicleBase::GetSpeedKmh() const
{
	return FMath::Abs(GetSignedForwardSpeedKmh());
}

bool AHGVehicleBase::TryEnterVehicle(AHGPlayerCharacter* Driver)
{
	if (!Driver || CurrentDriver.IsValid())
	{
		return false;
	}

	const bool bWasPolice = bIsPoliceAI;
	const bool bWasOccupiedByAI = (bIsTrafficAI || bWasPolice || bIsFixedRouteBus || bIsPassengerAuto) && !CurrentDriver.IsValid();

	// v1.2 FIX: A hijacked vehicle permanently leaves ALL AI controllers (traffic, police, bus, auto)
	// and switches cleanly back into full Chaos physics for player driving.
	SetKinematicAIMode(false);
	bIsTrafficAI = false;
	bIsPoliceAI = false;
	bIsFixedRouteBus = false;
	bIsPassengerAuto = false;
	SetSirenActive(false);

	// Reset drive state cleanly so player starts stopped with handbrake released.
	DriveState = EHGVehicleDriveState::StoppedHold;
	ReverseHoldTimer = 0.0f;
	DesiredDriveAxis = 0.0f;
	DesiredSteerAxis = 0.0f;
	SmoothedSteer = 0.0f;
	bDesiredHandbrake = false;
	bPlayerDriveActive = true;
	SetDriveInputs(0.0f, 0.0f, 0.0f, false);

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
			Wanted->ReportCrime(TEXT("Vehicle Theft"), GetActorLocation(), Driver, bWasPolice ? 2 : 1);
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
	bPlayerDriveActive = false;
	DriveState = EHGVehicleDriveState::StoppedHold;
	ReverseHoldTimer = 0.0f;
	DesiredDriveAxis = 0.0f;
	DesiredSteerAxis = 0.0f;
	SmoothedSteer = 0.0f;
	bDesiredHandbrake = true;
	// v1.2 FIX: Parked = zero throttle, zero brake, handbrake ON (never Brake=1 with bReverseAsBrake=true).
	SetDriveInputs(0.0f, 0.0f, 0.0f, true);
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

void AHGVehicleBase::SwapDriverSilent(AHGPlayerCharacter* OldDriver, AHGPlayerCharacter* NewDriver)
{
	if (!OldDriver || !NewDriver) return;
	// Keep vehicle running smoothly with zero handbrake bump while Rishi <-> Kishu swap seats!
	OldDriver->AttachToVehicleAsPassenger(this);
	CurrentDriver = NewDriver;
	NewDriver->AttachToVehicleAsPassenger(this);
	CachedDriverVisState = -1;
	UpdateDriverAndLightVisuals();
}

void AHGVehicleBase::SetPlayerControls(float ForwardBrakeAxis, float SteerAxis, bool bHandbrake)
{
	bPlayerDriveActive = true;
	DesiredDriveAxis = FMath::Clamp(ForwardBrakeAxis, -1.0f, 1.0f);
	DesiredSteerAxis = FMath::Clamp(SteerAxis, -1.0f, 1.0f);
	bDesiredHandbrake = bHandbrake;
}

void AHGVehicleBase::UpdatePlayerDriveControls(float DeltaTime)
{
	UChaosVehicleMovementComponent* MoveComp = GetVehicleMovementComponent();
	if (!MoveComp) return;

	// Smooth steering interpolation (snappy turn-in, slightly faster self-centering).
	const float SteerRate = (FMath::Abs(DesiredSteerAxis) > FMath::Abs(SmoothedSteer)) ? 6.5f : 9.0f;
	SmoothedSteer = FMath::FInterpConstantTo(SmoothedSteer, DesiredSteerAxis, DeltaTime, SteerRate);

	const float SignedSpeedKmh = GetSignedForwardSpeedKmh();
	constexpr float StopSpeedKmh = 3.0f;
	constexpr float StopHoldDwellSec = 0.20f;

	float ThrottleOut = 0.0f;
	float BrakeOut = 0.0f;

	if (bDesiredHandbrake)
	{
		// Space handbrake overrides throttle cleanly.
		DriveState = EHGVehicleDriveState::StoppedHold;
		ReverseHoldTimer = 0.0f;
		ThrottleOut = 0.0f;
		BrakeOut = (FMath::Abs(SignedSpeedKmh) > StopSpeedKmh) ? 0.6f : 0.0f;
	}
	else if (DesiredDriveAxis > 0.05f)
	{
		// W pressed: brake if rolling backward, otherwise drive forward in gear >= 1.
		ReverseHoldTimer = 0.0f;
		if (SignedSpeedKmh < -StopSpeedKmh)
		{
			DriveState = EHGVehicleDriveState::Braking;
			ThrottleOut = 0.0f;
			BrakeOut = 0.0f;
			if (MoveComp->GetTargetGear() < 1)
			{
				MoveComp->SetTargetGear(1, true);
			}
			// With bReverseAsBrake=true and bThrottleAsBrake=true, positive throttle brakes when rolling backward.
			ThrottleOut = DesiredDriveAxis;
		}
		else
		{
			DriveState = EHGVehicleDriveState::Forward;
			if (MoveComp->GetTargetGear() < 1)
			{
				MoveComp->SetTargetGear(1, true);
			}
			ThrottleOut = DesiredDriveAxis;
			if (VehicleKind == EHGVehicleKind::AutoRickshaw)
			{
				// Cap auto-rickshaw comfortably near ~60 km/h (fade throttle from 53 -> 60 km/h)
				ThrottleOut *= FMath::Clamp((60.0f - SignedSpeedKmh) / 7.0f, 0.0f, 1.0f);
			}
			BrakeOut = 0.0f;
		}
	}
	else if (DesiredDriveAxis < -0.05f)
	{
		const float SStrength = -DesiredDriveAxis;
		if (SignedSpeedKmh > StopSpeedKmh)
		{
			// Moving forward -> brake first! Never jump straight to reverse.
			DriveState = EHGVehicleDriveState::Braking;
			ReverseHoldTimer = 0.0f;
			ThrottleOut = 0.0f;
			BrakeOut = SStrength;
		}
		else if (DriveState != EHGVehicleDriveState::Reverse)
		{
			// Just came to a stop -> hold briefly before engaging reverse gear.
			DriveState = EHGVehicleDriveState::StoppedHold;
			ReverseHoldTimer += DeltaTime;
			ThrottleOut = 0.0f;
			BrakeOut = 0.0f;
			if (ReverseHoldTimer >= StopHoldDwellSec)
			{
				DriveState = EHGVehicleDriveState::Reverse;
				MoveComp->SetTargetGear(-1, true);
				BrakeOut = SStrength;
			}
		}
		else
		{
			// Actively reversing: in UE 5.8 bReverseAsBrake=true, positive BrakeInput drives reverse when TargetGear < 0.
			if (MoveComp->GetTargetGear() >= 0)
			{
				MoveComp->SetTargetGear(-1, true);
			}
			ThrottleOut = 0.0f;
			// v1.2.1: reverse tops out at ~25 km/h (it reached 48-89 km/h before); power fades out from 20.
			BrakeOut = SStrength * FMath::Clamp((25.0f - FMath::Abs(SignedSpeedKmh)) / 5.0f, 0.0f, 1.0f);
		}
	}
	else
	{
		// Coast / idle: reset hold dwell so next S press brakes/holds properly.
		ReverseHoldTimer = 0.0f;
		DriveState = (FMath::Abs(SignedSpeedKmh) <= StopSpeedKmh)
			? EHGVehicleDriveState::StoppedHold
			: ((SignedSpeedKmh > 0.0f) ? EHGVehicleDriveState::Forward : EHGVehicleDriveState::Reverse);
		ThrottleOut = 0.0f;
		BrakeOut = 0.0f;
	}

	MoveComp->SetRequiresControllerForInputs(false);
	if (ThrottleOut > 0.02f || BrakeOut > 0.02f)
	{
		MoveComp->SetSleeping(false);
	}
	MoveComp->SetThrottleInput(FMath::Clamp(ThrottleOut, 0.0f, 1.0f));
	MoveComp->SetSteeringInput(FMath::Clamp(SmoothedSteer, -1.0f, 1.0f));
	MoveComp->SetBrakeInput(FMath::Clamp(BrakeOut, 0.0f, 1.0f));
	MoveComp->SetHandbrakeInput(bDesiredHandbrake);
}

void AHGVehicleBase::SetKinematicAIMode(bool bEnable)
{
	if (bKinematicAIMode == bEnable)
	{
		return;
	}
	bKinematicAIMode = bEnable;
	KinematicSpeedKmh = 0.0f;
	if (bEnable && VehicleKind == EHGVehicleKind::AutoRickshaw)
	{
		BuildAutoOccupants();
	}
	UpdateDriverAndLightVisuals();

	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		// Keep QueryAndPhysics collision enabled so players, cameras, and driven cars collide solidly!
		Skel->SetCollisionProfileName(TEXT("Vehicle"));
		Skel->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		if (bEnable)
		{
			Skel->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Skel->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			Skel->SetSimulatePhysics(false);
		}
		else
		{
			Skel->SetSimulatePhysics(true);
			Skel->WakeAllRigidBodies();
			Skel->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Skel->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}
	}

	if (UChaosVehicleMovementComponent* MoveComp = GetVehicleMovementComponent())
	{
		MoveComp->SetComponentTickEnabled(!bEnable);
		if (!bEnable)
		{
			MoveComp->SetSleeping(false);
			MoveComp->SetThrottleInput(0.0f);
			MoveComp->SetSteeringInput(0.0f);
			MoveComp->SetBrakeInput(0.0f);
			MoveComp->SetHandbrakeInput(false);
		}
	}
}

void AHGVehicleBase::SetDriveInputs(float Throttle, float Steering, float Brake, bool bHandbrake)
{
	if (UChaosVehicleMovementComponent* MoveComp = GetVehicleMovementComponent())
	{
		MoveComp->SetRequiresControllerForInputs(false);
		if (FMath::Abs(Throttle) > 0.02f || FMath::Abs(Brake) > 0.02f)
		{
			MoveComp->SetSleeping(false);
		}
		// Never pass negative throttle when bReverseAsBrake=true (Chaos clamps it to 0).
		const float SafeThrottle = MoveComp->bReverseAsBrake ? FMath::Clamp(Throttle, 0.0f, 1.0f) : FMath::Clamp(Throttle, -1.0f, 1.0f);
		MoveComp->SetThrottleInput(SafeThrottle);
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
