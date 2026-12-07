// Per-session player choices that survive level changes (car selection, music mute) + music helper.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TUSession.generated.h"

class UAudioComponent;

UENUM(BlueprintType)
enum class ETUCarChoice : uint8
{
	TrackDefault,   // whatever car the track was built with
	SportsCar,      // v4 Chaos sports car
	RallyCar,       // classic RCK rally car
};

UCLASS()
class TAMISCHESUMMERFETZN_API UTUSession : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY() ETUCarChoice Car = ETUCarChoice::TrackDefault;
	UPROPERTY() bool bMusicMuted = false;
	/** Leaderboard track shown in the menu. */
	UPROPERTY() FString MenuTrackKey = TEXT("trackAlpine");

	static FText CarName(ETUCarChoice Choice);
	UClass* GetCarClass() const;

	/** Music is mixed quietly and faded in so it never blasts at the start. */
	static constexpr float MusicVolume = 0.16f;
	static constexpr float MusicFadeIn = 4.f;
	static UAudioComponent* StartMusic(UObject* WorldContext, const TCHAR* SoundName, bool bPersistAcrossLevels = false);
};
