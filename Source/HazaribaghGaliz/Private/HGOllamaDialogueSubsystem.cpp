// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGOllamaDialogueSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HGGameInstance.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

void UHGOllamaDialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadOfflineDialogueBank();

	// Step 4: Ollama stays OFF by default (only probed if the user opted in inside F8 Demo Panel).
	if (const UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		bOllamaEnabled = GI->UserSettings.bEnableOllama;
	}
	if (bOllamaEnabled)
	{
		ProbeOllamaAsync();
	}
	else
	{
		bOllamaOnline = false;
		LastStatusText = FString::Printf(TEXT("Built-in Hinglish (%d lines)"), TotalLoadedLines);
	}
}

void UHGOllamaDialogueSubsystem::SetOllamaEnabled(bool bEnable)
{
	bOllamaEnabled = bEnable;
	if (UHGGameInstance* GI = Cast<UHGGameInstance>(GetGameInstance()))
	{
		GI->UserSettings.bEnableOllama = bEnable;
		GI->ApplyAndSaveSettings(GI->UserSettings);
	}
	if (bEnable)
	{
		LastStatusText = TEXT("Probing localhost:11434...");
		ProbeOllamaAsync();
	}
	else
	{
		bOllamaOnline = false;
		LastStatusText = FString::Printf(TEXT("Built-in Hinglish (%d lines)"), TotalLoadedLines);
	}
}

void UHGOllamaDialogueSubsystem::LoadOfflineDialogueBank()
{
	TotalLoadedLines = 0;
	RoleLines.Empty();
	ContextLines.Empty();
	PlaceLines.Empty();
	LandmarkHints.Empty();

	FString JsonText;
	for (const FString& Path : {
		FPaths::ProjectContentDir() / TEXT("Data/npc_dialogue_hinglish.json"),
		FPaths::ProjectDir() / TEXT("Data/npc_dialogue_hinglish.json") })
	{
		if (FFileHelper::LoadFileToString(JsonText, *Path))
		{
			break;
		}
	}
	if (JsonText.IsEmpty())
	{
		UE_LOG(LogHG, Warning, TEXT("npc_dialogue_hinglish.json missing; using compact built-in lines."));
		return;
	}

	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogHG, Warning, TEXT("Failed to parse npc_dialogue_hinglish.json."));
		return;
	}

	auto ReadStringArray = [this](const TArray<TSharedPtr<FJsonValue>>& Arr, TArray<FString>& Out)
	{
		for (const TSharedPtr<FJsonValue>& V : Arr)
		{
			FString S;
			if (V->TryGetString(S) && !S.IsEmpty())
			{
				Out.Add(S);
				++TotalLoadedLines;
			}
		}
	};

	if (const TSharedPtr<FJsonObject>* RolesObj = nullptr; Root->TryGetObjectField(TEXT("roles"), RolesObj))
	{
		for (const auto& RolePair : (*RolesObj)->Values)
		{
			const TSharedPtr<FJsonObject>* CatObj = nullptr;
			if (!RolePair.Value->TryGetObject(CatObj)) continue;
			TMap<FString, TArray<FString>>& Cats = RoleLines.FindOrAdd(FString(RolePair.Key).ToLower());
			for (const auto& CatPair : (*CatObj)->Values)
			{
				const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
				if (CatPair.Value->TryGetArray(Arr))
				{
					ReadStringArray(*Arr, Cats.FindOrAdd(FString(CatPair.Key).ToLower()));
				}
			}
		}
	}

	if (const TSharedPtr<FJsonObject>* CtxObj = nullptr; Root->TryGetObjectField(TEXT("contextual"), CtxObj))
	{
		for (const auto& Pair : (*CtxObj)->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (Pair.Value->TryGetArray(Arr))
			{
				ReadStringArray(*Arr, ContextLines.FindOrAdd(FString(Pair.Key).ToLower()));
			}
		}
	}

	if (const TSharedPtr<FJsonObject>* PlacesObj = nullptr; Root->TryGetObjectField(TEXT("places"), PlacesObj))
	{
		for (const auto& Pair : (*PlacesObj)->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
			if (Pair.Value->TryGetArray(Arr))
			{
				ReadStringArray(*Arr, PlaceLines.FindOrAdd(FString(Pair.Key).ToLower()));
			}
		}
	}

	if (const TArray<TSharedPtr<FJsonValue>>* HintsArr = nullptr; Root->TryGetArrayField(TEXT("landmark_hints"), HintsArr))
	{
		for (const TSharedPtr<FJsonValue>& V : *HintsArr)
		{
			const TSharedPtr<FJsonObject>* O = nullptr;
			if (V->TryGetObject(O) && (*O).IsValid())
			{
				FHGDialogueLandmarkHint H;
				H.LandmarkName = (*O)->GetStringField(TEXT("name"));
				H.Line = (*O)->GetStringField(TEXT("line"));
				if (!H.LandmarkName.IsEmpty() && !H.Line.IsEmpty())
				{
					LandmarkHints.Add(H);
					++TotalLoadedLines;
				}
			}
		}
	}

	UE_LOG(LogHG, Log, TEXT("Loaded built-in Hinglish dialogue bank: %d unique lines across %d roles."), TotalLoadedLines, RoleLines.Num());
}

void UHGOllamaDialogueSubsystem::ProbeOllamaAsync()
{
	if (!bOllamaEnabled || bProbeInFlight)
	{
		return;
	}
	bProbeInFlight = true;

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(TEXT("http://127.0.0.1:11434/api/tags"));
	Req->SetVerb(TEXT("GET"));
	Req->SetTimeout(2.5f);

	TWeakObjectPtr<UHGOllamaDialogueSubsystem> WeakSelf(this);
	Req->OnProcessRequestComplete().BindLambda([WeakSelf](FHttpRequestPtr, FHttpResponsePtr Resp, bool bConnected)
	{
		if (!WeakSelf.IsValid()) return;
		WeakSelf->bProbeInFlight = false;

		if (bConnected && Resp.IsValid() && Resp->GetResponseCode() == 200)
		{
			TSharedPtr<FJsonObject> Root;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				const TArray<TSharedPtr<FJsonValue>>* Models = nullptr;
				if (Root->TryGetArrayField(TEXT("models"), Models) && Models->Num() > 0)
				{
					WeakSelf->ActiveModel = (*Models)[0]->AsObject()->GetStringField(TEXT("name"));
					for (const TSharedPtr<FJsonValue>& M : *Models)
					{
						const FString Name = M->AsObject()->GetStringField(TEXT("name"));
						if (Name.Contains(TEXT("gpt-oss")) || Name.Contains(TEXT("llama")) || Name.Contains(TEXT("qwen")))
						{
							WeakSelf->ActiveModel = Name;
							break;
						}
					}
					WeakSelf->bOllamaOnline = true;
					WeakSelf->LastStatusText = FString::Printf(TEXT("Optional Ollama Online (%s)"), *WeakSelf->ActiveModel);
					return;
				}
			}
		}

		WeakSelf->bOllamaOnline = false;
		WeakSelf->LastStatusText = TEXT("Optional Ollama Not Detected (Using Built-in)");
	});
	Req->ProcessRequest();
}

void UHGOllamaDialogueSubsystem::RequestNPCDialogueChoice(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
	EHGDialogueChoice Choice, const FString& DistrictName, int32 WantedStars, int32 HourOfDay,
	const FString& WeatherName, bool bMissionActive, FString& OutSuggestedLandmark)
{
	OutSuggestedLandmark.Empty();

	// DEFAULT path: zero-latency, zero-GPU built-in 445-line Hinglish engine.
	if (!bOllamaEnabled || !bOllamaOnline)
	{
		const FString Line = PickOfflineHinglishLine(NpcId, NpcName, NpcRole, Choice, DistrictName, WantedStars, HourOfDay, WeatherName, bMissionActive, OutSuggestedLandmark);
		OnNPCDialogueReply.Broadcast(NpcName, Line, false);
		return;
	}

	// Optional opt-in Ollama path (only when explicitly enabled in F8 Demo Panel).
	const TCHAR* ChoicePrompt = TEXT("Namaste bhai, kya haal hai?");
	switch (Choice)
	{
	case EHGDialogueChoice::AskWork:       ChoicePrompt = TEXT("Koi kaam ya dhandha hai aaj Hazaribagh mein?"); break;
	case EHGDialogueChoice::AskDirections: ChoicePrompt = TEXT("Yahan se landmark ka raasta batao."); break;
	case EHGDialogueChoice::AskNews:       ChoicePrompt = TEXT("Shehar ki taza khabar kya hai?"); break;
	default: break;
	}
	RequestNPCDialogue(NpcId, NpcName, NpcRole, ChoicePrompt, DistrictName, WantedStars, HourOfDay);
}

void UHGOllamaDialogueSubsystem::RequestNPCDialogue(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
	const FString& PlayerPrompt, const FString& DistrictName, int32 WantedStars, int32 HourOfDay)
{
	if (!bOllamaEnabled || !bOllamaOnline)
	{
		FString IgnoredLandmark;
		const FString Line = PickOfflineHinglishLine(NpcId, NpcName, NpcRole, EHGDialogueChoice::Greet, DistrictName, WantedStars, HourOfDay, TEXT("Clear"), false, IgnoredLandmark);
		OnNPCDialogueReply.Broadcast(NpcName, Line, false);
		return;
	}

	const FString SystemPrompt = FString::Printf(
		TEXT("You are %s (%s) in Hazaribagh, Jharkhand, India. Location: %s. Time: %02d:00. Player Wanted Stars: %d/5. ")
		TEXT("Reply in natural, punchy Hinglish (Hindi+English in Latin script). Strictly 1 to 2 short sentences under 35 words. ")
		TEXT("Never use caste surnames, community markers, or stereotypes; use first names or nicknames only (player is Rishi, partner is Kishu)."),
		*NpcName, *NpcRole, *DistrictName, HourOfDay, WantedStars);

	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("model"), ActiveModel);
	Payload->SetBoolField(TEXT("stream"), false);

	TArray<TSharedPtr<FJsonValue>> Messages;
	{
		TSharedPtr<FJsonObject> SysMsg = MakeShared<FJsonObject>();
		SysMsg->SetStringField(TEXT("role"), TEXT("system"));
		SysMsg->SetStringField(TEXT("content"), SystemPrompt);
		Messages.Add(MakeShared<FJsonValueObject>(SysMsg));
	}
	{
		TSharedPtr<FJsonObject> UserMsg = MakeShared<FJsonObject>();
		UserMsg->SetStringField(TEXT("role"), TEXT("user"));
		UserMsg->SetStringField(TEXT("content"), PlayerPrompt.IsEmpty() ? TEXT("Kya haal hai bhai?") : PlayerPrompt);
		Messages.Add(MakeShared<FJsonValueObject>(UserMsg));
	}
	Payload->SetArrayField(TEXT("messages"), Messages);

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(TEXT("http://127.0.0.1:11434/api/chat"));
	Req->SetVerb(TEXT("POST"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetContentAsString(Body);
	Req->SetTimeout(10.0f);

	TWeakObjectPtr<UHGOllamaDialogueSubsystem> WeakSelf(this);
	Req->OnProcessRequestComplete().BindLambda([WeakSelf, NpcId, NpcName, NpcRole, DistrictName, WantedStars, HourOfDay](FHttpRequestPtr, FHttpResponsePtr Resp, bool bConnected)
	{
		if (!WeakSelf.IsValid()) return;
		if (bConnected && Resp.IsValid() && Resp->GetResponseCode() == 200)
		{
			TSharedPtr<FJsonObject> Root;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				const TSharedPtr<FJsonObject>* MsgObj = nullptr;
				if (Root->TryGetObjectField(TEXT("message"), MsgObj))
				{
					FString Content = (*MsgObj)->GetStringField(TEXT("content")).TrimStartAndEnd();
					Content.ReplaceInline(TEXT("\n"), TEXT(" "));
					if (!Content.IsEmpty())
					{
						WeakSelf->LastStatusText = FString::Printf(TEXT("Optional Ollama Live (%s)"), *WeakSelf->ActiveModel);
						WeakSelf->OnNPCDialogueReply.Broadcast(NpcName, Content, true);
						return;
					}
				}
			}
		}

		WeakSelf->bOllamaOnline = false;
		WeakSelf->LastStatusText = TEXT("Optional Ollama Timeout (Using Built-in)");
		FString IgnoredLandmark;
		const FString Fallback = WeakSelf->PickOfflineHinglishLine(NpcId, NpcName, NpcRole, EHGDialogueChoice::Greet, DistrictName, WantedStars, HourOfDay, TEXT("Clear"), false, IgnoredLandmark);
		WeakSelf->OnNPCDialogueReply.Broadcast(NpcName, Fallback, false);
	});
	Req->ProcessRequest();
}

FString UHGOllamaDialogueSubsystem::MapRoleKey(const FString& NpcId, const FString& NpcRole) const
{
	const FString Combined = (NpcId + TEXT(" ") + NpcRole).ToLower();
	if (Combined.Contains(TEXT("chai")) || Combined.Contains(TEXT("bhola"))) return TEXT("chaiwala");
	if (Combined.Contains(TEXT("mech")) || Combined.Contains(TEXT("guddu")) || Combined.Contains(TEXT("spark"))) return TEXT("mechanic");
	if (Combined.Contains(TEXT("naina")) || Combined.Contains(TEXT("rj")) || Combined.Contains(TEXT("fm")) || Combined.Contains(TEXT("journal"))) return TEXT("journalist");
	if (Combined.Contains(TEXT("boat")) || Combined.Contains(TEXT("kalu"))) return TEXT("boatman");
	if (Combined.Contains(TEXT("auto")) || Combined.Contains(TEXT("driver")) || Combined.Contains(TEXT("pappu"))) return TEXT("driver");
	if (Combined.Contains(TEXT("shop")) || Combined.Contains(TEXT("vendor")) || Combined.Contains(TEXT("merchant")) || Combined.Contains(TEXT("seth"))) return TEXT("shopkeeper");
	return TEXT("civilian");
}

FString UHGOllamaDialogueSubsystem::PickNonRepeating(const TArray<FString>& Pool, int32 Salt)
{
	if (Pool.Num() == 0) return FString();
	const int32 StartIdx = FMath::Abs(Salt + SelectionCursor++) % Pool.Num();
	for (int32 offset = 0; offset < Pool.Num(); ++offset)
	{
		const FString& Cand = Pool[(StartIdx + offset) % Pool.Num()];
		if (!RecentLinesLRU.Contains(Cand))
		{
			RecentLinesLRU.Add(Cand);
			if (RecentLinesLRU.Num() > 36)
			{
				RecentLinesLRU.RemoveAt(0);
			}
			return Cand;
		}
	}
	return Pool[StartIdx];
}

FString UHGOllamaDialogueSubsystem::PickOfflineHinglishLine(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
	EHGDialogueChoice Choice, const FString& DistrictName, int32 WantedStars, int32 HourOfDay,
	const FString& WeatherName, bool bMissionActive, FString& OutSuggestedLandmark)
{
	int32& Meetings = MeetingCounts.FindOrAdd(NpcId);
	const bool bRepeatVisitor = (Meetings > 0);
	Meetings++;

	const int32 Salt = GetTypeHash(NpcId) ^ (HourOfDay * 17) ^ (WantedStars * 31);
	auto FormatCtx = [&](FString Line)
	{
		Line.ReplaceInline(TEXT("{district}"), *DistrictName);
		Line.ReplaceInline(TEXT("{stars}"), *FString::FromInt(WantedStars));
		return Line;
	};

	// High-priority context overrides (wanted level first!)
	if (WantedStars >= 3)
	{
		if (const TArray<FString>* P = ContextLines.Find(TEXT("wanted_high")))
			return FormatCtx(PickNonRepeating(*P, Salt));
	}
	if (WantedStars >= 1 && (Choice == EHGDialogueChoice::Greet || (SelectionCursor % 3 == 0)))
	{
		if (const TArray<FString>* P = ContextLines.Find(TEXT("wanted_low")))
			return FormatCtx(PickNonRepeating(*P, Salt));
	}

	// Directions choice can pin a REAL Hazaribagh landmark on the player's GPS!
	if (Choice == EHGDialogueChoice::AskDirections && LandmarkHints.Num() > 0 && (SelectionCursor % 2 == 0))
	{
		const FHGDialogueLandmarkHint& Hint = LandmarkHints[(SelectionCursor + FMath::Abs(Salt)) % LandmarkHints.Num()];
		OutSuggestedLandmark = Hint.LandmarkName;
		SelectionCursor++;
		return Hint.Line;
	}

	// Contextual flavor mix for Greet / News
	if (Choice == EHGDialogueChoice::Greet && bRepeatVisitor && (Meetings % 2 == 0))
	{
		if (const TArray<FString>* P = ContextLines.Find(TEXT("repeat_greeting")))
			return FormatCtx(PickNonRepeating(*P, Salt));
	}
	if (Choice == EHGDialogueChoice::AskWork && bMissionActive && (SelectionCursor % 2 == 0))
	{
		if (const TArray<FString>* P = ContextLines.Find(TEXT("mission_active")))
			return FormatCtx(PickNonRepeating(*P, Salt));
	}
	if (Choice == EHGDialogueChoice::AskNews && (SelectionCursor % 4 == 0))
	{
		if (WeatherName.Contains(TEXT("Rain")))
		{
			if (const TArray<FString>* P = ContextLines.Find(TEXT("weather_rain")))
				return FormatCtx(PickNonRepeating(*P, Salt));
		}
		else if (WeatherName.Contains(TEXT("Fog")))
		{
			if (const TArray<FString>* P = ContextLines.Find(TEXT("weather_fog")))
				return FormatCtx(PickNonRepeating(*P, Salt));
		}
		else
		{
			const TCHAR* TimeKey = (HourOfDay >= 5 && HourOfDay < 12) ? TEXT("time_morning")
				: (HourOfDay >= 12 && HourOfDay < 17) ? TEXT("time_afternoon")
				: (HourOfDay >= 17 && HourOfDay < 21) ? TEXT("time_evening") : TEXT("time_night");
			if (const TArray<FString>* P = ContextLines.Find(TimeKey))
				return FormatCtx(PickNonRepeating(*P, Salt));
		}
	}

	// Place-specific line (~25% of AskNews / Greet)
	if ((Choice == EHGDialogueChoice::AskNews || Choice == EHGDialogueChoice::Greet) && (SelectionCursor % 4 == 1))
	{
		const FString DistLow = DistrictName.ToLower();
		for (const auto& PlacePair : PlaceLines)
		{
			if (DistLow.Contains(PlacePair.Key))
			{
				return PickNonRepeating(PlacePair.Value, Salt);
			}
		}
	}

	// Primary role x choice line pool
	const FString RoleKey = MapRoleKey(NpcId, NpcRole);
	const TCHAR* ChoiceKey = TEXT("greet");
	switch (Choice)
	{
	case EHGDialogueChoice::AskWork:       ChoiceKey = TEXT("work"); break;
	case EHGDialogueChoice::AskDirections: ChoiceKey = TEXT("directions"); break;
	case EHGDialogueChoice::AskNews:       ChoiceKey = TEXT("news"); break;
	default: break;
	}

	if (const TMap<FString, TArray<FString>>* Cats = RoleLines.Find(RoleKey))
	{
		if (const TArray<FString>* Lines = Cats->Find(ChoiceKey))
		{
			const FString Pick = PickNonRepeating(*Lines, Salt);
			if (!Pick.IsEmpty()) return FormatCtx(Pick);
		}
	}

	return FString::Printf(TEXT("%s mein aaj sab badhiya chal raha hai Rishi bhai — [M] se map dekh lo!"), *DistrictName);
}
