// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGPlayerCharacter.h"
#include "HazaribaghGaliz.h"
#include "HGCityDataSubsystem.h"
#include "HGEnvironmentSubsystem.h"
#include "HGGameInstance.h"
#include "HGOllamaDialogueSubsystem.h"
#include "HGPedestrianNPC.h"
#include "HGPedestrianSubsystem.h"
#include "HGPlayerController.h"
#include "HGRadioSubsystem.h"
#include "HGStorySubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

AHGPlayerCharacter::AHGPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(38.0f, 92.0f);
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	Move->JumpZVelocity = 480.0f;
	Move->AirControl = 0.35f;
	Move->MaxWalkSpeed = 420.0f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 340.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 45.0f, 75.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.0f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	BuildCharacterMeshRig();
}

void AHGPlayerCharacter::BuildCharacterMeshRig()
{
	// Pure blocky voxel humanoid limbs built exclusively from cubes (zero cylinders or spheres)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CubeAsset = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;

	auto MakeBlock = [this, CubeAsset](const TCHAR* Name, USceneComponent* Parent, const FVector& RelLoc, const FVector& Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetRelativeLocation(RelLoc);
		Comp->SetRelativeScale3D(Scale);
		if (CubeAsset) Comp->SetStaticMesh(CubeAsset);
		return Comp;
	};

	JacketTorsoMesh = MakeBlock(TEXT("VoxelTorsoMesh"), RootComponent, FVector(0.0f, 0.0f, 4.0f), FVector(0.26f, 0.44f, 0.56f));
	HeadMesh        = MakeBlock(TEXT("VoxelHeadMesh"),  RootComponent, FVector(0.0f, 0.0f, 49.0f), FVector(0.30f, 0.30f, 0.30f));
	HairCapMesh     = MakeBlock(TEXT("VoxelHairMesh"),  RootComponent, FVector(-1.0f, 0.0f, 66.0f), FVector(0.32f, 0.32f, 0.08f));

	LeftArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftArmPivot"));
	LeftArmPivot->SetupAttachment(RootComponent);
	LeftArmPivot->SetRelativeLocation(FVector(0.0f, -32.0f, 28.0f));
	LeftArmMesh = MakeBlock(TEXT("VoxelLeftArm"), LeftArmPivot, FVector(0.0f, 0.0f, -24.0f), FVector(0.20f, 0.18f, 0.52f));

	RightArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightArmPivot"));
	RightArmPivot->SetupAttachment(RootComponent);
	RightArmPivot->SetRelativeLocation(FVector(0.0f, 32.0f, 28.0f));
	RightArmMesh = MakeBlock(TEXT("VoxelRightArm"), RightArmPivot, FVector(0.0f, 0.0f, -24.0f), FVector(0.20f, 0.18f, 0.52f));

	LeftLegPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftLegPivot"));
	LeftLegPivot->SetupAttachment(RootComponent);
	LeftLegPivot->SetRelativeLocation(FVector(0.0f, -11.0f, -24.0f));
	LeftLegMesh = MakeBlock(TEXT("VoxelLeftLeg"), LeftLegPivot, FVector(0.0f, 0.0f, -31.0f), FVector(0.22f, 0.20f, 0.62f));

	RightLegPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightLegPivot"));
	RightLegPivot->SetupAttachment(RootComponent);
	RightLegPivot->SetRelativeLocation(FVector(0.0f, 11.0f, -24.0f));
	RightLegMesh = MakeBlock(TEXT("VoxelRightLeg"), RightLegPivot, FVector(0.0f, 0.0f, -31.0f), FVector(0.22f, 0.20f, 0.62f));

	StunnerPropMesh = MakeBlock(TEXT("VoxelStunnerProp"), RightArmPivot, FVector(22.0f, 0.0f, -42.0f), FVector(0.46f, 0.10f, 0.12f));

	// Readable blocky voxel face features & shoes (unscaled children on RootComponent/Pivots)
	FaceEyeWhiteL = MakeBlock(TEXT("PlayerEyeWhiteL"), RootComponent, FVector(15.2f, -6.0f, 51.0f), FVector(0.02f, 0.06f, 0.036f));
	FaceEyeWhiteR = MakeBlock(TEXT("PlayerEyeWhiteR"), RootComponent, FVector(15.2f,  6.0f, 51.0f), FVector(0.02f, 0.06f, 0.036f));
	FacePupilL    = MakeBlock(TEXT("PlayerPupilL"),    RootComponent, FVector(15.6f, -5.6f, 51.0f), FVector(0.02f, 0.032f, 0.032f));
	FacePupilR    = MakeBlock(TEXT("PlayerPupilR"),    RootComponent, FVector(15.6f,  5.6f, 51.0f), FVector(0.02f, 0.032f, 0.032f));
	FaceBrowL     = MakeBlock(TEXT("PlayerBrowL"),     RootComponent, FVector(15.5f, -6.0f, 54.8f), FVector(0.02f, 0.066f, 0.018f));
	FaceBrowR     = MakeBlock(TEXT("PlayerBrowR"),     RootComponent, FVector(15.5f,  6.0f, 54.8f), FVector(0.02f, 0.066f, 0.018f));
	FaceNoseMesh  = MakeBlock(TEXT("PlayerNose"),      RootComponent, FVector(16.0f,  0.0f, 47.0f), FVector(0.03f, 0.035f, 0.042f));
	FaceMouthMesh = MakeBlock(TEXT("PlayerMouth"),     RootComponent, FVector(15.4f,  0.0f, 41.8f), FVector(0.02f, 0.088f, 0.020f));
	LeftShoeMesh  = MakeBlock(TEXT("PlayerLeftShoe"),  LeftLegPivot,  FVector(3.0f,   0.0f, -59.0f), FVector(0.28f, 0.21f, 0.10f));
	RightShoeMesh = MakeBlock(TEXT("PlayerRightShoe"), RightLegPivot, FVector(3.0f,   0.0f, -59.0f), FVector(0.28f, 0.21f, 0.10f));

	MuzzleFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BijliMuzzleFlash"));
	MuzzleFlashLight->SetupAttachment(RightArmPivot);
	MuzzleFlashLight->SetRelativeLocation(FVector(52.0f, 0.0f, -40.0f));
	MuzzleFlashLight->SetLightColor(FLinearColor(0.25f, 0.85f, 1.0f));
	MuzzleFlashLight->SetAttenuationRadius(1100.0f);
	MuzzleFlashLight->SetIntensity(0.0f);
}

void AHGPlayerCharacter::TintVoxelLimb(UStaticMeshComponent* Comp, const FLinearColor& Color)
{
	if (!Comp) return;
	if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Voxel/Materials/MV_CharacterBlock.MV_CharacterBlock")))
	{
		if (UMaterialInstanceDynamic* Dyn = Comp->CreateAndSetMaterialInstanceDynamicFromMaterial(0, BaseMat))
		{
			Dyn->SetVectorParameterValue(TEXT("BlockTint"), Color);
		}
	}
}

bool AHGPlayerCharacter::IsUsingBlockyHumanoidRig() const
{
	if (!JacketTorsoMesh || !HeadMesh || !LeftArmMesh || !RightArmMesh || !LeftLegMesh || !RightLegMesh)
	{
		return false;
	}
	const UStaticMesh* TorsoSM = JacketTorsoMesh->GetStaticMesh();
	const UStaticMesh* HeadSM = HeadMesh->GetStaticMesh();
	const FString TorsoName = TorsoSM ? TorsoSM->GetName() : TEXT("");
	const FString HeadName = HeadSM ? HeadSM->GetName() : TEXT("");
	return TorsoName.Contains(TEXT("Cube")) && HeadName.Contains(TEXT("Cube"));
}

void AHGPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Iconic Rana Verma palette: cobalt-slate jacket, warm skin, dark hair, indigo sleeves & dark jeans
	TintVoxelLimb(JacketTorsoMesh, FLinearColor(0.14f, 0.34f, 0.64f));
	TintVoxelLimb(HeadMesh,        FLinearColor(0.78f, 0.56f, 0.40f));
	TintVoxelLimb(HairCapMesh,     FLinearColor(0.07f, 0.06f, 0.05f));
	TintVoxelLimb(LeftArmMesh,     FLinearColor(0.18f, 0.40f, 0.72f));
	TintVoxelLimb(RightArmMesh,    FLinearColor(0.18f, 0.40f, 0.72f));
	TintVoxelLimb(LeftLegMesh,     FLinearColor(0.12f, 0.14f, 0.20f));
	TintVoxelLimb(RightLegMesh,    FLinearColor(0.12f, 0.14f, 0.20f));
	TintVoxelLimb(LeftShoeMesh,    FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(RightShoeMesh,   FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(FaceEyeWhiteL,   FLinearColor(0.95f, 0.96f, 0.98f));
	TintVoxelLimb(FaceEyeWhiteR,   FLinearColor(0.95f, 0.96f, 0.98f));
	TintVoxelLimb(FacePupilL,      FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(FacePupilR,      FLinearColor(0.05f, 0.05f, 0.06f));
	TintVoxelLimb(FaceBrowL,       FLinearColor(0.06f, 0.05f, 0.05f));
	TintVoxelLimb(FaceBrowR,       FLinearColor(0.06f, 0.05f, 0.05f));
	TintVoxelLimb(FaceNoseMesh,    FLinearColor(0.68f, 0.46f, 0.31f));
	TintVoxelLimb(FaceMouthMesh,   FLinearColor(0.48f, 0.22f, 0.18f));
	TintVoxelLimb(StunnerPropMesh, FLinearColor(0.10f, 0.12f, 0.15f));

	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		CashINR = GI->PlayerCashINR;
	}
}

void AHGPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (StunnerPropMesh)
	{
		StunnerPropMesh->SetVisibility(bUseBijliStunner && !CurrentVehicle.IsValid());
	}
	if (MuzzleFlashTimer > 0.0f)
	{
		MuzzleFlashTimer -= DeltaTime;
		if (MuzzleFlashLight) MuzzleFlashLight->SetIntensity(MuzzleFlashTimer > 0.0f ? 2800.0f : 0.0f);
	}

	// Blocky walk/run swing animation for arms and legs around shoulder/hip pivots
	const float Speed2D = GetVelocity().Size2D();
	float TargetSwing = 0.0f;
	if (Speed2D > 12.0f)
	{
		WalkAnimPhase += DeltaTime * FMath::Clamp(Speed2D * 0.028f, 4.0f, 12.5f);
		const float Amp = FMath::Clamp(Speed2D / 420.0f, 0.30f, 1.0f) * 38.0f;
		TargetSwing = FMath::Sin(WalkAnimPhase) * Amp;
	}
	else
	{
		WalkAnimPhase = 0.0f;
	}

	const auto SetPivotPitch = [DeltaTime](USceneComponent* Pivot, float TargetPitch)
	{
		if (!Pivot) return;
		const float NewPitch = FMath::FInterpTo(Pivot->GetRelativeRotation().Pitch, TargetPitch, DeltaTime, 14.0f);
		Pivot->SetRelativeRotation(FRotator(NewPitch, 0.0f, 0.0f));
	};

	SetPivotPitch(LeftLegPivot,  TargetSwing);
	SetPivotPitch(RightLegPivot, -TargetSwing);
	SetPivotPitch(LeftArmPivot,  -TargetSwing * 0.85f);
	SetPivotPitch(RightArmPivot, bUseBijliStunner ? (12.0f + TargetSwing * 0.35f) : (TargetSwing * 0.85f));
}

void AHGPlayerCharacter::MoveInput(const FVector2D& Axis)
{
	if (!Controller || Axis.IsNearlyZero()) return;

	const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	const FVector ForwardDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardDir, Axis.Y);
	AddMovementInput(RightDir, Axis.X);
}

void AHGPlayerCharacter::LookInput(const FVector2D& Axis)
{
	float Sens = 1.0f;
	float Invert = 1.0f;
	if (const UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		Sens = GI->UserSettings.MouseSensitivity;
		Invert = GI->UserSettings.bInvertY ? -1.0f : 1.0f;
	}
	AddControllerYawInput(Axis.X * Sens);
	AddControllerPitchInput(Axis.Y * Sens * Invert);
}

void AHGPlayerCharacter::SetSprinting(bool bSprint)
{
	GetCharacterMovement()->MaxWalkSpeed = bSprint ? 680.0f : 420.0f;
}

void AHGPlayerCharacter::ToggleWeapon()
{
	bUseBijliStunner = !bUseBijliStunner;
}

void AHGPlayerCharacter::PerformPrimaryAttack()
{
	UWorld* World = GetWorld();
	if (!World) return;

	const float Now = World->GetTimeSeconds();
	const float Cooldown = bUseBijliStunner ? 0.35f : 0.45f;
	if (Now - LastAttackTime < Cooldown) return;
	LastAttackTime = Now;

	const FVector Start = FollowCamera ? FollowCamera->GetComponentLocation() : GetActorLocation() + FVector(0, 0, 50);
	const FVector Dir = FollowCamera ? FollowCamera->GetForwardVector() : GetActorForwardVector();
	const float Range = bUseBijliStunner ? 3600.0f : 230.0f;
	const FVector End = Start + Dir * Range;

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params);

	if (bUseBijliStunner)
	{
		const FVector Muzzle = GetActorLocation() + GetActorForwardVector() * 45.0f + FVector(0, 0, 22.0f);
		const FVector VisualEnd = bHit ? Hit.ImpactPoint : End;
		DrawDebugLine(World, Muzzle, VisualEnd, FColor(70, 210, 255), false, 0.14f, 0, 3.0f);
		MuzzleFlashTimer = 0.14f;
		if (MuzzleFlashLight) MuzzleFlashLight->SetIntensity(3200.0f);

		if (UGameInstance* GI = GetGameInstance())
		{
			if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
			{
				if (USoundWave* Zap = Radio->LoadSoundWaveFromWavFile(TEXT("Audio/SFX_Bijli_Stun.wav")))
				{
					UGameplayStatics::PlaySoundAtLocation(this, Zap, Muzzle, 0.65f);
				}
			}
		}

		// Discharge alerts nearby pedestrians & Wanted Director
		if (UHGPedestrianSubsystem* PedSys = World->GetSubsystem<UHGPedestrianSubsystem>())
		{
			PedSys->BroadcastDangerPanic(GetActorLocation(), 2500.0f);
		}
		if (UHGWantedDirectorSubsystem* Wanted = World->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ReportCrime(TEXT("Bijli Stunner Discharge"), GetActorLocation(), this, 1);
		}
	}

	if (bHit && Hit.GetActor())
	{
		if (AHGPedestrianNPC* NPC = Cast<AHGPedestrianNPC>(Hit.GetActor()))
		{
			NPC->ApplyStunDamage(bUseBijliStunner ? 55.0f : 40.0f, this);
			if (!bUseBijliStunner)
			{
				if (UGameInstance* GI = GetGameInstance())
				{
					if (UHGRadioSubsystem* Radio = GI->GetSubsystem<UHGRadioSubsystem>())
					{
						if (USoundWave* HitSfx = Radio->LoadSoundWaveFromWavFile(TEXT("Audio/SFX_Melee_Hit.wav")))
						{
							UGameplayStatics::PlaySoundAtLocation(this, HitSfx, Hit.ImpactPoint, 0.7f);
						}
					}
				}
			}
		}
	}
}

void AHGPlayerCharacter::TryInteractOrTalk()
{
	UWorld* World = GetWorld();
	if (!World) return;

	TArray<AActor*> Peds;
	UGameplayStatics::GetAllActorsOfClass(World, AHGPedestrianNPC::StaticClass(), Peds);

	AHGPedestrianNPC* BestNPC = nullptr;
	float BestDistSq = 600.0f * 600.0f;
	for (AActor* A : Peds)
	{
		AHGPedestrianNPC* Ped = Cast<AHGPedestrianNPC>(A);
		if (!Ped || Ped->IsStunned()) continue;
		const float D2 = FVector::DistSquared(GetActorLocation(), Ped->GetActorLocation());
		if (D2 < BestDistSq)
		{
			BestDistSq = D2;
			BestNPC = Ped;
		}
	}

	if (!BestNPC)
	{
		if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetController()))
		{
			PC->ShowToastBanner(TEXT("No Hazaribagh NPC nearby to talk to."));
		}
		return;
	}

	// Notify StorySubsystem in case current mission stage is TalkNPC
	if (UHGStorySubsystem* Story = World->GetSubsystem<UHGStorySubsystem>())
	{
		Story->NotifyTalkedToNPC(BestNPC->GetNpcId());
	}

	// Trigger async Ollama Hinglish reply (never blocks Game Thread)
	FString District = TEXT("Hazaribagh");
	if (UHGCityDataSubsystem* City = World->GetSubsystem<UHGCityDataSubsystem>())
	{
		District = City->GetNearestDistrictName(GetActorLocation());
	}
	int32 Stars = 0;
	if (UHGWantedDirectorSubsystem* Wanted = World->GetSubsystem<UHGWantedDirectorSubsystem>())
	{
		Stars = Wanted->GetWantedStars();
	}
	int32 Hour = 10;
	if (UHGEnvironmentSubsystem* Env = World->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Hour = FMath::FloorToInt(Env->GetTimeOfDay());
	}

	if (UHGOllamaDialogueSubsystem* Ollama = GetGameInstance()->GetSubsystem<UHGOllamaDialogueSubsystem>())
	{
		if (AHGPlayerController* PC = Cast<AHGPlayerController>(GetController()))
		{
			PC->ShowToastBanner(FString::Printf(TEXT("Asking %s..."), *BestNPC->GetDisplayName()));
		}
		Ollama->RequestNPCDialogue(BestNPC->GetNpcId(), BestNPC->GetDisplayName(), BestNPC->GetNpcRole(),
			TEXT("Bhai, Hazaribagh ka kya haal hai abhi?"), District, Stars, Hour);
	}
}

void AHGPlayerCharacter::TryEnterNearestVehicle()
{
	UWorld* World = GetWorld();
	if (!World) return;

	TArray<AActor*> Vehicles;
	UGameplayStatics::GetAllActorsOfClass(World, AHGVehicleBase::StaticClass(), Vehicles);

	AHGVehicleBase* BestVeh = nullptr;
	float BestDistSq = 480.0f * 480.0f;
	for (AActor* A : Vehicles)
	{
		AHGVehicleBase* V = Cast<AHGVehicleBase>(A);
		if (!V || V->HasPlayerDriver()) continue;
		const float D2 = FVector::DistSquared(GetActorLocation(), V->GetActorLocation());
		if (D2 < BestDistSq)
		{
			BestDistSq = D2;
			BestVeh = V;
		}
	}

	if (BestVeh)
	{
		BestVeh->TryEnterVehicle(this);
	}
}

void AHGPlayerCharacter::OnEnteredVehicle(AHGVehicleBase* Vehicle)
{
	CurrentVehicle = Vehicle;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
	AttachToActor(Vehicle, FAttachmentTransformRules::KeepWorldTransform);
}

void AHGPlayerCharacter::OnExitedVehicle(const FVector& ExitLocation)
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	CurrentVehicle.Reset();
	SetActorLocation(ExitLocation, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void AHGPlayerCharacter::ApplyPlayerDamage(float Amount)
{
	if (Armor > 0.0f)
	{
		const float Absorbed = FMath::Min(Armor, Amount * 0.65f);
		Armor -= Absorbed;
		Amount -= Absorbed;
	}
	Health = FMath::Max(0.0f, Health - Amount);

	if (Health <= 0.0f)
	{
		// Respawn cleanly at Jhanda Chowk / Boddom Bazar clinic without gore
		RestoreFullHealth();
		if (UHGWantedDirectorSubsystem* Wanted = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
		{
			Wanted->ClearWantedLevel();
		}
		if (UHGStorySubsystem* Story = GetWorld()->GetSubsystem<UHGStorySubsystem>())
		{
			Story->NotifyPlayerKnockedOut();
		}
		if (UHGCityDataSubsystem* City = GetWorld()->GetSubsystem<UHGCityDataSubsystem>())
		{
			bool bFound = false;
			FVector SafeLoc = City->GetLandmarkLocation(TEXT("Jhanda Chowk"), bFound);
			if (bFound)
			{
				SetActorLocation(SafeLoc + FVector(0, 0, 120), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
}

void AHGPlayerCharacter::RestoreFullHealth()
{
	Health = MaxHealth;
	Armor = 50.0f;
}

void AHGPlayerCharacter::AddCashINR(int32 DeltaINR)
{
	CashINR = FMath::Max(0, CashINR + DeltaINR);
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		GI->PlayerCashINR = CashINR;
	}
}
