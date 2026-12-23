// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGReelDirector.h"
#include "HazaribaghGaliz.h"
#include "HGCityLoader.h"
#include "HGEnvironmentSubsystem.h"
#include "HGVehicleBase.h"
#include "HGWantedDirectorSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	constexpr int32 ReelFps = 30;
	enum class EMove : uint8 { Path, Walk, SkyCar, FollowAuto, LeadAuto, FollowPolice, LeadPolice };
	bool IsPolice(EMove M) { return M == EMove::FollowPolice || M == EMove::LeadPolice; }

	// Positions in metres on the real map (x = east, y = south), angles in degrees
	struct FShot
	{
		EMove Move; float Sec; float Warm; float H0, H1; EHGWeatherType Weather;
		FVector P0, P1; FRotator R0, R1; float Fov; FVector PawnM;
	};

	const TArray<FShot>& Shots()
	{
		static const TArray<FShot> S = {
			// 0 neon street, low and fast
			{ EMove::Path, 4, 8, 19.7f, 19.7f, EHGWeatherType::Clear, {-525,112,2.0}, {-460,135,2.4}, {5,19.4,0}, {5,19.4,0}, 64, {-450,160,1} },
			// 1 crane up from the street above the roofs
			{ EMove::Path, 6, 4, 19.8f, 19.8f, EHGWeatherType::Clear, {-455,137,3.4}, {-395,158,58}, {4,19.4,0}, {-13,22,0}, 64, {-420,170,1} },
			// 2 right behind a flying car
			{ EMove::SkyCar, 5, 4, 20.0f, 20.0f, EHGWeatherType::Clear, {-430,60,50}, {}, {}, {}, 66, {-380,170,1} },
			// 3 day turns into neon night
			{ EMove::Path, 6, 4, 16.8f, 20.4f, EHGWeatherType::Clear, {-600,40,46}, {-565,52,44}, {-9,22,0}, {-7,20,0}, 64, {-450,160,1} },
			// 4 Hazaribagh Jheel at sunset, low over the water
			{ EMove::Path, 8, 4, 17.55f, 17.8f, EHGWeatherType::Clear, {25,-1450,5}, {-20,-1760,9}, {0,-92,0}, {-2,-100,0}, 68, {70,-1600,1} },
			// 5 Jheel from above
			{ EMove::Path, 6, 4, 17.3f, 17.6f, EHGWeatherType::Clear, {230,-1420,120}, {330,-1700,130}, {-24,-128,0}, {-24,-165,0}, 68, {60,-1500,1} },
			// 6 Jheel at night, from the bank
			{ EMove::Path, 4, 4, 20.6f, 20.6f, EHGWeatherType::Clear, {-60,-1700,3}, {-40,-1690,4}, {6,-20,0}, {8,15,0}, 68, {-100,-1690,1} },
			// 7 behind an auto in real traffic
			{ EMove::FollowAuto, 5, 9, 19.6f, 19.6f, EHGWeatherType::Clear, {-400,155,3}, {}, {}, {}, 66, {-400,175,1} },
			// 8 in front of an auto, looking back at it
			{ EMove::LeadAuto, 4, 5, 18.6f, 18.6f, EHGWeatherType::Clear, {-400,155,3}, {}, {}, {}, 60, {-400,175,1} },
			// 9 police chase from behind
			{ EMove::FollowPolice, 5, 10, 20.0f, 20.0f, EHGWeatherType::Clear, {-300,190,3}, {}, {}, {}, 66, {-330,184,1} },
			// 10 police chase from the front
			{ EMove::LeadPolice, 4, 8, 20.0f, 20.0f, EHGWeatherType::Clear, {-300,190,3}, {}, {}, {}, 60, {-330,184,1} },
			// 11 the hero walks towards the camera
			{ EMove::Walk, 4, 4, 19.6f, 19.6f, EHGWeatherType::Clear, {}, {}, {}, {}, 58, {-500,125.8,1} },
			// 12 monsoon rain
			{ EMove::Path, 4, 6, 19.9f, 19.9f, EHGWeatherType::Rain, {-296,178,2.2}, {-283,118,2.6}, {5,-77,0}, {5,-77,0}, 64, {-300,140,1} },
			// 13 straight down on a crossing
			{ EMove::Path, 4, 6, 19.4f, 19.4f, EHGWeatherType::Clear, {-292,195,52}, {-292,195,34}, {-88,0,0}, {-88,40,0}, 64, {-320,215,1} },
			// 14 lying at the roadside while traffic rushes past
			{ EMove::Path, 4, 7, 19.5f, 19.5f, EHGWeatherType::Clear, {-402,158.5,0.7}, {-401,159,0.8}, {9,186,0}, {9,190,0}, 66, {-440,170,1} },
			// 15 Bara Bazar in the evening
			{ EMove::Path, 4, 5, 18.4f, 18.4f, EHGWeatherType::Clear, {-600,55.4,2.2}, {-560,55.4,2.8}, {5,0,0}, {5,0,0}, 64, {-575,70,1} },
			// 16 golden hour over the main road
			{ EMove::Path, 4, 5, 17.45f, 17.6f, EHGWeatherType::Clear, {-315,310,9}, {-296,220,14}, {-4,-79,0}, {-6,-79,0}, 64, {-330,240,1} },
			// 17 wide night city for the title
			{ EMove::Path, 9, 4, 20.3f, 20.3f, EHGWeatherType::Clear, {-560,-40,70}, {-520,0,80}, {-10,30,0}, {-10,24,0}, 64, {-450,160,1} },
		};
		return S;
	}
}

AHGReelDirector::AHGReelDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // after the vehicles moved, so follow shots do not shake
}

void AHGReelDirector::BeginPlay()
{
	Super::BeginPlay();
	// Every game step is exactly one video frame, however long the PC needs to draw it
	FApp::SetUseFixedTimeStep(true);
	FApp::SetFixedDeltaTime(1.0 / ReelFps);

	// Vertical picture for a reel. Not saved to the user settings.
	if (IConsoleVariable* Res = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SetRes"))) Res->Set(TEXT("1080x1920w"));

	Cam = GetWorld()->SpawnActor<ACameraActor>();
	Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->OnScreenshotCaptured().AddUObject(this, &AHGReelDirector::OnFrame);
	}
}

void AHGReelDirector::BeginShot(int32 Index)
{
	Out.Reset();
	ShotIndex = Index;
	if (!Shots().IsValidIndex(Index))
	{
		if (GEngine && GEngine->GameViewport) GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
		FPlatformMisc::RequestExit(false);
		return;
	}
	const FShot& S = Shots()[Index];
	Frame = -FMath::RoundToInt(S.Warm * ReelFps);
	Target = nullptr;
	SkyIdx = -1;

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (Hero)
	{
		// The hero is only visible in his own shot; in the others he just keeps traffic and people alive around the camera
		const bool bVisible = S.Move == EMove::Walk;
		Hero->SetActorHiddenInGame(!bVisible);
		Hero->SetActorEnableCollision(bVisible);
		Hero->GetCharacterMovement()->SetMovementMode(bVisible ? MOVE_Walking : MOVE_None);
		Hero->SetActorLocationAndRotation(S.PawnM * 100.0f, FRotator(0, 19.4f, 0), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		Env->SetTimePaused(true);
		Env->SetWeather(S.Weather);
		Env->SetTimeOfDay(S.H0);
	}
	if (UHGWantedDirectorSubsystem* W = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>())
	{
		W->ForceWantedStars(IsPolice(S.Move) ? 4 : 0);
	}
	Cam->SetActorLocation(S.P0 * 100.0f);
	UpdateShotCamera(0.0f, 1.0f / ReelFps);
	if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(this, AHGCityLoader::StaticClass())))
	{
		Loader->ForceStreamAroundLocation(Cam->GetActorLocation());
	}
	const FString File = FString::Printf(TEXT("F:/Projects/HazaribaghGaliz/Saved/Reel/shot%02d.mjpeg"), Index);
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
	Out.Reset(IFileManager::Get().CreateFileWriter(*File));
}

AHGVehicleBase* AHGReelDirector::PickVehicle(bool bPolice, const FVector& Near) const
{
	AHGVehicleBase* Best = nullptr;
	double BestScore = TNumericLimits<double>::Max();
	for (TActorIterator<AHGVehicleBase> It(GetWorld()); It; ++It)
	{
		if (bPolice ? !It->bIsPoliceAI : (!It->bIsTrafficAI || It->bIsFixedRouteBus)) continue;
		double Score = FVector::Dist2D(It->GetActorLocation(), Near);
		if (FMath::Abs(It->GetSpeedKmh()) < 10.0f) Score += 100000.0;                                  // a moving one, please
		if (!bPolice && It->GetVehicleKind() != EHGVehicleKind::AutoRickshaw) Score += 20000.0;        // an auto if there is one
		if (Score < BestScore) { BestScore = Score; Best = *It; }
	}
	return Best;
}

void AHGReelDirector::UpdateShotCamera(float T01, float DeltaTime)
{
	const FShot& S = Shots()[ShotIndex];
	Cam->GetCameraComponent()->SetFieldOfView(S.Fov);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APawn* Hero = PC ? PC->GetPawn() : nullptr;

	if (S.Move == EMove::Path)
	{
		const float E = T01;   // constant speed: cuts between moving shots look better than stop and go
		Cam->SetActorLocationAndRotation(FMath::Lerp(S.P0, S.P1, E) * 100.0f, FMath::Lerp(S.R0, S.R1, E));
		return;
	}
	if (S.Move == EMove::Walk)
	{
		if (!Hero) return;
		const FVector Fwd = FRotator(0, 19.4f, 0).Vector();
		Hero->AddMovementInput(Fwd, 1.0f);
		const FVector Side = FVector(-Fwd.Y, Fwd.X, 0);
		const FVector Loc = Hero->GetActorLocation() + Fwd * FMath::Lerp(430.0f, 330.0f, T01) - Side * 70.0f + FVector(0, 0, -20);
		Cam->SetActorLocationAndRotation(Loc, (Hero->GetActorLocation() + FVector(0, 0, 45) - Loc).Rotation());
		return;
	}

	if (S.Move == EMove::SkyCar)
	{
		// The flying cars are instances of one mesh: find that component and chase one instance
		if (AHGCityLoader* Loader = Cast<AHGCityLoader>(UGameplayStatics::GetActorOfClass(this, AHGCityLoader::StaticClass())))
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Comps(Loader);
			for (UInstancedStaticMeshComponent* C : Comps)
			{
				if (C->GetInstanceCount() != 28) continue;
				if (SkyIdx < 0)
				{
					double Best = TNumericLimits<double>::Max();
					for (int32 i = 0; i < 28; ++i)
					{
						FTransform X; C->GetInstanceTransform(i, X, true);
						const double D = FVector::Dist(X.GetLocation(), S.P0 * 100.0f);
						if (D < Best) { Best = D; SkyIdx = i; }
					}
				}
				FTransform X; C->GetInstanceTransform(SkyIdx, X, true);
				const FVector V = X.GetLocation();
				const FRotator Around(0, X.Rotator().Yaw + FMath::Lerp(38.0f, 8.0f, T01), 0);
				const FVector Loc = V - Around.Vector() * FMath::Lerp(1050.0f, 1300.0f, T01) + FVector(0, 0, FMath::Lerp(120.0f, 330.0f, T01));
				Cam->SetActorLocationAndRotation(Loc, (V - Loc).Rotation());
				break;
			}
		}
		return;
	}

	// Follow shots
	const bool bPolice = IsPolice(S.Move);
	const bool bLead = S.Move == EMove::LeadAuto || S.Move == EMove::LeadPolice;
	if (bPolice && Hero)
	{
		// The hidden suspect runs down the main road, so the cruisers really chase
		const FVector RunDir = FRotator(0, 199.4f, 0).Vector();
		if (Hero->GetActorLocation().X > -54000.0f) Hero->SetActorLocation(Hero->GetActorLocation() + RunDir * 900.0f * DeltaTime);
	}
	if (!Target.IsValid())
	{
		Target = PickVehicle(bPolice, Hero ? Hero->GetActorLocation() : S.P0 * 100.0f);
		if (Target.IsValid()) SmoothYaw = Target->GetActorRotation().Yaw;
	}
	if (!Target.IsValid())
	{
		Cam->SetActorLocationAndRotation(S.P0 * 100.0f, FRotator(2, 199.4f, 0));
		return;
	}
	const FVector V = Target->GetActorLocation();
	SmoothYaw += FMath::FindDeltaAngleDegrees(SmoothYaw, Target->GetActorRotation().Yaw) * FMath::Clamp(DeltaTime * 3.0f, 0.0f, 1.0f);
	// Behind: slow swing from the back corner. In front: low, looking back at the grille.
	const FRotator Around(0.0f, SmoothYaw + (bLead ? 180.0f + FMath::Lerp(-22.0f, 16.0f, T01) : FMath::Lerp(30.0f, -16.0f, T01)), 0.0f);
	const float Dist = bLead ? (bPolice ? 720.0f : 600.0f) : (bPolice ? 820.0f : 680.0f);
	const FVector Loc = V - Around.Vector() * Dist + FVector(0, 0, bLead ? 95.0f : 260.0f);
	FRotator Look = (V + FVector(0, 0, bLead ? 150.0f : 130.0f) - Loc).Rotation();
	Look.Roll = FMath::Lerp(-3.0f, 3.0f, T01);
	Cam->SetActorLocationAndRotation(Loc, Look);
	if (!bPolice && Hero)
	{
		const FVector Right = FRotator(0, SmoothYaw + 90.0f, 0).Vector();
		Hero->SetActorLocation(FVector(V.X, V.Y, 100.0f) + Right * 1500.0f);   // keeps the city alive around the auto
	}
}

void AHGReelDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !Cam) return;
	if (PC->GetHUD()) PC->GetHUD()->bShowHUD = false;
	if (PC->GetViewTarget() != Cam) PC->SetViewTarget(Cam);

	if (ShotIndex < 0)
	{
		StartDelay -= DeltaTime;
		if (StartDelay <= 0.0f) BeginShot(0);
		return;
	}
	if (!Shots().IsValidIndex(ShotIndex)) return;

	const FShot& S = Shots()[ShotIndex];
	const int32 NumFrames = FMath::RoundToInt(S.Sec * ReelFps);
	if (Frame >= NumFrames) { BeginShot(ShotIndex + 1); return; }
	if (Frame == 0) { Target = nullptr; SkyIdx = -1; }   // choose the vehicle fresh, now that traffic is flowing

	const float T = FMath::Clamp(static_cast<float>(Frame) / FMath::Max(1, NumFrames - 1), 0.0f, 1.0f);
	if (UHGEnvironmentSubsystem* Env = GetWorld()->GetSubsystem<UHGEnvironmentSubsystem>())
	{
		if (S.H0 != S.H1) Env->SetTimeOfDay(FMath::Lerp(S.H0, S.H1, T));
	}
	if (IsPolice(S.Move) && (Frame % 60) == 0)
	{
		if (UHGWantedDirectorSubsystem* W = GetWorld()->GetSubsystem<UHGWantedDirectorSubsystem>()) W->ForceWantedStars(4);
	}
	UpdateShotCamera(T, DeltaTime);
	// The first part of a warm-up only has to simulate, not to draw: much faster
	if (GEngine && GEngine->GameViewport) GEngine->GameViewport->bDisableWorldRendering = Frame < -45;
	if (Frame >= 0)
	{
		bCaptureThisFrame = true;
		FScreenshotRequest::RequestScreenshot(TEXT("reel"), false, false);
	}
	++Frame;
}

void AHGReelDirector::OnFrame(int32 Width, int32 Height, const TArray<FColor>& Bitmap)
{
	if (!bCaptureThisFrame || !Out) return;
	bCaptureThisFrame = false;
	TArray<FColor> Opaque = Bitmap;
	for (FColor& C : Opaque) C.A = 255;
	TArray64<uint8> Jpg;
	if (FImageUtils::CompressImage(Jpg, TEXT("jpg"), FImageView(Opaque.GetData(), Width, Height), 93))
	{
		Out->Serialize(Jpg.GetData(), Jpg.Num());
	}
}
