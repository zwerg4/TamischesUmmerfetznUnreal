#include "TULeaderboard.h"

#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/GameplayStatics.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const TCHAR* UTULeaderboard::VersionNR = TEXT("3.01");

static const TCHAR* SaveSlot = TEXT("TU_Leaderboard_Easter");

FString FTURecordEntry::TimeString() const
{
	// Leaderboard.cs: min "00" : sec "00" . milli without decimal separator
	FString MilliStr = FString::SanitizeFloat(FMath::RoundToDouble(Milli * 100.0) / 100.0, 0);
	MilliStr.ReplaceInline(TEXT("."), TEXT(""));
	MilliStr.ReplaceInline(TEXT(","), TEXT(""));
	return FString::Printf(TEXT("%02d:%02d.%s"), Min, Sec, *MilliStr);
}

void UTULeaderboard::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Records.SetNum(NumRecords);
	LoadLocal();
}

void UTULeaderboard::LoadLocal()
{
	if (UTULeaderboardSave* S = Cast<UTULeaderboardSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0)))
	{
		if (S->Records.Num() == NumRecords) { Records = S->Records; }
	}
}

void UTULeaderboard::SaveLocal()
{
	UTULeaderboardSave* S = Cast<UTULeaderboardSave>(UGameplayStatics::CreateSaveGameObject(UTULeaderboardSave::StaticClass()));
	S->Records = Records;
	UGameplayStatics::SaveGameToSlot(S, SaveSlot, 0);
}

bool UTULeaderboard::ParseRecords(const FString& Json, TArray<FTURecordEntry>& Out) const
{
	TSharedPtr<FJsonObject> Obj;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Obj) || !Obj.IsValid()) { return false; }
	const TArray<TSharedPtr<FJsonValue>>* Mins; const TArray<TSharedPtr<FJsonValue>>* Secs;
	const TArray<TSharedPtr<FJsonValue>>* Millis; const TArray<TSharedPtr<FJsonValue>>* Names;
	if (!Obj->TryGetArrayField(TEXT("min"), Mins) || !Obj->TryGetArrayField(TEXT("sec"), Secs) ||
		!Obj->TryGetArrayField(TEXT("milli"), Millis) || !Obj->TryGetArrayField(TEXT("username"), Names)) { return false; }
	Out.SetNum(NumRecords);
	for (int32 i = 0; i < NumRecords; ++i)
	{
		if (Mins->IsValidIndex(i)) { Out[i].Min = (int32)(*Mins)[i]->AsNumber(); }
		if (Secs->IsValidIndex(i)) { Out[i].Sec = (int32)(*Secs)[i]->AsNumber(); }
		if (Millis->IsValidIndex(i)) { Out[i].Milli = (float)(*Millis)[i]->AsNumber(); }
		if (Names->IsValidIndex(i)) { Out[i].Username = (*Names)[i]->AsString(); }
	}
	return true;
}

FString UTULeaderboard::RecordsToJson() const
{
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Mins, Secs, Millis, Names;
	for (const FTURecordEntry& R : Records)
	{
		Mins.Add(MakeShared<FJsonValueNumber>(R.Min));
		Secs.Add(MakeShared<FJsonValueNumber>(R.Sec));
		Millis.Add(MakeShared<FJsonValueNumber>(R.Milli));
		Names.Add(MakeShared<FJsonValueString>(R.Username));
	}
	Obj->SetArrayField(TEXT("min"), Mins);
	Obj->SetArrayField(TEXT("sec"), Secs);
	Obj->SetArrayField(TEXT("milli"), Millis);
	Obj->SetArrayField(TEXT("username"), Names);
	FString Out;
	FJsonSerializer::Serialize(Obj, TJsonWriterFactory<>::Create(&Out));
	return Out;
}

void UTULeaderboard::FetchRecords(FTURecordsLoaded OnDone)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/%s.json"), *BaseUrl, *TrackKey));
	Req->SetVerb(TEXT("GET"));
	Req->SetTimeout(6.f);
	TWeakObjectPtr<UTULeaderboard> WeakThis(this);
	Req->OnProcessRequestComplete().BindLambda([WeakThis, OnDone](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
	{
		if (!WeakThis.IsValid()) { return; }
		bool bServer = false;
		if (bOk && Resp.IsValid() && EHttpResponseCodes::IsOk(Resp->GetResponseCode()))
		{
			TArray<FTURecordEntry> Parsed;
			if (WeakThis->ParseRecords(Resp->GetContentAsString(), Parsed))
			{
				WeakThis->Records = Parsed;
				WeakThis->SaveLocal();
				bServer = true;
			}
		}
		if (!bServer) { UE_LOG(LogTemp, Log, TEXT("Leaderboard: server not reachable, using local records")); }
		OnDone.ExecuteIfBound(bServer);
	});
	Req->ProcessRequest();
}

void UTULeaderboard::CheckVersion(FTUVersionChecked OnNewerVersion)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/version.json"), *BaseUrl));
	Req->SetVerb(TEXT("GET"));
	Req->SetTimeout(6.f);
	Req->OnProcessRequestComplete().BindLambda([OnNewerVersion](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
	{
		if (!bOk || !Resp.IsValid() || !EHttpResponseCodes::IsOk(Resp->GetResponseCode())) { return; }
		FString V = Resp->GetContentAsString().TrimStartAndEnd().TrimQuotes();
		if (!V.IsEmpty() && V != TEXT("null") && V != VersionNR) { OnNewerVersion.ExecuteIfBound(V); }
	});
	Req->ProcessRequest();
}

int32 UTULeaderboard::InsertTime(int32 Min, int32 Sec, float Milli)
{
	FTURecordEntry New;
	New.Min = Min; New.Sec = Sec; New.Milli = Milli; New.Username = TEXT("Database_Write_Error");
	for (int32 i = 0; i < NumRecords; ++i)
	{
		if (New.TotalSeconds() < Records[i].TotalSeconds())
		{
			Records.Insert(New, i);
			Records.SetNum(NumRecords);
			SaveLocal();
			return i + 1;
		}
	}
	return 0;
}

void UTULeaderboard::SubmitName(int32 Place, const FString& Name)
{
	if (Place < 1 || Place > NumRecords) { return; }
	Records[Place - 1].Username = Name.IsEmpty() ? TEXT("anonymous") : Name;
	SaveLocal();

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(FString::Printf(TEXT("%s/%s.json"), *BaseUrl, *TrackKey));
	Req->SetVerb(TEXT("PUT"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetContentAsString(RecordsToJson());
	Req->SetTimeout(6.f);
	Req->ProcessRequest();
}
