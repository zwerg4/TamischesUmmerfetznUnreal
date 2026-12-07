// Version 4 car: Epic's SportsCar (vehicle template) on native Chaos Vehicle physics,
// extended with the Tamisches Ummerfetzn mechanics (boost gauge, reset, camera views, engine sound).
#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "ChaosVehicleWheel.h"
#include "TUDrivable.h"
#include "TUSportsCar.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UAudioComponent;
class UStaticMeshComponent;

UCLASS()
class TAMISCHESUMMERFETZN_API UTUSportsWheelFront : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	UTUSportsWheelFront();
};

UCLASS()
class TAMISCHESUMMERFETZN_API UTUSportsWheelRear : public UChaosVehicleWheel
{
	GENERATED_BODY()
public:
	UTUSportsWheelRear();
};

UCLASS()
class TAMISCHESUMMERFETZN_API ATUSportsCar : public AWheeledVehiclePawn, public ITUDrivable
{
	GENERATED_BODY()

public:
	ATUSportsCar();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ITUDrivable
	virtual float GetSpeedKmh() const override;
	virtual float GetBoostPercent() const override { return Boost; }
	virtual int32 GetGearForHud() const override;
	virtual void SetAutopilot(bool bEnabled, float Throttle, float Steer) override;
	virtual void ResetToTrack() override;

	// Epic's SportsCar skeletal mesh is only the physics rig; the visible parts are static meshes
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ChassisBody;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ChassisGlass;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> WheelMeshes;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> ChaseArm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> ChaseCamera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> HoodArm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> HoodCamera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> EngineLow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> EngineHigh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> BoostAudio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> SkidAudio;

	UPROPERTY(EditAnywhere, Category = "Boost") float BoostAcceleration = 5.5f;   // m/s^2 extra while boosting
	UPROPERTY(EditAnywhere, Category = "Boost") float BoostDrainPerSecond = 25.f;
	UPROPERTY(EditAnywhere, Category = "Boost") float BoostRechargePerSecond = 5.f;
	UPROPERTY(EditAnywhere, Category = "Control") bool bActiveControl = true;

protected:
	void ReadInput(float Dt);
	void ApplyCameraView();
	void UpdateAudio(float Dt);

	float Boost = 100.f;
	bool bBoostLocked = false;   // RCK "shifmotor": empty gauge must refill to 20% before reuse
	int32 CameraView = 0;
	float FlipTimer = 0.f;
	float ResetCooldown = 0.f;

	bool bAutopilot = false;
	float AutoThrottle = 0.f;
	float AutoSteer = 0.f;
	float SmoothedSteer = 0.f;
};
