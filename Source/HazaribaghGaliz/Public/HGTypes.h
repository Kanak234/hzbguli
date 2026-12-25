// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HGTypes.generated.h"

/**
 * Vehicle archetypes available on Hazaribagh streets.
 * Why: Drives Chaos Vehicle suspension/steering tuning, mesh selection, horn audio, and mission spawns.
 * Flow: Used by AHGVehicleBase, UHGTrafficSubsystem, UHGWantedDirectorSubsystem, and UHGStorySubsystem.
 */
UENUM(BlueprintType)
enum class EHGVehicleKind : uint8
{
	AutoRickshaw UMETA(DisplayName = "Bhaukal Auto-Rickshaw"),
	Bike         UMETA(DisplayName = "Gali 150 Bike"),
	SUV          UMETA(DisplayName = "Damodar Cruiser SUV"),
	PoliceCruiser UMETA(DisplayName = "Hazaribagh Police Cruiser"),
	Bus          UMETA(DisplayName = "Jheel Express Bus")
};

/**
 * Faction / AI affiliation for pedestrians and combatants.
 * Why: Determines StateTree routine behavior, combat targeting, and witness crime reporting.
 * Flow: Read by AHGPedestrianNPC and UHGWantedDirectorSubsystem.
 */
UENUM(BlueprintType)
enum class EHGFaction : uint8
{
	Civilian   UMETA(DisplayName = "Civilian"),
	Shopkeeper UMETA(DisplayName = "Galiyaan Shopkeeper"),
	Syndicate  UMETA(DisplayName = "Koyla Syndicate"),
	Cartel     UMETA(DisplayName = "Jheel Cartel"),
	Police     UMETA(DisplayName = "Hazaribagh Police")
};

/**
 * Operational phase of the Wanted Level AI Director.
 * Why: Distinguishes active line-of-sight chase from LKP search cones and evasion cooldown.
 * Flow: Updated every tick in UHGWantedDirectorSubsystem and visualized on AHGHUD.
 */
UENUM(BlueprintType)
enum class EHGWantedState : uint8
{
	Clear            UMETA(DisplayName = "Clear"),
	WitnessReporting UMETA(DisplayName = "Witness Reporting"),
	ActivePursuit    UMETA(DisplayName = "Active Pursuit"),
	SearchingLKP     UMETA(DisplayName = "Searching LKP"),
	Cooldown         UMETA(DisplayName = "Cooldown")
};

/**
 * Mission stage objective types across all 28 story missions.
 * Why: Keeps the 10-12 hour campaign data-driven via Content/Data/missions.json.
 * Flow: Parsed by UHGStorySubsystem and evaluated each tick against world state.
 */
UENUM(BlueprintType)
enum class EHGMissionStageType : uint8
{
	ReachLocation     UMETA(DisplayName = "Reach Location"),
	EnterVehicle      UMETA(DisplayName = "Enter Vehicle"),
	TalkNPC           UMETA(DisplayName = "Talk to NPC"),
	NeutralizeTargets UMETA(DisplayName = "Neutralize Targets"),
	EvadeWanted       UMETA(DisplayName = "Evade Wanted Level")
};

/**
 * Original fictional radio stations broadcast inside Hazaribagh vehicles.
 */
UENUM(BlueprintType)
enum class EHGRadioStation : uint8
{
	Off        UMETA(DisplayName = "Radio Off"),
	JheelFM    UMETA(DisplayName = "91.4 Jheel FM"),
	GaliBeats  UMETA(DisplayName = "104.2 Gali Beats"),
	CanaryRock UMETA(DisplayName = "88.8 Canary Rock")
};

/**
 * Simulator weather presets affecting visibility, fog, rain particles, and traffic speed.
 */
UENUM(BlueprintType)
enum class EHGWeatherType : uint8
{
	Clear UMETA(DisplayName = "Clear Sun"),
	Rain  UMETA(DisplayName = "Monsoon Rain"),
	Fog   UMETA(DisplayName = "Winter Fog")
};

/**
 * Top-level gameplay mode selected from the Main Menu.
 */
UENUM(BlueprintType)
enum class EHGPlayMode : uint8
{
	FreeRoam UMETA(DisplayName = "Simulator / Free Roam"),
	Story    UMETA(DisplayName = "Story Mode")
};

/**
 * Free-roam sandbox activities available at any time in Simulator mode.
 */
UENUM(BlueprintType)
enum class EHGFreeRoamJobType : uint8
{
	None     UMETA(DisplayName = "None"),
	AutoTaxi UMETA(DisplayName = "Auto-Rickshaw Passenger"),
	Delivery UMETA(DisplayName = "Bara Bazar Delivery"),
	Race     UMETA(DisplayName = "Hazaribagh Street Race")
};

/**
 * Single OSM road graph node in local Unreal coordinates (centimeters).
 */
USTRUCT(BlueprintType)
struct FHGRoadNode
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	int64 Id = 0;

	UPROPERTY(BlueprintReadOnly)
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly)
	bool bIsIntersection = false;

	// Indices into UHGCityDataSubsystem::RoadEdges leaving this node
	TArray<int32> OutgoingEdgeIndices;
};

/**
 * Directed OSM road segment used by Traffic AI, Police A* routing, and Minimap rendering.
 */
USTRUCT(BlueprintType)
struct FHGRoadEdge
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	int32 FromNodeIdx = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 ToNodeIdx = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	float LengthCm = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	float WidthCm = 600.0f;

	UPROPERTY(BlueprintReadOnly)
	float SpeedKmh = 35.0f;

	UPROPERTY(BlueprintReadOnly)
	FString RoadClass;

	UPROPERTY(BlueprintReadOnly)
	FString RoadName;
};

/**
 * Named Hazaribagh landmark resolved from real OSM coordinates.
 */
USTRUCT(BlueprintType)
struct FHGLandmark
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString Name;

	UPROPERTY(BlueprintReadOnly)
	FString Kind;

	UPROPERTY(BlueprintReadOnly)
	FString Description;

	UPROPERTY(BlueprintReadOnly)
	FVector Location = FVector::ZeroVector;
};

/**
 * 2D polygon for Hazaribagh Jheel waterbodies and OSM minimap rendering.
 */
USTRUCT(BlueprintType)
struct FHGWaterPolygon
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString Name;

	UPROPERTY(BlueprintReadOnly)
	TArray<FVector2D> Points;
};

/**
 * Single mission stage definition parsed from missions.json.
 */
USTRUCT(BlueprintType)
struct FHGMissionStage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EHGMissionStageType Type = EHGMissionStageType::ReachLocation;

	UPROPERTY(BlueprintReadOnly)
	FString LandmarkName;

	UPROPERTY(BlueprintReadOnly)
	FString PromptText;

	UPROPERTY(BlueprintReadOnly)
	float RadiusCm = 2000.0f;

	UPROPERTY(BlueprintReadOnly)
	FString VehicleType;

	UPROPERTY(BlueprintReadOnly)
	FString NpcId;

	UPROPERTY(BlueprintReadOnly)
	FString NpcName;

	UPROPERTY(BlueprintReadOnly)
	FString NpcRole;

	UPROPERTY(BlueprintReadOnly)
	FString Faction;

	UPROPERTY(BlueprintReadOnly)
	int32 TargetCount = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 TargetWantedStars = 0;
};

/**
 * Full mission metadata across the 5-chapter / 28-mission storyline.
 */
// v2.0 §6A: Story banter & passed-line structs parsed from Data/missions.json
USTRUCT(BlueprintType)
struct FHGStoryBanterEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite)
	FString Speaker;

	UPROPERTY(BlueprintReadWrite)
	FString Line;
};

USTRUCT(BlueprintType)
struct FHGStoryPassedLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite)
	FString Speaker;

	UPROPERTY(BlueprintReadWrite)
	FString Line;
};

USTRUCT(BlueprintType)
struct FHGMissionDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString Id;

	UPROPERTY(BlueprintReadOnly)
	int32 Chapter = 1;

	UPROPERTY(BlueprintReadOnly)
	FString Title;

	UPROPERTY(BlueprintReadOnly)
	int32 EstimatedMinutes = 22;

	UPROPERTY(BlueprintReadOnly)
	int32 RewardINR = 1500;

	UPROPERTY(BlueprintReadOnly)
	FString StartLandmark;

	UPROPERTY(BlueprintReadOnly)
	FString Briefing;

	// v1.1 GTA-IV style story guidance: the contact who PHONES you to offer this mission and what they
	// say. Optional in missions.json ("contact", "call"). Shown in the Jugaad-Phone call panel.
	UPROPERTY(BlueprintReadOnly)
	FString ContactName;

	UPROPERTY(BlueprintReadOnly)
	TArray<FString> CallLines;

	UPROPERTY(BlueprintReadOnly)
	TArray<FHGMissionStage> Stages;

	// v2.0 §6A: Hero requirement parsed from Data/missions.json ("rishi", "kishu", "both", "any")
	UPROPERTY(BlueprintReadOnly)
	FString HeroTag = TEXT("any");

	UPROPERTY(BlueprintReadOnly)
	TArray<FString> CallLinesRishi;

	UPROPERTY(BlueprintReadOnly)
	TArray<FString> CallLinesKishu;

	UPROPERTY(BlueprintReadOnly)
	TArray<FHGStoryBanterEntry> BanterLines;

	UPROPERTY(BlueprintReadOnly)
	FHGStoryPassedLine PassedLine;

	UPROPERTY(BlueprintReadOnly)
	TArray<FHGStoryBanterEntry> RahulSiyarLines;

	UPROPERTY(BlueprintReadOnly)
	TArray<FHGStoryBanterEntry> RescueLines;
};

/**
 * Playable hero identity (v2.0 §6A: equal partners Rishi and Kishu).
 */
UENUM(BlueprintType)
enum class EHGHeroId : uint8
{
	Rishi UMETA(DisplayName = "Rishi"),
	Kishu UMETA(DisplayName = "Kishu")
};

/**
 * Per-hero persistent state saved in SaveVersion >= 2.
 */
USTRUCT(BlueprintType)
struct FHGHeroSaveData
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float Health = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float Armor = 50.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FVector Location = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool bWeaponDrawn = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 WantedStars = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool bValid = false;
};

/**
 * Chapter header metadata.
 */
USTRUCT(BlueprintType)
struct FHGChapterDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	int32 Chapter = 1;

	UPROPERTY(BlueprintReadOnly)
	FString Title;

	UPROPERTY(BlueprintReadOnly)
	FString Subtitle;
};

/**
 * User graphics/audio/control preferences persisted across sessions.
 */
USTRUCT(BlueprintType)
struct FHGUserSettingsData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite)
	int32 GraphicsPreset = 2; // 0=Low, 1=Med, 2=High, 3=Epic

	UPROPERTY(BlueprintReadWrite)
	bool bVSync = true; // v1.1: ON by default — screen tearing with VSync off looked like "flicker"

	// v1.1: bumped so old saved settings (VSync off) are migrated once to the new defaults
	UPROPERTY(BlueprintReadWrite)
	int32 SettingsVersion = 0; // old saves deserialize as 0 -> migrated in UHGGameInstance::Init

	UPROPERTY(BlueprintReadWrite)
	float MasterVolume = 0.85f;

	UPROPERTY(BlueprintReadWrite)
	float RadioVolume = 0.70f;

	UPROPERTY(BlueprintReadWrite)
	float SfxVolume = 0.85f;

	UPROPERTY(BlueprintReadWrite)
	float MouseSensitivity = 1.0f;

	UPROPERTY(BlueprintReadWrite)
	bool bInvertY = false;

	// v2.1: Low-poly cel-shading & distance-faded ink outlines post-process toggle
	UPROPERTY(BlueprintReadWrite)
	bool bComicLook = true;

	UPROPERTY(BlueprintReadWrite)
	bool bShowTelemetryOverlay = false;

	// v1.2 Step 5: Low-end PC controls (render scale %, FPS cap, auto-detect flag)
	UPROPERTY(BlueprintReadWrite)
	float RenderScalePercent = 100.0f; // 60..100

	UPROPERTY(BlueprintReadWrite)
	int32 FrameRateLimit = 60; // 30, 60, 120, or 0 (uncapped)

	// v1.2 Step 4: Ollama is optional and OFF by default (built-in 445-line Hinglish bank is default).
	UPROPERTY(BlueprintReadWrite)
	bool bEnableOllama = false;
};
