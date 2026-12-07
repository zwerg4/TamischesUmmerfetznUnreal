// UI of the Unity version (UIDisplay canvas in Track_Easter, Canvas in StartScene), built in C++.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TUWidgets.generated.h"

class UCanvasPanel;
class UTextBlock;
class UButton;
class UImage;
class UEditableTextBox;
class UBorder;
class UTexture2D;
class UWidget;

/** Small helpers to place widgets with Unity-RectTransform-like numbers (anchor, anchoredPosition, sizeDelta). */
UCLASS(Abstract)
class TAMISCHESUMMERFETZN_API UTUBaseWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void BuildTree(UCanvasPanel* Root) {}

	/** Unity anchors use y-up; pass Unity values, they are converted. */
	void Place(UCanvasPanel* Canvas, UWidget* W, FVector2D AnchorUnity, FVector2D AnchoredPosUnity, FVector2D Size);
	UTextBlock* MakeText(UCanvasPanel* Canvas, const FString& Text, FVector2D Anchor, FVector2D Pos, FVector2D Size, int32 UnityFontSize,
		FLinearColor Color, bool bCenter = false);
	UButton* MakeButton(UCanvasPanel* Canvas, const FString& Label, FVector2D Anchor, FVector2D Pos, FVector2D Size, int32 UnityFontSize,
		FLinearColor TextColor, UTextBlock** OutLabel = nullptr);
	UImage* MakeImage(UCanvasPanel* Canvas, UTexture2D* Tex, FVector2D Anchor, FVector2D Pos, FVector2D Size, FLinearColor Tint = FLinearColor::White);
	static UTexture2D* LoadUITexture(const TCHAR* Name);
	static struct FSlateFontInfo Font(int32 UnityFontSize);
};

UCLASS()
class TAMISCHESUMMERFETZN_API UTURaceHUD : public UTUBaseWidget
{
	GENERATED_BODY()

public:
	void SetLapTime(float Seconds);
	void SetWorldRecord(const FString& User, int32 Min, int32 Sec, float Milli);
	void SetCountdown(const FString& Text, bool bVisible);
	void ShowFinish(const FString& Label, bool bAskForName);
	void SetMuteIcon(bool bMuted);
	void SetLapInfo(const FString& Text);

protected:
	virtual void BuildTree(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void OnMenu();
	UFUNCTION() void OnRestart();
	UFUNCTION() void OnMute();
	UFUNCTION() void OnSubmit();

	UPROPERTY() TObjectPtr<UTextBlock> MinDisplay;
	UPROPERTY() TObjectPtr<UTextBlock> SecDisplay;
	UPROPERTY() TObjectPtr<UTextBlock> MilliDisplay;
	UPROPERTY() TObjectPtr<UTextBlock> WRMin;
	UPROPERTY() TObjectPtr<UTextBlock> WRSec;
	UPROPERTY() TObjectPtr<UTextBlock> WRMilli;
	UPROPERTY() TObjectPtr<UTextBlock> WRUser;
	UPROPERTY() TObjectPtr<UTextBlock> SpeedLabel;
	UPROPERTY() TObjectPtr<UTextBlock> BoostLabel;
	UPROPERTY() TObjectPtr<UTextBlock> CountdownText;
	UPROPERTY() TObjectPtr<UTextBlock> GearLabel;
	UPROPERTY() TObjectPtr<UTextBlock> LapLabel;
	UPROPERTY() TObjectPtr<UTextBlock> NewWRLabel;
	UPROPERTY() TObjectPtr<UEditableTextBox> WRInput;
	UPROPERTY() TObjectPtr<UButton> WRSubmit;
	UPROPERTY() TObjectPtr<UImage> MuteImage;
	UPROPERTY() TObjectPtr<UTexture2D> MuteTex;
	UPROPERTY() TObjectPtr<UTexture2D> UnmuteTex;
};

UCLASS()
class TAMISCHESUMMERFETZN_API UTUMenuWidget : public UTUBaseWidget
{
	GENERATED_BODY()

public:
	void ShowNewVersion(const FString& Version);
	void ToggleLeaderboardForTest() { OnLeaderboard(); }

protected:
	virtual void BuildTree(UCanvasPanel* Root) override;
	virtual void NativeConstruct() override;

	UFUNCTION() void OnPlay();
	UFUNCTION() void OnPlayEaster();
	UFUNCTION() void OnCar();
	UFUNCTION() void OnNextTrack();
	UFUNCTION() void OnLeaderboard();
	UFUNCTION() void OnQuit();
	UFUNCTION() void OnCloseUpdate();
	void FillLeaderboard();
	void RefreshCarLabel();

	UPROPERTY() TObjectPtr<UCanvasPanel> LeaderboardPanel;
	UPROPERTY() TObjectPtr<UCanvasPanel> UpdatePanel;
	UPROPERTY() TObjectPtr<UTextBlock> UpdateText;
	UPROPERTY() TObjectPtr<UTextBlock> CarLabel;
	UPROPERTY() TObjectPtr<UTextBlock> TrackLabel;
	UPROPERTY() TObjectPtr<UTextBlock> StatusLabel;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TimeLabels;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> NameLabels;
};
