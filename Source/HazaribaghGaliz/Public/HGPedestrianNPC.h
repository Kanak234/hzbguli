// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HGTypes.h"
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

	// Story / Activity tag for mission tracking
	UPROPERTY(BlueprintReadWrite, Category = "Hazaribagh|NPC")
	bool bIsMissionTarget = false;

protected:
	void BuildVisualBodyParts();
	void ApplyFactionOutfitColor();
	void TintVoxelLimb(UStaticMeshComponent* Comp, const FLinearColor& Color);
	void PickNextStrollTarget();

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
	float Health = 100.0f;
	float StateTimer = 0.0f;
	float AttackCooldown = 0.0f;
};
