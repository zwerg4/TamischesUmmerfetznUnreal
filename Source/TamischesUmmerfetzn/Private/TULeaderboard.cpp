#include "TULeaderboard.h"

#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/GameplayStatics.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const TCHAR* UTULeaderboard::VersionNR = TEXT("4.0");

static const TCHAR* SaveSlot = TEXT("TU_Leaderboards");
static const TCHAR* LegacySaveSlot = TEXT("TU_Leaderboard_Easter");

FString FTURecordEntry::TimeString() const
{
	if (IsPlaceholder()) { return TEXT("--:--.-"); }
	return FString::Printf(TEXT("%02d:%02d.%d"), Min, Sec, FMath::Clamp(FMath::FloorToInt(Milli), 0, 9));
}

FTURecordEntry FTURecordEntry::FromSeconds(float Seconds, const FString& Name)
{
	FTURecordEntry E;
	E.Min = FMath::FloorToInt(Seconds / 60.f);
	E.Sec = FMath::FloorToInt(FMath::Fmod(Seconds, 60.f));
	E.Milli = FMath::Frac(Seconds) * 10.f;
	E.Username = Name;
	return E;
}

void UTULeaderboard::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadLocal();
}

bool UTULeaderboard::IsFirebaseEnabled() const
{
	const UTULeaderboardSettings* S = GetDefault<UTULeaderboardSettings>();
	return S->bUseFirebase && !S->FirebaseDatabaseUrl.IsEmpty();
}

FString UTULeaderboard::TableUrl(const FString& TrackKey) const
{
	const UTULeaderboardSettings* S = GetDefault<UTULeaderboardSettings>();
	FString Url = S->FirebaseDatabaseUrl;
	Url.RemoveFromEnd(TEXT("/"));
	Url += FString::Printf(TEXT("/%s.json"), *TrackKey);
	if (!S->FirebaseAuth.IsEmpty()) { Url += TEXT("?auth=") + S->FirebaseAuth; }
	return Url;
}

TArray<FTURecordEntry>& UTULeaderboard::Table(const FString& TrackKey)
{
	FTURecordTable& T = Tables.FindOrAdd(TrackKey);
	if (T.Records.Num() != NumRecords) { T.Records.SetNum(NumRecords); }
	return T.Records;
}

const TArray<FTURecordEntry>& UTULeaderboard::GetRecords(const FString& TrackKey)
{
	return Table(TrackKey);
}

void UTULeaderboard::LoadLocal()
{
	if (UTULeaderboardSave* S = Cast<UTULeaderboardSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0)))
	{
		Tables = S->Tables;
	}
	else if (UTULeaderboardSave* Old = Cast<UTULeaderboardSave>(UGameplayStatics::LoadGameFromSlot(LegacySaveSlot, 0)))
	{
		// migrate the v3 (Easter only) leaderboard
		Tables.FindOrAdd(TEXT("trackEaster")).Records = Old->Records;
		SaveLocal();
	}
}

void UTULeaderboard::SaveLocal()
{
	UTULeaderboardSave* S = Cast<UTULeaderboardSave>(UGameplayStatics::CreateSaveGameObject(UTULeaderboardSave::StaticClass()));
	S->Tables = Tables;
	UGameplayStatics::SaveGameToSlot(S, SaveSlot, 0);
}

bool UTULeaderboard::ParseRecords(const FString& Json, TArray<FTURecordEntry>& Out)
{
	TSharedPtr<FJsonObject> Obj;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Obj) || !Obj.IsValid()) { return false; }
	const TArray<TSharedPtr<FJsonValue>>* Mins; const TArray<TSharedPtr<FJsonValue>>* Secs;
	const TArray<TSharedPtr<FJsonValue>>* Millis; const TArray<TSharedPtr<FJsonValue>>* Names;
	if (!Obj->TryGetArrayField(TEXT("min"), Mins) || !Obj->TryGetArrayField(TEXT("sec"), Secs) ||
		!Obj->TryGetArrayField(TEXT("milli"), Millis) || !Obj->TryGetArrayField(TEXT("username"), Names)) { return false; }
	Out.Reset();
	const int32 Num = FMath::Min(FMath::Min(Mins->Num(), Secs->Num()), FMath::Min(Millis->Num(), Names->Num()));
	for (int32 i = 0; i < Num; ++i)
	{
		FTURecordEntry E;
		E.Min = (int32)(*Mins)[i]->AsNumber();
		E.Sec = (int32)(*Secs)[i]->AsNumber();
		E.Milli = (float)(*Millis)[i]->AsNumber();
		E.Username = (*Names)[i]->AsString();
		Out.Add(E);
	}
	return true;
}

FString UTULeaderboard::RecordsToJson(const TArray<FTURecordEntry>& Records)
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

void UTULeaderboard::MergeInto(TArray<FTURecordEntry>& Local, const TArray<FTURecordEntry>& Remote)
{
	TArray<FTURecordEntry> All;
	for (const FTURecordEntry& E : Local) { if (!E.IsPlaceholder()) { All.Add(E); } }
	for (const FTURecordEntry& E : Remote)
	{
		if (E.IsPlaceholder()) { continue; }
		const bool bDup = All.ContainsByPredicate([&E](const FTURecordEntry& X) {
			return X.Username == E.Username && FMath::IsNearlyEqual(X.TotalSeconds(), E.TotalSeconds(), 0.01f); });
		if (!bDup) { All.Add(E); }
	}
	All.Sort([](const FTURecordEntry& A, const FTURecordEntry& B) { return A.TotalSeconds() < B.TotalSeconds(); });
	All.SetNum(NumRecords);
	Local = All;
}

void UTULeaderboard::FetchRecords(const FString& TrackKey, FTURecordsLoaded OnDone)
{
	if (!IsFirebaseEnabled())
	{
		OnDone.ExecuteIfBound(false);
		return;
	}
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(TableUrl(TrackKey));
	Req->SetVerb(TEXT("GET"));
	Req->SetTimeout(6.f);
	TWeakObjectPtr<UTULeaderboard> WeakThis(this);
	Req->OnProcessRequestComplete().BindLambda([WeakThis, OnDone, TrackKey](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
	{
		if (!WeakThis.IsValid()) { return; }
		bool bServer = false;
		if (bOk && Resp.IsValid() && EHttpResponseCodes::IsOk(Resp->GetResponseCode()))
		{
			TArray<FTURecordEntry> Remote;
			if (ParseRecords(Resp->GetContentAsString(), Remote))
			{
				MergeInto(WeakThis->Table(TrackKey), Remote);
				WeakThis->SaveLocal();
				bServer = true;
			}
		}
		if (!bServer) { UE_LOG(LogTemp, Log, TEXT("Leaderboard: Firebase not reachable for %s, using local records"), *TrackKey); }
		OnDone.ExecuteIfBound(bServer);
	});
	Req->ProcessRequest();
}

void UTULeaderboard::CheckVersion(FTUVersionChecked OnNewerVersion)
{
	if (!IsFirebaseEnabled()) { return; }
	const UTULeaderboardSettings* S = GetDefault<UTULeaderboardSettings>();
	FString Url = S->FirebaseDatabaseUrl;
	Url.RemoveFromEnd(TEXT("/"));
	Url += TEXT("/version.json");
	if (!S->FirebaseAuth.IsEmpty()) { Url += TEXT("?auth=") + S->FirebaseAuth; }

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(Url);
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

int32 UTULeaderboard::InsertTime(const FString& TrackKey, float Seconds)
{
	TArray<FTURecordEntry>& Records = Table(TrackKey);
	const FTURecordEntry New = FTURecordEntry::FromSeconds(Seconds, TEXT("anonymous"));
	for (int32 i = 0; i < NumRecords; ++i)
	{
		if (Records[i].IsPlaceholder() || New.TotalSeconds() < Records[i].TotalSeconds())
		{
			Records.Insert(New, i);
			Records.SetNum(NumRecords);
			SaveLocal();
			return i + 1;
		}
	}
	return 0;
}

void UTULeaderboard::SubmitName(const FString& TrackKey, int32 Place, const FString& Name)
{
	TArray<FTURecordEntry>& Records = Table(TrackKey);
	if (Place < 1 || Place > NumRecords) { return; }
	Records[Place - 1].Username = Name.IsEmpty() ? TEXT("anonymous") : Name.Left(24);
	SaveLocal();

	if (!IsFirebaseEnabled()) { return; }
	// read-merge-write so we never overwrite times other players uploaded meanwhile
	TWeakObjectPtr<UTULeaderboard> WeakThis(this);
	FetchRecords(TrackKey, FTURecordsLoaded::CreateLambda([WeakThis, TrackKey](bool)
	{
		if (!WeakThis.IsValid()) { return; }
		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Put = FHttpModule::Get().CreateRequest();
		Put->SetURL(WeakThis->TableUrl(TrackKey));
		Put->SetVerb(TEXT("PUT"));
		Put->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Put->SetContentAsString(RecordsToJson(WeakThis->Table(TrackKey)));
		Put->SetTimeout(6.f);
		Put->ProcessRequest();
	}));
}
