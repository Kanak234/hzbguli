// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGAssetFixCommandlet.h"
#include "HazaribaghGaliz.h"

#if WITH_EDITOR
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BoxElem.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "UObject/SavePackage.h"
#endif

UHGAssetFixCommandlet::UHGAssetFixCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

#if WITH_EDITOR
namespace
{
	bool SaveAssetPackage(UObject* Asset)
	{
		if (!Asset) return false;
		UPackage* Pkg = Asset->GetOutermost();
		if (!Pkg) return false;
		Pkg->MarkPackageDirty();
		const FString PkgName = Pkg->GetName();
		const FString FileName = FPackageName::LongPackageNameToFilename(PkgName, FPackageName::GetAssetPackageExtension());
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.Error = GError;
		const bool bOk = UPackage::SavePackage(Pkg, Asset, *FileName, SaveArgs);
		UE_LOG(LogHG, Display, TEXT("[HGAssetFix] Save %s -> %s (%d)"), *PkgName, *FileName, bOk ? 1 : 0);
		return bOk;
	}

	bool FixVehiclePhysicsAsset(const TCHAR* MeshPath, const TCHAR* PaPkgPath, const TCHAR* PaObjPath, const TCHAR* PaName, const FVector& BoxSize, float CenterZ)
	{
		USkeletalMesh* VehMesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
		if (!VehMesh)
		{
			UE_LOG(LogHG, Error, TEXT("[HGAssetFix] FAILED to load %s"), MeshPath);
			return false;
		}

		UPhysicsAsset* PA = LoadObject<UPhysicsAsset>(nullptr, PaObjPath);
		if (!PA)
		{
			UPackage* Pkg = CreatePackage(PaPkgPath);
			PA = NewObject<UPhysicsAsset>(Pkg, PaName, RF_Public | RF_Standalone);
		}

		// Single clean Root-anchored box clearing wheel radius safely -> zero self-collision, rock-solid Chaos driving!
		PA->SkeletalBodySetups.Empty();
		PA->ConstraintSetup.Empty();
		PA->SetPreviewMesh(VehMesh);

		USkeletalBodySetup* BS = NewObject<USkeletalBodySetup>(PA, NAME_None, RF_Transactional);
		BS->BoneName = TEXT("Root");
		BS->PhysicsType = EPhysicsType::PhysType_Simulated;
		BS->CollisionReponse = EBodyCollisionResponse::BodyCollision_Enabled;

		FKBoxElem Box;
		Box.Center = FVector(0.0f, 0.0f, CenterZ);
		Box.Rotation = FRotator::ZeroRotator;
		Box.X = BoxSize.X;
		Box.Y = BoxSize.Y;
		Box.Z = BoxSize.Z;
		BS->AggGeom.BoxElems.Add(Box);
		BS->InvalidatePhysicsData();
		BS->CreatePhysicsMeshes();

		PA->SkeletalBodySetups.Add(BS);
		PA->UpdateBodySetupIndexMap();
		PA->UpdateBoundsBodiesArray();
		PA->Modify();

		VehMesh->SetPhysicsAsset(PA);
		VehMesh->Modify();

		const bool bSavedPA = SaveAssetPackage(PA);
		const bool bSavedMesh = SaveAssetPackage(VehMesh);
		UE_LOG(LogHG, Display, TEXT("[HGAssetFix] %s PA saved=%d Mesh saved=%d (Root box %.0fx%.0fx%.0f @ Z=%.0f, MinZ=%.0f)"),
			PaName, bSavedPA ? 1 : 0, bSavedMesh ? 1 : 0, BoxSize.X, BoxSize.Y, BoxSize.Z, CenterZ, CenterZ - BoxSize.Z * 0.5f);
		return bSavedPA && bSavedMesh;
	}

	bool FixCharacterMaterials(const TCHAR* MeshPath, bool bBindToManny = false)
	{
		USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, MeshPath);
		if (!Skel)
		{
			UE_LOG(LogHG, Error, TEXT("[HGAssetFix] FAILED to load character %s"), MeshPath);
			return false;
		}
		if (bBindToManny)
		{
			if (USkeleton* Manny = LoadObject<USkeleton>(nullptr, TEXT("/Game/ThirdParty/Mannequins/Meshes/SK_Mannequin.SK_Mannequin")))
			{
				if (Skel->GetSkeleton() != Manny)
				{
					Skel->SetSkeleton(Manny);
					Skel->Modify();
					UE_LOG(LogHG, Display, TEXT("[HGAssetFix] Bound %s directly onto SK_Mannequin!"), *Skel->GetName());
				}
			}
		}

		static const TPair<const TCHAR*, const TCHAR*> SlotMats[] = {
			{ TEXT("M_Char_Skin"),     TEXT("/Game/Real3D/Materials/M_Char_Skin.M_Char_Skin") },
			{ TEXT("M_Char_Lips"),     TEXT("/Game/Real3D/Materials/M_Char_Lips.M_Char_Lips") },
			{ TEXT("M_Char_EyeDark"),  TEXT("/Game/Real3D/Materials/M_Char_EyeDark.M_Char_EyeDark") },
			{ TEXT("M_Char_EyeWhite"), TEXT("/Game/Real3D/Materials/M_Char_EyeWhite.M_Char_EyeWhite") },
			{ TEXT("M_Char_Hair"),     TEXT("/Game/Real3D/Materials/M_Char_Hair.M_Char_Hair") },
			{ TEXT("M_Char_Bindi"),    TEXT("/Game/Real3D/Materials/M_Char_Bindi.M_Char_Bindi") },
			{ TEXT("M_Char_Sandal"),   TEXT("/Game/Real3D/Materials/M_Char_Sandal.M_Char_Sandal") },
			{ TEXT("M_Char_SoleDark"), TEXT("/Game/Real3D/Materials/M_Char_SoleDark.M_Char_SoleDark") },
			{ TEXT("M_Rana_JacketTrim"), TEXT("/Game/Real3D/Materials/M_Char_RanaJacketTrim.M_Char_RanaJacketTrim") },
			{ TEXT("M_Rana_Jacket"),   TEXT("/Game/Real3D/Materials/M_Char_RanaJacket.M_Char_RanaJacket") },
			{ TEXT("M_Rana_Tee"),      TEXT("/Game/Real3D/Materials/M_Char_RanaTee.M_Char_RanaTee") },
			{ TEXT("M_Rana_Jeans"),    TEXT("/Game/Real3D/Materials/M_Char_RanaJeans.M_Char_RanaJeans") },
			{ TEXT("M_Kishu_JacketTrim"), TEXT("/Game/Real3D/Materials/M_Char_KishuJacketTrim.M_Char_KishuJacketTrim") },
			{ TEXT("M_Kishu_Jacket"),  TEXT("/Game/Real3D/Materials/M_Char_KishuJacket.M_Char_KishuJacket") },
			{ TEXT("M_Kishu_Tee"),     TEXT("/Game/Real3D/Materials/M_Char_KishuTee.M_Char_KishuTee") },
			{ TEXT("M_Kishu_Cargo"),   TEXT("/Game/Real3D/Materials/M_Char_KishuCargo.M_Char_KishuCargo") },
			{ TEXT("M_Kishu_Wrist"),   TEXT("/Game/Real3D/Materials/M_Char_KishuWrist.M_Char_KishuWrist") },
			{ TEXT("M_Kishu_Bag"),     TEXT("/Game/Real3D/Materials/M_Char_KishuBag.M_Char_KishuBag") },
			{ TEXT("M_Kishu_Strap"),   TEXT("/Game/Real3D/Materials/M_Char_KishuStrap.M_Char_KishuStrap") },
			{ TEXT("M_Kishu_HairTie"), TEXT("/Game/Real3D/Materials/M_Char_KishuHairTie.M_Char_KishuHairTie") },
			{ TEXT("M_Char_Buckle"),   TEXT("/Game/Real3D/Materials/M_Char_Buckle.M_Char_Buckle") },
			{ TEXT("M_Char_Belt"),     TEXT("/Game/Real3D/Materials/M_Char_Belt.M_Char_Belt") },
			{ TEXT("M_Char_Shoe"),     TEXT("/Game/Real3D/Materials/M_Char_Shoe.M_Char_Shoe") },
			{ TEXT("M_Char_Sole"),     TEXT("/Game/Real3D/Materials/M_Char_Sole.M_Char_Sole") },
			{ TEXT("M_Kurta_Saffron"), TEXT("/Game/Real3D/Materials/M_Char_Kurta.M_Char_Kurta") },
			{ TEXT("M_Kurta_Pyjama"),  TEXT("/Game/Real3D/Materials/M_Char_Pyjama.M_Char_Pyjama") },
			{ TEXT("M_Saree_Magenta"), TEXT("/Game/Real3D/Materials/M_Char_Saree.M_Char_Saree") },
			{ TEXT("M_Saree_Gold"),    TEXT("/Game/Real3D/Materials/M_Char_SareeGold.M_Char_SareeGold") },
			{ TEXT("M_Saree_Blouse"),  TEXT("/Game/Real3D/Materials/M_Char_Blouse.M_Char_Blouse") },
		};

		TArray<FSkeletalMaterial>& Mats = Skel->GetMaterials();
		int32 Mapped = 0;
		for (int32 i = 0; i < Mats.Num(); ++i)
		{
			const FString SN = Mats[i].MaterialSlotName.ToString();
			for (const auto& KV : SlotMats)
			{
				if (SN.Contains(KV.Key))
				{
					if (UMaterialInterface* MI = LoadObject<UMaterialInterface>(nullptr, KV.Value))
					{
						if (UMaterial* Base = MI->GetMaterial())
						{
							if (!Base->bUsedWithSkeletalMesh)
							{
								Base->bUsedWithSkeletalMesh = true;
								SaveAssetPackage(Base);
							}
						}
						Mats[i].MaterialInterface = MI;
						Mapped++;
						UE_LOG(LogHG, Display, TEXT("[HGAssetFix] %s slot[%d] '%s' -> '%s'"), *Skel->GetName(), i, *SN, *MI->GetName());
					}
					break;
				}
			}
		}
		Skel->Modify();
		const bool bOk = SaveAssetPackage(Skel);

		// Never modify Epic's shared SK_Mannequin skeleton! Only set modes on legacy custom MPFB skeletons.
		bool bSkelOk = true;
		if (USkeleton* Skn = Skel->GetSkeleton(); Skn && Skn->GetName() != TEXT("SK_Mannequin"))
		{
			const FReferenceSkeleton& RefSkel = Skn->GetReferenceSkeleton();
			for (int32 Bi = 0; Bi < RefSkel.GetNum(); ++Bi)
			{
				const FName BN = RefSkel.GetBoneName(Bi);
				const bool bRootOrPelvis = (BN == TEXT("root") || BN == TEXT("pelvis"));
				Skn->SetBoneTranslationRetargetingMode(Bi, bRootOrPelvis ? EBoneTranslationRetargetingMode::Animation : EBoneTranslationRetargetingMode::Skeleton, false);
			}
			Skn->Modify();
			bSkelOk = SaveAssetPackage(Skn);
			UE_LOG(LogHG, Display, TEXT("[HGAssetFix] %s set Skeleton mode on limbs, Animation on root/pelvis (%d bones, saved=%d)"), *Skn->GetName(), RefSkel.GetNum(), bSkelOk ? 1 : 0);
		}
		UE_LOG(LogHG, Display, TEXT("[HGAssetFix] %s mapped=%d/%d saved=%d"), *Skel->GetName(), Mapped, Mats.Num(), bOk ? 1 : 0);
		return bOk && bSkelOk;
	}

	bool FixCharacterAnimBoneLengths(const TCHAR* MeshPath, const TCHAR* AnimFolder)
	{
		USkeletalMesh* Skel = LoadObject<USkeletalMesh>(nullptr, MeshPath);
		if (!Skel || !Skel->GetSkeleton()) return false;
		const FReferenceSkeleton& RefSkel = Skel->GetSkeleton()->GetReferenceSkeleton();
		const TArray<FTransform>& RefPose = RefSkel.GetRefBonePose();
		const int32 NumBones = RefSkel.GetNum();

		// Build exact component-space ref transforms for every bone
		TArray<FTransform> RefCS;
		RefCS.SetNum(NumBones);
		for (int32 i = 0; i < NumBones; ++i)
		{
			const int32 P = RefSkel.GetParentIndex(i);
			RefCS[i] = (P == INDEX_NONE) ? RefPose[i] : (RefPose[i] * RefCS[P]);
		}

		// Self-calibrate orthonormal character basis directly from the skeleton's own anatomy!
		auto GetCSPos = [&](const TCHAR* BN) -> FVector {
			const int32 Idx = RefSkel.FindBoneIndex(BN);
			return Idx != INDEX_NONE ? RefCS[Idx].GetLocation() : FVector::ZeroVector;
		};
		const FVector PelCS  = GetCSPos(TEXT("pelvis"));
		const FVector HeadCS = GetCSPos(TEXT("head"));
		const FVector ThLCS  = GetCSPos(TEXT("thigh_l"));
		const FVector ThRCS  = GetCSPos(TEXT("thigh_r"));
		const FVector FtLCS  = GetCSPos(TEXT("foot_l"));
		const FVector BallCS = GetCSPos(TEXT("ball_l"));
		const FVector UAL_CS = GetCSPos(TEXT("upperarm_l"));
		const FVector LAL_CS = GetCSPos(TEXT("lowerarm_l"));

		const FVector UpAxis   = (HeadCS - PelCS).GetSafeNormal();
		const FVector LeftRaw  = (ThLCS - ThRCS).GetSafeNormal();
		const FVector LeftAxis = (LeftRaw - UpAxis * FVector::DotProduct(LeftRaw, UpAxis)).GetSafeNormal();
		FVector FwdAxis        = FVector::CrossProduct(LeftAxis, UpAxis).GetSafeNormal();
		// Guarantee FwdAxis points toward toes!
		if (FVector::DotProduct(BallCS - FtLCS, FwdAxis) < 0.0f) FwdAxis = -FwdAxis;
		const FVector RightAxis = -LeftAxis;
		// Check which way arm_l hangs in RefPose so arm drop pulls straight down toward -UpAxis!
		const FVector ArmLDir = (LAL_CS - UAL_CS).GetSafeNormal();
		// Verified visually in p1_jhanda_noon.png: positive ArmDropDeg lifted upperarms UP, so negate sign!
		const float ArmDropSign = (FVector::DotProduct(FVector::CrossProduct(FwdAxis, ArmLDir), -UpAxis) >= 0.0f) ? -1.0f : 1.0f;

		UE_LOG(LogHG, Display, TEXT("[HGAssetFix] Basis %s: Up=%s Fwd=%s Right=%s PelZ=%.1f HeadZ=%.1f FtLZ=%.1f ArmDropSign=%.0f"),
			*Skel->GetName(), *UpAxis.ToCompactString(), *FwdAxis.ToCompactString(), *RightAxis.ToCompactString(),
			PelCS.Z, HeadCS.Z, FtLCS.Z, ArmDropSign);

		auto MakeDeltaCS = [&](const FVector& Axis, float Deg) -> FQuat {
			return FQuat(Axis.GetSafeNormal(), FMath::DegreesToRadians(Deg));
		};
		auto WriteClip = [&](UAnimSequence* Seq, const FString& Name, int32 NumFrames,
			TFunctionRef<void(float t, TMap<FName, FQuat>& OutDeltasCS, float& OutPelvisBob)> PoseFn)
		{
			IAnimationDataController& Ctrl = Seq->GetController();
			Ctrl.OpenBracket(FText::FromString(TEXT("Build Clean MPFB Pose")), false);

			TArray<TArray<FVector3f>> AllPos; AllPos.SetNum(NumBones);
			TArray<TArray<FQuat4f>>   AllRot; AllRot.SetNum(NumBones);
			TArray<TArray<FVector3f>> AllScl; AllScl.SetNum(NumBones);
			for (int32 i = 0; i < NumBones; ++i)
			{
				AllPos[i].Reserve(NumFrames);
				AllRot[i].Reserve(NumFrames);
				AllScl[i].Reserve(NumFrames);
			}

			for (int32 f = 0; f < NumFrames; ++f)
			{
				const float t = (NumFrames > 1) ? (float(f) / float(NumFrames - 1)) : 0.0f;
				TMap<FName, FQuat> DeltasCS;
				float PelvisBob = 0.0f;
				PoseFn(t, DeltasCS, PelvisBob);

				// Apply local deltas cleanly in component space keeping exact parent->child bone lengths!
				TArray<FQuat> CurCSRot; CurCSRot.SetNum(NumBones);
				for (int32 i = 0; i < NumBones; ++i)
				{
					const int32 P = RefSkel.GetParentIndex(i);
					const FName BN = RefSkel.GetBoneName(i);
					FQuat LocalDeltaCS = FQuat::Identity;
					if (const FQuat* Found = DeltasCS.Find(BN)) LocalDeltaCS = *Found;

					// Rotate bone's RefCS orientation by LocalDeltaCS, and inherit parent's accumulated delta!
					const FQuat ParentCurCS = (P == INDEX_NONE) ? FQuat::Identity : CurCSRot[P];
					const FQuat ParentRefCS = (P == INDEX_NONE) ? FQuat::Identity : RefCS[P].GetRotation();
					const FQuat ParentAccumDelta = ParentCurCS * ParentRefCS.Inverse();

					const FQuat DesiredCS = ParentAccumDelta * LocalDeltaCS * RefCS[i].GetRotation();
					CurCSRot[i] = DesiredCS;

					const FQuat NewLocalRot = (P == INDEX_NONE) ? DesiredCS : (ParentCurCS.Inverse() * DesiredCS);
					FVector NewLocalPos = RefPose[i].GetTranslation();
					if (BN == TEXT("pelvis") && FMath::Abs(PelvisBob) > 0.001f)
					{
						// Apply bob in character UpAxis transformed into pelvis parent (root) local space
						const FVector BobParent = (P == INDEX_NONE) ? (UpAxis * PelvisBob) : ParentRefCS.UnrotateVector(UpAxis * PelvisBob);
						NewLocalPos += BobParent;
					}
					AllPos[i].Add(FVector3f(NewLocalPos));
					AllRot[i].Add(FQuat4f(NewLocalRot.GetNormalized()));
					AllScl[i].Add(FVector3f(1.0f, 1.0f, 1.0f));
					if (f == 0 && Name.Contains(TEXT("Idle")) && (BN == TEXT("spine_03") || BN == TEXT("clavicle_l") || BN == TEXT("upperarm_l")))
					{
						UE_LOG(LogHG, Display, TEXT("[QCHK] %s/%s: ref=%s new=%s"), *Skel->GetName(), *BN.ToString(),
							*RefPose[i].GetRotation().Rotator().ToCompactString(), *NewLocalRot.Rotator().ToCompactString());
					}
				}
			}

			for (int32 i = 0; i < NumBones; ++i)
			{
				const FName BN = RefSkel.GetBoneName(i);
				Ctrl.SetBoneTrackKeys(BN, AllPos[i], AllRot[i], AllScl[i], false);
			}
			Ctrl.CloseBracket(false);
			Seq->PostEditChange();
			Seq->CacheDerivedDataForCurrentPlatform();
			Seq->WaitOnExistingCompression(true);
			Seq->MarkPackageDirty();
			Seq->Modify();
			SaveAssetPackage(Seq);
			UE_LOG(LogHG, Display, TEXT("[HGAssetFix] CleanClip %s/%s (%d frames, %d bones)"), *Skel->GetName(), *Name, NumFrames, NumBones);
		};

		FAssetRegistryModule& ARM = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
		TArray<FAssetData> Assets;
		ARM.Get().GetAssetsByPath(FName(AnimFolder), Assets, false);

		int32 FixedClips = 0;
		for (const FAssetData& AD : Assets)
		{
			UAnimSequence* Seq = Cast<UAnimSequence>(AD.GetAsset());
			if (!Seq || !Seq->GetDataModel()) continue;
			const FString NM = Seq->GetName();
			const int32 NumKeys = Seq->GetDataModel()->GetNumberOfKeys();
			if (NumKeys <= 1) continue;

			const float FwdSwingSign = (FVector::DotProduct(FVector::CrossProduct(RightAxis, -UpAxis), FwdAxis) >= 0.0f) ? 1.0f : -1.0f;
			// Natural relaxed hanging arms: measure exact MPFB A-pose angle and pull straight down toward -UpAxis!
			const float ArmDropDeg = 32.0f;
			const FQuat DropL = MakeDeltaCS(FwdAxis,  ArmDropSign * ArmDropDeg);
			const FQuat DropR = MakeDeltaCS(FwdAxis, -ArmDropSign * ArmDropDeg);
			if (NM.Contains(TEXT("Idle")))
			{
				WriteClip(Seq, NM, NumKeys, [&](float t, TMap<FName, FQuat>& D, float& Bob) {
					const float Br = FMath::Sin(t * 2.0f * PI);
					D.Add(TEXT("spine_02"),   MakeDeltaCS(RightAxis, FwdSwingSign * (Br * 1.2f)));
					D.Add(TEXT("head"),       MakeDeltaCS(UpAxis,    FMath::Sin(t * 2.0f * PI + 0.7f) * 2.0f));
					D.Add(TEXT("upperarm_l"), MakeDeltaCS(FwdAxis,   ArmDropSign * (ArmDropDeg - Br * 1.2f)));
					D.Add(TEXT("upperarm_r"), MakeDeltaCS(FwdAxis,  -ArmDropSign * (ArmDropDeg - Br * 1.2f)));
					D.Add(TEXT("lowerarm_l"), MakeDeltaCS(RightAxis, FwdSwingSign * 12.0f));
					D.Add(TEXT("lowerarm_r"), MakeDeltaCS(RightAxis, FwdSwingSign * 12.0f));
					Bob = Br * 0.35f;
				});
			}
			else if (NM.Contains(TEXT("Walk")))
			{
				WriteClip(Seq, NM, NumKeys, [&](float t, TMap<FName, FQuat>& D, float& Bob) {
					const float Ph = t * 2.0f * PI;
					const float Sw = FMath::Sin(Ph);
					const float SwR = -Sw;
					const float KneeL = FMath::Max(0.0f, -FMath::Cos(Ph)) * 30.0f;
					const float KneeR = FMath::Max(0.0f,  FMath::Cos(Ph)) * 30.0f;
					D.Add(TEXT("thigh_l"),    MakeDeltaCS(RightAxis,  FwdSwingSign * Sw * 22.0f));
					D.Add(TEXT("thigh_r"),    MakeDeltaCS(RightAxis,  FwdSwingSign * SwR * 22.0f));
					D.Add(TEXT("calf_l"),     MakeDeltaCS(RightAxis, -FwdSwingSign * KneeL));
					D.Add(TEXT("calf_r"),     MakeDeltaCS(RightAxis, -FwdSwingSign * KneeR));
					// Compose relaxed arm drop FIRST, then natural forward/back walk swing!
					D.Add(TEXT("upperarm_l"), MakeDeltaCS(RightAxis,  FwdSwingSign * SwR * 18.0f) * DropL);
					D.Add(TEXT("upperarm_r"), MakeDeltaCS(RightAxis,  FwdSwingSign * Sw  * 18.0f) * DropR);
					D.Add(TEXT("lowerarm_l"), MakeDeltaCS(RightAxis,  FwdSwingSign * (14.0f + FMath::Max(0.0f, SwR) * 16.0f)));
					D.Add(TEXT("lowerarm_r"), MakeDeltaCS(RightAxis,  FwdSwingSign * (14.0f + FMath::Max(0.0f, Sw)  * 16.0f)));
					D.Add(TEXT("spine_01"),   MakeDeltaCS(RightAxis,  FwdSwingSign * 2.5f));
					Bob = FMath::Abs(FMath::Cos(Ph)) * 2.0f - 1.0f;
				});
			}
			else if (NM.Contains(TEXT("Jog")))
			{
				WriteClip(Seq, NM, NumKeys, [&](float t, TMap<FName, FQuat>& D, float& Bob) {
					const float Ph = t * 2.0f * PI;
					const float Sw = FMath::Sin(Ph);
					const float SwR = -Sw;
					const float KneeL = 8.0f + FMath::Max(0.0f, -FMath::Cos(Ph)) * 44.0f;
					const float KneeR = 8.0f + FMath::Max(0.0f,  FMath::Cos(Ph)) * 44.0f;
					D.Add(TEXT("thigh_l"),    MakeDeltaCS(RightAxis,  FwdSwingSign * Sw * 30.0f));
					D.Add(TEXT("thigh_r"),    MakeDeltaCS(RightAxis,  FwdSwingSign * SwR * 30.0f));
					D.Add(TEXT("calf_l"),     MakeDeltaCS(RightAxis, -FwdSwingSign * KneeL));
					D.Add(TEXT("calf_r"),     MakeDeltaCS(RightAxis, -FwdSwingSign * KneeR));
					D.Add(TEXT("upperarm_l"), MakeDeltaCS(RightAxis,  FwdSwingSign * SwR * 28.0f) * DropL);
					D.Add(TEXT("upperarm_r"), MakeDeltaCS(RightAxis,  FwdSwingSign * Sw  * 28.0f) * DropR);
					D.Add(TEXT("lowerarm_l"), MakeDeltaCS(RightAxis,  FwdSwingSign * 48.0f));
					D.Add(TEXT("lowerarm_r"), MakeDeltaCS(RightAxis,  FwdSwingSign * 48.0f));
					D.Add(TEXT("spine_01"),   MakeDeltaCS(RightAxis,  FwdSwingSign * 6.0f));
					Bob = FMath::Abs(FMath::Cos(Ph)) * 3.0f - 1.5f;
				});
			}
			else if (NM.Contains(TEXT("Jump")) || NM.Contains(TEXT("Fall")))
			{
				WriteClip(Seq, NM, NumKeys, [&](float t, TMap<FName, FQuat>& D, float& Bob) {
					const float Br = FMath::Sin(t * 2.0f * PI);
					D.Add(TEXT("thigh_l"),    MakeDeltaCS(RightAxis,  FwdSwingSign * 22.0f));
					D.Add(TEXT("thigh_r"),    MakeDeltaCS(RightAxis,  FwdSwingSign * 10.0f));
					D.Add(TEXT("calf_l"),     MakeDeltaCS(RightAxis, -FwdSwingSign * 38.0f));
					D.Add(TEXT("calf_r"),     MakeDeltaCS(RightAxis, -FwdSwingSign * 24.0f));
					D.Add(TEXT("upperarm_l"), MakeDeltaCS(FwdAxis,  ArmDropSign * (14.0f + Br * 4.0f)));
					D.Add(TEXT("upperarm_r"), MakeDeltaCS(FwdAxis, -ArmDropSign * (14.0f + Br * 4.0f)));
					D.Add(TEXT("lowerarm_l"), MakeDeltaCS(RightAxis,  FwdSwingSign * 28.0f));
					D.Add(TEXT("lowerarm_r"), MakeDeltaCS(RightAxis,  FwdSwingSign * 28.0f));
				});
			}
			else if (NM.Contains(TEXT("Death")))
			{
				WriteClip(Seq, NM, NumKeys, [&](float t, TMap<FName, FQuat>& D, float& Bob) {
					const float E = FMath::SmoothStep(0.0f, 0.7f, t);
					D.Add(TEXT("pelvis"),     MakeDeltaCS(RightAxis,  FwdSwingSign * (E * 88.0f)));
					D.Add(TEXT("upperarm_l"), MakeDeltaCS(FwdAxis,  ArmDropSign * ArmDropDeg));
					D.Add(TEXT("upperarm_r"), MakeDeltaCS(FwdAxis, -ArmDropSign * ArmDropDeg));
					Bob = -E * 72.0f;
				});
			}
			FixedClips++;
		}
		return FixedClips > 0;
	}
}
#endif

int32 UHGAssetFixCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	UE_LOG(LogHG, Display, TEXT("=== HGAssetFixCommandlet START ==="));
	bool bAllOk = true;
	bAllOk &= FixVehiclePhysicsAsset(
		TEXT("/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw.SK_AutoRickshaw"),
		TEXT("/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw_PhysicsAsset"),
		TEXT("/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw_PhysicsAsset.SK_AutoRickshaw_PhysicsAsset"),
		TEXT("SK_AutoRickshaw_PhysicsAsset"), FVector(224.0f, 132.0f, 120.0f), 102.0f);
	bAllOk &= FixVehiclePhysicsAsset(
		TEXT("/Game/Vehicles/SK_Bike/SK_Bike/SkeletalMeshes/SK_Bike.SK_Bike"),
		TEXT("/Game/Vehicles/SK_Bike/SK_Bike/SkeletalMeshes/SK_Bike_PhysicsAsset"),
		TEXT("/Game/Vehicles/SK_Bike/SK_Bike/SkeletalMeshes/SK_Bike_PhysicsAsset.SK_Bike_PhysicsAsset"),
		TEXT("SK_Bike_PhysicsAsset"), FVector(168.0f, 44.0f, 72.0f), 78.0f);
	bAllOk &= FixVehiclePhysicsAsset(
		TEXT("/Game/Vehicles/SK_DamodarSUV/SK_DamodarSUV/SkeletalMeshes/SK_DamodarSUV.SK_DamodarSUV"),
		TEXT("/Game/Vehicles/SK_DamodarSUV/SK_DamodarSUV/SkeletalMeshes/SK_DamodarSUV_PhysicsAsset"),
		TEXT("/Game/Vehicles/SK_DamodarSUV/SK_DamodarSUV/SkeletalMeshes/SK_DamodarSUV_PhysicsAsset.SK_DamodarSUV_PhysicsAsset"),
		TEXT("SK_DamodarSUV_PhysicsAsset"), FVector(390.0f, 178.0f, 120.0f), 112.0f);
	bAllOk &= FixVehiclePhysicsAsset(
		TEXT("/Game/Vehicles/SK_PoliceCruiser/SK_PoliceCruiser/SkeletalMeshes/SK_PoliceCruiser.SK_PoliceCruiser"),
		TEXT("/Game/Vehicles/SK_PoliceCruiser/SK_PoliceCruiser/SkeletalMeshes/SK_PoliceCruiser_PhysicsAsset"),
		TEXT("/Game/Vehicles/SK_PoliceCruiser/SK_PoliceCruiser/SkeletalMeshes/SK_PoliceCruiser_PhysicsAsset.SK_PoliceCruiser_PhysicsAsset"),
		TEXT("SK_PoliceCruiser_PhysicsAsset"), FVector(390.0f, 178.0f, 120.0f), 112.0f);
	bAllOk &= FixVehiclePhysicsAsset(
		TEXT("/Game/Vehicles/SK_JheelBus/SK_JheelBus/SkeletalMeshes/SK_JheelBus.SK_JheelBus"),
		TEXT("/Game/Vehicles/SK_JheelBus/SK_JheelBus/SkeletalMeshes/SK_JheelBus_PhysicsAsset"),
		TEXT("/Game/Vehicles/SK_JheelBus/SK_JheelBus/SkeletalMeshes/SK_JheelBus_PhysicsAsset.SK_JheelBus_PhysicsAsset"),
		TEXT("SK_JheelBus_PhysicsAsset"), FVector(790.0f, 224.0f, 210.0f), 172.0f);
	bAllOk &= FixCharacterMaterials(TEXT("/Game/Real3D/Characters/SK_Rana_Verma/SK_Rana_Verma.SK_Rana_Verma"), true);
	bAllOk &= FixCharacterMaterials(TEXT("/Game/Real3D/Characters/SK_Kishu/SK_Kishu.SK_Kishu"), false);
	bAllOk &= FixCharacterMaterials(TEXT("/Game/Real3D/Characters/SK_NPC_Kurta/SK_NPC_Kurta.SK_NPC_Kurta"), false);
	bAllOk &= FixCharacterMaterials(TEXT("/Game/Real3D/Characters/SK_NPC_Saree/SK_NPC_Saree.SK_NPC_Saree"), false);
	if (Params.Contains(TEXT("RebuildProceduralAnims")))
	{
		bAllOk &= FixCharacterAnimBoneLengths(TEXT("/Game/Real3D/Characters/SK_Rana_Verma/SK_Rana_Verma.SK_Rana_Verma"), TEXT("/Game/Real3D/Characters/Anims/SK_Rana_Verma"));
		bAllOk &= FixCharacterAnimBoneLengths(TEXT("/Game/Real3D/Characters/SK_Kishu/SK_Kishu.SK_Kishu"), TEXT("/Game/Real3D/Characters/Anims/SK_Kishu"));
		bAllOk &= FixCharacterAnimBoneLengths(TEXT("/Game/Real3D/Characters/SK_NPC_Kurta/SK_NPC_Kurta.SK_NPC_Kurta"), TEXT("/Game/Real3D/Characters/Anims/SK_NPC_Kurta"));
		bAllOk &= FixCharacterAnimBoneLengths(TEXT("/Game/Real3D/Characters/SK_NPC_Saree/SK_NPC_Saree.SK_NPC_Saree"), TEXT("/Game/Real3D/Characters/Anims/SK_NPC_Saree"));
	}
	else
	{
		UE_LOG(LogHG, Display, TEXT("[HGAssetFix] Skipping procedural anim overwrite (preserving real IK-retargeted animations)."));
	}
	UE_LOG(LogHG, Display, TEXT("=== HGAssetFixCommandlet DONE ok=%d ==="), bAllOk ? 1 : 0);
	return bAllOk ? 0 : 1;
#else
	return 0;
#endif
}
