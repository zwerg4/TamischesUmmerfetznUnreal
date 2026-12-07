#include "TURaceGameMode.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "TULeaderboard.h"
#include "TURaceTrigger.h"
#include "TUVehiclePawn.h"
#include "TUWidgets.h"

const FName ATURaceGameMode::BarrierClosedTag(TEXT("SchrankeZU"));
const FName ATURaceGameMode::BarrierOpenTag(TEXT("SchrankeOFFEN"));

static USoundBase* TULoadSound(const TCHAR* Name)
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/TU/Audio/%s.%s"), Name, Name));
}

ATURaceGameMode::ATURaceGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// The car is placed in the level and auto-possesses player 0 (like the Unity scene object).
	DefaultPawnClass = nullptr;
}

void ATURaceGameMode::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC)
	{
		Hud = CreateWidget<UTURaceHUD>(PC, UTURaceHUD::StaticClass());
		Hud->AddToViewport();
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}

	SetBarrierOpen(false);

	// Countdown.cs Start(): show cached WR, then refresh it from the server
	UpdateWorldRecordDisplay();
	if (UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>())
	{
		TWeakObjectPtr<ATURaceGameMode> WeakThis(this);
		LB->FetchRecords(FTURecordsLoaded::CreateLambda([WeakThis](bool) { if (WeakThis.IsValid()) { WeakThis->UpdateWorldRecordDisplay(); } }));
	}

	Music = UGameplayStatics::CreateSound2D(this, TULoadSound(TEXT("Music_Game")), 0.45f);
	if (Hud)
	{
		const UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>();
		Hud->SetMuteIcon(LB && LB->bMusicMuted);
	}

	// CountStart coroutine: 0.5s, "3", 1s, "2", 1s, "1", 1s, GO
	CountdownStage = 0;
	GetWorldTimerManager().SetTimer(CountdownTimer, this, &ATURaceGameMode::CountdownStep, 0.5f, false);
}

void ATURaceGameMode::CountdownStep()
{
	static const TCHAR* Numbers[] = { TEXT("3"), TEXT("2"), TEXT("1") };
	if (CountdownStage < 3)
	{
		if (Hud) { Hud->SetCountdown(Numbers[CountdownStage], true); }
		UGameplayStatics::PlaySound2D(this, TULoadSound(TEXT("GetReady")), 0.6f);
		CountdownStage++;
		GetWorldTimerManager().SetTimer(CountdownTimer, this, &ATURaceGameMode::CountdownStep, 1.0f, false);
		return;
	}
	// GO
	if (Hud) { Hud->SetCountdown(TEXT(""), false); }
	UGameplayStatics::PlaySound2D(this, TULoadSound(TEXT("GoAudio")), 0.6f);
	SetBarrierOpen(true);
	bTiming = true;
	LapTime = 0.f;
	const UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>();
	if (Music && !(LB && LB->bMusicMuted)) { Music->Play(); }
}

void ATURaceGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bTiming)
	{
		LapTime += DeltaSeconds;
		if (Hud) { Hud->SetLapTime(LapTime); }
	}
}

void ATURaceGameMode::UpdateWorldRecordDisplay()
{
	const UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>();
	if (!LB || !Hud || LB->GetRecords().Num() == 0) { return; }
	const FTURecordEntry& WR = LB->GetRecords()[0];
	Hud->SetWorldRecord(WR.Username, WR.Min, WR.Sec, WR.Milli);
}

void ATURaceGameMode::SetBarrierOpen(bool bOpen)
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const bool bClosedBar = It->ActorHasTag(BarrierClosedTag);
		const bool bOpenBar = It->ActorHasTag(BarrierOpenTag);
		if (!bClosedBar && !bOpenBar) { continue; }
		const bool bShow = bClosedBar ? !bOpen : bOpen;
		It->SetActorHiddenInGame(!bShow);
		It->SetActorEnableCollision(bShow);
	}
}

void ATURaceGameMode::OnRaceTrigger(ATURaceTrigger* Trigger)
{
	if (Trigger->TriggerType == ETUTriggerType::PreEnd)
	{
		// PreEndTrigger.cs
		Trigger->SetTriggerActive(false);
		for (TActorIterator<ATURaceTrigger> It(GetWorld()); It; ++It)
		{
			if (It->TriggerType == ETUTriggerType::End) { It->SetTriggerActive(true); }
		}
	}
	else if (Trigger->TriggerType == ETUTriggerType::End && !bFinished)
	{
		Trigger->SetTriggerActive(false);
		FinishRace();
	}
}

void ATURaceGameMode::FinishRace()
{
	// EndTrigger.cs OnTriggerEnter
	bFinished = true;
	bTiming = false;
	const int32 Min = FMath::FloorToInt(LapTime / 60.f);
	const int32 Sec = FMath::FloorToInt(FMath::Fmod(LapTime, 60.f));
	const float Milli = FMath::Frac(LapTime) * 10.f;
	const FString TimeStr = FString::Printf(TEXT("%d:%d.%d"), Min, Sec, (int32)Milli);
	UE_LOG(LogTemp, Display, TEXT("End Trigger passed with: %s"), *TimeStr);

	Place = 0;
	if (UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>())
	{
		Place = LB->InsertTime(Min, Sec, Milli);
	}
	if (Hud)
	{
		if (Place > 0)
		{
			Hud->ShowFinish(FString::Printf(TEXT("%s\n You are the new %d !"), *TimeStr, Place), true);
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				FInputModeGameAndUI Mode;
				Mode.SetHideCursorDuringCapture(false);
				PC->SetInputMode(Mode);
			}
		}
		else
		{
			Hud->ShowFinish(FString::Printf(TEXT("%s\nToo slow, press Restart"), *TimeStr), false);
		}
	}
	UpdateWorldRecordDisplay();
}

void ATURaceGameMode::SubmitName(const FString& Name)
{
	if (UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>())
	{
		LB->SubmitName(Place, Name);
	}
	UpdateWorldRecordDisplay();
}

bool ATURaceGameMode::ToggleMusic()
{
	UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>();
	if (!LB) { return false; }
	LB->bMusicMuted = !LB->bMusicMuted;
	if (Music)
	{
		if (LB->bMusicMuted) { Music->Stop(); }
		else if (bTiming || bFinished) { Music->Play(); }
	}
	return LB->bMusicMuted;
}

void ATURaceGameMode::RestartRace()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void ATURaceGameMode::LoadMenu()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("StartScene")));
}
