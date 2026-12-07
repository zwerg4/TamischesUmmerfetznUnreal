// Port of RecordObject / RestClient usage (Countdown.cs, EndTrigger.cs, Leaderboard.cs, VersionCheck.cs).
// Talks to the same Firebase REST endpoint as the Unity game and mirrors the table in a local save game,
// so the leaderboard also works offline.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "TULeaderboard.generated.h"

USTRUCT(BlueprintType)
struct FTURecordEntry
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadWrite) FString Username = TEXT("no internet connection");
	UPROPERTY(BlueprintReadWrite) int32 Min = 9;
	UPROPERTY(BlueprintReadWrite) int32 Sec = 9;
	UPROPERTY(BlueprintReadWrite) float Milli = 9.9f;   // tenths of a second, like LapTimeManager.MilliCount

	float TotalSeconds() const { return Min * 60.f + Sec + Milli / 10.f; }
	FString TimeString() const;
};

UCLASS()
class UTULeaderboardSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() TArray<FTURecordEntry> Records;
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

	const TArray<FTURecordEntry>& GetRecords() const { return Records; }

	/** RestClient.Get(trackEaster.json) */
	void FetchRecords(FTURecordsLoaded OnDone);
	/** RestClient.Get(version.json) */
	void CheckVersion(FTUVersionChecked OnNewerVersion);

	/** Returns the 1-based place the time would get, or 0 if it is not in the top 10. Inserts it (EndTrigger logic). */
	int32 InsertTime(int32 Min, int32 Sec, float Milli);
	/** button_pressed(): store the name for that place and upload the table (RestClient.Put). */
	void SubmitName(int32 Place, const FString& Name);

	/** Music / mute state shared between menu and track (Music.cs, MuteIngame.cs). */
	bool bMusicMuted = false;

private:
	void SaveLocal();
	void LoadLocal();
	bool ParseRecords(const FString& Json, TArray<FTURecordEntry>& Out) const;
	FString RecordsToJson() const;

	TArray<FTURecordEntry> Records;
	FString BaseUrl = TEXT("https://tamischesummerfetzn.firebaseio.com");
	FString TrackKey = TEXT("trackEaster");
};
