// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HGTypes.h"
#include "HGLowPolyRig.h"
#include "HGPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class AHGVehicleBase;

/**
 * Third-person protagonist character: Rishi.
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
	// v1.1: Q = gun NIKALO / CHHUPAO (draw / holster). Holstered = fists (street melee), gun prop hidden.
	// Why: bug report "gun hamesha haath me rehta hai, hide nahi hota". Player now spawns holstered and
	//      the gun is auto-holstered when entering a vehicle. Flow: AHGPlayerController::OnSwapWeapon().
	void ToggleWeapon();
	void HolsterWeapon() { bUseBijliStunner = false; }
	bool IsWeaponDrawn() const { return bUseBijliStunner; }

	// v1.1: On-foot camera mode (TPP over-shoulder <-> FPP eyes). Flow: controller [V] -> SetFirstPersonView().
	void SetFirstPersonView(bool bFirstPerson);
	bool IsFirstPersonView() const { return bFirstPersonView; }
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
	FString GetEquippedWeaponName() const { return bUseBijliStunner ? TEXT("Bijli EMP Pistol [Q] chhupao") : TEXT("Haath (holstered) [Q] gun nikalo"); }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	AHGVehicleBase* GetCurrentVehicle() const { return CurrentVehicle.Get(); }

	// v2.0 §6A: Dual-hero profile (single class driving both Rishi and Kishu)
	void ApplyHeroProfile(EHGHeroId InHeroId);
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	EHGHeroId GetHeroId() const { return HeroId; }
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	FString GetHeroDisplayName() const { return (HeroId == EHGHeroId::Kishu) ? TEXT("Kishu") : TEXT("Rishi"); }
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	bool IsKnockedOut() const { return bIsKnockedOut; }
	void ReviveHero(float NewHealth = 70.0f);
	void SetVitals(float NewHealth, float NewArmor);
	void AttachToVehicleAsPassenger(AHGVehicleBase* Vehicle);
	void DetachFromVehicleAsPassenger(const FVector& ExitLocation);

	// v2.0 Real3D: Returns true when the character uses a real skeletal mesh with ZERO visible cube limbs
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	bool IsUsingRealSkeletalRig() const;

	// v2.1 Low-Poly Comic rig check
	UFUNCTION(BlueprintPure, Category = "Hazaribagh|Player")
	bool IsUsingLowPolyRig() const { return LowPolyRig.IsValid(); }

protected:
	FHGLowPolyRig LowPolyRig;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VFX")
	TObjectPtr<class UPointLightComponent> NightRimLight;
	void HideAllLegacyCubeParts();
	EHGHeroId HeroId = EHGHeroId::Rishi;
	bool bIsKnockedOut = false;
	void LoadHeroSkeletalAppearance(EHGHeroId InHeroId);
	void BuildCharacterMeshRig();
	void TintVoxelLimb(UStaticMeshComponent* Comp, const FLinearColor& Color);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	// v1.1: First-person eye camera (inactive by default)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	bool bFirstPersonView = false;
	UCameraComponent* GetActiveViewCamera() const;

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
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> KishuPonytailMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> KishuBagMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> KishuBagStrapMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HairSideLMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HairSideRMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HairBackMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> JacketCollarMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> JacketStripeMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> BeltMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> BuckleMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> LeftSoleMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> RightSoleMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VFX")
	TObjectPtr<class UPointLightComponent> MuzzleFlashLight;
	float MuzzleFlashTimer = 0.0f;

	// v1.1: real EMP beam mesh. The old beam was DrawDebugLine, which is compiled OUT of Shipping builds,
	// so in the packaged game the shot was invisible. Absolute-transform cube stretched muzzle -> hit.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VFX")
	TObjectPtr<UStaticMeshComponent> EmpBeamMesh;

	// Real-time retargeted animation sequences driven smoothly by speed / airborne state!
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimIdle;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimWalk;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimJog;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimJump;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimFall;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimDeath;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> CurrentPlayedAnim;
	float WalkAnimPhase = 0.0f;

	float Health = 100.0f;
	float MaxHealth = 100.0f;
	float Armor = 50.0f;
	int32 CashINR = 2500;
	bool bUseBijliStunner = false; // v1.1: spawn HOLSTERED (true = EMP pistol drawn & visible)
	float LastAttackTime = -10.0f;

	TWeakObjectPtr<AHGVehicleBase> CurrentVehicle;
};
