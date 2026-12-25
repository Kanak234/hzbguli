// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleWheel.h"
#include "HGTypes.h"
#include "HGLowPolyRig.h"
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
 * Explicit longitudinal drive state machine for player-controlled Chaos vehicles.
 * Why: With UE 5.8 bReverseAsBrake=true, RawThrottleInput is clamped to [0,1] (negative throttle
 *      is ignored) and BrakeInput=1 when stationary engages reverse gear. Tracking state explicitly
 *      ensures W=forward, S=brake->stop hold->reverse, and parked cars never creep backward.
 */
UENUM(BlueprintType)
enum class EHGVehicleDriveState : uint8
{
	StoppedHold,
	Forward,
	Braking,
	Reverse
};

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

	// Deferred spawn helper so VehicleKind is set BEFORE BeginPlay(), ensuring ConfigureVehicleKind
	// runs and builds Chaos physics EXACTLY ONCE per spawned vehicle (instead of twice).
	static AHGVehicleBase* SpawnConfiguredVehicle(UWorld* World, const FTransform& Transform, EHGVehicleKind InKind,
		ESpawnActorCollisionHandlingMethod Handling = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|Vehicle")
	void ResetPhysicsUprightZeroVelocity(const FVector& WorldLoc, float YawDeg);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	EHGVehicleKind GetVehicleKind() const { return VehicleKind; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	int32 GetConfigureCallCount() const { return ConfigureCallCount; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	EHGVehicleDriveState GetDriveState() const { return DriveState; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	float GetSignedForwardSpeedKmh() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	float GetSmoothedSteering() const { return SmoothedSteer; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	FString GetVehicleDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Vehicle")
	float GetSpeedKmh() const;

	// Player enter/exit vehicle lifecycle
	bool TryEnterVehicle(AHGPlayerCharacter* Driver);
	void ExitVehicle();
	void SwapDriverSilent(AHGPlayerCharacter* OldDriver, AHGPlayerCharacter* NewDriver);
	bool HasPlayerDriver() const { return CurrentDriver.IsValid(); }

	// Player control API: ForwardBrakeAxis in [-1 (S brake/rev), +1 (W throttle)],
	// SteerAxis in [-1 (A left), +1 (D right)], bHandbrake (Space).
	// Drives the explicit Brake -> StopHold -> Reverse state machine and smooth steering every Tick.
	void SetPlayerControls(float ForwardBrakeAxis, float SteerAxis, bool bHandbrake);

	// Direct low-level Chaos input hook (used by parked/reset states and automation checks).
	void SetDriveInputs(float Throttle, float Steering, float Brake, bool bHandbrake);
	// v1.2 Step 2: AI traffic & police move via smooth kinematic lane-following (zero spins/flips).
	// Full Chaos physics is re-enabled automatically the moment a player enters via TryEnterVehicle().
	void SetKinematicAIMode(bool bEnable);
	bool IsInKinematicAIMode() const { return bKinematicAIMode; }
	void SetKinematicSpeedKmh(float InSpeedKmh) { KinematicSpeedKmh = InSpeedKmh; }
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

	// v2.0.1: Read-only occupant checks, used by the automation test so an "empty auto" can never ship again.
	bool IsSeatedDriverVisible() const;
	int32 GetVisiblePassengerCount() const;
	bool HasValidLowPolyDriverRig() const;
	bool IsAnyLegacyDriverMeshVisible() const;
	bool IsLowPolyDriverHeadVisible() const;
	bool IsDriverSeatMeshVisible() const;

protected:
	void UpdateDriverAndLightVisuals();

	// v2.0.1: Builds the seated voxel driver limbs + rear-seat passengers for the real-3D auto-rickshaw.
	// Flow: BeginPlay() calls it once -> UpdateDriverAndLightVisuals() shows/hides and colours the parts.
	void BuildAutoOccupants();

	// v2.0.1: Seats one voxel person on the rear bench (SideY = left/right offset in cm) and returns the root.
	USceneComponent* AddSeatedPerson(float SideY, const FLinearColor& Shirt, const FLinearColor& Pant);

	// v2.0.1: The partner hero riding along while the player drives (Kishu with Rishi, or Rishi with Kishu).
	AHGPlayerCharacter* FindRidingPartner() const;
	void ShowPartnerInRearSeat(const AHGPlayerCharacter* Partner);

	// v1.1: Finds a recovery spot on the nearest road lane that is NOT occupied by the player or another
	// vehicle. Returns false when every candidate is blocked (caller retries next second instead of
	// teleporting a car on top of the player — fixes "police gaadi character ke upar gir jaati hai").
	bool FindSafeRecoverySpot(const FVector& FromLoc, FVector& OutLoc, float& OutYaw) const;
	bool IsSpotClearForVehicle(const FVector& Loc) const;

	// v1.1: Per-frame chase/cockpit camera upkeep (auto-recentre behind car, pitch-safe cockpit look)
	void UpdatePlayerCameraRig(float DeltaTime);

	// v1.2: Per-frame player drive state machine (W forward, S brake->hold->reverse, smooth A/D steer)
	void UpdatePlayerDriveControls(float DeltaTime);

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

	// v2.0.1: Auto-rickshaw only. Driver arms/legs hang under DriverRoot, each passenger under its own root.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> AutoDriverArmParts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> AutoDriverLegParts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> AutoPassengerRoots;

	// Built only when first needed, so ordinary traffic autos carry no extra components.
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> PartnerRishiRoot;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> PartnerKishuRoot;

	// v2.1 Low-Poly Comic seated occupants (driver + rear passengers + riding partner)
	FHGLowPolyRig LowPolyDriverRig;
	TArray<FHGLowPolyRig> LowPolyPassengerRigs;
	FHGLowPolyRig LowPolyPartnerRishiRig;
	FHGLowPolyRig LowPolyPartnerKishuRig;
	int32 CachedDriverHeroKind = -1; // -1=none, 0=AI, 1=Rishi, 2=Kishu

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
	int32 CachedPartnerState = -1; // 0 = nobody, 1 = Rishi, 2 = Kishu on the rear seat

	// v1.2: Single-configure guard so Chaos physics is built exactly once per spawned vehicle.
	bool bHasConfiguredPhysics = false;
	EHGVehicleKind ConfiguredPhysicsKind = EHGVehicleKind::AutoRickshaw;
	int32 ConfigureCallCount = 0;

	// v1.2: Explicit player drive state machine + smooth steering accumulator.
	EHGVehicleDriveState DriveState = EHGVehicleDriveState::StoppedHold;
	float DesiredDriveAxis = 0.0f;   // -1 (S) .. +1 (W)
	float DesiredSteerAxis = 0.0f;   // -1 (A) .. +1 (D)
	float SmoothedSteer = 0.0f;      // interpolated toward DesiredSteerAxis every Tick
	bool bDesiredHandbrake = false;  // Space key
	float ReverseHoldTimer = 0.0f;   // brief stop-hold dwell before engaging reverse gear
	bool bPlayerDriveActive = false; // true while player or driving test owns controls
	bool bKinematicAIMode = false;   // true while traffic/police lane follower drives this vehicle
	float KinematicSpeedKmh = 0.0f;  // current speed reported by kinematic follower
};
