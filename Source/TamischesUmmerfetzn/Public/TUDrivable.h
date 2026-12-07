// Common interface for every player car (classic RallyCar and the v4 Chaos SportsCar),
// so HUD, game mode and triggers do not depend on a concrete vehicle class.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TUDrivable.generated.h"

UINTERFACE(MinimalAPI)
class UTUDrivable : public UInterface
{
	GENERATED_BODY()
};

class TAMISCHESUMMERFETZN_API ITUDrivable
{
	GENERATED_BODY()

public:
	virtual float GetSpeedKmh() const = 0;
	/** Nitro / boost gauge 0..100 (Unity "powerShift"). */
	virtual float GetBoostPercent() const = 0;
	/** 0 = reverse/neutral, 1.. = forward gears */
	virtual int32 GetGearForHud() const = 0;
	/** Lets the game mode drive the car (headless tests, attract mode). */
	virtual void SetAutopilot(bool bEnabled, float Throttle, float Steer) = 0;
	/** Put the car back on the road (G key). */
	virtual void ResetToTrack() = 0;
};
