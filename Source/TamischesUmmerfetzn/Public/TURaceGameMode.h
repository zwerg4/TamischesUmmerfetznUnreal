// Track game flow: Countdown.cs + LapTimeManager.cs + PreEndTrigger/EndTrigger.cs + Restart/Play/MuteIngame.cs.
// v4: if the level contains an ATURoadSpline the race is a lap race with sector checks along the spline;
// otherwise (classic Easter track) the PreEnd/End triggers finish the race like in Unity.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TURaceGameMode.generated.h"

class ATURaceTrigger;
class ATURoadSpline;
class UTURaceHUD;
class UAudioComponent;

UCLASS()
class TAMISCHESUMMERFETZN_API ATURaceGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATURaceGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void OnRaceTrigger(ATURaceTrigger* Trigger);
	void RestartRace();
	void LoadMenu();
	/** Returns true if music is now muted. */
	bool ToggleMusic();
	void SubmitName(const FString& Name);

	/** Leaderboard key of this track (Unity used "trackEaster"). */
	UPROPERTY(EditAnywhere, Category = "Race") FString TrackKey = TEXT("trackEaster");

	static const FName BarrierClosedTag;
	static const FName BarrierOpenTag;

protected:
	void SetupPlayerCar();
	void CountdownStep();
	void UpdateWorldRecordDisplay();
	void SetBarrierOpen(bool bOpen);
	void FinishRace();
	void UpdateLapProgress();
	void UpdateAutopilot();
	APawn* GetPlayerCar() const;

	UPROPERTY() TObjectPtr<UTURaceHUD> Hud;
	UPROPERTY() TObjectPtr<UAudioComponent> Music;
	UPROPERTY() TObjectPtr<ATURoadSpline> Road;

	int32 CountdownStage = 0;
	FTimerHandle CountdownTimer;
	bool bTiming = false;
	bool bFinished = false;
	float RaceTime = 0.f;
	int32 Place = 0;

	// lap race
	int32 Laps = 1;
	int32 CurrentLap = 1;
	int32 NextSector = 0;
	float LapStartTime = 0.f;
	float LastLapTime = 0.f;
	float BestLapTime = 0.f;

	bool bAutoDrive = false;
};
