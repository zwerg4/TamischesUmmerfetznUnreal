#include "TUVehiclePawn.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "TURaceTrigger.h"
#include "TURoadSpline.h"
#include "TURaceGameMode.h"

namespace TUVehicle
{
	// Centre of the physics box in "Unity car space" (origin = Unity prefab root, cm, UE axes).
	static const FVector BoxCenter(20.f, 0.f, 110.f);
	static const FVector BoxExtent(295.f, 120.f, 65.f);
	// RallyCar.FBX was imported by Unity with globalScale 2.5 and needs a -90 yaw in UE.
	static const FRotator MeshRotation(0.f, -90.f, 0.f);
	static const FVector MeshScale(2.5f);
	// Wheel centres from the Unity prefab (FL/FR/BL/BR), converted to UE cm.
	static const FVector WheelPos[4] = {
		FVector(189.6f, -114.3f, 44.45f), FVector(189.6f, 114.3f, 44.45f),
		FVector(-158.75f, -114.3f, 44.45f), FVector(-158.75f, 114.3f, 44.45f) };

	// RCK efficiency table
	static const float Efficiency[] = { 0.6f, 0.65f, 0.7f, 0.75f, 0.8f, 0.85f, 0.9f, 1.0f, 1.0f, 0.95f, 0.80f, 0.70f, 0.60f, 0.5f, 0.45f, 0.40f, 0.36f, 0.33f, 0.30f, 0.20f, 0.10f, 0.05f };
	static const float EfficiencyStep = 250.f;

	static USoundBase* LoadSound(const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/TU/Audio/%s.%s"), Name, Name));
	}
}

static UAudioComponent* MakeAudio(AActor* Owner, USceneComponent* Parent, const FName Name)
{
	UAudioComponent* A = Owner->CreateDefaultSubobject<UAudioComponent>(Name);
	A->SetupAttachment(Parent);
	A->bAutoActivate = false;
	return A;
}

ATUVehiclePawn::ATUVehiclePawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	Chassis = CreateDefaultSubobject<UBoxComponent>(TEXT("Chassis"));
	Chassis->SetBoxExtent(TUVehicle::BoxExtent);
	Chassis->SetCollisionProfileName(TEXT("PhysicsActor"));
	Chassis->SetSimulatePhysics(true);
	Chassis->SetNotifyRigidBodyCollision(true);
	Chassis->SetGenerateOverlapEvents(true);
	Chassis->SetLinearDamping(0.02f);
	Chassis->SetAngularDamping(0.6f);
	Chassis->BodyInstance.bUseCCD = true;
	RootComponent = Chassis;

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CarSpace"));
	VisualRoot->SetupAttachment(Chassis);
	VisualRoot->SetRelativeLocation(-TUVehicle::BoxCenter);

	auto MakePart = [this](const FName Name) {
		UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		M->SetupAttachment(VisualRoot);
		M->SetRelativeRotation(TUVehicle::MeshRotation);
		M->SetRelativeScale3D(TUVehicle::MeshScale);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return M;
	};
	BodyMesh = MakePart(TEXT("Body"));
	GlassMesh = MakePart(TEXT("Glass"));
	InsideMesh = MakePart(TEXT("Inside"));
	SteerMesh = MakePart(TEXT("SteeringWheel"));

	auto MakePivot = [this](const FName Name, int32 Idx) {
		USceneComponent* P = CreateDefaultSubobject<USceneComponent>(Name);
		P->SetupAttachment(VisualRoot);
		P->SetRelativeLocation(TUVehicle::WheelPos[Idx]);
		return P;
	};
	PivotFL = MakePivot(TEXT("PivotFL"), 0);
	PivotFR = MakePivot(TEXT("PivotFR"), 1);
	PivotBL = MakePivot(TEXT("PivotBL"), 2);
	PivotBR = MakePivot(TEXT("PivotBR"), 3);
	auto MakeWheel = [](ATUVehiclePawn* Self, const FName Name, USceneComponent* Pivot) {
		UStaticMeshComponent* M = Self->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		M->SetupAttachment(Pivot);
		M->SetRelativeRotation(TUVehicle::MeshRotation);
		M->SetRelativeScale3D(TUVehicle::MeshScale);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return M;
	};
	WheelFL = MakeWheel(this, TEXT("WheelFL"), PivotFL);
	WheelFR = MakeWheel(this, TEXT("WheelFR"), PivotFR);
	WheelBL = MakeWheel(this, TEXT("WheelBL"), PivotBL);
	WheelBR = MakeWheel(this, TEXT("WheelBR"), PivotBR);

	// Unity camera views (Main Camera under View2, plus View1/View2/View3 switch views on "C")
	CameraViews.Add(FTransform(FRotator(-19.9f, 0.f, 0.f), FVector(-655.f, 0.f, 414.f)));
	CameraViews.Add(FTransform(FQuat(-0.0249f, 0.1931f, 0.1253f, 0.9728f).GetNormalized(), FVector(-402.8f, -218.4f, 202.3f)));
	CameraViews.Add(FTransform(FRotator(-5.f, 0.f, 0.f), FVector(10.f, -50.f, 150.7f)));
	CameraViews.Add(FTransform(FRotator::ZeroRotator, FVector(130.f, 0.f, 165.7f)));

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(VisualRoot);
	CameraArm->TargetArmLength = 0.f;
	CameraArm->bDoCollisionTest = false;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 14.f;
	CameraArm->bEnableCameraRotationLag = true;
	CameraArm->CameraRotationLagSpeed = 9.f;
	CameraArm->bInheritRoll = false;
	CameraArm->SetRelativeTransform(CameraViews[0]);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm);
	Camera->SetFieldOfView(90.f);

	IdleAudio = MakeAudio(this, VisualRoot, TEXT("IdleAudio"));
	LowAudio = MakeAudio(this, VisualRoot, TEXT("LowAudio"));
	HighAudio = MakeAudio(this, VisualRoot, TEXT("HighAudio"));
	NitroAudio = MakeAudio(this, VisualRoot, TEXT("NitroAudio"));
	GearAudio = MakeAudio(this, VisualRoot, TEXT("GearAudio"));
	SkidAudio = MakeAudio(this, VisualRoot, TEXT("SkidAudio"));
	CrashAudio = MakeAudio(this, VisualRoot, TEXT("CrashAudio"));

	BodyAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/Body.Body")));
	GlassAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/Glass.Glass")));
	InsideAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/Inside.Inside")));
	SteerAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/Steer.Steer")));
	WheelFLAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/FL.FL")));
	WheelFRAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/FR.FR")));
	WheelBLAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/BL.BL")));
	WheelBRAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/TU/Meshes/Car/BR.BR")));
}

void ATUVehiclePawn::LoadAssets()
{
	auto Set = [](UStaticMeshComponent* C, const TSoftObjectPtr<UStaticMesh>& A) {
		if (UStaticMesh* M = A.LoadSynchronous()) { C->SetStaticMesh(M); }
	};
	Set(BodyMesh, BodyAsset);
	Set(GlassMesh, GlassAsset);
	Set(InsideMesh, InsideAsset);
	Set(SteerMesh, SteerAsset);
	Set(WheelFL, WheelFLAsset);
	Set(WheelFR, WheelFRAsset);
	Set(WheelBL, WheelBLAsset);
	Set(WheelBR, WheelBRAsset);
	SetupWheelPivot(PivotFL, WheelFL);
	SetupWheelPivot(PivotFR, WheelFR);
	SetupWheelPivot(PivotBL, WheelBL);
	SetupWheelPivot(PivotBR, WheelBR);
}

void ATUVehiclePawn::SetupWheelPivot(USceneComponent* Pivot, UStaticMeshComponent* Mesh)
{
	// The wheel meshes were imported with their vertices in car space, so shift the mesh so that
	// its bounds centre sits on the pivot -> rotating the pivot spins the wheel around its hub.
	if (!Mesh->GetStaticMesh()) { return; }
	const FVector CenterImport = Mesh->GetStaticMesh()->GetBounds().Origin;
	const FVector CenterCar = TUVehicle::MeshRotation.RotateVector(CenterImport * TUVehicle::MeshScale);
	Pivot->SetRelativeLocation(CenterCar);
	Mesh->SetRelativeLocation(-CenterCar);
}

void ATUVehiclePawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadAssets();
}

void ATUVehiclePawn::BeginPlay()
{
	Super::BeginPlay();
	LoadAssets();

	Chassis->SetMassOverrideInKg(NAME_None, MassKg, true);
	// RCK shiftCentre puts the centre of mass very low -> keeps the car on its wheels
	Chassis->SetCenterOfMass(FVector(0.f, 0.f, 35.f - TUVehicle::BoxCenter.Z));

	const USceneComponent* Pivots[4] = { PivotFL, PivotFR, PivotBL, PivotBR };
	UStaticMeshComponent* Meshes[4] = { WheelFL, WheelFR, WheelBL, WheelBR };
	Wheels.SetNum(4);
	for (int32 i = 0; i < 4; ++i)
	{
		FTUWheel& W = Wheels[i];
		W.Pivot = const_cast<USceneComponent*>(Pivots[i]);
		W.Mesh = Meshes[i];
		W.bFront = i < 2;
		// Anchor sits half the travel above the modelled wheel centre -> rest position looks like Unity.
		W.LocalAnchor = W.Pivot->GetRelativeLocation() + FVector(0.f, 0.f, SuspensionTravel * 0.5f);
		W.Extension = SuspensionTravel * 0.5f;
	}

	IdleAudio->SetSound(TUVehicle::LoadSound(TEXT("Engine_Idle")));
	LowAudio->SetSound(TUVehicle::LoadSound(TEXT("Engine_Low")));
	HighAudio->SetSound(TUVehicle::LoadSound(TEXT("Engine_High")));
	NitroAudio->SetSound(TUVehicle::LoadSound(TEXT("Nitro")));
	GearAudio->SetSound(TUVehicle::LoadSound(TEXT("SwitchGear")));
	SkidAudio->SetSound(TUVehicle::LoadSound(TEXT("Brake")));
	CrashAudio->SetSound(TUVehicle::LoadSound(TEXT("Crash")));
	for (UAudioComponent* A : { IdleAudio.Get(), LowAudio.Get(), HighAudio.Get(), SkidAudio.Get() })
	{
		A->SetVolumeMultiplier(0.f);
		A->Play();
	}
	IdleAudio->SetVolumeMultiplier(0.6f);

	CurTorque = CarPower;
	// the classic self-test only makes sense on the Easter track (it teleports through its triggers)
	bAutoDrive = FParse::Param(FCommandLine::Get(), TEXT("TUAutoDrive")) && TActorIterator<ATURaceTrigger>(GetWorld());
	if (bAutoDrive)
	{
		FHitResult Hit;
		FCollisionQueryParams P(SCENE_QUERY_STAT(TUDiag), true, this);
		const FVector L = GetActorLocation();
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, L + FVector(0, 0, 2000), L - FVector(0, 0, 5000), ECC_Visibility, P);
		UE_LOG(LogTemp, Display, TEXT("TUDiag ground trace hit=%d actor=%s comp=%s z=%.1f"), bHit,
			bHit && Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("-"), bHit && Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("-"), Hit.ImpactPoint.Z);
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		{
			UStaticMeshComponent* C = It->GetStaticMeshComponent();
			if (C && C->GetStaticMesh() && C->GetStaticMesh()->GetName() == TEXT("SM_Terrain"))
			{
				UE_LOG(LogTemp, Display, TEXT("TUDiag terrain physicsState=%d bodySetup=%d enabled=%d"), C->IsPhysicsStateCreated(),
					C->GetBodySetup() != nullptr, (int32)C->GetCollisionEnabled());
			}
		}
	}
}

void ATUVehiclePawn::ResetCar()
{
	if (ResetCooldown > 0.f) { return; }
	FRotator Yaw(0.f, GetActorRotation().Yaw, 0.f);
	FVector Loc = GetActorLocation() + FVector(0, 0, 150.f);
	for (TActorIterator<ATURoadSpline> It(GetWorld()); It; ++It)
	{
		const FTransform T = It->GetTrackTransformNear(GetActorLocation());
		Yaw = FRotator(0.f, T.Rotator().Yaw, 0.f);
		Loc = T.GetLocation() + FVector(0, 0, 180.f);
		break;
	}
	SetActorLocationAndRotation(Loc, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
	Chassis->SetPhysicsLinearVelocity(FVector(0, 0, 250.f));
	Chassis->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	ResetCooldown = 2.f;
}

void ATUVehiclePawn::ShiftUp()
{
	if (Elapsed < ShiftDelay) { return; }
	if (CurrentGear < Gears.Num() - 1)
	{
		GearAudio->Play();
		CurrentGear++;
		ShiftDelay = Elapsed + 1.0f;
		ShiftTime = 1.5f;
	}
}

void ATUVehiclePawn::ShiftDown()
{
	if (Elapsed < ShiftDelay) { return; }
	if (CurrentGear > 0)
	{
		GearAudio->Play();
		CurrentGear--;
		ShiftDelay = Elapsed + 0.1f;
		ShiftTime = 2.0f;
	}
}

void ATUVehiclePawn::ReadInput(float Dt)
{
	float RawThrottle = 0.f, RawSteer = 0.f;
	bool bHandbrake = false, bNitro = false;

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && bActiveControl)
	{
		auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
		RawThrottle += (Down(EKeys::W) || Down(EKeys::Up)) ? 1.f : 0.f;
		RawThrottle -= (Down(EKeys::S) || Down(EKeys::Down)) ? 1.f : 0.f;
		RawSteer += (Down(EKeys::D) || Down(EKeys::Right)) ? 1.f : 0.f;
		RawSteer -= (Down(EKeys::A) || Down(EKeys::Left)) ? 1.f : 0.f;
		RawThrottle += PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) - PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
		const float PadX = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		if (FMath::Abs(PadX) > 0.15f) { RawSteer += PadX; }
		bHandbrake = Down(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Right);
		bNitro = Down(EKeys::LeftShift) || Down(EKeys::RightShift) || Down(EKeys::Gamepad_FaceButton_Bottom);

		if (PC->WasInputKeyJustPressed(EKeys::G) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) { ResetCar(); }
		if (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder))
		{
			CameraIndex = (CameraIndex + 1) % CameraViews.Num();
			CameraArm->SetRelativeTransform(CameraViews[CameraIndex]);
		}
		if (PC->WasInputKeyJustPressed(EKeys::R))
		{
			if (ATURaceGameMode* GM = GetWorld()->GetAuthGameMode<ATURaceGameMode>()) { GM->RestartRace(); }
		}
	}
	if (bAutopilot) { RawThrottle = AutoThrottle; RawSteer = AutoSteer; }
	else if (bAutoDrive) { RawThrottle = 1.f; RawSteer = 0.f; }

	RawThrottle = FMath::Clamp(RawThrottle, -1.f, 1.f);
	RawSteer = FMath::Clamp(RawSteer, -1.f, 1.f);

	// Unity Input.GetAxis smoothing (sensitivity/gravity 3, snap when reversing)
	if (RawThrottle * SmoothedThrottle < 0.f) { SmoothedThrottle = 0.f; }
	SmoothedThrottle = FMath::FInterpConstantTo(SmoothedThrottle, RawThrottle, Dt, 3.f);
	if (RawSteer * SmoothedSteerInput < 0.f) { SmoothedSteerInput = 0.f; }
	SmoothedSteerInput = FMath::FInterpConstantTo(SmoothedSteerInput, RawSteer, Dt, 4.f);

	Accel = SmoothedThrottle;
	Steer = FMath::FInterpConstantTo(Steer, SmoothedSteerInput, Dt, 10.f);   // MoveTowards(steer, h, 0.2) @50Hz
	bBrake = bHandbrake;
	bShift = bNitro;
}

void ATUVehiclePawn::UpdateGearbox()
{
	const float SpeedRCK = SpeedKmh / 3.6f * 2.7f;   // RCK "speed" units
	if (CurrentGear == 1 && Accel < 0.f)
	{
		if (SpeedRCK < 5.f) { ShiftDown(); }
	}
	else if (CurrentGear == 0 && Accel > 0.f)
	{
		if (SpeedRCK < 5.f) { ShiftUp(); }
	}
	else if (MotorRPM > ShiftUpRPM && Accel > 0.f && SpeedRCK > 10.f && !bBrake && CurrentGear > 0)
	{
		ShiftUp();
	}
	else if (MotorRPM < ShiftDownRPM && CurrentGear > 1)
	{
		ShiftDown();
	}
}

void ATUVehiclePawn::UpdateWheels(float Dt)
{
	UWorld* World = GetWorld();
	const FTransform CarSpace = VisualRoot->GetComponentTransform();
	const FVector Up = Chassis->GetUpVector();
	const FVector CarFwd = Chassis->GetForwardVector();
	const float WheelMass = MassKg * 0.25f;
	const float SpeedRCK = SpeedKmh / 3.6f * 2.7f;
	const float Gravity = 9.81f;

	// ---- engine force (RCK torque model) ----
	const int32 EffIndex = FMath::Clamp(FMath::FloorToInt(MotorRPM / TUVehicle::EfficiencyStep), 0, (int32)UE_ARRAY_COUNT(TUVehicle::Efficiency) - 1);
	const float GearRatio = Gears.IsValidIndex(CurrentGear) ? Gears[CurrentGear] : 0.f;
	const float NewTorque = CurTorque * GearRatio * TUVehicle::Efficiency[EffIndex];

	const bool bReverseGear = CurrentGear == 0;
	const float DriveAmount = bReverseGear ? FMath::Max(-Accel, 0.f) : FMath::Max(Accel, 0.f);
	const bool bPedalBrake = bReverseGear ? Accel > 0.f : Accel < 0.f;
	float DriveTotal = 0.f;
	if (!bBrake && DriveAmount > 0.f)
	{
		const bool bUnderLimit = (SpeedKmh < LimitForwardSpeed && !bReverseGear) || (SpeedKmh < LimitBackwardSpeed && bReverseGear);
		if (bUnderLimit) { DriveTotal = NewTorque * TorqueToForce * DriveAmount; }
	}

	// steering (RCK: less lock at speed)
	const float SteerDiv = FMath::Clamp(SpeedRCK / MaxSteerAngle, 1.f, MaxSteerAngle);
	const float TargetSteer = Steer * (MaxSteerAngle / SteerDiv);

	int32 Grounded = 0;
	float WheelRPMSum = 0.f;
	bool bSkidding = false;

	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		FTUWheel& W = Wheels[i];
		W.SteerDeg = W.bFront ? (bBrake ? FMath::Lerp(W.SteerDeg, Steer * MaxSteerAngle, FMath::Min(1.f, Dt * 1.f)) : TargetSteer) : 0.f;

		const FVector Anchor = CarSpace.TransformPosition(W.LocalAnchor);
		const float RayLen = SuspensionTravel + WheelRadius;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TUWheel), false, this);
		W.bGrounded = World->LineTraceSingleByChannel(Hit, Anchor, Anchor - Up * RayLen, ECC_Visibility, Params);

		const FQuat SteerQ(Up, FMath::DegreesToRadians(W.SteerDeg));
		FVector WheelFwd = SteerQ.RotateVector(CarFwd);

		if (W.bGrounded)
		{
			Grounded++;
			W.Extension = FMath::Clamp(Hit.Distance - WheelRadius, 0.f, SuspensionTravel);
			const float Compression = (SuspensionTravel - W.Extension) / 100.f;     // m
			const float CompVel = (Compression - W.LastCompression) / FMath::Max(Dt, 1e-4f);
			W.LastCompression = Compression;

			float Load = SpringRate * Compression + DamperRate * CompVel;
			if (Hit.Distance < WheelRadius) { Load += 250000.f * (WheelRadius - Hit.Distance) / 100.f; } // bump stop
			Load = FMath::Clamp(Load, 0.f, MassKg * Gravity * 3.f);
			Chassis->AddForceAtLocation(Up * Load * 100.f, Anchor);

			// tyre frame on the contact plane
			const FVector N = Hit.ImpactNormal;
			FVector F = (WheelFwd - N * FVector::DotProduct(WheelFwd, N)).GetSafeNormal();
			const FVector R = FVector::CrossProduct(N, F).GetSafeNormal();
			const FVector ForcePoint = Hit.ImpactPoint + Up * (WheelRadius * 0.8f);
			const FVector V = Chassis->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint) / 100.f;   // m/s
			const float VLong = FVector::DotProduct(V, F);
			const float VLat = FVector::DotProduct(V, R);

			float Grip = TireGrip;
			const bool bRearHandbrake = bBrake && !W.bFront;
			if (bRearHandbrake) { Grip *= HandbrakeRearGrip; }
			const float MaxF = Grip * Load;

			float FLat = -VLat * 6500.f;
			float FLong = DriveTotal * 0.25f;
			if (bRearHandbrake || bPedalBrake)
			{
				const float B = bPedalBrake ? BrakeForce * 0.25f : BrakeForce * 0.35f;
				FLong -= FMath::Sign(VLong) * FMath::Min(B, FMath::Abs(VLong) * WheelMass / FMath::Max(Dt, 1e-3f) * 0.5f);
			}
			else if (DriveAmount <= 0.f)
			{
				// RCK applies brakeTorque 1000 when off throttle -> gentle engine braking
				FLong -= FMath::Sign(VLong) * FMath::Min(450.f, FMath::Abs(VLong) * WheelMass / FMath::Max(Dt, 1e-3f) * 0.5f);
			}
			FLong -= VLong * 25.f; // rolling resistance

			FVector2D TyreF(FLong, FLat);
			if (TyreF.Size() > MaxF && MaxF > 0.f)
			{
				// keep longitudinal priority low when drifting so the car still turns
				TyreF *= MaxF / TyreF.Size();
			}
			Chassis->AddForceAtLocation((F * TyreF.X + R * TyreF.Y) * 100.f, ForcePoint);

			W.LateralSlip = VLat;
			if ((FMath::Abs(VLat) > 4.f || bRearHandbrake) && SpeedKmh > 10.f) { bSkidding = true; }

			const float WheelRPM = VLong / (2.f * PI * WheelRadius / 100.f) * 60.f;
			WheelRPMSum += WheelRPM;
			W.SpinDeg = FMath::Fmod(W.SpinDeg + (bRearHandbrake ? 0.f : VLong / (WheelRadius / 100.f) * (180.f / PI) * Dt), 360.f);
		}
		else
		{
			W.Extension = FMath::FInterpTo(W.Extension, SuspensionTravel, Dt, 10.f);
			W.LastCompression = 0.f;
			W.LateralSlip = 0.f;
			// RCK pushes airborne cars down (AddForce(Vector3.down * 5000))
			Chassis->AddForce(FVector(0, 0, -2500.f * 100.f));
			WheelRPMSum += ForwardSpeed / (2.f * PI * WheelRadius / 100.f) * 60.f;
			W.SpinDeg = FMath::Fmod(W.SpinDeg + DriveAmount * 900.f * Dt, 360.f);
		}

		// visuals
		W.Pivot->SetRelativeLocation(W.LocalAnchor - FVector(0.f, 0.f, W.Extension));
		W.Pivot->SetRelativeRotation(FRotator(-W.SpinDeg, W.SteerDeg, 0.f));
	}

	// motor RPM (smoothed like RCK: 0.95/0.05 per 50Hz step)
	const float AvgWheelRPM = WheelRPMSum / FMath::Max(1, Wheels.Num());
	float TargetRPM = FMath::Abs(AvgWheelRPM * GearRatio);
	if (bBrake && CurrentGear < 2) { TargetRPM = FMath::Abs(Accel) * IdleRPM * 4.f; }
	const float Alpha = 1.f - FMath::Pow(0.95f, Dt * 50.f);
	MotorRPM = FMath::Lerp(MotorRPM, TargetRPM, Alpha);
	if (MotorRPM > 5500.f) { MotorRPM = 5200.f; }

	// aerodynamic drag
	const FVector Vel = Chassis->GetPhysicsLinearVelocity() / 100.f;
	Chassis->AddForce(-Vel * Vel.Size() * DragCoefficient * 100.f);

	// skid sound
	const float SkidTarget = bSkidding && Grounded > 0 ? 0.6f : 0.f;
	SkidAudio->SetVolumeMultiplier(FMath::FInterpTo(SkidAudio->VolumeMultiplier, SkidTarget, Dt, 10.f));
}

void ATUVehiclePawn::UpdateAudio(float Dt)
{
	const float Step = Dt * 50.f; // RCK lerps were per FixedUpdate (50 Hz)
	auto LerpVol = [Step](UAudioComponent* A, float Target, float Rate) {
		const float Cur = A->VolumeMultiplier;
		A->SetVolumeMultiplier(FMath::Max(0.f, FMath::Lerp(Cur, Target, FMath::Min(1.f, Rate * Step))));
	};

	const float Pitch = FMath::Clamp(1.2f + (MotorRPM - IdleRPM) / (ShiftUpRPM - IdleRPM), 1.f, 3.5f);
	ShiftTime = FMath::FInterpConstantTo(ShiftTime, 0.f, Dt, 5.f);
	const float Gain = 2.2f;

	if (Pitch <= 1.f)
	{
		LerpVol(IdleAudio, 0.33f * Gain, 0.1f);
		LerpVol(LowAudio, 0.125f * Gain, 0.1f);
		LerpVol(HighAudio, 0.f, 0.1f);
	}
	else
	{
		LerpVol(IdleAudio, FMath::Max(0.f, 0.6f - Pitch) * Gain, 0.1f);
		if ((Pitch > PitchDelay || Accel > 0.f) && ShiftTime <= 0.f)
		{
			LerpVol(LowAudio, 0.f, 0.2f);
			LerpVol(HighAudio, 0.25f * Gain, 0.1f);
		}
		else
		{
			LerpVol(LowAudio, 0.12f * Gain, 0.1f);
			LerpVol(HighAudio, 0.f, 0.2f);
		}
		HighAudio->SetPitchMultiplier(Pitch);
		LowAudio->SetPitchMultiplier(Pitch);
		PitchDelay = Pitch;
	}
}

void ATUVehiclePawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 1.f / 30.f);
	Elapsed += Dt;
	ResetCooldown = FMath::Max(0.f, ResetCooldown - Dt);
	if (Wheels.Num() != 4) { return; }

	const FVector Vel = Chassis->GetPhysicsLinearVelocity() / 100.f;
	SpeedKmh = Vel.Size() * 3.6f;
	ForwardSpeed = FVector::DotProduct(Vel, Chassis->GetForwardVector());

	ReadInput(Dt);
	UpdateGearbox();

	// ---- nitro / powerShift (RCK drains 4x per step because it runs inside the wheel loop) ----
	const bool bNitroActive = bShift && CurrentGear > 1 && SpeedKmh > 50.f && bShiftMotor && FMath::Abs(Steer) < 0.2f;
	if (bNitroActive)
	{
		if (PowerShift <= 0.f) { bShiftMotor = false; }
		PowerShift = FMath::FInterpConstantTo(PowerShift, 0.f, Dt, 40.f);
		CurTorque = PowerShift > 0.f ? ShiftPower : CarPower;
		NitroAudio->SetVolumeMultiplier(FMath::Lerp(NitroAudio->VolumeMultiplier, 0.5f, FMath::Min(1.f, Dt * 10.f)));
		if (!NitroAudio->IsPlaying()) { NitroAudio->Play(); }
	}
	else
	{
		if (PowerShift > 20.f) { bShiftMotor = true; }
		const float NV = FMath::FInterpConstantTo(NitroAudio->VolumeMultiplier, 0.f, Dt, 2.f);
		NitroAudio->SetVolumeMultiplier(NV);
		if (NV <= 0.f && NitroAudio->IsPlaying()) { NitroAudio->Stop(); }
		PowerShift = FMath::FInterpConstantTo(PowerShift, 100.f, Dt, 4.f);
		CurTorque = CarPower;
	}

	UpdateWheels(Dt);
	UpdateAudio(Dt);

	if (bAutoDrive)
	{
		// headless validation: screenshots at fixed times, then quit
		static const float ShotTimes[] = { 2.f, 6.f, 9.f, 13.f };
		for (int32 i = 0; i < UE_ARRAY_COUNT(ShotTimes); ++i)
		{
			if (Elapsed - Dt < ShotTimes[i] && Elapsed >= ShotTimes[i])
			{
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("TUAutoDrive_%d.png"), i), true, false);
			}
		}
		if (Elapsed > 16.f) { FGenericPlatformMisc::RequestExit(false); }
		// teleport through PreEnd and End trigger to validate the finish flow
		const float TeleportTimes[2] = { 8.f, 10.5f };
		for (int32 k = 0; k < 2; ++k)
		{
			if (Elapsed - Dt < TeleportTimes[k] && Elapsed >= TeleportTimes[k])
			{
				for (TActorIterator<ATURaceTrigger> It(GetWorld()); It; ++It)
				{
					if ((k == 0 && It->TriggerType == ETUTriggerType::PreEnd) || (k == 1 && It->TriggerType == ETUTriggerType::End))
					{
						SetActorLocation(It->GetActorLocation() + FVector(0, 0, 150.f), false, nullptr, ETeleportType::TeleportPhysics);
						UE_LOG(LogTemp, Display, TEXT("TUAutoDrive teleported into %s"), *It->GetName());
					}
				}
			}
		}
		AutoLogTimer += Dt;
		if (AutoLogTimer > 0.5f)
		{
			AutoLogTimer = 0.f;
			int32 G = 0; for (const FTUWheel& W : Wheels) { G += W.bGrounded ? 1 : 0; }
			UE_LOG(LogTemp, Display, TEXT("TUAutoDrive t=%.1f speed=%.1f km/h gear=%d rpm=%.0f grounded=%d boost=%.0f loc=%s"),
				Elapsed, SpeedKmh, CurrentGear, MotorRPM, G, PowerShift, *GetActorLocation().ToCompactString());
		}
	}
}

void ATUVehiclePawn::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved,
	FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	// crash sound for hard side/front impacts (not for landing on the ground)
	const float ImpulseNs = NormalImpulse.Size() / 100.f;
	if (ImpulseNs > MassKg * 4.f && FMath::Abs(HitNormal.Z) < 0.6f && !CrashAudio->IsPlaying())
	{
		CrashAudio->SetVolumeMultiplier(FMath::Clamp(ImpulseNs / (MassKg * 12.f), 0.3f, 1.f));
		CrashAudio->Play();
	}
}
