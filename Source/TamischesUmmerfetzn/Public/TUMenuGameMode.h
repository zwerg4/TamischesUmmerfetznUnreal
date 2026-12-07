// StartScene: menu (Play.cs, Leaderboard.cs, Quit.cs, VersionCheck.cs, Music.cs)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TUMenuGameMode.generated.h"

class UTUMenuWidget;

UCLASS()
class TAMISCHESUMMERFETZN_API ATUMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATUMenuGameMode();
	virtual void BeginPlay() override;

protected:
	UPROPERTY() TObjectPtr<UTUMenuWidget> Menu;
};
