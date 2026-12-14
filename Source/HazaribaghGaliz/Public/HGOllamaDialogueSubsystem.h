// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "HGOllamaDialogueSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHGOnNPCDialogueReply, const FString&, NpcName, const FString&, ReplyText, bool, bUsedOllama);

/**
 * Asynchronous Hinglish LLM dialogue subsystem backed by local Ollama (http://localhost:11434).
 * Why: Gives Hazaribagh NPCs (chaiwala, shopkeepers, auto drivers, informants) dynamic Hinglish
 *      personality without ever blocking the Unreal Game Thread.
 * Flow: Probes /api/tags at startup -> posts /api/chat on NPC talk -> broadcasts FHGOnNPCDialogueReply
 *       (or returns a deterministic contextual Hinglish fallback line if Ollama is offline).
 */
UCLASS()
class HAZARIBAGHGALIZ_API UHGOllamaDialogueSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Probes http://localhost:11434/api/tags asynchronously to verify availability & pick model
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Ollama")
	void ProbeOllamaAsync();

	// Sends an async Hinglish dialogue request for an NPC; falls back immediately if Ollama is offline
	UFUNCTION(BlueprintCallable, Category = "Hazaribagh|AI|Ollama")
	void RequestNPCDialogue(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
		const FString& PlayerPrompt, const FString& DistrictName, int32 WantedStars, int32 HourOfDay);

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Ollama")
	bool IsOllamaAvailable() const { return bOllamaOnline; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Ollama")
	FString GetActiveModelName() const { return ActiveModel; }

	UFUNCTION(BlueprintPure, Category = "Hazaribagh|AI|Ollama")
	FString GetLastStatusText() const { return LastStatusText; }

	UPROPERTY(BlueprintAssignable, Category = "Hazaribagh|AI|Ollama")
	FHGOnNPCDialogueReply OnNPCDialogueReply;

private:
	FString GetFallbackHinglishLine(const FString& NpcId, const FString& NpcName, const FString& DistrictName, int32 WantedStars) const;

	bool bOllamaOnline = false;
	bool bProbeInFlight = false;
	FString ActiveModel = TEXT("gpt-oss:20b");
	FString LastStatusText = TEXT("Probing localhost:11434...");
	int32 FallbackCounter = 0;
};
