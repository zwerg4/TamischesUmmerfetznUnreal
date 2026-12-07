// Track game flow: Countdown.cs + LapTimeManager.cs + PreEndTrigger/EndTrigger.cs + Restart/Play/MuteIngame.cs
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TURaceGameMode.generated.h"

class ATURaceTrigger;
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

	/** Actor tags used in the level for the start barrier (Unity "SchrankeZU" / "SchrankeOFFEN"). */
	static const FName BarrierClosedTag;
	static const FName BarrierOpenTag;

protected:
	void CountdownStep();
	void UpdateWorldRecordDisplay();
	void SetBarrierOpen(bool bOpen);
	void FinishRace();

	UPROPERTY() TObjectPtr<UTURaceHUD> Hud;
	UPROPERTY() TObjectPtr<UAudioComponent> Music;

	int32 CountdownStage = 0;
	FTimerHandle CountdownTimer;
	bool bTiming = false;
	bool bFinished = false;
	float LapTime = 0.f;
	int32 Place = 0;
};
