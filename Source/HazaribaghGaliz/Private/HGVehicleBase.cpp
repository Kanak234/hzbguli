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
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->TargetArmLength = 520.0f;
	SpringArm->SocketOffset = FVector(0.0f, 0.0f, 155.0f);
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 8.0f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(SpringArm);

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

	// 2-second auto-righting recovery onto nearest road lane if flipped or knocked airborne
	const FRotator CurRot = GetActorRotation();
	FVector Loc = GetActorLocation();

	// Active gyroscopic anti-roll / anti-pitch stabilizer (prevents bikes/autos from nose-diving under hard braking)
	if (FMath::Abs(CurRot.Pitch) > 14.0f || FMath::Abs(CurRot.Roll) > 14.0f)
	{
		if (USkeletalMeshComponent* Skel = GetMesh())
		{
			if (Skel->IsSimulatingPhysics())
			{
				const FVector WorldAng = Skel->GetPhysicsAngularVelocityInDegrees();
				const FVector LocalAng = GetActorTransform().InverseTransformVectorNoScale(WorldAng);
				const FVector SafeWorldAng = GetActorTransform().TransformVectorNoScale(FVector(LocalAng.X * 0.15f, LocalAng.Y * 0.15f, LocalAng.Z));
				Skel->SetPhysicsAngularVelocityInDegrees(SafeWorldAng);
			}
		}
		const FRotator StabilizedRot(FMath::Clamp(CurRot.Pitch, -12.0f, 12.0f), CurRot.Yaw, FMath::Clamp(CurRot.Roll, -12.0f, 12.0f));
		SetActorRotation(StabilizedRot, ETeleportType::TeleportPhysics);
	}

	const float UpZ = GetActorUpVector().Z;
	const bool bOutOfBoundsZ = (Loc.Z > 120.0f || Loc.Z < -25.0f);

	if (UpZ < 0.85f || bOutOfBoundsZ)
	{
		FlipAccumSec += DeltaTime;
		const float TriggerTime = bOutOfBoundsZ ? 0.65f : 2.0f;
		if (FlipAccumSec >= TriggerTime)
		{
			FlipAccumSec = 0.0f;
			FVector SafeLoc(Loc.X, Loc.Y, 4.0f);
			float SafeYaw = CurRot.Yaw;
			if (UWorld* World = GetWorld())
			{
				if (const UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
				{
					const int32 NearestNode = City->FindNearestRoadNode(Loc);
					const TArray<FHGRoadNode>& Nodes = City->GetRoadNodes();
					if (Nodes.IsValidIndex(NearestNode))
					{
						SafeLoc = Nodes[NearestNode].Location;
						if (Nodes[NearestNode].OutgoingEdgeIndices.Num() > 0)
						{
							const int32 NextN = City->GetRoadEdges()[Nodes[NearestNode].OutgoingEdgeIndices[0]].ToNodeIdx;
							if (Nodes.IsValidIndex(NextN))
							{
								const FVector SegDir = (Nodes[NextN].Location - SafeLoc).GetSafeNormal2D();
								SafeYaw = SegDir.Rotation().Yaw;
								SafeLoc += FVector(-SegDir.Y, SegDir.X, 0.0f) * 85.0f;
							}
						}
					}
				}
				FHitResult GroundHit;
				FCollisionQueryParams QP;
				QP.AddIgnoredActor(this);
				if (World->LineTraceSingleByChannel(GroundHit, FVector(SafeLoc.X, SafeLoc.Y, 600.0f), FVector(SafeLoc.X, SafeLoc.Y, -300.0f), ECC_WorldStatic, QP))
				{
					SafeLoc.Z = GroundHit.ImpactPoint.Z + 2.0f;
				}
				else
				{
					SafeLoc.Z = 2.0f;
				}
			}
			ResetPhysicsUprightZeroVelocity(SafeLoc, SafeYaw);
		}
	}
	else
	{
		FlipAccumSec = 0.0f;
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
		SpringArm->SocketOffset = FVector(0.0f, 0.0f, 260.0f);
		break;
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
