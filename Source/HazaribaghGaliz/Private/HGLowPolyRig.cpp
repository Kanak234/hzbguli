// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGLowPolyRig.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace HGLPInternal
{
	static UMaterialInterface* GetBaseMat(bool bEmissive)
	{
		const TCHAR* Path = bEmissive
			? TEXT("/Game/Real3D/LowPolyPeople/M_LP_EmissiveBase.M_LP_EmissiveBase")
			: TEXT("/Game/Real3D/LowPolyPeople/M_LP_CharacterBase.M_LP_CharacterBase");
		return LoadObject<UMaterialInterface>(nullptr, Path);
	}

	static FLinearColor ColorForSlot(const FString& SlotLower, const FHGLowPolyPalette& Pal, bool& bOutEmissive)
	{
		bOutEmissive = false;
		if (SlotLower.Contains(TEXT("neon")))     { bOutEmissive = true; return Pal.Neon; }
		if (SlotLower.Contains(TEXT("secondary"))){ return Pal.Secondary; }
		if (SlotLower.Contains(TEXT("accent")))   { return Pal.Accent; }
		if (SlotLower.Contains(TEXT("skin")))     { return Pal.Skin; }
		if (SlotLower.Contains(TEXT("hair")))     { return Pal.Hair; }
		if (SlotLower.Contains(TEXT("pants")))    { return Pal.Pants; }
		if (SlotLower.Contains(TEXT("sole")))     { return Pal.Sole; }
		if (SlotLower.Contains(TEXT("shoe")))     { return Pal.Shoe; }
		if (SlotLower.Contains(TEXT("eyewhite"))) { return Pal.EyeWhite; }
		if (SlotLower.Contains(TEXT("eyedark")))  { return Pal.EyeDark; }
		if (SlotLower.Contains(TEXT("mouth")))    { return Pal.Mouth; }
		if (SlotLower.Contains(TEXT("metal")))    { return Pal.Metal; }
		if (SlotLower.Contains(TEXT("leather")))  { return Pal.Leather; }
		return Pal.Primary;
	}

	static void InterpPivot(USceneComponent* Pivot, float TargetPitch, float TargetRoll, float DeltaTime, float Speed)
	{
		if (!Pivot) return;
		const FRotator Cur = Pivot->GetRelativeRotation();
		Pivot->SetRelativeRotation(FRotator(
			FMath::FInterpTo(Cur.Pitch, TargetPitch, DeltaTime, Speed),
			0.0f,
			FMath::FInterpTo(Cur.Roll, TargetRoll, DeltaTime, Speed)));
	}
}

UStaticMesh* FHGLowPolyRig::LoadPartMesh(const FString& AssetName)
{
	const FString Path = FString::Printf(TEXT("/Game/Real3D/LowPolyPeople/%s.%s"), *AssetName, *AssetName);
	return LoadObject<UStaticMesh>(nullptr, *Path);
}

void FHGLowPolyRig::ApplyPaletteToMesh(UStaticMeshComponent* Comp, const FHGLowPolyPalette& Pal)
{
	if (!Comp) return;
	UStaticMesh* SM = Comp->GetStaticMesh();
	if (!SM) return;

	const TArray<FStaticMaterial>& Slots = SM->GetStaticMaterials();
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const FString SlotLower = Slots[i].MaterialSlotName.ToString().ToLower();
		bool bEmissive = false;
		const FLinearColor Col = HGLPInternal::ColorForSlot(SlotLower, Pal, bEmissive);
		if (UMaterialInterface* BaseMat = HGLPInternal::GetBaseMat(bEmissive))
		{
			if (UMaterialInstanceDynamic* MID = Comp->CreateAndSetMaterialInstanceDynamicFromMaterial(i, BaseMat))
			{
				MID->SetVectorParameterValue(TEXT("Tint"), Col);
				if (bEmissive)
				{
					MID->SetScalarParameterValue(TEXT("EmissiveStrength"), Pal.NeonStrength);
				}
			}
		}
	}
}

UStaticMeshComponent* FHGLowPolyRig::MakePart(
	AActor* Owner, USceneComponent* Parent, const FString& MeshName,
	const FVector& RelLoc, const FHGLowPolyPalette& Pal,
	const FRotator& RelRot, const FVector& RelScale)
{
	UStaticMesh* SM = LoadPartMesh(MeshName);
	if (!SM || !Owner || !Parent) return nullptr;

	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner);
	Comp->SetupAttachment(Parent);
	Comp->SetStaticMesh(SM);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetCastShadow(true);
	Comp->SetRelativeLocation(RelLoc);
	Comp->SetRelativeRotation(RelRot);
	Comp->SetRelativeScale3D(RelScale);
	// Distance-friendly culling & crisp low-poly look at 1080p
	Comp->SetCullDistance(9500.0f);
	Comp->RegisterComponent();
	ApplyPaletteToMesh(Comp, Pal);
	return Comp;
}

void FHGLowPolyRig::DestroyParts()
{
	if (RigRoot)
	{
		TArray<USceneComponent*> Stack;
		Stack.Add(RigRoot);
		while (Stack.Num() > 0)
		{
			USceneComponent* Cur = Stack.Pop();
			if (!Cur) continue;
			TArray<USceneComponent*> Kids;
			Cur->GetChildrenComponents(false, Kids);
			for (USceneComponent* K : Kids) Stack.Add(K);
			Cur->DestroyComponent();
		}
	}
	RigRoot = HeadRoot = nullptr;
	TorsoMesh = HeadMesh = EyesMesh = HairMesh = nullptr;
	AccMeshes.Reset();
	UpperArmLPivot = UpperArmRPivot = ForearmLPivot = ForearmRPivot = nullptr;
	UpperArmLMesh = UpperArmRMesh = ForearmLMesh = ForearmRMesh = HandLMesh = HandRMesh = WeaponMesh = nullptr;
	ThighLPivot = ThighRPivot = ShinLPivot = ShinRPivot = nullptr;
	ThighLMesh = ThighRMesh = ShinLMesh = ShinRMesh = ShoeLMesh = ShoeRMesh = nullptr;
	bBuilt = false;
}

void FHGLowPolyRig::Build(AActor* Owner, USceneComponent* Parent, const FVector& FeetOffset, const FHGLowPolySpec& Spec, bool bCreateWeaponSlot)
{
	DestroyParts();
	if (!Owner || !Parent) return;

	// Verify base package exists before building (keeps graceful fallback if un-imported!)
	if (!LoadPartMesh(TEXT("LP_Top_RishiJacket")))
	{
		return;
	}

	bSlim = Spec.bIsSlim;

	RigRoot = NewObject<USceneComponent>(Owner);
	RigRoot->SetupAttachment(Parent);
	RigRoot->SetRelativeLocation(FeetOffset);
	RigRoot->SetRelativeScale3D(FVector(Spec.HeightScale));
	RigRoot->RegisterComponent();

	const float ShY = bSlim ? 16.8f : 19.8f;
	const float ShZ = 115.5f;
	const float ArmSX = bSlim ? 0.90f : 1.0f;
	const float LegY = bSlim ? 9.4f : 10.6f;

	TorsoMesh = MakePart(Owner, RigRoot, FString::Printf(TEXT("LP_Top_%s"), *Spec.Top), FVector(0.0f, 0.0f, 90.0f), Spec.Palette);

	HeadRoot = NewObject<USceneComponent>(Owner);
	HeadRoot->SetupAttachment(RigRoot);
	HeadRoot->SetRelativeLocation(FVector(0.0f, 0.0f, 129.0f));
	HeadRoot->RegisterComponent();

	HeadMesh = MakePart(Owner, HeadRoot, FString::Printf(TEXT("LP_Head_%d"), FMath::Clamp(Spec.HeadVariant, 0, 5)), FVector::ZeroVector, Spec.Palette);
	EyesMesh = MakePart(Owner, HeadRoot, TEXT("LP_Eyes"), FVector::ZeroVector, Spec.Palette);
	HairMesh = MakePart(Owner, HeadRoot, FString::Printf(TEXT("LP_Hair_%s"), *Spec.Hair), FVector::ZeroVector, Spec.Palette);

	for (const FString& Acc : Spec.Accessories)
	{
		const bool bBodyAcc = Acc.Equals(TEXT("CourierBag"), ESearchCase::IgnoreCase);
		USceneComponent* AccParent = bBodyAcc ? RigRoot : HeadRoot;
		const FVector AccLoc = bBodyAcc ? FVector(0.0f, 0.0f, 90.0f) : FVector::ZeroVector;
		if (UStaticMeshComponent* AM = MakePart(Owner, AccParent, FString::Printf(TEXT("LP_Acc_%s"), *Acc), AccLoc, Spec.Palette))
		{
			AccMeshes.Add(AM);
		}
	}

	const FString ForearmName = Spec.bSleeved ? TEXT("LP_Forearm_Sleeve") : TEXT("LP_Forearm_Bare");

	auto BuildArm = [&](float SideSign, USceneComponent*& OutUA, UStaticMeshComponent*& OutUAM, USceneComponent*& OutFA, UStaticMeshComponent*& OutFAM, UStaticMeshComponent*& OutHand)
	{
		OutUA = NewObject<USceneComponent>(Owner);
		OutUA->SetupAttachment(RigRoot);
		OutUA->SetRelativeLocation(FVector(0.0f, SideSign * ShY, ShZ));
		OutUA->SetRelativeRotation(FRotator(0.0f, 0.0f, SideSign * -4.0f));
		OutUA->RegisterComponent();

		OutUAM = MakePart(Owner, OutUA, TEXT("LP_UpperArm"), FVector::ZeroVector, Spec.Palette, FRotator::ZeroRotator, FVector(ArmSX, ArmSX, 1.0f));

		OutFA = NewObject<USceneComponent>(Owner);
		OutFA->SetupAttachment(OutUA);
		OutFA->SetRelativeLocation(FVector(0.0f, 0.0f, -25.5f));
		OutFA->SetRelativeRotation(FRotator(13.0f, 0.0f, 0.0f));
		OutFA->RegisterComponent();

		OutFAM = MakePart(Owner, OutFA, ForearmName, FVector::ZeroVector, Spec.Palette, FRotator::ZeroRotator, FVector(ArmSX, ArmSX, 1.0f));
		OutHand = MakePart(Owner, OutFA, TEXT("LP_Hand"), FVector(0.0f, 0.0f, -22.2f), Spec.Palette);
	};

	BuildArm(-1.0f, UpperArmLPivot, UpperArmLMesh, ForearmLPivot, ForearmLMesh, HandLMesh);
	BuildArm( 1.0f, UpperArmRPivot, UpperArmRMesh, ForearmRPivot, ForearmRMesh, HandRMesh);

	if (bCreateWeaponSlot && HandRMesh)
	{
		WeaponMesh = MakePart(Owner, HandRMesh, TEXT("LP_Weapon_Bijli"), FVector(3.2f, 0.0f, -7.2f), Spec.Palette, FRotator(88.0f, 0.0f, 0.0f));
		if (WeaponMesh) WeaponMesh->SetVisibility(false);
	}

	auto BuildLeg = [&](float SideSign, USceneComponent*& OutTh, UStaticMeshComponent*& OutThM, USceneComponent*& OutSh, UStaticMeshComponent*& OutShM, UStaticMeshComponent*& OutShoe)
	{
		OutTh = NewObject<USceneComponent>(Owner);
		OutTh->SetupAttachment(RigRoot);
		OutTh->SetRelativeLocation(FVector(0.0f, SideSign * LegY, 74.0f));
		OutTh->RegisterComponent();

		OutThM = MakePart(Owner, OutTh, FString::Printf(TEXT("LP_Thigh_%s"), *Spec.Bottom), FVector::ZeroVector, Spec.Palette);

		OutSh = NewObject<USceneComponent>(Owner);
		OutSh->SetupAttachment(OutTh);
		OutSh->SetRelativeLocation(FVector(0.0f, 0.0f, -34.0f));
		OutSh->RegisterComponent();

		OutShM = MakePart(Owner, OutSh, FString::Printf(TEXT("LP_Shin_%s"), *Spec.Bottom), FVector::ZeroVector, Spec.Palette);
		OutShoe = MakePart(Owner, OutSh, FString::Printf(TEXT("LP_Shoe_%s"), *Spec.Shoe), FVector(0.0f, 0.0f, -33.0f), Spec.Palette);
	};

	BuildLeg(-1.0f, ThighLPivot, ThighLMesh, ShinLPivot, ShinLMesh, ShoeLMesh);
	BuildLeg( 1.0f, ThighRPivot, ThighRMesh, ShinRPivot, ShinRMesh, ShoeRMesh);

	BlinkTimer = FMath::FRandRange(2.8f, 5.2f);
	bIsBlinking = false;
	bBuilt = (TorsoMesh != nullptr && HeadMesh != nullptr);
}

void FHGLowPolyRig::SetHandPose(const TCHAR* HandSuffix)
{
	if (UStaticMesh* HM = LoadPartMesh(HandSuffix))
	{
		if (HandLMesh && HandLMesh->GetStaticMesh() != HM) HandLMesh->SetStaticMesh(HM);
		if (HandRMesh && HandRMesh->GetStaticMesh() != HM) HandRMesh->SetStaticMesh(HM);
	}
}

void FHGLowPolyRig::UpdatePose(float DeltaTime, float WorldTime, float Speed2D, bool bSitting, bool bFalling, bool bAimingWeapon, bool bSteeringWheelPose)
{
	if (!IsValid()) return;

	// Natural eye blinking every 3.0-5.2 seconds (scales Eyes Z smoothly down to 0.10 for 0.12s!)
	if (EyesMesh)
	{
		BlinkTimer -= DeltaTime;
		if (!bIsBlinking && BlinkTimer <= 0.0f)
		{
			bIsBlinking = true;
			BlinkTimer = 0.12f;
			EyesMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 0.10f));
		}
		else if (bIsBlinking && BlinkTimer <= 0.0f)
		{
			bIsBlinking = false;
			BlinkTimer = FMath::FRandRange(3.0f, 5.2f);
			EyesMesh->SetRelativeScale3D(FVector::OneVector);
		}
	}

	float ThL = 0.0f, ThR = 0.0f, ShL = 0.0f, ShR = 0.0f;
	float UaL = 0.0f, UaR = 0.0f, FaL = 13.0f, FaR = 13.0f;
	float RollL = -4.0f, RollR = 4.0f;

	if (bSitting)
	{
		ThL = 88.0f;  ThR = 88.0f;
		ShL = -88.0f; ShR = -88.0f;
		UaL = bSteeringWheelPose ? 58.0f : 34.0f;
		UaR = bSteeringWheelPose ? 58.0f : 34.0f;
		FaL = bSteeringWheelPose ? 26.0f : 42.0f;
		FaR = bSteeringWheelPose ? 26.0f : 42.0f;
		RollL = -8.0f; RollR = 8.0f;
		WalkPhase = 0.0f;
	}
	else if (bFalling)
	{
		ThL = 22.0f;  ThR = -16.0f;
		ShL = -26.0f; ShR = -14.0f;
		UaL = 36.0f;  UaR = -20.0f;
		FaL = 22.0f;  FaR = 18.0f;
	}
	else if (Speed2D > 12.0f)
	{
		WalkPhase += DeltaTime * FMath::Clamp(Speed2D * 0.026f, 3.8f, 12.5f);
		const float Amp = FMath::Clamp(Speed2D / 420.0f, 0.28f, 1.05f) * 32.0f;
		const float Swing = FMath::Sin(WalkPhase) * Amp;
		ThL = Swing;
		ThR = -Swing;
		ShL = -FMath::Max(0.0f, -FMath::Cos(WalkPhase)) * Amp * 0.9f;
		ShR = -FMath::Max(0.0f,  FMath::Cos(WalkPhase)) * Amp * 0.9f;
		UaL = -Swing * 0.85f;
		FaL = 16.0f + FMath::Abs(Swing) * 0.35f;
		if (bAimingWeapon)
		{
			UaR = 88.0f;
			FaR = 6.0f;
		}
		else
		{
			UaR = Swing * 0.85f;
			FaR = 16.0f + FMath::Abs(Swing) * 0.35f;
		}
	}
	else
	{
		const float Breathe = FMath::Sin(WorldTime * 2.1f);
		UaL = Breathe * 2.4f - 2.0f;
		FaL = 13.0f + Breathe * 1.5f;
		if (bAimingWeapon)
		{
			UaR = 88.0f;
			FaR = 6.0f;
		}
		else
		{
			UaR = -Breathe * 2.4f + 2.0f;
			FaR = 13.0f - Breathe * 1.5f;
		}
		WalkPhase = 0.0f;
	}

	if (WeaponMesh)
	{
		WeaponMesh->SetVisibility(bAimingWeapon && !bSitting);
	}

	HGLPInternal::InterpPivot(ThighLPivot, ThL, 0.0f, DeltaTime, 14.0f);
	HGLPInternal::InterpPivot(ThighRPivot, ThR, 0.0f, DeltaTime, 14.0f);
	HGLPInternal::InterpPivot(ShinLPivot, ShL, 0.0f, DeltaTime, 14.0f);
	HGLPInternal::InterpPivot(ShinRPivot, ShR, 0.0f, DeltaTime, 14.0f);
	HGLPInternal::InterpPivot(UpperArmLPivot, UaL, RollL, DeltaTime, 14.0f);
	HGLPInternal::InterpPivot(UpperArmRPivot, UaR, RollR, DeltaTime, 14.0f);
	HGLPInternal::InterpPivot(ForearmLPivot, FaL, 0.0f, DeltaTime, 14.0f);
	HGLPInternal::InterpPivot(ForearmRPivot, FaR, 0.0f, DeltaTime, 14.0f);
}

void FHGLowPolyRig::ApplyStaticSeatedPose(bool bHoldingHandlebars)
{
	if (!IsValid()) return;
	if (ThighLPivot) ThighLPivot->SetRelativeRotation(FRotator(88.0f, 0.0f, 0.0f));
	if (ThighRPivot) ThighRPivot->SetRelativeRotation(FRotator(88.0f, 0.0f, 0.0f));
	if (ShinLPivot)  ShinLPivot->SetRelativeRotation(FRotator(-88.0f, 0.0f, 0.0f));
	if (ShinRPivot)  ShinRPivot->SetRelativeRotation(FRotator(-88.0f, 0.0f, 0.0f));
	if (UpperArmLPivot) UpperArmLPivot->SetRelativeRotation(FRotator(bHoldingHandlebars ? 58.0f : 32.0f, 0.0f, -8.0f));
	if (UpperArmRPivot) UpperArmRPivot->SetRelativeRotation(FRotator(bHoldingHandlebars ? 58.0f : 32.0f, 0.0f,  8.0f));
	if (ForearmLPivot)  ForearmLPivot->SetRelativeRotation(FRotator(bHoldingHandlebars ? 24.0f : 42.0f, 0.0f, 0.0f));
	if (ForearmRPivot)  ForearmRPivot->SetRelativeRotation(FRotator(bHoldingHandlebars ? 24.0f : 42.0f, 0.0f, 0.0f));
	SetHandPose(bHoldingHandlebars ? TEXT("LP_Hand_Grip") : TEXT("LP_Hand"));
}

void FHGLowPolyRig::SetVisibility(bool bVisible)
{
	if (RigRoot)
	{
		RigRoot->SetVisibility(bVisible, true);
	}
}

// ----------------------------------------------------------------------------
// Character Spec Presets
// ----------------------------------------------------------------------------

FHGLowPolySpec FHGLowPolyRig::MakeHeroSpec(EHGHeroId HeroId)
{
	FHGLowPolySpec S;
	const FLinearColor SkinM(0.56f, 0.36f, 0.23f);
	const FLinearColor Black(0.04f, 0.03f, 0.03f);

	if (HeroId == EHGHeroId::Kishu)
	{
		S.HeadVariant = 1;
		S.Hair = TEXT("KishuPonytail");
		S.Top = TEXT("KishuJacket");
		S.Bottom = TEXT("Cargo");
		S.Shoe = TEXT("Sneaker");
		S.bSleeved = true;
		S.bIsSlim = true;
		S.HeightScale = 0.96f;
		S.Accessories.Add(TEXT("CourierBag"));
		S.Palette.Primary   = FLinearColor(0.03f, 0.48f, 0.52f);
		S.Palette.Secondary = FLinearColor(0.06f, 0.28f, 0.32f);
		S.Palette.Accent    = FLinearColor(0.08f, 0.92f, 0.96f);
		S.Palette.Pants     = FLinearColor(0.18f, 0.22f, 0.14f);
		S.Palette.Skin      = SkinM;
		S.Palette.Hair      = Black;
		S.Palette.Neon      = FLinearColor(0.08f, 0.95f, 1.00f);
		S.Palette.Leather   = FLinearColor(0.38f, 0.18f, 0.08f);
		S.Palette.Shoe      = FLinearColor(0.14f, 0.16f, 0.18f);
	}
	else
	{
		S.HeadVariant = 0;
		S.Hair = TEXT("RishiShort");
		S.Top = TEXT("RishiJacket");
		S.Bottom = TEXT("Jeans");
		S.Shoe = TEXT("Sneaker");
		S.bSleeved = true;
		S.bIsSlim = false;
		S.HeightScale = 1.02f;
		S.Palette.Primary   = FLinearColor(0.04f, 0.22f, 0.78f);
		S.Palette.Secondary = FLinearColor(0.07f, 0.10f, 0.18f);
		S.Palette.Pants     = FLinearColor(0.08f, 0.12f, 0.24f);
		S.Palette.Skin      = SkinM;
		S.Palette.Hair      = Black;
		S.Palette.Neon      = FLinearColor(0.08f, 0.92f, 1.00f);
		S.Palette.Shoe      = FLinearColor(0.14f, 0.16f, 0.22f);
	}
	return S;
}

FHGLowPolySpec FHGLowPolyRig::MakeNpcSpec(EHGFaction Faction, const FString& NpcId, const FString& DisplayName, bool bOutFemaleHint, bool& bOutIsFemale)
{
	FHGLowPolySpec S;
	const FString LowerId = NpcId.ToLower();
	const FString LowerName = DisplayName.ToLower();
	const uint32 Hash = GetTypeHash(NpcId) ^ GetTypeHash(DisplayName);

	const FLinearColor SkinTones[] = {
		FLinearColor(0.68f, 0.46f, 0.32f),
		FLinearColor(0.56f, 0.36f, 0.23f),
		FLinearColor(0.42f, 0.26f, 0.17f),
	};
	const FLinearColor Black(0.04f, 0.03f, 0.03f);
	const FLinearColor Silver(0.60f, 0.60f, 0.62f);

	S.Palette.Skin = SkinTones[Hash % 3];
	S.Palette.Hair = ((Hash % 7) == 0 && Faction == EHGFaction::Civilian) ? Silver : Black;
	S.HeightScale = 0.96f + ((Hash % 10) * 0.008f);

	// Story friends: Roshan & Sachin clearly recognizable!
	if (LowerName.Contains(TEXT("roshan")) || LowerId.Contains(TEXT("roshan")))
	{
		bOutIsFemale = false;
		S.HeadVariant = 2; S.Hair = TEXT("Curly"); S.Top = TEXT("Roshan"); S.Bottom = TEXT("Jeans"); S.Shoe = TEXT("Sneaker");
		S.Accessories.Add(TEXT("Mustache"));
		S.Palette.Primary = FLinearColor(0.14f, 0.44f, 0.28f);
		S.Palette.Secondary = FLinearColor(0.92f, 0.88f, 0.76f);
		S.Palette.Accent = FLinearColor(0.88f, 0.56f, 0.16f);
		S.Palette.Pants = FLinearColor(0.12f, 0.16f, 0.24f);
		S.Palette.Skin = SkinTones[2]; S.Palette.Hair = Black;
		S.HeightScale = 1.03f;
		return S;
	}
	if (LowerName.Contains(TEXT("sachin")) || LowerId.Contains(TEXT("sachin")))
	{
		bOutIsFemale = false;
		S.HeadVariant = 4; S.Hair = TEXT("SidePart"); S.Top = TEXT("Sachin"); S.Bottom = TEXT("Cargo"); S.Shoe = TEXT("Boot");
		S.Accessories.Add(TEXT("Glasses"));
		S.Palette.Primary = FLinearColor(0.16f, 0.18f, 0.24f);
		S.Palette.Secondary = FLinearColor(0.76f, 0.18f, 0.18f);
		S.Palette.Accent = FLinearColor(0.84f, 0.22f, 0.16f);
		S.Palette.Pants = FLinearColor(0.10f, 0.12f, 0.14f);
		S.Palette.Neon = FLinearColor(1.00f, 0.38f, 0.12f);
		S.Palette.Skin = SkinTones[0]; S.Palette.Hair = Black;
		S.HeightScale = 1.04f;
		return S;
	}

	if (Faction == EHGFaction::Police)
	{
		bOutIsFemale = false;
		S.HeadVariant = 4; S.Hair = TEXT("PoliceCap"); S.Top = TEXT("Police"); S.Bottom = TEXT("Tactical"); S.Shoe = TEXT("Boot");
		S.Accessories.Add(TEXT("Mustache"));
		S.Palette.Primary = FLinearColor(0.60f, 0.48f, 0.26f);
		S.Palette.Secondary = FLinearColor(0.10f, 0.16f, 0.30f);
		S.Palette.Accent = FLinearColor(0.10f, 0.16f, 0.30f);
		S.Palette.Pants = FLinearColor(0.48f, 0.38f, 0.20f);
		S.Palette.Metal = FLinearColor(0.92f, 0.76f, 0.22f);
		S.Palette.Hair = Black;
		S.HeightScale = 1.02f;
		return S;
	}
	if (Faction == EHGFaction::Syndicate || Faction == EHGFaction::Cartel)
	{
		bOutIsFemale = false;
		const bool bCartel = (Faction == EHGFaction::Cartel);
		S.HeadVariant = 4; S.Hair = TEXT("CombineHelmet"); S.Top = TEXT("Combine"); S.Bottom = TEXT("Tactical"); S.Shoe = TEXT("Boot");
		S.Palette.Primary   = bCartel ? FLinearColor(0.32f, 0.14f, 0.56f) : FLinearColor(0.62f, 0.10f, 0.12f);
		S.Palette.Secondary = FLinearColor(0.10f, 0.10f, 0.14f);
		S.Palette.Accent    = bCartel ? FLinearColor(0.58f, 0.20f, 0.88f) : FLinearColor(0.88f, 0.14f, 0.14f);
		S.Palette.Pants     = FLinearColor(0.09f, 0.09f, 0.12f);
		S.Palette.Neon      = bCartel ? FLinearColor(0.95f, 0.25f, 1.00f) : FLinearColor(1.00f, 0.18f, 0.28f);
		S.HeightScale = 1.05f;
		return S;
	}
	if (Faction == EHGFaction::Shopkeeper)
	{
		bOutIsFemale = false;
		S.HeadVariant = 2; S.Hair = (Hash % 3 == 0) ? TEXT("Pagri") : TEXT("SidePart");
		S.Top = TEXT("Shopkeeper"); S.Bottom = TEXT("Jeans"); S.Shoe = TEXT("Sandal");
		S.Accessories.Add(TEXT("Mustache"));
		S.Palette.Primary = FLinearColor(0.86f, 0.56f, 0.14f);
		S.Palette.Secondary = FLinearColor(0.94f, 0.92f, 0.84f);
		S.Palette.Accent = FLinearColor(0.28f, 0.48f, 0.32f);
		S.Palette.Pants = FLinearColor(0.20f, 0.24f, 0.32f);
		return S;
	}

	// Civilians: diverse respectful Indian outfits, hair styles, ages & builds!
	bOutIsFemale = bOutFemaleHint;
	if (bOutIsFemale)
	{
		S.bIsSlim = true;
		S.HeadVariant = 1;
		S.Shoe = TEXT("Sandal");
		S.HeightScale = 0.93f + ((Hash % 5) * 0.012f);
		const int32 Variant = Hash % 3;
		if (Variant == 0)
		{
			S.Hair = TEXT("Bun"); S.Top = TEXT("SariBlouse"); S.Bottom = TEXT("Sari");
			S.Accessories.Add(TEXT("Bindi"));
			const FLinearColor Blouses[] = { FLinearColor(0.32f, 0.06f, 0.18f), FLinearColor(0.08f, 0.30f, 0.34f), FLinearColor(0.42f, 0.14f, 0.08f) };
			const FLinearColor Saris[]   = { FLinearColor(0.86f, 0.20f, 0.36f), FLinearColor(0.88f, 0.42f, 0.14f), FLinearColor(0.20f, 0.56f, 0.36f) };
			S.Palette.Primary   = Blouses[Hash % 3];
			S.Palette.Secondary = Saris[(Hash / 3) % 3];
			S.Palette.Pants     = S.Palette.Secondary;
			S.Palette.Accent    = FLinearColor(0.96f, 0.78f, 0.22f);
		}
		else if (Variant == 1)
		{
			S.Hair = TEXT("Braid"); S.Top = TEXT("SalwarKameez"); S.Bottom = TEXT("Salwar");
			S.Accessories.Add(TEXT("Bindi"));
			S.Palette.Primary = FLinearColor(0.10f, 0.58f, 0.62f);
			S.Palette.Accent  = FLinearColor(0.96f, 0.70f, 0.22f);
			S.Palette.Pants   = FLinearColor(0.92f, 0.90f, 0.84f);
		}
		else
		{
			S.Hair = TEXT("DupattaWrap"); S.Top = TEXT("SalwarKameez"); S.Bottom = TEXT("Salwar");
			S.Palette.Primary = FLinearColor(0.46f, 0.24f, 0.68f);
			S.Palette.Accent  = FLinearColor(0.96f, 0.82f, 0.36f);
			S.Palette.Pants   = FLinearColor(0.88f, 0.86f, 0.82f);
		}
	}
	else
	{
		const int32 Variant = Hash % 5;
		S.HeadVariant = (Variant == 4) ? 5 : ((Variant <= 1) ? 3 : 2);
		if (Variant == 0)
		{
			S.Hair = TEXT("SidePart"); S.Top = TEXT("Kurta"); S.Bottom = TEXT("Dhoti"); S.Shoe = TEXT("Sandal");
			S.Accessories.Add(TEXT("Mustache"));
			if ((Hash % 2) == 0) S.Accessories.Add(TEXT("Glasses"));
			S.Palette.Primary = FLinearColor(0.92f, 0.88f, 0.74f);
			S.Palette.Accent  = FLinearColor(0.76f, 0.54f, 0.22f);
			S.Palette.Pants   = FLinearColor(0.90f, 0.88f, 0.82f);
		}
		else if (Variant == 1)
		{
			S.Hair = TEXT("Pagri"); S.Top = TEXT("Kurta"); S.Bottom = TEXT("Dhoti"); S.Shoe = TEXT("Sandal");
			S.Accessories.Add(TEXT("Beard"));
			S.Palette.Primary = FLinearColor(0.90f, 0.48f, 0.14f);
			S.Palette.Accent  = FLinearColor(0.86f, 0.24f, 0.16f);
			S.Palette.Pants   = FLinearColor(0.90f, 0.88f, 0.84f);
		}
		else if (Variant == 2)
		{
			S.Hair = TEXT("HardHat"); S.Top = TEXT("Worker"); S.Bottom = TEXT("Cargo"); S.Shoe = TEXT("Boot");
			S.bSleeved = false;
			S.Palette.Primary = FLinearColor(0.28f, 0.38f, 0.56f);
			S.Palette.Secondary = FLinearColor(0.92f, 0.94f, 0.96f);
			S.Palette.Accent = FLinearColor(0.96f, 0.78f, 0.10f);
			S.Palette.Pants = FLinearColor(0.18f, 0.20f, 0.24f);
		}
		else if (Variant == 3)
		{
			S.Hair = TEXT("Curly"); S.Top = TEXT("Shirt"); S.Bottom = TEXT("Jeans"); S.Shoe = TEXT("Sneaker");
			const FLinearColor Shirts[] = { FLinearColor(0.24f, 0.56f, 0.72f), FLinearColor(0.82f, 0.34f, 0.20f), FLinearColor(0.26f, 0.56f, 0.36f) };
			S.Palette.Primary = Shirts[Hash % 3];
			S.Palette.Secondary = FLinearColor(0.94f, 0.94f, 0.96f);
			S.Palette.Accent = FLinearColor(0.16f, 0.24f, 0.42f);
			S.Palette.Pants = FLinearColor(0.14f, 0.18f, 0.26f);
		}
		else
		{
			S.Hair = TEXT("SidePart"); S.Top = TEXT("SchoolUniform"); S.Bottom = TEXT("Shorts"); S.Shoe = TEXT("Sneaker");
			S.bSleeved = false;
			S.HeightScale = 0.86f;
			S.Palette.Primary = FLinearColor(0.94f, 0.96f, 0.98f);
			S.Palette.Secondary = FLinearColor(0.96f, 0.96f, 0.98f);
			S.Palette.Accent = FLinearColor(0.14f, 0.24f, 0.62f);
			S.Palette.Pants = FLinearColor(0.12f, 0.20f, 0.40f);
		}
	}
	return S;
}

FHGLowPolySpec FHGLowPolyRig::MakeDriverSpec(uint32 Seed, bool bAutoDriver)
{
	if (bAutoDriver)
	{
		FHGLowPolySpec S;
		S.HeadVariant = 2; S.Hair = TEXT("SidePart"); S.Top = TEXT("Shirt"); S.Bottom = TEXT("Jeans"); S.Shoe = TEXT("Sandal");
		S.Accessories.Add(TEXT("Mustache"));
		S.Palette.Primary = FLinearColor(0.50f, 0.38f, 0.18f);
		S.Palette.Secondary = FLinearColor(0.90f, 0.86f, 0.72f);
		S.Palette.Accent = FLinearColor(0.32f, 0.22f, 0.10f);
		S.Palette.Pants = FLinearColor(0.10f, 0.11f, 0.15f);
		S.HeightScale = 0.90f; // fits snugly under auto canopy ribs Z=165!
		return S;
	}
	bool bFemale = (Seed % 2 == 1);
	FHGLowPolySpec S = MakeNpcSpec(EHGFaction::Civilian, FString::Printf(TEXT("sawari_%u"), Seed), TEXT("Passenger"), bFemale, bFemale);
	S.HeightScale = FMath::Min(S.HeightScale, 0.88f); // fits cleanly inside auto canopy ribs!
	return S;
}
