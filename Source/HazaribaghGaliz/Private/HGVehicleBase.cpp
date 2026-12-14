// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGVehicleBase.h"
#include "HazaribaghGaliz.h"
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
#include "Kismet/GameplayStatics.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

UHGVehicleWheel::UHGVehicleWheel()
{
	AxleType = EAxleType::Rear;
	WheelRadius = 35.0f;
	WheelWidth = 20.0f;
	FrictionForceMultiplier = 3.2f;
	CorneringStiffness = 1100.0f;
	MaxSteerAngle = 0.0f;
	bAffectedByEngine = true;
	bAffectedBySteering = false;
	bAffectedByBrake = true;
	bAffectedByHandbrake = true;
	SuspensionMaxRaise = 12.0f;
	SuspensionMaxDrop = 14.0f;
	SuspensionDampingRatio = 0.55f;
	SpringRate = 280.0f;
	SpringPreload = 50.0f;
}

UHGVehicleSteerWheel::UHGVehicleSteerWheel()
{
	AxleType = EAxleType::Front;
	MaxSteerAngle = 44.0f;
	bAffectedBySteering = true;
	bAffectedByHandbrake = false;
}

UHGWheel_AutoR::UHGWheel_AutoR()
{
	WheelRadius = 28.0f; WheelWidth = 18.0f;
	SpringRate = 240.0f; SpringPreload = 45.0f; SuspensionMaxRaise = 8.0f; SuspensionMaxDrop = 8.0f;
	SuspensionDampingRatio = 0.72f;
}
UHGWheel_AutoF::UHGWheel_AutoF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 46.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_BikeR::UHGWheel_BikeR()
{
	WheelRadius = 30.0f; WheelWidth = 14.0f;
	SpringRate = 180.0f; SpringPreload = 35.0f; SuspensionMaxRaise = 6.0f; SuspensionMaxDrop = 6.0f;
	SuspensionDampingRatio = 0.78f;
}
UHGWheel_BikeF::UHGWheel_BikeF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 38.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_SUVR::UHGWheel_SUVR()
{
	WheelRadius = 38.0f; WheelWidth = 26.0f;
	SpringRate = 520.0f; SpringPreload = 90.0f; SuspensionMaxRaise = 10.0f; SuspensionMaxDrop = 10.0f;
	SuspensionDampingRatio = 0.70f;
}
UHGWheel_SUVF::UHGWheel_SUVF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 42.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
}

UHGWheel_BusR::UHGWheel_BusR()
{
	WheelRadius = 52.0f; WheelWidth = 34.0f;
	SpringRate = 1400.0f; SpringPreload = 220.0f; SuspensionMaxRaise = 12.0f; SuspensionMaxDrop = 12.0f;
	SuspensionDampingRatio = 0.75f;
}
UHGWheel_BusF::UHGWheel_BusF()
{
	AxleType = EAxleType::Front; MaxSteerAngle = 35.0f; bAffectedBySteering = true; bAffectedByHandbrake = false;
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
	if (CubeMesh.Succeeded())
	{
		FallbackBodyMesh->SetStaticMesh(CubeMesh.Object);
	}
	FallbackBodyMesh->SetVisibility(false);
}

void AHGVehicleBase::BeginPlay()
{
	Super::BeginPlay();
	ConfigureVehicleKind(VehicleKind);
}

void AHGVehicleBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Alternate red/blue police roof strobes when siren is active
	if (bSirenActive)
	{
		SirenFlashTimer += DeltaTime * 7.0f;
		const bool bRedPhase = FMath::Sin(SirenFlashTimer) > 0.0f;
		PoliceBeaconRed->SetIntensity(bRedPhase ? 18000.0f : 0.0f);
		PoliceBeaconBlue->SetIntensity(bRedPhase ? 0.0f : 18000.0f);
	}

	// Safety upright self-righting guard: keep vehicles flat & upright on the road
	if (GetActorUpVector().Z < 0.94f)
	{
		FHitResult Hit;
		FCollisionQueryParams QP;
		QP.AddIgnoredActor(this);
		FVector Loc = GetActorLocation();
		if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, FVector(Loc.X, Loc.Y, 300.0f), FVector(Loc.X, Loc.Y, -200.0f), ECC_WorldStatic, QP))
		{
			Loc.Z = Hit.ImpactPoint.Z + 3.0f;
		}
		else
		{
			Loc.Z = 3.0f;
		}
		SetActorLocationAndRotation(Loc, FRotator(0.0f, GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		if (USkeletalMeshComponent* Skel = GetMesh())
		{
			Skel->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Skel->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}
	}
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
		ChassisMass = 620.0f;
		MaxTorque = 420.0f;
		MaxRPM = 5600.0f;
		MaxSteer = 48.0f; // Tight galiyaan turning radius
		WheelRad = 26.0f;
		WheelOffsetF = FVector(105.0f, 18.0f, 26.0f);
		WheelOffsetR = FVector(-95.0f, 65.0f, 26.0f);
		FallbackScale = FVector(2.3f, 1.35f, 1.5f);
		SpringArm->TargetArmLength = 440.0f;
		break;

	case EHGVehicleKind::Bike:
		AssetPath = TEXT("/Game/Vehicles/SK_Bike/SK_Bike/SkeletalMeshes/SK_Bike.SK_Bike");
		ChassisMass = 260.0f;
		MaxTorque = 360.0f;
		MaxRPM = 8200.0f;
		MaxSteer = 38.0f;
		WheelRad = 30.0f;
		WheelOffsetF = FVector(78.0f, 14.0f, 30.0f);
		WheelOffsetR = FVector(-78.0f, 14.0f, 30.0f);
		FallbackScale = FVector(1.9f, 0.55f, 1.0f);
		SpringArm->TargetArmLength = 390.0f;
		break;

	case EHGVehicleKind::SUV:
		AssetPath = TEXT("/Game/Vehicles/SK_DamodarSUV/SK_DamodarSUV/SkeletalMeshes/SK_DamodarSUV.SK_DamodarSUV");
		ChassisMass = 1750.0f;
		MaxTorque = 780.0f;
		MaxRPM = 6400.0f;
		MaxSteer = 40.0f;
		WheelRad = 38.0f;
		WheelOffsetF = FVector(142.0f, 82.0f, 38.0f);
		WheelOffsetR = FVector(-142.0f, 82.0f, 38.0f);
		FallbackScale = FVector(3.8f, 1.85f, 1.55f);
		SpringArm->TargetArmLength = 540.0f;
		break;

	case EHGVehicleKind::PoliceCruiser:
		AssetPath = TEXT("/Game/Vehicles/SK_PoliceCruiser/SK_PoliceCruiser/SkeletalMeshes/SK_PoliceCruiser.SK_PoliceCruiser");
		ChassisMass = 1800.0f;
		MaxTorque = 920.0f; // Interceptor pursuit tuning
		MaxRPM = 6800.0f;
		MaxSteer = 42.0f;
		WheelRad = 38.0f;
		WheelOffsetF = FVector(142.0f, 82.0f, 38.0f);
		WheelOffsetR = FVector(-142.0f, 82.0f, 38.0f);
		FallbackScale = FVector(3.8f, 1.85f, 1.55f);
		SpringArm->TargetArmLength = 540.0f;
		break;

	case EHGVehicleKind::Bus:
		AssetPath = TEXT("/Game/Vehicles/SK_JheelBus/SK_JheelBus/SkeletalMeshes/SK_JheelBus.SK_JheelBus");
		ChassisMass = 6400.0f;
		MaxTorque = 1650.0f;
		MaxRPM = 3600.0f;
		MaxSteer = 34.0f;
		WheelRad = 52.0f;
		WheelOffsetF = FVector(285.0f, 108.0f, 52.0f);
		WheelOffsetR = FVector(-285.0f, 108.0f, 52.0f);
		FallbackScale = FVector(8.2f, 2.4f, 2.7f);
		SpringArm->TargetArmLength = 880.0f;
		SpringArm->SocketOffset = FVector(0.0f, 0.0f, 260.0f);
		break;
	}

	if (USkeletalMesh* LoadedSkel = LoadObject<USkeletalMesh>(nullptr, *AssetPath))
	{
		GetMesh()->SetSkeletalMesh(LoadedSkel);
		// Lower Center of Mass & increase angular damping so blocky vehicles corner briskly without rolling/flipping
		GetMesh()->SetCenterOfMass(FVector(0.0f, 0.0f, -35.0f));
		GetMesh()->SetAngularDamping(2.8f);
		GetMesh()->SetLinearDamping(0.15f);
		FallbackBodyMesh->SetVisibility(false);
	}
	else
	{
		FallbackBodyMesh->SetWorldScale3D(FallbackScale);
		FallbackBodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, FallbackScale.Z * 50.0f + 20.0f));
		FallbackBodyMesh->SetVisibility(true);
	}

	// Configure Chaos Wheeled Vehicle Movement component with exact per-kind wheel radii & spring rates
	if (UChaosWheeledVehicleMovementComponent* MoveComp = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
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

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
		{
			Radio->StopRadio();
		}
	}

	const FVector ExitOffset = GetActorRightVector() * -190.0f + FVector(0.0f, 0.0f, 60.0f);
	Driver->OnExitedVehicle(GetActorLocation() + ExitOffset);

	if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetController()))
	{
		PC->PossessPlayerCharacter(Driver);
	}
}

void AHGVehicleBase::SetDriveInputs(float Throttle, float Steering, float Brake, bool bHandbrake)
{
	if (UChaosVehicleMovementComponent* MoveComp = GetVehicleMovementComponent())
	{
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
