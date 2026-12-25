// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "HGTypes.h"

/**
 * Full colour palette matching the 14 consistent Blender material slots
 * exported by Tools/blender/build_lowpoly_people.py.
 */
struct FHGLowPolyPalette
{
	FLinearColor Primary   = FLinearColor(0.04f, 0.22f, 0.78f);
	FLinearColor Secondary = FLinearColor(0.07f, 0.10f, 0.18f);
	FLinearColor Accent    = FLinearColor(0.95f, 0.72f, 0.16f);
	FLinearColor Skin      = FLinearColor(0.56f, 0.36f, 0.23f);
	FLinearColor Hair      = FLinearColor(0.04f, 0.03f, 0.03f);
	FLinearColor Pants     = FLinearColor(0.08f, 0.12f, 0.24f);
	FLinearColor Shoe      = FLinearColor(0.14f, 0.16f, 0.22f);
	FLinearColor Sole      = FLinearColor(0.84f, 0.82f, 0.78f);
	FLinearColor EyeWhite  = FLinearColor(0.97f, 0.97f, 0.99f);
	FLinearColor EyeDark   = FLinearColor(0.04f, 0.04f, 0.05f);
	FLinearColor Mouth     = FLinearColor(0.56f, 0.24f, 0.21f);
	FLinearColor Neon      = FLinearColor(0.08f, 0.92f, 1.00f);
	FLinearColor Metal     = FLinearColor(0.84f, 0.70f, 0.24f);
	FLinearColor Leather   = FLinearColor(0.36f, 0.17f, 0.07f);
	float NeonStrength     = 2.6f;
};

/**
 * Modular low-poly comic character specification (zero skinning, code-driven pivots).
 */
struct FHGLowPolySpec
{
	int32 HeadVariant = 0;           // 0..5
	FString Hair = TEXT("RishiShort");
	FString Top = TEXT("RishiJacket");
	FString Bottom = TEXT("Jeans");
	FString Shoe = TEXT("Sneaker");
	bool bSleeved = true;
	bool bIsSlim = false;
	float HeightScale = 1.0f;
	TArray<FString> Accessories;     // Mustache, Beard, Glasses, Bindi, CourierBag
	FHGLowPolyPalette Palette;
};

/**
 * Reusable pivot-aligned low-poly comic humanoid rig.
 * Used identically for Rishi, Kishu, Roshan, Sachin, pedestrians, police,
 * Combine enemies, and seated vehicle drivers/passengers/riding partner.
 */
struct FHGLowPolyRig
{
	USceneComponent* RigRoot = nullptr;
	USceneComponent* HeadRoot = nullptr;
	UStaticMeshComponent* TorsoMesh = nullptr;
	UStaticMeshComponent* HeadMesh = nullptr;
	UStaticMeshComponent* EyesMesh = nullptr;
	UStaticMeshComponent* HairMesh = nullptr;
	TArray<UStaticMeshComponent*> AccMeshes;

	USceneComponent* UpperArmLPivot = nullptr;
	USceneComponent* UpperArmRPivot = nullptr;
	UStaticMeshComponent* UpperArmLMesh = nullptr;
	UStaticMeshComponent* UpperArmRMesh = nullptr;
	USceneComponent* ForearmLPivot = nullptr;
	USceneComponent* ForearmRPivot = nullptr;
	UStaticMeshComponent* ForearmLMesh = nullptr;
	UStaticMeshComponent* ForearmRMesh = nullptr;
	UStaticMeshComponent* HandLMesh = nullptr;
	UStaticMeshComponent* HandRMesh = nullptr;
	UStaticMeshComponent* WeaponMesh = nullptr;

	USceneComponent* ThighLPivot = nullptr;
	USceneComponent* ThighRPivot = nullptr;
	UStaticMeshComponent* ThighLMesh = nullptr;
	UStaticMeshComponent* ThighRMesh = nullptr;
	USceneComponent* ShinLPivot = nullptr;
	USceneComponent* ShinRPivot = nullptr;
	UStaticMeshComponent* ShinLMesh = nullptr;
	UStaticMeshComponent* ShinRMesh = nullptr;
	UStaticMeshComponent* ShoeLMesh = nullptr;
	UStaticMeshComponent* ShoeRMesh = nullptr;

	// State for smooth code-driven animation & natural eye blinking
	float WalkPhase = 0.0f;
	float BlinkTimer = 3.2f;
	bool bIsBlinking = false;
	bool bBuilt = false;
	bool bSlim = false;

	// Predefined character specs (heroes, friends, police, Combine, diverse citizens)
	static FHGLowPolySpec MakeHeroSpec(EHGHeroId HeroId);
	static FHGLowPolySpec MakeNpcSpec(EHGFaction Faction, const FString& NpcId, const FString& DisplayName, bool bOutFemaleHint, bool& bOutIsFemale);
	static FHGLowPolySpec MakeDriverSpec(uint32 Seed, bool bAutoDriver);

	// Builds/replaces all low-poly parts under Parent (Feet at Parent + FeetOffset).
	void Build(AActor* Owner, USceneComponent* Parent, const FVector& FeetOffset, const FHGLowPolySpec& Spec, bool bCreateWeaponSlot = false);
	void DestroyParts();

	// Updates idle/walk/run/aim/sit/jump limb angles + natural eye blinking every 3-5 seconds.
	void UpdatePose(float DeltaTime, float WorldTime, float Speed2D, bool bSitting, bool bFalling, bool bAimingWeapon, bool bSteeringWheelPose = false);
	// Applies static seated pose immediately (for auto driver, passengers & rear-seat riding partner).
	void ApplyStaticSeatedPose(bool bHoldingHandlebars);
	void SetVisibility(bool bVisible);
	void SetHandPose(const TCHAR* HandSuffix); // "LP_Hand", "LP_Hand_Fist", "LP_Hand_Grip"

	bool IsValid() const { return bBuilt && RigRoot != nullptr && TorsoMesh != nullptr; }

private:
	static UStaticMesh* LoadPartMesh(const FString& AssetName);
	static void ApplyPaletteToMesh(UStaticMeshComponent* Comp, const FHGLowPolyPalette& Pal);
	UStaticMeshComponent* MakePart(AActor* Owner, USceneComponent* Parent, const FString& MeshName, const FVector& RelLoc, const FHGLowPolyPalette& Pal, const FRotator& RelRot = FRotator::ZeroRotator, const FVector& RelScale = FVector::OneVector);
};
