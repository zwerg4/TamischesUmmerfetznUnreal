#include "TUSportsCar.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Curves/CurveFloat.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "TURoadSpline.h"
#include "TURaceGameMode.h"

// ------------------------------------------------------------------ wheels (values from Epic's vehicle template)

UTUSportsWheelFront::UTUSportsWheelFront()
{
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	MaxSteerAngle = 40.f;
	WheelRadius = 39.f;
	WheelWidth = 35.f;
	FrictionForceMultiplier = 3.f;
	MaxBrakeTorque = 4500.f;
	MaxHandBrakeTorque = 6000.f;
}

UTUSportsWheelRear::UTUSportsWheelRear()
{
	AxleType = EAxleType::Rear;
	bAffectedByHandbrake = true;
	bAffectedByEngine = true;
	WheelRadius = 40.f;
	WheelWidth = 40.f;
	FrictionForceMultiplier = 4.f;
	SlipThreshold = 100.f;
	SkidThreshold = 100.f;
	MaxSteerAngle = 0.f;
	MaxHandBrakeTorque = 6000.f;
}

// ------------------------------------------------------------------ car

static USoundBase* TULoadCarSound(const TCHAR* Name)
{
	return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/TU/Audio/%s.%s"), Name, Name));
}

ATUSportsCar::ATUSportsCar()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> CarMesh(TEXT("/Game/Vehicles/SportsCar/SKM_SportsCar.SKM_SportsCar"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> CarAnim(TEXT("/Game/Vehicles/SportsCar/ABP_SportsCar"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMeshAsset(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar.SM_SportsCar"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GlassMeshAsset(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Glass.SM_SportsCar_Glass"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WheelMeshAsset(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Wheel.SM_SportsCar_Wheel"));
	static ConstructorHelpers::FObjectFinder<UCurveFloat> TorqueCurve(TEXT("/Game/VehicleTemplate/Blueprints/SportsCar/FC_Torque_SportsCar.FC_Torque_SportsCar"));

	USkeletalMeshComponent* Body = GetMesh();
	if (CarMesh.Succeeded()) { Body->SetSkeletalMesh(CarMesh.Object); }
	if (CarAnim.Succeeded()) { Body->SetAnimInstanceClass(CarAnim.Class); }
	Body->SetSimulatePhysics(true);
	Body->SetCollisionProfileName(FName("Vehicle"));
	Body->SetNotifyRigidBodyCollision(true);
	Body->SetGenerateOverlapEvents(true);

	auto MakeVisual = [this, Body](const FName Name, UStaticMesh* PartMesh, const FName Socket) {
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Body, Socket);
		C->SetStaticMesh(PartMesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	ChassisBody = MakeVisual(TEXT("ChassisBody"), BodyMeshAsset.Object, NAME_None);
	ChassisGlass = MakeVisual(TEXT("ChassisGlass"), GlassMeshAsset.Object, NAME_None);
	const TCHAR* WheelNames[4] = { TEXT("WheelFL"), TEXT("WheelFR"), TEXT("WheelBL"), TEXT("WheelBR") };
	const TCHAR* WheelBones[4] = { TEXT("Phys_Wheel_FL"), TEXT("Phys_Wheel_FR"), TEXT("Phys_Wheel_BL"), TEXT("Phys_Wheel_BR") };
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* W = MakeVisual(WheelNames[i], WheelMeshAsset.Object, FName(WheelBones[i]));
		const bool bLeft = (i % 2) == 0;
		W->SetRelativeRotation(FRotator(0.f, bLeft ? -90.f : 90.f, 0.f));
		W->SetRelativeScale3D(FVector(bLeft ? -1.f : 1.f, 1.f, 1.f));
		WheelMeshes.Add(W);
	}

	UChaosWheeledVehicleMovementComponent* Move = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	Move->ChassisHeight = 144.f;
	Move->DragCoefficient = 0.31f;
	Move->bLegacyWheelFrictionPosition = true;
	Move->WheelSetups.SetNum(4);
	const TCHAR* Bones[4] = { TEXT("Phys_Wheel_FL"), TEXT("Phys_Wheel_FR"), TEXT("Phys_Wheel_BL"), TEXT("Phys_Wheel_BR") };
	for (int32 i = 0; i < 4; ++i)
	{
		Move->WheelSetups[i].WheelClass = i < 2 ? UTUSportsWheelFront::StaticClass() : UTUSportsWheelRear::StaticClass();
		Move->WheelSetups[i].BoneName = FName(Bones[i]);
		Move->WheelSetups[i].AdditionalOffset = FVector::ZeroVector;
	}
	Move->EngineSetup.MaxTorque = 750.f;
	Move->EngineSetup.MaxRPM = 7000.f;
	Move->EngineSetup.EngineIdleRPM = 900.f;
	Move->EngineSetup.EngineBrakeEffect = 0.2f;
	Move->EngineSetup.EngineRevUpMOI = 5.f;
	Move->EngineSetup.EngineRevDownRate = 600.f;
	if (TorqueCurve.Succeeded()) { Move->EngineSetup.TorqueCurve.ExternalCurve = TorqueCurve.Object; }
	Move->TransmissionSetup.bUseAutomaticGears = true;
	Move->TransmissionSetup.bUseAutoReverse = true;
	Move->TransmissionSetup.FinalRatio = 2.81f;
	Move->TransmissionSetup.ChangeUpRPM = 6000.f;
	Move->TransmissionSetup.ChangeDownRPM = 2000.f;
	Move->TransmissionSetup.GearChangeTime = 0.2f;
	Move->TransmissionSetup.TransmissionEfficiency = 0.9f;
	Move->TransmissionSetup.ForwardGearRatios = { 4.25f, 2.52f, 1.66f, 1.22f, 1.0f };
	Move->TransmissionSetup.ReverseGearRatios = { 4.04f };
	Move->SteeringSetup.SteeringType = ESteeringType::Ackermann;
	Move->SteeringSetup.AngleRatio = 0.7f;

	// cameras: chase (default), far chase, hood
	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(Body);
	ChaseArm->TargetArmLength = 650.f;
	ChaseArm->SocketOffset.Z = 150.f;
	ChaseArm->bDoCollisionTest = false;
	ChaseArm->bInheritPitch = false;
	ChaseArm->bInheritRoll = false;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraRotationLagSpeed = 3.f;
	ChaseArm->CameraLagMaxDistance = 50.f;
	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm);
	ChaseCamera->SetFieldOfView(90.f);

	HoodArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("HoodArm"));
	HoodArm->SetupAttachment(Body);
	HoodArm->TargetArmLength = 0.f;
	HoodArm->bDoCollisionTest = false;
	HoodArm->bEnableCameraRotationLag = true;
	HoodArm->CameraRotationLagSpeed = 15.f;
	HoodArm->SetRelativeLocation(FVector(30.f, 0.f, 120.f));
	HoodCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("HoodCamera"));
	HoodCamera->SetupAttachment(HoodArm);
	HoodCamera->bAutoActivate = false;
	HoodCamera->SetFieldOfView(95.f);

	auto MakeAudio = [this, Body](const FName Name) {
		UAudioComponent* A = CreateDefaultSubobject<UAudioComponent>(Name);
		A->SetupAttachment(Body);
		A->bAutoActivate = false;
		return A;
	};
	EngineLow = MakeAudio(TEXT("EngineLow"));
	EngineHigh = MakeAudio(TEXT("EngineHigh"));
	BoostAudio = MakeAudio(TEXT("BoostAudio"));
	SkidAudio = MakeAudio(TEXT("SkidAudio"));
}

void ATUSportsCar::BeginPlay()
{
	Super::BeginPlay();
	EngineLow->SetSound(TULoadCarSound(TEXT("Engine_Low")));
	EngineHigh->SetSound(TULoadCarSound(TEXT("Engine_High")));
	BoostAudio->SetSound(TULoadCarSound(TEXT("Nitro")));
	SkidAudio->SetSound(TULoadCarSound(TEXT("Brake")));
	for (UAudioComponent* A : { EngineLow.Get(), EngineHigh.Get(), SkidAudio.Get() })
	{
		A->SetVolumeMultiplier(0.f);
		A->Play();
	}
	ApplyCameraView();
}

float ATUSportsCar::GetSpeedKmh() const
{
	return FMath::Abs(GetVehicleMovementComponent()->GetForwardSpeed()) * 0.036f;
}

int32 ATUSportsCar::GetGearForHud() const
{
	return GetVehicleMovementComponent()->GetCurrentGear();
}

void ATUSportsCar::SetAutopilot(bool bEnabled, float Throttle, float Steer)
{
	bAutopilot = bEnabled;
	AutoThrottle = Throttle;
	AutoSteer = Steer;
}

void ATUSportsCar::ResetToTrack()
{
	if (ResetCooldown > 0.f) { return; }
	ResetCooldown = 1.5f;
	FTransform Target(FRotator(0.f, GetActorRotation().Yaw, 0.f), GetActorLocation() + FVector(0, 0, 150.f));
	for (TActorIterator<ATURoadSpline> It(GetWorld()); It; ++It)
	{
		Target = It->GetTrackTransformNear(GetActorLocation());
		Target.AddToTranslation(FVector(0, 0, 120.f));
		break;
	}
	GetMesh()->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
	GetMesh()->SetAllPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	SetActorTransform(Target, false, nullptr, ETeleportType::TeleportPhysics);
	GetVehicleMovementComponent()->ResetVehicle();
}

void ATUSportsCar::ApplyCameraView()
{
	// 0 = chase, 1 = far chase, 2 = hood
	const bool bHood = CameraView == 2;
	ChaseCamera->SetActive(!bHood);
	HoodCamera->SetActive(bHood);
	ChaseArm->TargetArmLength = CameraView == 1 ? 950.f : 650.f;
	ChaseArm->SocketOffset.Z = CameraView == 1 ? 260.f : 150.f;
}

void ATUSportsCar::ReadInput(float Dt)
{
	float Throttle = 0.f, Steer = 0.f;
	bool bHandbrake = false, bBoost = false;
	APlayerController* PC = Cast<APlayerController>(GetController());

	if (PC && bActiveControl && !bAutopilot)
	{
		auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
		Throttle += (Down(EKeys::W) || Down(EKeys::Up)) ? 1.f : 0.f;
		Throttle -= (Down(EKeys::S) || Down(EKeys::Down)) ? 1.f : 0.f;
		Steer += (Down(EKeys::D) || Down(EKeys::Right)) ? 1.f : 0.f;
		Steer -= (Down(EKeys::A) || Down(EKeys::Left)) ? 1.f : 0.f;
		Throttle += PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) - PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
		const float PadX = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		if (FMath::Abs(PadX) > 0.12f) { Steer += PadX; }
		bHandbrake = Down(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Right);
		bBoost = Down(EKeys::LeftShift) || Down(EKeys::RightShift) || Down(EKeys::Gamepad_FaceButton_Bottom);
	}
	else if (bAutopilot && bActiveControl)
	{
		Throttle = AutoThrottle;
		Steer = AutoSteer;
	}
	if (PC)
	{
		if (PC->WasInputKeyJustPressed(EKeys::G) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) { ResetToTrack(); }
		if (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder))
		{
			CameraView = (CameraView + 1) % 3;
			ApplyCameraView();
		}
		if (PC->WasInputKeyJustPressed(EKeys::R))
		{
			if (ATURaceGameMode* GM = GetWorld()->GetAuthGameMode<ATURaceGameMode>()) { GM->RestartRace(); }
		}
	}

	Throttle = FMath::Clamp(Throttle, -1.f, 1.f);
	// keyboard steering is digital -> smooth it, speed sensitive like the original RCK car
	const float SpeedK = FMath::GetMappedRangeValueClamped(FVector2D(40.f, 200.f), FVector2D(1.f, 0.45f), GetSpeedKmh());
	SmoothedSteer = FMath::FInterpTo(SmoothedSteer, FMath::Clamp(Steer, -1.f, 1.f) * SpeedK, Dt, 8.f);

	UChaosVehicleMovementComponent* Move = GetVehicleMovementComponent();
	Move->SetThrottleInput(FMath::Max(Throttle, 0.f));
	Move->SetBrakeInput(FMath::Max(-Throttle, 0.f));
	Move->SetSteeringInput(SmoothedSteer);
	Move->SetHandbrakeInput(bHandbrake);

	// ---- boost (Unity powerShift): only in gear, above 30 km/h, while not steering hard
	const bool bCanBoost = bBoost && !bBoostLocked && Boost > 0.f && Throttle > 0.f && GetSpeedKmh() > 30.f && Move->GetCurrentGear() > 0;
	if (bCanBoost)
	{
		Boost = FMath::Max(0.f, Boost - BoostDrainPerSecond * Dt);
		if (Boost <= 0.f) { bBoostLocked = true; }
		GetMesh()->AddForce(GetActorForwardVector() * BoostAcceleration * 100.f, NAME_None, true);
		if (!BoostAudio->IsPlaying()) { BoostAudio->Play(); }
		BoostAudio->SetVolumeMultiplier(FMath::FInterpTo(BoostAudio->VolumeMultiplier, 0.5f, Dt, 10.f));
	}
	else
	{
		Boost = FMath::Min(100.f, Boost + BoostRechargePerSecond * Dt);
		if (Boost > 20.f) { bBoostLocked = false; }
		const float V = FMath::FInterpConstantTo(BoostAudio->VolumeMultiplier, 0.f, Dt, 2.f);
		BoostAudio->SetVolumeMultiplier(V);
		if (V <= 0.f && BoostAudio->IsPlaying()) { BoostAudio->Stop(); }
	}
}

void ATUSportsCar::UpdateAudio(float Dt)
{
	const UChaosWheeledVehicleMovementComponent* Move = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	const float RPM = Move ? Move->GetEngineRotationSpeed() : 0.f;
	const float Norm = FMath::Clamp(RPM / 7000.f, 0.f, 1.f);
	const float Pitch = 0.7f + Norm * 1.6f;
	EngineLow->SetPitchMultiplier(Pitch);
	EngineHigh->SetPitchMultiplier(Pitch);
	EngineLow->SetVolumeMultiplier(FMath::Lerp(0.5f, 0.1f, Norm));
	EngineHigh->SetVolumeMultiplier(FMath::Lerp(0.05f, 0.55f, Norm));

	bool bSkid = false;
	if (Move)
	{
		for (int32 i = 0; i < Move->GetNumWheels(); ++i)
		{
			const FWheelStatus& S = Move->GetWheelState(i);
			if (S.bInContact && (S.bIsSkidding || S.bIsSlipping)) { bSkid = true; }
		}
	}
	const float SkidTarget = bSkid && GetSpeedKmh() > 15.f ? 0.5f : 0.f;
	SkidAudio->SetVolumeMultiplier(FMath::FInterpTo(SkidAudio->VolumeMultiplier, SkidTarget, Dt, 8.f));
}

void ATUSportsCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 1.f / 20.f);
	ResetCooldown = FMath::Max(0.f, ResetCooldown - Dt);

	ReadInput(Dt);
	UpdateAudio(Dt);

	// template behaviour: damp rotation in the air, re-centre the chase camera, auto-flip
	GetMesh()->SetAngularDamping(GetVehicleMovementComponent()->IsMovingOnGround() ? 0.f : 3.f);
	const float Yaw = FMath::FInterpTo(ChaseArm->GetRelativeRotation().Yaw, 0.f, Dt, 1.f);
	ChaseArm->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	ChaseCamera->SetFieldOfView(FMath::FInterpTo(ChaseCamera->FieldOfView, 85.f + FMath::Min(GetSpeedKmh(), 220.f) / 220.f * 15.f, Dt, 3.f));

	if (FVector::DotProduct(FVector::UpVector, GetMesh()->GetUpVector()) < 0.2f && GetSpeedKmh() < 10.f)
	{
		FlipTimer += Dt;
		if (FlipTimer > 2.f) { FlipTimer = 0.f; ResetToTrack(); }
	}
	else
	{
		FlipTimer = 0.f;
	}
}
