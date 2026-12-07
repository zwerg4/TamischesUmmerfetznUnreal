#include "TURaceGameMode.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "TUDrivable.h"
#include "TULeaderboard.h"
#include "TURaceTrigger.h"
#include "TURoadSpline.h"
#include "TUSession.h"
#include "TUWidgets.h"

const FName ATURaceGameMode::BarrierClosedTag(TEXT("SchrankeZU"));
const FName ATURaceGameMode::BarrierOpenTag(TEXT("SchrankeOFFEN"));

static USoundBase* TULoadSound(const TCHAR* Name)
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/TU/Audio/%s.%s"), Name, Name));
}

static FString FormatTime(float Seconds)
{
	const int32 M = FMath::FloorToInt(Seconds / 60.f);
	const int32 S = FMath::FloorToInt(FMath::Fmod(Seconds, 60.f));
	const int32 T = FMath::Clamp(FMath::FloorToInt(FMath::Frac(Seconds) * 10.f), 0, 9);
	return FString::Printf(TEXT("%d:%02d.%d"), M, S, T);
}

ATURaceGameMode::ATURaceGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// The car is placed in the level and auto-possesses player 0 (like the Unity scene object).
	DefaultPawnClass = nullptr;
}

APawn* ATURaceGameMode::GetPlayerCar() const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	return PC ? PC->GetPawn() : nullptr;
}

void ATURaceGameMode::SetupPlayerCar()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) { return; }

	// the car placed in the level (auto-possess); fall back to any drivable pawn
	APawn* Placed = PC->GetPawn();
	if (!Placed)
	{
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			if (It->Implements<UTUDrivable>()) { Placed = *It; break; }
		}
	}
	const UTUSession* Session = GetGameInstance()->GetSubsystem<UTUSession>();
	UClass* Wanted = Session ? Session->GetCarClass() : nullptr;
	if (Placed && Wanted && !Placed->IsA(Wanted))
	{
		FTransform T(FRotator(0.f, Placed->GetActorRotation().Yaw, 0.f), Placed->GetActorLocation() + FVector(0, 0, 60.f));
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (APawn* NewCar = GetWorld()->SpawnActor<APawn>(Wanted, T, P))
		{
			Placed->Destroy();
			Placed = NewCar;
		}
	}
	if (Placed && PC->GetPawn() != Placed) { PC->Possess(Placed); }
}

void ATURaceGameMode::BeginPlay()
{
	Super::BeginPlay();

	bAutoDrive = FParse::Param(FCommandLine::Get(), TEXT("TUAutoDrive"));
	for (TActorIterator<ATURoadSpline> It(GetWorld()); It; ++It)
	{
		Road = *It;
		TrackKey = Road->TrackKey;
		Laps = FMath::Max(1, Road->Laps);
		int32 LapOverride = 0;
		if (FParse::Value(FCommandLine::Get(), TEXT("TULaps="), LapOverride) && LapOverride > 0) { Laps = LapOverride; }
		break;
	}

	SetupPlayerCar();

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
		if (Road) { Hud->SetLapInfo(FString::Printf(TEXT("LAP 1/%d"), Laps)); }
	}

	SetBarrierOpen(false);

	UpdateWorldRecordDisplay();
	if (UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>())
	{
		TWeakObjectPtr<ATURaceGameMode> WeakThis(this);
		LB->FetchRecords(TrackKey, FTURecordsLoaded::CreateLambda([WeakThis](bool) { if (WeakThis.IsValid()) { WeakThis->UpdateWorldRecordDisplay(); } }));
	}
	if (Hud)
	{
		const UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>();
		Hud->SetMuteIcon(S && S->bMusicMuted);
	}

	// CountStart coroutine: 0.5s, "3", 1s, "2", 1s, "1", 1s, GO
	CountdownStage = 0;
	GetWorldTimerManager().SetTimer(CountdownTimer, this, &ATURaceGameMode::CountdownStep, 0.5f, false);

	if (bAutoDrive)
	{
		// headless validation run: periodic screenshots, then quit
		for (int32 i = 0; i < 6; ++i)
		{
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, [i] { FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("TURace_%d.png"), i), true, false); },
				2.f + i * 12.f, false);
		}
	}
}

void ATURaceGameMode::CountdownStep()
{
	static const TCHAR* Numbers[] = { TEXT("3"), TEXT("2"), TEXT("1") };
	if (CountdownStage < 3)
	{
		if (Hud) { Hud->SetCountdown(Numbers[CountdownStage], true); }
		UGameplayStatics::PlaySound2D(this, TULoadSound(TEXT("GetReady")), 0.45f);
		CountdownStage++;
		GetWorldTimerManager().SetTimer(CountdownTimer, this, &ATURaceGameMode::CountdownStep, 1.0f, false);
		return;
	}
	// GO
	if (Hud) { Hud->SetCountdown(TEXT("GO!"), true); }
	FTimerHandle Hide;
	TWeakObjectPtr<UTURaceHUD> WeakHud(Hud);
	GetWorldTimerManager().SetTimer(Hide, [WeakHud] { if (WeakHud.IsValid()) { WeakHud->SetCountdown(TEXT(""), false); } }, 0.8f, false);
	UGameplayStatics::PlaySound2D(this, TULoadSound(TEXT("GoAudio")), 0.45f);
	SetBarrierOpen(true);
	bTiming = true;
	RaceTime = 0.f;
	LapStartTime = 0.f;
	const UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>();
	if (!(S && S->bMusicMuted)) { Music = UTUSession::StartMusic(this, TEXT("Music_Game")); }
}

void ATURaceGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bTiming)
	{
		RaceTime += DeltaSeconds;
		if (Hud) { Hud->SetLapTime(RaceTime); }
		if (Road) { UpdateLapProgress(); }
	}
	if (bAutoDrive && Road) { UpdateAutopilot(); }
	if (bAutoDrive && (bFinished || RaceTime > 400.f))
	{
		static float QuitTimer = 0.f;
		QuitTimer += DeltaSeconds;
		if (QuitTimer > 4.f) { FGenericPlatformMisc::RequestExit(false); }
	}
}

void ATURaceGameMode::UpdateLapProgress()
{
	APawn* Car = GetPlayerCar();
	if (!Car || bFinished) { return; }
	const FVector Loc = Car->GetActorLocation();
	const float D = Road->GetDistanceAlongTrack(Loc);
	// ignore readings when the car is far from the road (e.g. flying off) to avoid sector skipping
	if (FVector::Dist2D(Road->GetTrackTransformAtDistance(D).GetLocation(), Loc) > 4000.f) { return; }

	const int32 NumSectors = FMath::Max(2, Road->Sectors);
	const int32 Sector = FMath::Clamp(FMath::FloorToInt(D / Road->GetTrackLength() * NumSectors), 0, NumSectors - 1);
	if (Sector != NextSector % NumSectors) { return; }

	NextSector++;
	if (NextSector <= NumSectors) { return; }   // sector 0 at the start, then 1..N-1

	// crossed the start/finish line after visiting every sector
	LastLapTime = RaceTime - LapStartTime;
	BestLapTime = BestLapTime <= 0.f ? LastLapTime : FMath::Min(BestLapTime, LastLapTime);
	LapStartTime = RaceTime;
	NextSector = 1;
	UE_LOG(LogTemp, Display, TEXT("Lap %d finished in %s"), CurrentLap, *FormatTime(LastLapTime));
	if (CurrentLap >= Laps)
	{
		FinishRace();
		return;
	}
	CurrentLap++;
	if (Hud)
	{
		Hud->SetLapInfo(FString::Printf(TEXT("LAP %d/%d   last %s   best %s"), CurrentLap, Laps, *FormatTime(LastLapTime), *FormatTime(BestLapTime)));
	}
	UGameplayStatics::PlaySound2D(this, TULoadSound(TEXT("GetReady")), 0.35f);
}

void ATURaceGameMode::UpdateAutopilot()
{
	APawn* Car = GetPlayerCar();
	ITUDrivable* Drv = Cast<ITUDrivable>(Car);
	if (!Car || !Drv) { return; }
	const float Speed = Drv->GetSpeedKmh();
	const float D = Road->GetDistanceAlongTrack(Car->GetActorLocation());
	const float Look = 1800.f + Speed * 18.f;
	const FVector Target = Road->GetTrackTransformAtDistance(D + Look).GetLocation();
	const FVector Local = Car->GetActorTransform().InverseTransformPosition(Target);
	const float Steer = FMath::Clamp(FMath::Atan2(Local.Y, Local.X) * 2.2f, -1.f, 1.f);

	// slow down for corners: heading change over the next 80 m
	const float H0 = Road->GetTrackTransformAtDistance(D + 1000.f).Rotator().Yaw;
	const float H1 = Road->GetTrackTransformAtDistance(D + 9000.f).Rotator().Yaw;
	const float Turn = FMath::Abs(FMath::FindDeltaAngleDegrees(H0, H1));
	const float TargetSpeed = FMath::GetMappedRangeValueClamped(FVector2D(10.f, 90.f), FVector2D(190.f, 70.f), Turn);
	const float Throttle = bFinished ? -1.f : (Speed < TargetSpeed ? 1.f : (Speed > TargetSpeed + 15.f ? -0.7f : 0.f));
	Drv->SetAutopilot(true, Throttle, Steer);
}

void ATURaceGameMode::UpdateWorldRecordDisplay()
{
	UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>();
	if (!LB || !Hud) { return; }
	const FTURecordEntry& WR = LB->GetRecords(TrackKey)[0];
	Hud->SetWorldRecord(WR.IsPlaceholder() ? TEXT("(no record yet)") : WR.Username, WR.Min, WR.Sec, WR.Milli);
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
	bFinished = true;
	bTiming = false;
	const FString TimeStr = FormatTime(RaceTime);
	UE_LOG(LogTemp, Display, TEXT("Race finished (%s) in %s"), *TrackKey, *TimeStr);

	Place = 0;
	if (UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>())
	{
		Place = bAutoDrive ? 0 : LB->InsertTime(TrackKey, RaceTime);   // test runs never pollute the leaderboard
	}
	if (Hud)
	{
		const FString LapInfo = Road ? FString::Printf(TEXT("\nbest lap %s"), *FormatTime(BestLapTime)) : FString();
		if (Place > 0)
		{
			Hud->ShowFinish(FString::Printf(TEXT("%s%s\nYou are the new %d !"), *TimeStr, *LapInfo, Place), true);
		}
		else
		{
			Hud->ShowFinish(FString::Printf(TEXT("%s%s\nToo slow, press Restart"), *TimeStr, *LapInfo), false);
		}
	}
	UpdateWorldRecordDisplay();
}

void ATURaceGameMode::SubmitName(const FString& Name)
{
	if (UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>())
	{
		LB->SubmitName(TrackKey, Place, Name);
	}
	UpdateWorldRecordDisplay();
}

bool ATURaceGameMode::ToggleMusic()
{
	UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>();
	if (!S) { return false; }
	S->bMusicMuted = !S->bMusicMuted;
	if (S->bMusicMuted)
	{
		if (Music) { Music->FadeOut(0.5f, 0.f); }
	}
	else if (bTiming || bFinished)
	{
		if (Music) { Music->FadeIn(UTUSession::MusicFadeIn, UTUSession::MusicVolume); }
		else { Music = UTUSession::StartMusic(this, TEXT("Music_Game")); }
	}
	return S->bMusicMuted;
}

void ATURaceGameMode::RestartRace()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void ATURaceGameMode::LoadMenu()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("StartScene")));
}
