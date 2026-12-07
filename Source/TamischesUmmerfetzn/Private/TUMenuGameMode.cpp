#include "TUMenuGameMode.h"

#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TULeaderboard.h"
#include "TUWidgets.h"
#include "TUSession.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "TimerManager.h"

ATUMenuGameMode::ATUMenuGameMode()
{
	DefaultPawnClass = nullptr;
}

void ATUMenuGameMode::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) { return; }

	Menu = CreateWidget<UTUMenuWidget>(PC, UTUMenuWidget::StaticClass());
	Menu->AddToViewport();
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	PC->SetInputMode(Mode);

	UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>();
	if (LB)
	{
		TWeakObjectPtr<UTUMenuWidget> WeakMenu(Menu);
		LB->CheckVersion(FTUVersionChecked::CreateLambda([WeakMenu](const FString& V) { if (WeakMenu.IsValid()) { WeakMenu->ShowNewVersion(V); } }));
		LB->FetchRecords(TEXT("trackAlpine"), FTURecordsLoaded());
	}

	// headless validation (-TUAutoDrive): screenshot of the menu, then the leaderboard, then quit
	if (FParse::Param(FCommandLine::Get(), TEXT("TUAutoDrive")))
	{
		FTimerHandle H1, H2, H3;
		GetWorldTimerManager().SetTimer(H1, [] { FScreenshotRequest::RequestScreenshot(TEXT("TUMenu_0.png"), true, false); }, 3.f, false);
		TWeakObjectPtr<UTUMenuWidget> WeakMenu(Menu);
		GetWorldTimerManager().SetTimer(H2, [WeakMenu] { if (WeakMenu.IsValid()) { WeakMenu->ToggleLeaderboardForTest(); } }, 4.f, false);
		GetWorldTimerManager().SetTimer(H3, [] { FScreenshotRequest::RequestScreenshot(TEXT("TUMenu_1.png"), true, false); }, 6.f, false);
		FTimerHandle H4;
		GetWorldTimerManager().SetTimer(H4, [] { FGenericPlatformMisc::RequestExit(false); }, 8.f, false);
	}

	// Music.cs: menu music (Starset - MONSTER) - quiet and faded in
	const UTUSession* Session = GetGameInstance()->GetSubsystem<UTUSession>();
	if (!(Session && Session->bMusicMuted))
	{
		UTUSession::StartMusic(this, TEXT("Music_Menu"));
	}

}
