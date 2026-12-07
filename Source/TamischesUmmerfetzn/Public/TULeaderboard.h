// Leaderboards (top 10 per track). Stored locally in a save game. Optionally synchronised with a
// Firebase Realtime Database through its REST API, using the same JSON layout as the Unity game
// ({"min":[..],"sec":[..],"milli":[..],"username":[..]} under /<trackKey>.json).
// Enable it in Config/DefaultGame.ini:
//   [/Script/TamischesUmmerfetzn.TULeaderboardSettings]
//   bUseFirebase=True
//   FirebaseDatabaseUrl=https://<your-db>.firebaseio.com
//   FirebaseAuth=<optional database secret / id token>
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "Engine/DeveloperSettings.h"
#include "TULeaderboard.generated.h"

UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Tamisches Ummerfetzn Leaderboard"))
class TAMISCHESUMMERFETZN_API UTULeaderboardSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UPROPERTY(config, EditAnywhere, Category = "Firebase") bool bUseFirebase = false;
	/** e.g. https://my-project-default-rtdb.europe-west1.firebasedatabase.app (no trailing slash) */
	UPROPERTY(config, EditAnywhere, Category = "Firebase") FString FirebaseDatabaseUrl;
	/** Optional ?auth= token (database secret or Firebase ID token). */
	UPROPERTY(config, EditAnywhere, Category = "Firebase") FString FirebaseAuth;
};

USTRUCT(BlueprintType)
struct FTURecordEntry
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadWrite) FString Username = TEXT("---");
	UPROPERTY(BlueprintReadWrite) int32 Min = 9;
	UPROPERTY(BlueprintReadWrite) int32 Sec = 59;
	UPROPERTY(BlueprintReadWrite) float Milli = 9.9f;   // tenths of a second (Unity LapTimeManager.MilliCount)

	float TotalSeconds() const { return Min * 60.f + Sec + Milli / 10.f; }
	bool IsPlaceholder() const { return Username == TEXT("---") || Username.StartsWith(TEXT("no internet")); }
	FString TimeString() const;
	static FTURecordEntry FromSeconds(float Seconds, const FString& Name);
};

USTRUCT()
struct FTURecordTable
{
	GENERATED_BODY()
	UPROPERTY() TArray<FTURecordEntry> Records;
};

UCLASS()
class UTULeaderboardSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() TArray<FTURecordEntry> Records;              // v3 save (Easter only)
	UPROPERTY() TMap<FString, FTURecordTable> Tables;       // v4: per track key
};

DECLARE_DELEGATE_OneParam(FTURecordsLoaded, bool /*bFromServer*/);
DECLARE_DELEGATE_OneParam(FTUVersionChecked, const FString& /*NewestVersion*/);

UCLASS()
class TAMISCHESUMMERFETZN_API UTULeaderboard : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 NumRecords = 10;
	static const TCHAR* VersionNR;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const TArray<FTURecordEntry>& GetRecords(const FString& TrackKey);
	bool IsFirebaseEnabled() const;

	/** Refresh a track table from Firebase (merged with the local one). Calls back immediately if Firebase is off. */
	void FetchRecords(const FString& TrackKey, FTURecordsLoaded OnDone);
	void CheckVersion(FTUVersionChecked OnNewerVersion);

	/** Returns the 1-based place the time gets (0 = not in the top 10) and inserts it. */
	int32 InsertTime(const FString& TrackKey, float Seconds);
	/** Name for that place, saved locally and pushed to Firebase if enabled. */
	void SubmitName(const FString& TrackKey, int32 Place, const FString& Name);

private:
	TArray<FTURecordEntry>& Table(const FString& TrackKey);
	void SaveLocal();
	void LoadLocal();
	FString TableUrl(const FString& TrackKey) const;
	static bool ParseRecords(const FString& Json, TArray<FTURecordEntry>& Out);
	static FString RecordsToJson(const TArray<FTURecordEntry>& Records);
	static void MergeInto(TArray<FTURecordEntry>& Local, const TArray<FTURecordEntry>& Remote);

	TMap<FString, FTURecordTable> Tables;
};
