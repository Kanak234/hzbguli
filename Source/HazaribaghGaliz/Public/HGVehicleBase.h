// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleWheel.h"
#include "HGTypes.h"
#include "HGVehicleBase.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UPointLightComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class AHGPlayerCharacter;

/**
 * Custom Chaos Vehicle Wheel tuned for Hazaribagh paved roads & galiyaan.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGVehicleWheel : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	UHGVehicleWheel();
};

UCLASS()
class HAZARIBAGHGALIZ_API UHGVehicleSteerWheel : public UHGVehicleWheel
{
	GENERATED_BODY()
public:
	UHGVehicleSteerWheel();
};

// Vehicle-specific wheel sizes so every voxel chassis rests squarely at Z=0 without floating or bouncing
UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_AutoR : public UHGVehicleWheel { GENERATED_BODY() public: UHGWheel_AutoR(); };
UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_AutoF : public UHGWheel_AutoR { GENERATED_BODY() public: UHGWheel_AutoF(); };

UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_BikeR : public UHGVehicleWheel { GENERATED_BODY() public: UHGWheel_BikeR(); };
UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_BikeF : public UHGWheel_BikeR { GENERATED_BODY() public: UHGWheel_BikeF(); };

UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_SUVR : public UHGVehicleWheel { GENERATED_BODY() public: UHGWheel_SUVR(); };
UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_SUVF : public UHGWheel_SUVR { GENERATED_BODY() public: UHGWheel_SUVF(); };

UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_BusR : public UHGVehicleWheel { GENERATED_BODY() public: UHGWheel_BusR(); };
UCLASS()
class HAZARIBAGHGALIZ_API UHGWheel_BusF : public UHGWheel_BusR { GENERATED_BODY() public: UHGWheel_BusF(); };

/**
 * Unified Chaos Wheeled Vehicle Pawn for all 5 vehicle types in Hazaribagh Galiz
 * (Auto-Rickshaw, Bike, Damodar SUV, Hazaribagh Police Cruiser, Jheel Express Bus).
 * Why: Uses UE5 Chaos Vehicles physics with Indian-road handling curves and supports
 *      seamless player hijack/exit as well as AI traffic & police pursuit control.
 * Flow: Configured by SetVehicleKind() -> driven by PlayerController or Traffic/Wanted subsystems.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGVehicleBase : public AWheeledVehiclePawn
{
	GENERATED_BODY()

public:
	AHGVehicleBase();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Vehicle")
	void ConfigureVehicleKind(EHGVehicleKind InKind);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Vehicle")
	void ResetPhysicsUprightZeroVelocity(const FVector& WorldLoc, float YawDeg);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	EHGVehicleKind GetVehicleKind() const { return VehicleKind; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	FString GetVehicleDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	float GetSpeedKmh() const;

	// Player enter/exit vehicle lifecycle
	bool TryEnterVehicle(AHGPlayerCharacter* Driver);
	void ExitVehicle();
	bool HasPlayerDriver() const { return CurrentDriver.IsValid(); }

	// Input & AI driving hooks
	void SetDriveInputs(float Throttle, float Steering, float Brake, bool bHandbrake);
	void SoundHorn();
	void SetSirenActive(bool bActive);

	// ---- v1.1 Camera system (FPP cockpit / TPP chase) ----
	// WHY: Bug report "gaadi me baithte hi neeche ka view dikhta hai". Root cause was the chase
	//      SpringArm pivot sitting at the chassis root (road level, Z~0): its collision probe started
	//      inside the road blocks, so the camera collapsed to under the car. Pitch was also unclamped.
	// WHAT: SetFirstPersonView() swaps between the roof-mounted chase camera and a driver-eye cockpit
	//       camera. AddCockpitLook() lets the mouse look around inside the cabin.
	// FLOW: AHGPlayerController::OnToggleCameraView() [V key] -> SetFirstPersonView(); OnLook() -> AddCockpitLook()
	void SetFirstPersonView(bool bFirstPerson);
	bool IsFirstPersonView() const { return bFirstPersonView; }
	void AddCockpitLook(float YawDelta, float PitchDelta);
	void NotifyPlayerLookInput() { TimeSinceLookInputSec = 0.0f; }

	// Puts the controller rotation directly behind the vehicle (called on possess so the view never starts underneath).
	void SnapChaseCameraBehind(class AController* InController);

	// AI ownership metadata
	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Vehicle|AI")
	bool bIsTrafficAI = false;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Vehicle|AI")
	bool bIsPoliceAI = false;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Vehicle|AI")
	bool bIsFixedRouteBus = false;

	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|Vehicle|AI")
	bool bIsPassengerAuto = false;

protected:
	void UpdateDriverAndLightVisuals();

	// v1.1: Finds a recovery spot on the nearest road lane that is NOT occupied by the player or another
	// vehicle. Returns false when every candidate is blocked (caller retries next second instead of
	// teleporting a car on top of the player — fixes "police gaadi character ke upar gir jaati hai").
	bool FindSafeRecoverySpot(const FVector& FromLoc, FVector& OutLoc, float& OutYaw) const;
	bool IsSpotClearForVehicle(const FVector& Loc) const;

	// v1.1: Per-frame chase/cockpit camera upkeep (auto-recentre behind car, pitch-safe cockpit look)
	void UpdatePlayerCameraRig(float DeltaTime);

	UFUNCTION()
	void OnVehicleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	// v1.1: Driver-eye first-person camera (FPP). Positioned per vehicle kind in ConfigureVehicleKind().
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> CockpitCamera;

	bool bFirstPersonView = false;
	FRotator CockpitLookOffset = FRotator::ZeroRotator;
	float TimeSinceLookInputSec = 10.0f;
	float RecoveryRetryTimer = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lights")
	TObjectPtr<UPointLightComponent> PoliceBeaconRed;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lights")
	TObjectPtr<UPointLightComponent> PoliceBeaconBlue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lights")
	TObjectPtr<USpotLightComponent> HeadlightSpot;

	// Interior cabin seats, steering wheel/handlebars & seated blocky voxel driver rig
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Seats")
	TObjectPtr<UStaticMeshComponent> DriverSeatMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Seats")
	TObjectPtr<UStaticMeshComponent> PassengerSeatMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Seats")
	TObjectPtr<UStaticMeshComponent> SteeringControlMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Driver")
	TObjectPtr<USceneComponent> DriverRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Driver")
	TObjectPtr<UStaticMeshComponent> DriverTorsoMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Driver")
	TObjectPtr<UStaticMeshComponent> DriverHeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Driver")
	TObjectPtr<UStaticMeshComponent> DriverCapMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Driver")
	TObjectPtr<UStaticMeshComponent> DriverArmsMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Lights")
	TObjectPtr<UStaticMeshComponent> HeadlightBarMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Lights")
	TObjectPtr<UStaticMeshComponent> TaillightBarMesh;

	// Fallback visible body primitive if SkeletalMesh is unavailable in early headless tests
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> FallbackBodyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazaribagh|Vehicle")
	EHGVehicleKind VehicleKind = EHGVehicleKind::AutoRickshaw;

	TWeakObjectPtr<AHGPlayerCharacter> CurrentDriver;
	bool bSirenActive = false;
	float SirenFlashTimer = 0.0f;
	float LastHornTime = -10.0f;
	float LastCrashCrimeTime = -10.0f;
	float FlipAccumSec = 0.0f;
	int32 CachedDriverVisState = -1;
	int32 CachedNightLightState = -1;
};
