// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "HGOllamaDialogueSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHGOnNPCDialogueReply, const FString&, NpcName, const FString&, ReplyText, bool, bUsedOllama);

/**
 * Player reply category when conversing with a Hazaribagh NPC.
 */
UENUM(BlueprintType)
enum class EHGDialogueChoice : uint8
{
	Greet = 0,
	AskWork = 1,
	AskDirections = 2,
	AskNews = 3
};

USTRUCT()
struct FHGDialogueLandmarkHint
{
	GENERATED_BODY()
	FString LandmarkName;
	FString Line;
};

/**
 * Offline-First Hinglish NPC Dialogue Subsystem (445+ original lines loaded from JSON).
 * Why: Most players will not have Ollama installed. Built-in dialogue is the DEFAULT with
 *      near-zero RAM/GPU cost, contextual selection (role, place, time, weather, wanted level,
 *      active mission), session meeting memory, LRU non-repeat tracking, and real GPS hints.
 *      Ollama stays strictly opt-in (OFF by default) inside the [F8] Demo Panel.
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGOllamaDialogueSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Probes http://localhost:11434/api/tags asynchronously (only when user enables Ollama in F8 panel).
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Ollama")
	void ProbeOllamaAsync();

	// Opt-in toggle for optional Ollama demo mode (OFF by default).
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Ollama")
	void SetOllamaEnabled(bool bEnable);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Ollama")
	bool IsOllamaEnabled() const { return bOllamaEnabled; }

	// Primary dialogue API supporting 4 reply choices, weather, active mission, and optional GPS landmark hint.
	void RequestNPCDialogueChoice(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
		EHGDialogueChoice Choice, const FString& DistrictName, int32 WantedStars, int32 HourOfDay,
		const FString& WeatherName, bool bMissionActive, FString& OutSuggestedLandmark);

	// Legacy wrapper kept for automation tests & existing callers.
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Ollama")
	void RequestNPCDialogue(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
		const FString& PlayerPrompt, const FString& DistrictName, int32 WantedStars, int32 HourOfDay);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Ollama")
	bool IsOllamaAvailable() const { return bOllamaOnline; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Ollama")
	FString GetActiveModelName() const { return ActiveModel; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Ollama")
	FString GetLastStatusText() const { return LastStatusText; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Dialogue")
	int32 GetLoadedDialogueLineCount() const { return TotalLoadedLines; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Dialogue")
	bool HasMetNpcThisSession(const FString& NpcId) const { return MeetingCounts.Contains(NpcId); }

	// Safe explicit loader for unit tests without a GameInstance subsystem collection.
	void LoadOfflineDialogueBank();

	UPROPERTY(BlueprintAssignable, Category = "Hazaribagh|AI|Ollama")
	FHGOnNPCDialogueReply OnNPCDialogueReply;

private:
	FString MapRoleKey(const FString& NpcId, const FString& NpcRole) const;
	FString PickNonRepeating(const TArray<FString>& Pool, int32 Salt);
	FString PickOfflineHinglishLine(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
		EHGDialogueChoice Choice, const FString& DistrictName, int32 WantedStars, int32 HourOfDay,
		const FString& WeatherName, bool bMissionActive, FString& OutSuggestedLandmark);

	bool bOllamaEnabled = false; // Step 4: OFF by default for normal players
	bool bOllamaOnline = false;
	bool bProbeInFlight = false;
	FString ActiveModel = TEXT("gpt-oss:20b");
	FString LastStatusText = TEXT("Built-in Hinglish (Offline Ready)");

	// Loaded 445-line bank: RoleKey -> (Category -> Lines)
	TMap<FString, TMap<FString, TArray<FString>>> RoleLines;
	TMap<FString, TArray<FString>> ContextLines;
	TMap<FString, TArray<FString>> PlaceLines;
	TArray<FHGDialogueLandmarkHint> LandmarkHints;
	int32 TotalLoadedLines = 0;

	// Session state: meeting memory & LRU ring to prevent quick repeats.
	TMap<FString, int32> MeetingCounts;
	TArray<FString> RecentLinesLRU;
	int32 SelectionCursor = 0;
};
