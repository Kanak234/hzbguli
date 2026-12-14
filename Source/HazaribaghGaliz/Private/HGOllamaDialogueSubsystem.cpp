// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HGOllamaDialogueSubsystem.h"
#include "HazaribaghGaliz.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

void UHGOllamaDialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ProbeOllamaAsync();
}

void UHGOllamaDialogueSubsystem::ProbeOllamaAsync()
{
	if (bProbeInFlight)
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
					// Prefer gpt-oss:20b or llama/qwen if present, otherwise use first installed model
					FString FirstName = (*Models)[0]->AsObject()->GetStringField(TEXT("name"));
					WeakSelf->ActiveModel = FirstName;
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
					WeakSelf->LastStatusText = FString::Printf(TEXT("Online (%s)"), *WeakSelf->ActiveModel);
					UE_LOG(LogHG, Log, TEXT("Ollama detected online: model=%s"), *WeakSelf->ActiveModel);
					return;
				}
			}
		}

		WeakSelf->bOllamaOnline = false;
		WeakSelf->LastStatusText = TEXT("Offline (Hinglish Fallback Active)");
		UE_LOG(LogHG, Warning, TEXT("Ollama offline or no models found; using Hinglish fallback dialogue."));
	});
	Req->ProcessRequest();
}

void UHGOllamaDialogueSubsystem::RequestNPCDialogue(const FString& NpcId, const FString& NpcName, const FString& NpcRole,
	const FString& PlayerPrompt, const FString& DistrictName, int32 WantedStars, int32 HourOfDay)
{
	// Fast offline fallback when Ollama is unreachable — ensures zero UI wait/hang
	if (!bOllamaOnline)
	{
		const FString Line = GetFallbackHinglishLine(NpcId, NpcName, DistrictName, WantedStars);
		OnNPCDialogueReply.Broadcast(NpcName, Line, false);
		ProbeOllamaAsync(); // Quietly re-probe in background in case user starts Ollama mid-game
		return;
	}

	const FString SystemPrompt = FString::Printf(
		TEXT("You are %s (%s) in Hazaribagh, Jharkhand, India. Location: %s. Time: %02d:00. Player Wanted Stars: %d/5. ")
		TEXT("Reply in natural, punchy Hinglish (Hindi+English written in Latin script, e.g. 'Arre bhai, scene tight hai yahan!'). ")
		TEXT("Keep it strictly 1 to 2 short sentences under 35 words. Original fictional setting only."),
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
		UserMsg->SetStringField(TEXT("content"), PlayerPrompt.IsEmpty() ? TEXT("Kya haal hai bhai? Yahan ka scene batao.") : PlayerPrompt);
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
	Req->OnProcessRequestComplete().BindLambda([WeakSelf, NpcId, NpcName, DistrictName, WantedStars](FHttpRequestPtr, FHttpResponsePtr Resp, bool bConnected)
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
						WeakSelf->LastStatusText = FString::Printf(TEXT("Live Reply (%s)"), *WeakSelf->ActiveModel);
						WeakSelf->OnNPCDialogueReply.Broadcast(NpcName, Content, true);
						return;
					}
				}
			}
		}

		// Graceful fallback on timeout / error
		WeakSelf->bOllamaOnline = false;
		WeakSelf->LastStatusText = TEXT("Fallback (Ollama Timeout/Offline)");
		const FString Fallback = WeakSelf->GetFallbackHinglishLine(NpcId, NpcName, DistrictName, WantedStars);
		WeakSelf->OnNPCDialogueReply.Broadcast(NpcName, Fallback, false);
	});
	Req->ProcessRequest();
}

FString UHGOllamaDialogueSubsystem::GetFallbackHinglishLine(const FString& NpcId, const FString& NpcName, const FString& DistrictName, int32 WantedStars) const
{
	if (WantedStars >= 3)
	{
		return FString::Printf(TEXT("Arre Rana bhai, %d-star naka lag gaya hai %s ke paas! Jaldi gali se nikal lo!"), WantedStars, *DistrictName);
	}
	if (WantedStars >= 1)
	{
		return TEXT("Bhai thoda sambhal ke, police ghoom rahi hai idhar! Side wali gali pakad lo.");
	}

	const int32 Pick = (GetTypeHash(NpcId) + FallbackCounter) % 3;
	const_cast<UHGOllamaDialogueSubsystem*>(this)->FallbackCounter++;

	if (NpcId.Contains(TEXT("bhola")))
	{
		static const TCHAR* Lines[] = {
			TEXT("Ek garma-garam adrak chai lo Rana! Bara Bazar mein aaj syndicate wale phir dikhe the."),
			TEXT("Jhanda Chowk pe sab chalta rehta hai beta, bas apna dimaag thanda aur auto tez rakhna."),
			TEXT("Sham hote hi galiyaan bhar jaati hain, par raat ko Police Line wale strict ho jaate hain.")
		};
		return Lines[Pick];
	}
	if (NpcId.Contains(TEXT("naina")))
	{
		static const TCHAR* Lines[] = {
			TEXT("91.4 Jheel FM pe live jaane se pehle humein Korrah ki asli file chahiye Rana!"),
			TEXT("Hazaribagh Jheel dekhne mein shaant lagti hai, par raat ko cartel boats chalti hain wahan."),
			TEXT("Public sab dekh rahi hai, bas proof haath aate hi poora shehar jag jayega!")
		};
		return Lines[Pick];
	}
	if (NpcId.Contains(TEXT("guddu")))
	{
		static const TCHAR* Lines[] = {
			TEXT("Bhai Bhaukal Auto ka suspension set kar diya hai, Bara Bazar ke sharp turns pe makkhan chalega!"),
			TEXT("Bijli Stunner full charge hai—zero drama, bas clean shock aur kaam khatam!"),
			TEXT("Canary Hill chadhna ho toh Gali 150 bike le jao, hawa se baatein karti hai.")
		};
		return Lines[Pick];
	}

	return FString::Printf(TEXT("%s mein aaj mausam aur traffic dono full scene pe hain bhai—chal ke dekhte hain!"), *DistrictName);
}
