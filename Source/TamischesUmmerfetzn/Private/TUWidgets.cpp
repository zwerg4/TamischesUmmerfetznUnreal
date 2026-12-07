#include "TUWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/EditableTextBox.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "TURaceGameMode.h"
#include "TUMenuGameMode.h"
#include "TUDrivable.h"
#include "TUSession.h"
#include "TULeaderboard.h"

namespace TUUI
{
	static const FLinearColor Cyan(0.6745f, 0.9757f, 1.f);
	static const FLinearColor Yellow(0.9339f, 0.9265f, 0.f);
	static const FLinearColor ButtonYellow(0.9528f, 0.8889f, 0.2742f);
	static const FLinearColor DarkRed(0.3396f, 0.f, 0.f);
	static const FLinearColor Red(0.7735f, 0.f, 0.f);
}

// ------------------------------------------------------------------------------------------------ base

TSharedRef<SWidget> UTUBaseWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		BuildTree(Root);
	}
	return Super::RebuildWidget();
}

FSlateFontInfo UTUBaseWidget::Font(int32 UnityFontSize)
{
	// Unity font sizes are pixels, Slate sizes are points @96dpi -> roughly 3/4
	return FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(6, FMath::RoundToInt(UnityFontSize * 0.75f)));
}

UTexture2D* UTUBaseWidget::LoadUITexture(const TCHAR* Name)
{
	return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/TU/UI/%s.%s"), Name, Name));
}

void UTUBaseWidget::Place(UCanvasPanel* Canvas, UWidget* W, FVector2D A, FVector2D P, FVector2D Size)
{
	UCanvasPanelSlot* S = Canvas->AddChildToCanvas(W);
	S->SetAnchors(FAnchors(A.X, 1.f - A.Y));
	S->SetAlignment(FVector2D(0.5f, 0.5f));
	S->SetPosition(FVector2D(P.X, -P.Y));
	S->SetSize(Size);
}

UTextBlock* UTUBaseWidget::MakeText(UCanvasPanel* Canvas, const FString& Text, FVector2D A, FVector2D P, FVector2D Size, int32 FontSize, FLinearColor Color, bool bCenter)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>();
	T->SetText(FText::FromString(Text));
	T->SetFont(Font(FontSize));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetJustification(bCenter ? ETextJustify::Center : ETextJustify::Left);
	T->SetShadowOffset(FVector2D(1.f, 1.f));
	T->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.5f));
	Place(Canvas, T, A, P, Size);
	return T;
}

UButton* UTUBaseWidget::MakeButton(UCanvasPanel* Canvas, const FString& Label, FVector2D A, FVector2D P, FVector2D Size, int32 FontSize, FLinearColor TextColor, UTextBlock** OutLabel)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>();
	B->SetBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.9f));
	if (!Label.IsEmpty())
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>();
		T->SetText(FText::FromString(Label));
		T->SetFont(Font(FontSize));
		T->SetColorAndOpacity(FSlateColor(TextColor));
		T->SetJustification(ETextJustify::Center);
		B->AddChild(T);
		if (OutLabel) { *OutLabel = T; }
	}
	Place(Canvas, B, A, P, Size);
	return B;
}

UImage* UTUBaseWidget::MakeImage(UCanvasPanel* Canvas, UTexture2D* Tex, FVector2D A, FVector2D P, FVector2D Size, FLinearColor Tint)
{
	UImage* I = WidgetTree->ConstructWidget<UImage>();
	if (Tex) { I->SetBrushFromTexture(Tex, false); }
	I->SetColorAndOpacity(Tint);
	Place(Canvas, I, A, P, Size);
	return I;
}

// ------------------------------------------------------------------------------------------------ race HUD

void UTURaceHUD::BuildTree(UCanvasPanel* Root)
{
	using namespace TUUI;
	const FVector2D TL(0, 1), TR(1, 1), BL(0, 0), BR(1, 0), C(0.5f, 0.5f);

	// time / world record panel (top left)
	MakeImage(Root, nullptr, TL, FVector2D(156.56f, -33.2f), FVector2D(313.f, 60.f), FLinearColor(0.f, 0.f, 0.f, 0.35f));
	MakeText(Root, TEXT("Time:"), TL, FVector2D(40.f, -18.2f), FVector2D(60.f, 30.f), 20, Cyan);
	MinDisplay = MakeText(Root, TEXT("00:"), TL, FVector2D(86.f, -18.2f), FVector2D(36.f, 30.f), 20, Cyan);
	SecDisplay = MakeText(Root, TEXT("00."), TL, FVector2D(116.f, -18.2f), FVector2D(36.f, 30.f), 20, Cyan);
	MilliDisplay = MakeText(Root, TEXT("0"), TL, FVector2D(141.f, -18.2f), FVector2D(20.f, 30.f), 20, Cyan);
	MakeText(Root, TEXT("WR:"), TL, FVector2D(40.f, -48.2f), FVector2D(60.f, 30.f), 20, Cyan);
	WRMin = MakeText(Root, TEXT("00:"), TL, FVector2D(86.f, -48.2f), FVector2D(36.f, 30.f), 20, Cyan);
	WRSec = MakeText(Root, TEXT("00."), TL, FVector2D(116.f, -48.2f), FVector2D(36.f, 30.f), 20, Cyan);
	WRMilli = MakeText(Root, TEXT("0"), TL, FVector2D(141.f, -48.2f), FVector2D(20.f, 30.f), 20, Cyan);
	WRUser = MakeText(Root, TEXT("(....)"), TL, FVector2D(240.f, -48.2f), FVector2D(180.f, 30.f), 20, Cyan);

	// logo (bottom left)
	MakeImage(Root, LoadUITexture(TEXT("logo200x201Easter")), BL, FVector2D(72.38f, 74.f), FVector2D(150.f, 150.f));

	// speed / boost (bottom right)
	MakeImage(Root, nullptr, BR, FVector2D(-200.f, 33.5f), FVector2D(390.f, 56.f), FLinearColor(1.f, 1.f, 1.f, 0.35f));
	BoostLabel = MakeText(Root, TEXT("100%"), BR, FVector2D(-260.f, 33.57f), FVector2D(110.f, 54.f), 40, FLinearColor(0.1879f, 0.1768f, 0.2736f), true);
	SpeedLabel = MakeText(Root, TEXT("0 km/h"), BR, FVector2D(-95.68f, 33.57f), FVector2D(190.f, 54.f), 40, FLinearColor(0.0577f, 0.0285f, 0.3019f), true);

	// buttons (top right)
	UButton* Menu = MakeButton(Root, TEXT("MENU"), TR, FVector2D(-75.6f, -27.1f), FVector2D(129.5f, 52.f), 20, Red);
	UButton* Restart = MakeButton(Root, TEXT("RESTART"), TR, FVector2D(-199.f, -27.1f), FVector2D(111.3f, 52.f), 18, Red);
	UButton* Mute = MakeButton(Root, FString(), TR, FVector2D(-290.7f, -27.1f), FVector2D(66.3f, 52.f), 18, Red);
	MuteTex = LoadUITexture(TEXT("speaker_mute"));
	UnmuteTex = LoadUITexture(TEXT("speaker_unmute"));
	MuteImage = WidgetTree->ConstructWidget<UImage>();
	MuteImage->SetBrushFromTexture(MuteTex, false);
	MuteImage->SetDesiredSizeOverride(FVector2D(46.f, 39.f));
	Mute->AddChild(MuteImage);
	Menu->OnClicked.AddDynamic(this, &UTURaceHUD::OnMenu);
	Restart->OnClicked.AddDynamic(this, &UTURaceHUD::OnRestart);
	Mute->OnClicked.AddDynamic(this, &UTURaceHUD::OnMute);
	Menu->SetClickMethod(EButtonClickMethod::MouseDown);
	Restart->SetClickMethod(EButtonClickMethod::MouseDown);
	Mute->SetClickMethod(EButtonClickMethod::MouseDown);

	// gear (left of boost) and lap info (top centre, v4 lap races)
	GearLabel = MakeText(Root, TEXT("N"), BR, FVector2D(-360.f, 33.57f), FVector2D(60.f, 54.f), 40, FLinearColor(0.6f, 0.05f, 0.05f), true);
	LapLabel = MakeText(Root, TEXT(""), FVector2D(0.5f, 1.f), FVector2D(0.f, -24.f), FVector2D(700.f, 40.f), 26, Cyan, true);

	// countdown
	CountdownText = MakeText(Root, TEXT("3"), C, FVector2D(0.5f, 28.1f), FVector2D(266.f, 201.f), 180, DarkRed, true);
	CountdownText->SetVisibility(ESlateVisibility::Hidden);

	// "new world record" menu
	NewWRLabel = MakeText(Root, TEXT("NEW WORLD RECORD!"), C, FVector2D(-3.5f, 56.f), FVector2D(420.f, 100.f), 25, DarkRed, true);
	NewWRLabel->SetShadowColorAndOpacity(FLinearColor(1, 1, 1, 0.6f));
	NewWRLabel->SetVisibility(ESlateVisibility::Hidden);
	WRInput = WidgetTree->ConstructWidget<UEditableTextBox>();
	WRInput->SetHintText(FText::FromString(TEXT("Enter Username ...")));
	Place(Root, WRInput, C, FVector2D(-3.5f, -3.5f), FVector2D(200.f, 32.f));
	WRInput->SetVisibility(ESlateVisibility::Hidden);
	WRSubmit = MakeButton(Root, TEXT("Submit"), C, FVector2D(-3.5f, -40.f), FVector2D(160.f, 32.f), 16, FLinearColor(0.196f, 0.196f, 0.196f));
	WRSubmit->OnClicked.AddDynamic(this, &UTURaceHUD::OnSubmit);
	WRSubmit->SetVisibility(ESlateVisibility::Hidden);
}

void UTURaceHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// SpeedOMeterManager.cs
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (const ITUDrivable* Car = Cast<ITUDrivable>(PC->GetPawn()))
		{
			SpeedLabel->SetText(FText::FromString(FString::Printf(TEXT("%d km/h"), FMath::FloorToInt(Car->GetSpeedKmh()))));
			BoostLabel->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::FloorToInt(Car->GetBoostPercent()))));
			const int32 Gear = Car->GetGearForHud();
			GearLabel->SetText(FText::FromString(Gear > 0 ? FString::FromInt(Gear) : (Gear < 0 ? TEXT("R") : TEXT("N"))));
		}
	}
}

void UTURaceHUD::SetLapTime(float Seconds)
{
	// LapTimeManager.cs display: "00:" "00." "0" (tenths)
	const int32 Min = FMath::FloorToInt(Seconds / 60.f);
	const int32 Sec = FMath::FloorToInt(FMath::Fmod(Seconds, 60.f));
	const int32 Tenth = FMath::Clamp(FMath::FloorToInt(FMath::Frac(Seconds) * 10.f), 0, 9);
	MinDisplay->SetText(FText::FromString(FString::Printf(TEXT("%02d:"), Min)));
	SecDisplay->SetText(FText::FromString(FString::Printf(TEXT("%02d."), Sec)));
	MilliDisplay->SetText(FText::FromString(FString::FromInt(Tenth)));
}

void UTURaceHUD::SetWorldRecord(const FString& User, int32 Min, int32 Sec, float Milli)
{
	WRUser->SetText(FText::FromString(User));
	WRMin->SetText(FText::FromString(FString::Printf(TEXT("%02d:"), Min)));
	WRSec->SetText(FText::FromString(FString::Printf(TEXT("%02d."), Sec)));
	WRMilli->SetText(FText::FromString(FString::FromInt(FMath::FloorToInt(Milli))));
}

void UTURaceHUD::SetLapInfo(const FString& Text)
{
	LapLabel->SetText(FText::FromString(Text));
}

void UTURaceHUD::SetCountdown(const FString& Text, bool bVisible)
{
	CountdownText->SetText(FText::FromString(Text));
	CountdownText->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

void UTURaceHUD::ShowFinish(const FString& Label, bool bAskForName)
{
	NewWRLabel->SetText(FText::FromString(Label));
	NewWRLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	const ESlateVisibility V = bAskForName ? ESlateVisibility::Visible : ESlateVisibility::Hidden;
	WRInput->SetVisibility(V);
	WRSubmit->SetVisibility(V);
	if (bAskForName) { WRInput->SetKeyboardFocus(); }
}

void UTURaceHUD::SetMuteIcon(bool bMuted)
{
	MuteImage->SetBrushFromTexture(bMuted ? UnmuteTex : MuteTex, false);
	MuteImage->SetDesiredSizeOverride(FVector2D(46.f, 39.f));
}

void UTURaceHUD::OnMenu()
{
	if (ATURaceGameMode* GM = GetWorld()->GetAuthGameMode<ATURaceGameMode>()) { GM->LoadMenu(); }
}

void UTURaceHUD::OnRestart()
{
	if (ATURaceGameMode* GM = GetWorld()->GetAuthGameMode<ATURaceGameMode>()) { GM->RestartRace(); }
}

void UTURaceHUD::OnMute()
{
	if (ATURaceGameMode* GM = GetWorld()->GetAuthGameMode<ATURaceGameMode>()) { SetMuteIcon(GM->ToggleMusic()); }
}

void UTURaceHUD::OnSubmit()
{
	if (ATURaceGameMode* GM = GetWorld()->GetAuthGameMode<ATURaceGameMode>())
	{
		GM->SubmitName(WRInput->GetText().ToString());
	}
	WRInput->SetVisibility(ESlateVisibility::Hidden);
	WRSubmit->SetVisibility(ESlateVisibility::Hidden);
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

// ------------------------------------------------------------------------------------------------ main menu

namespace TUMenu
{
	struct FTrackEntry { const TCHAR* Key; const TCHAR* Map; const TCHAR* Title; };
	static const FTrackEntry Tracks[] = {
		{ TEXT("trackAlpine"), TEXT("Track_Alpine"), TEXT("ALPINE RING  (v4)") },
		{ TEXT("trackEaster"), TEXT("Track_Easter"), TEXT("EASTER CLASSIC") },
	};
}

void UTUMenuWidget::BuildTree(UCanvasPanel* Root)
{
	using namespace TUUI;
	const FVector2D C(0.5f, 0.5f), BottomCenter(0.5f, 0.f), BR(1, 0), BL(0, 0);
	const FLinearColor ButtonBg(0.12f, 0.13f, 0.18f, 0.92f);

	UImage* Bg = WidgetTree->ConstructWidget<UImage>();
	Bg->SetColorAndOpacity(FLinearColor(0.03f, 0.06f, 0.11f, 1.f));
	UCanvasPanelSlot* BgSlot = Root->AddChildToCanvas(Bg);
	BgSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	BgSlot->SetOffsets(FMargin(0));

	MakeText(Root, TEXT("TAMISCHES UMMERFETZN"), FVector2D(0.5f, 1.f), FVector2D(0.f, -100.f), FVector2D(1000.f, 90.f), 64, ButtonYellow, true);
	MakeText(Root, TEXT("Version 4"), FVector2D(0.5f, 1.f), FVector2D(0.f, -165.f), FVector2D(600.f, 40.f), 28, Cyan, true);

	UButton* PlayAlpine = MakeButton(Root, TEXT("PLAY  ALPINE RING"), C, FVector2D(0.f, 135.f), FVector2D(440.f, 62.f), 40, ButtonYellow);
	UButton* PlayEaster = MakeButton(Root, TEXT("PLAY  EASTER CLASSIC"), C, FVector2D(0.f, 62.f), FVector2D(440.f, 52.f), 30, ButtonYellow);
	UTextBlock* CarText = nullptr;
	UButton* Car = MakeButton(Root, TEXT(" "), C, FVector2D(0.f, -8.f), FVector2D(440.f, 52.f), 26, Cyan, &CarText);
	CarLabel = CarText;
	UButton* Leader = MakeButton(Root, TEXT("LEADERBOARD"), C, FVector2D(0.f, -78.f), FVector2D(440.f, 52.f), 30, ButtonYellow);
	UButton* Quit = MakeButton(Root, TEXT("QUIT"), BottomCenter, FVector2D(0.f, 95.f), FVector2D(202.f, 52.f), 30, ButtonYellow);
	for (UButton* B : { PlayAlpine, PlayEaster, Car, Leader, Quit }) { B->SetBackgroundColor(ButtonBg); }
	PlayAlpine->OnClicked.AddDynamic(this, &UTUMenuWidget::OnPlay);
	PlayEaster->OnClicked.AddDynamic(this, &UTUMenuWidget::OnPlayEaster);
	Car->OnClicked.AddDynamic(this, &UTUMenuWidget::OnCar);
	Leader->OnClicked.AddDynamic(this, &UTUMenuWidget::OnLeaderboard);
	Quit->OnClicked.AddDynamic(this, &UTUMenuWidget::OnQuit);

	MakeImage(Root, LoadUITexture(TEXT("logo200x201Easter")), BL, FVector2D(74.f, 75.f), FVector2D(150.f, 150.f));
	const FLinearColor Orange(1.f, 0.778f, 0.429f);
	MakeText(Root, FString::Printf(TEXT("Version: %s"), UTULeaderboard::VersionNR), BR, FVector2D(-110.f, 15.f), FVector2D(160.f, 30.f), 14, Orange);

	MakeText(Root, TEXT("W/S or arrows: drive   A/D: steer   SPACE: handbrake   SHIFT: boost   G: back on track   C: camera   R: restart"),
		BottomCenter, FVector2D(0.f, 28.f), FVector2D(1300.f, 30.f), 16, FLinearColor(0.8f, 0.8f, 0.8f), true);

	// leaderboard panel (per track)
	LeaderboardPanel = WidgetTree->ConstructWidget<UCanvasPanel>();
	UCanvasPanelSlot* LS = Root->AddChildToCanvas(LeaderboardPanel);
	LS->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 1.f));
	LS->SetAlignment(FVector2D(0.5f, 0.f));
	LS->SetOffsets(FMargin(0.f, 0.f, 900.f, 0.f));
	UImage* LBg = WidgetTree->ConstructWidget<UImage>();
	LBg->SetColorAndOpacity(FLinearColor(0.02f, 0.02f, 0.05f, 1.f));
	UCanvasPanelSlot* LBgS = LeaderboardPanel->AddChildToCanvas(LBg);
	LBgS->SetAnchors(FAnchors(0, 0, 1, 1));
	LBgS->SetOffsets(FMargin(0));

	MakeText(LeaderboardPanel, TEXT("LEADERBOARD"), FVector2D(0.5f, 1.f), FVector2D(0.f, -60.f), FVector2D(628.f, 70.f), 40, FLinearColor(0.632f, 0.478f, 0.0566f), true);
	UTextBlock* TrackText = nullptr;
	UButton* TrackBtn = MakeButton(LeaderboardPanel, TEXT(" "), FVector2D(0.5f, 1.f), FVector2D(0.f, -125.f), FVector2D(420.f, 44.f), 24, Cyan, &TrackText);
	TrackLabel = TrackText;
	TrackBtn->SetBackgroundColor(ButtonBg);
	TrackBtn->OnClicked.AddDynamic(this, &UTUMenuWidget::OnNextTrack);
	UButton* Back = MakeButton(LeaderboardPanel, TEXT("Back"), FVector2D(0.f, 1.f), FVector2D(70.f, -60.f), FVector2D(100.f, 40.f), 25, FLinearColor(0.6226f, 0.4907f, 0.0323f));
	Back->SetBackgroundColor(ButtonBg);
	Back->OnClicked.AddDynamic(this, &UTUMenuWidget::OnLeaderboard);
	StatusLabel = MakeText(LeaderboardPanel, TEXT(""), FVector2D(0.5f, 0.f), FVector2D(0.f, 40.f), FVector2D(700.f, 30.f), 16, FLinearColor(0.7f, 0.7f, 0.7f), true);

	const float Top = 90.f, RowH = 34.f;
	MakeText(LeaderboardPanel, TEXT("Place"), C, FVector2D(-230.f, Top), FVector2D(121.f, 31.f), 20, Yellow, true);
	MakeText(LeaderboardPanel, TEXT("Time"), C, FVector2D(-60.f, Top), FVector2D(160.f, 31.f), 20, Yellow, true);
	MakeText(LeaderboardPanel, TEXT("Username"), C, FVector2D(160.f, Top), FVector2D(300.f, 31.f), 20, Yellow, true);
	for (int32 i = 1; i <= UTULeaderboard::NumRecords; ++i)
	{
		const float Y = Top - i * RowH;
		MakeText(LeaderboardPanel, FString::FromInt(i), C, FVector2D(-230.f, Y), FVector2D(121.f, 31.f), 20, Yellow, true);
		TimeLabels.Add(MakeText(LeaderboardPanel, TEXT("--:--.-"), C, FVector2D(-60.f, Y), FVector2D(160.f, 31.f), 20, Yellow, true));
		NameLabels.Add(MakeText(LeaderboardPanel, TEXT("---"), C, FVector2D(160.f, Y), FVector2D(300.f, 31.f), 20, Yellow, true));
	}
	LeaderboardPanel->SetVisibility(ESlateVisibility::Collapsed);

	// new version panel (VersionCheck.cs) - only shown when Firebase is configured
	UpdatePanel = WidgetTree->ConstructWidget<UCanvasPanel>();
	UCanvasPanelSlot* US = Root->AddChildToCanvas(UpdatePanel);
	US->SetAnchors(FAnchors(0.5f, 0.5f));
	US->SetAlignment(FVector2D(0.5f, 0.5f));
	US->SetSize(FVector2D(620.f, 460.f));
	UImage* UBg = WidgetTree->ConstructWidget<UImage>();
	UBg->SetColorAndOpacity(FLinearColor(0.02f, 0.02f, 0.05f, 0.97f));
	UCanvasPanelSlot* UBgS = UpdatePanel->AddChildToCanvas(UBg);
	UBgS->SetAnchors(FAnchors(0, 0, 1, 1));
	UBgS->SetOffsets(FMargin(0));
	MakeText(UpdatePanel, TEXT("NEW VERSION AVAILABLE"), FVector2D(0.5f, 1.f), FVector2D(0.f, -57.f), FVector2D(560.f, 40.f), 25, Yellow, true);
	UpdateText = MakeText(UpdatePanel, TEXT(""), C, FVector2D(2.3f, -10.f), FVector2D(517.f, 180.f), 20, Yellow, true);
	UpdateText->SetAutoWrapText(true);
	UButton* UQuit = MakeButton(UpdatePanel, TEXT("QUIT"), C, FVector2D(-120.f, -170.f), FVector2D(200.f, 56.f), 20, FLinearColor(1.f, 0.866f, 0.f));
	UButton* UCont = MakeButton(UpdatePanel, TEXT("CONTINUE"), C, FVector2D(120.f, -170.f), FVector2D(200.f, 56.f), 20, FLinearColor(1.f, 0.866f, 0.f));
	UQuit->OnClicked.AddDynamic(this, &UTUMenuWidget::OnQuit);
	UCont->OnClicked.AddDynamic(this, &UTUMenuWidget::OnCloseUpdate);
	UQuit->SetBackgroundColor(ButtonBg);
	UCont->SetBackgroundColor(ButtonBg);
	UpdatePanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UTUMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshCarLabel();
	FillLeaderboard();
}

void UTUMenuWidget::RefreshCarLabel()
{
	const UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>();
	CarLabel->SetText(FText::Format(FText::FromString(TEXT("CAR:  {0}")), UTUSession::CarName(S ? S->Car : ETUCarChoice::TrackDefault)));
}

void UTUMenuWidget::FillLeaderboard()
{
	UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>();
	const FString Key = S ? S->MenuTrackKey : TEXT("trackAlpine");
	for (const TUMenu::FTrackEntry& T : TUMenu::Tracks)
	{
		if (Key == T.Key) { TrackLabel->SetText(FText::FromString(FString::Printf(TEXT("<  %s  >"), T.Title))); }
	}
	if (UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>())
	{
		const TArray<FTURecordEntry>& R = LB->GetRecords(Key);
		for (int32 i = 0; i < TimeLabels.Num() && i < R.Num(); ++i)
		{
			TimeLabels[i]->SetText(FText::FromString(R[i].TimeString()));
			NameLabels[i]->SetText(FText::FromString(R[i].IsPlaceholder() ? TEXT("---") : R[i].Username));
		}
		StatusLabel->SetText(FText::FromString(LB->IsFirebaseEnabled() ? TEXT("online leaderboard (Firebase)") : TEXT("local leaderboard on this PC")));
	}
}

void UTUMenuWidget::ShowNewVersion(const FString& Version)
{
	UpdateText->SetText(FText::FromString(FString::Printf(
		TEXT("For the sake of fairness you need to download the newer Version (%s). You are running %s."), *Version, UTULeaderboard::VersionNR)));
	UpdatePanel->SetVisibility(ESlateVisibility::Visible);
}

void UTUMenuWidget::OnPlay()
{
	UGameplayStatics::OpenLevel(this, FName(TUMenu::Tracks[0].Map));
}

void UTUMenuWidget::OnPlayEaster()
{
	UGameplayStatics::OpenLevel(this, FName(TUMenu::Tracks[1].Map));
}

void UTUMenuWidget::OnCar()
{
	if (UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>())
	{
		S->Car = (ETUCarChoice)(((int32)S->Car + 1) % 3);
	}
	RefreshCarLabel();
}

void UTUMenuWidget::OnNextTrack()
{
	if (UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>())
	{
		S->MenuTrackKey = S->MenuTrackKey == TUMenu::Tracks[0].Key ? TUMenu::Tracks[1].Key : TUMenu::Tracks[0].Key;
	}
	OnLeaderboard();
	OnLeaderboard();   // re-open = refresh + fetch
}

void UTUMenuWidget::OnLeaderboard()
{
	const bool bShow = LeaderboardPanel->GetVisibility() == ESlateVisibility::Collapsed;
	LeaderboardPanel->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bShow)
	{
		FillLeaderboard();
		UTULeaderboard* LB = GetGameInstance()->GetSubsystem<UTULeaderboard>();
		const UTUSession* S = GetGameInstance()->GetSubsystem<UTUSession>();
		if (LB && S)
		{
			TWeakObjectPtr<UTUMenuWidget> WeakThis(this);
			LB->FetchRecords(S->MenuTrackKey, FTURecordsLoaded::CreateLambda([WeakThis](bool) { if (WeakThis.IsValid()) { WeakThis->FillLeaderboard(); } }));
		}
	}
}

void UTUMenuWidget::OnQuit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UTUMenuWidget::OnCloseUpdate()
{
	UpdatePanel->SetVisibility(ESlateVisibility::Collapsed);
}
