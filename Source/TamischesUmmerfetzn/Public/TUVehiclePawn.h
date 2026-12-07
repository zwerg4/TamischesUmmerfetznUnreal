// Port of the RCK 2.3 "VehicleControl" + chase camera from the Unity version.
// Unity used WheelColliders; here a raycast-suspension arcade model emulates the same
// behaviour (automatic gears, efficiency table, nitro "powerShift", handbrake, reset).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TUDrivable.h"
#include "TUVehiclePawn.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UAudioComponent;
class USoundBase;

USTRUCT()
struct FTUWheel
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<USceneComponent> Pivot = nullptr;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh = nullptr;

	FVector LocalAnchor = FVector::ZeroVector;  // wheel centre at full compression (car space, cm)
	bool bFront = false;
	bool bGrounded = false;
	float Extension = 0.f;        // cm, 0 = fully compressed
	float LastCompression = 0.f;  // m
	float SpinDeg = 0.f;
	float SteerDeg = 0.f;
	float LateralSlip = 0.f;
};

UCLASS()
class TAMISCHESUMMERFETZN_API ATUVehiclePawn : public APawn, public ITUDrivable
{
	GENERATED_BODY()

public:
	ATUVehiclePawn();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
		FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

	// --- values read by the HUD (same meaning as in Unity) ---
	virtual float GetSpeedKmh() const override { return SpeedKmh; }
	virtual float GetBoostPercent() const override { return PowerShift; }
	virtual int32 GetGearForHud() const override { return CurrentGear; }
	virtual void SetAutopilot(bool bEnabled, float Throttle, float SteerIn) override { bAutopilot = bEnabled; AutoThrottle = Throttle; AutoSteer = SteerIn; }
	virtual void ResetToTrack() override { ResetCar(); }
	UFUNCTION(BlueprintPure) float GetPowerShift() const { return PowerShift; }
	UFUNCTION(BlueprintPure) int32 GetCurrentGear() const { return CurrentGear; }
	UFUNCTION(BlueprintPure) float GetMotorRPM() const { return MotorRPM; }

	/** RestCar() from VehicleCamera: pop the car up and put it back on its wheels. */
	UFUNCTION(BlueprintCallable) void ResetCar();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle") bool bActiveControl = true;

	// ---------------- components ----------------
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Chassis;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> VisualRoot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> GlassMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> InsideMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> SteerMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> PivotFL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> PivotFR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> PivotBL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> PivotBR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WheelFL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WheelFR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WheelBL;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> WheelBR;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraArm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> IdleAudio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> LowAudio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> HighAudio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> NitroAudio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> GearAudio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> SkidAudio;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> CrashAudio;

	// ---------------- assets (imported from the Unity project) ----------------
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> BodyAsset;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> GlassAsset;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> InsideAsset;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> SteerAsset;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> WheelFLAsset;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> WheelFRAsset;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> WheelBLAsset;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Assets") TSoftObjectPtr<UStaticMesh> WheelBRAsset;

	// ---------------- tuning (RCK carSetting values where they map 1:1) ----------------
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float MassKg = 2000.f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float WheelRadius = 45.f;          // cm (Radius 0.45)
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float SuspensionTravel = 25.f;     // cm (Distance 0.2)
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float SpringRate = 35000.f;        // N/m
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float DamperRate = 4500.f;         // Ns/m
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float CarPower = 120.f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float ShiftPower = 150.f;          // nitro torque
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float TorqueToForce = 18.f;        // N per (power*gear*eff)
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float BrakeForce = 14000.f;        // N total
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float MaxSteerAngle = 30.f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float ShiftDownRPM = 1400.f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float ShiftUpRPM = 3600.f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float IdleRPM = 700.f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") TArray<float> Gears = { -9.f, 9.f, 4.f, 3.f, 2.f, 1.f };
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float LimitBackwardSpeed = 60.f;   // km/h
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float LimitForwardSpeed = 220.f;   // km/h
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float TireGrip = 1.25f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float HandbrakeRearGrip = 0.45f;
	UPROPERTY(EditAnywhere, Category = "Vehicle|Setup") float DragCoefficient = 0.45f;     // 0.5*rho*Cd*A

	/** Unity chase camera was parented to the car (View2 -> Main Camera). */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Camera") TArray<FTransform> CameraViews;

protected:
	void LoadAssets();
	void SetupWheelPivot(USceneComponent* Pivot, UStaticMeshComponent* Mesh);
	void ReadInput(float Dt);
	void UpdateGearbox();
	void ShiftUp();
	void ShiftDown();
	void UpdateWheels(float Dt);
	void UpdateAudio(float Dt);
	void UpdateCamera(float Dt);

	TArray<FTUWheel> Wheels;

	// state (names follow VehicleControl.cs)
	float Steer = 0.f;
	float Accel = 0.f;
	bool bBrake = false;
	bool bShift = false;
	bool bShiftMotor = true;
	float PowerShift = 100.f;
	float CurTorque = 120.f;
	float SpeedKmh = 0.f;
	float ForwardSpeed = 0.f;     // m/s, signed
	int32 CurrentGear = 1;
	float MotorRPM = 0.f;
	float ShiftDelay = 0.f;
	float ShiftTime = 0.f;
	float PitchDelay = 0.f;
	float Slip2 = 0.f;
	float ResetCooldown = 0.f;
	float Elapsed = 0.f;
	int32 CameraIndex = 0;
	float SmoothedThrottle = 0.f;
	float SmoothedSteerInput = 0.f;

	// automated test drive (-TUAutoDrive on the command line), used for headless validation
	bool bAutoDrive = false;
	bool bAutopilot = false;
	float AutoThrottle = 0.f;
	float AutoSteer = 0.f;
	float AutoLogTimer = 0.f;
};
