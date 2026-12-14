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

/**
 * Steerable front wheel for Hazaribagh Chaos Vehicles.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGVehicleSteerWheel : public UHGVehicleWheel
{
	GENERATED_BODY()

public:
	UHGVehicleSteerWheel();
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
	UFUNCTION()
	void OnVehicleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lights")
	TObjectPtr<UPointLightComponent> PoliceBeaconRed;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lights")
	TObjectPtr<UPointLightComponent> PoliceBeaconBlue;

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
};
