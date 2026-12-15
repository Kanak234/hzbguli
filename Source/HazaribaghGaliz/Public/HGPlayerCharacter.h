// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HGPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class AHGVehicleBase;

/**
 * Third-person protagonist character: Rohan "Rana" Verma.
 * Why: Supports on-foot traversal (walk, sprint, jump), non-gory combat (melee +
 *      Bijli Stun Carbine), vehicle enter/exit, and NPC Ollama conversation triggers.
 * Flow: Possessed by AHGPlayerController -> hands control off to AHGVehicleBase when driving.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AHGPlayerCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// Movement & Actions called by AHGPlayerController
	void MoveInput(const FVector2D& Axis);
	void LookInput(const FVector2D& Axis);
	void SetSprinting(bool bSprint);
	void PerformPrimaryAttack();
	void ToggleWeapon();
	void TryInteractOrTalk();
	void TryEnterNearestVehicle();

	// Vehicle lifecycle callbacks
	void OnEnteredVehicle(AHGVehicleBase* Vehicle);
	void OnExitedVehicle(const FVector& ExitLocation);

	// Damage & Currency
	void ApplyPlayerDamage(float Amount);
	void RestoreFullHealth();
	void AddCashINR(int32 DeltaINR);
	void SetCashINR(int32 NewCash) { CashINR = NewCash; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	float GetArmor() const { return Armor; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	int32 GetCashINR() const { return CashINR; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	bool IsUsingBijliStunner() const { return bUseBijliStunner; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	FString GetEquippedWeaponName() const { return bUseBijliStunner ? TEXT("Bijli Stun Carbine") : TEXT("Street Melee"); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	AHGVehicleBase* GetCurrentVehicle() const { return CurrentVehicle.Get(); }

	// Returns true when all visual limbs are crisp blocky cubes (never capsule/cylinder/sphere)
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	bool IsUsingBlockyHumanoidRig() const;

protected:
	void BuildCharacterMeshRig();
	void TintVoxelLimb(UStaticMeshComponent* Comp, const FLinearColor& Color);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> JacketTorsoMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HairCapMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<USceneComponent> LeftArmPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> LeftArmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<USceneComponent> RightArmPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> RightArmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<USceneComponent> LeftLegPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> LeftLegMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<USceneComponent> RightLegPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> RightLegMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> StunnerPropMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceEyeWhiteL;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceEyeWhiteR;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FacePupilL;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FacePupilR;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceBrowL;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceBrowR;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceNoseMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceMouthMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> LeftShoeMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> RightShoeMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VFX")
	TObjectPtr<class UPointLightComponent> MuzzleFlashLight;
	float MuzzleFlashTimer = 0.0f;

	float WalkAnimPhase = 0.0f;

	float Health = 100.0f;
	float MaxHealth = 100.0f;
	float Armor = 50.0f;
	int32 CashINR = 2500;
	bool bUseBijliStunner = true;
	float LastAttackTime = -10.0f;

	TWeakObjectPtr<AHGVehicleBase> CurrentVehicle;
};
