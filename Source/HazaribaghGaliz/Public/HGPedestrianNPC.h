// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HGTypes.h"
#include "HGLowPolyRig.h"
#include "HGPedestrianNPC.generated.h"

class UStateTreeAIComponent;
class UStaticMeshComponent;

/**
 * StateTree behavior state for Hazaribagh pedestrians, shopkeepers, and faction combatants.
 */
UENUM(BlueprintType)
enum class EHGPedRoutineState : uint8
{
	Stroll,
	ShopkeeperStand,
	LakesideIdle,
	FleeDanger,
	CombatPursuit,
	Stunned
};

/**
 * Autonomous Hazaribagh NPC with StateTree AI component, faction behavior,
 * non-gory stun takedown, and Ollama Hinglish dialogue metadata.
 * Why: Drives city life (Bara Bazar shopkeepers, Jheel visitors, strolling crowds) as well
 *      as hostile Syndicate/Cartel squads and Police constables.
 * Flow: Spawned by UHGPedestrianSubsystem / UHGWantedDirectorSubsystem / UHGStorySubsystem ->
 *       executes routine & danger reactions in Tick/StateTree -> responds to player [E] talk & stun hits.
 */
UCLASS()
class HAZARIBAGHGALIZ_API AHGPedestrianNPC : public ACharacter
{
	GENERATED_BODY()

public:
	AHGPedestrianNPC();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|NPC")
	void InitializeNPC(EHGFaction InFaction, const FString& InNpcId, const FString& InDisplayName, const FString& InRole);

	// Called when player strikes NPC with melee or Bijli Stunner (non-gory takedown)
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|NPC")
	void ApplyStunDamage(float DamageAmount, AActor* Attacker);

	// Triggers danger flee state for nearby civilians when gunfire/crashes occur
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|NPC")
	void AlertDanger(const FVector& DangerLocation);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|NPC")
	bool IsStunned() const { return RoutineState == EHGPedRoutineState::Stunned; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|NPC")
	EHGFaction GetFaction() const { return Faction; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|NPC")
	FString GetNpcId() const { return NpcId; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|NPC")
	FString GetDisplayName() const { return DisplayName; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|NPC")
	FString GetNpcRole() const { return NpcRole; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|NPC")
	EHGPedRoutineState GetRoutineState() const { return RoutineState; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|NPC")
	bool IsFemaleCharacter() const { return bIsFemale; }

	// Direction of the footpath this person walks along (set by the crowd spawner)
	void SetStrollAxis(const FVector& RoadDir);

	// Story / Activity tag for mission tracking
	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|NPC")
	bool bIsMissionTarget = false;

protected:
	FHGLowPolyRig LowPolyRig;
	void BuildVisualBodyParts();
	void ApplyFactionOutfitColor();
	void TintVoxelLimb(UStaticMeshComponent* Comp, const FLinearColor& Color);
	void PickNextStrollTarget();
	void HandleVehicleContact(class AHGVehicleBase* Veh);
	FVector SideAwayFrom(const class AHGVehicleBase* Veh) const;

	UFUNCTION()
	void OnNpcCapsuleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	UFUNCTION()
	void OnNpcBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI")
	TObjectPtr<UStateTreeAIComponent> StateTreeComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> TorsoMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HairOrCapMesh;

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
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceMustacheMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|VoxelFace")
	TObjectPtr<UStaticMeshComponent> FaceBindiMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> HairBackBraidMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> DupattaSashMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> LeftShoeMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual|Voxel")
	TObjectPtr<UStaticMeshComponent> RightShoeMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazaribagh|NPC")
	bool bIsFemale = false;

	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimIdle;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimWalk;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimJog;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> AnimDeath;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> CurrentPlayedAnim;
	float WalkAnimPhase = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazaribagh|NPC")
	EHGFaction Faction = EHGFaction::Civilian;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazaribagh|NPC")
	FString NpcId = TEXT("citizen");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazaribagh|NPC")
	FString DisplayName = TEXT("Hazaribagh Citizen");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazaribagh|NPC")
	FString NpcRole = TEXT("Local resident");

	EHGPedRoutineState RoutineState = EHGPedRoutineState::Stroll;
	FVector HomeLocation = FVector::ZeroVector;
	FVector MoveTarget = FVector::ZeroVector;
	FVector DangerOrigin = FVector::ZeroVector;
	FVector StrollAxis = FVector::ZeroVector;
	float Health = 100.0f;
	float StateTimer = 0.0f;
	float AttackCooldown = 0.0f;
};
