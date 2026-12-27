#include "RidgeBike.h"

#include "RidgeBikeModel.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "UObject/ConstructorHelpers.h"

namespace RidgeBike
{
	constexpr float Gravity = 980.f;
	/** How fast the tyres kill sideways sliding, per second. High = planted; the grip limit still lets it slide. */
	constexpr float LateralResponse = 20.f;
	/** How far past full extension the ground sweep looks, in cm, so landings are seen coming. */
	constexpr float GroundLookAhead = 30.f;
	/** Damper speeds are capped so a hard landing can't produce an absurd force spike. */
	constexpr float MaxDamperSpeed = 400.f;
	/** How much front brake the combined brake (S) uses. Mostly rear, so a panic grab doesn't throw you over the bars. */
	constexpr float FrontBrakeShare = 0.45f;
	/** The wheel can't snap in or out faster than this (cm/s), which softens ramp lips and edge hits. */
	constexpr float MaxCompressionRate = 500.f;
	constexpr float MaxExtensionRate = 300.f;
	/** Nose-up spin given at the moment of a bunny hop, in rad/s, so the front wheel lifts first. */
	constexpr float HopNoseUpSpeed = 1.2f;
	/** Steepest lean the assist will ask for, in degrees. */
	constexpr float MaxAssistLean = 50.f;
	/** Where the bike model's bottom bracket sits on the physics frame, in cm. Puts the model's axles on the
	 *  wheel mounts, with the rear axle at the hub's height with the suspension sagged 30%. */
	const FVector ModelBB(64.f - 81.9f, 0.f, -19.2f);
	/** Crank turns per wheel turn while pedalling (32 tooth ring on a middle cog). */
	constexpr float CrankPerWheel = 0.55f;
}

ARidgeBike::ARidgeBike()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	// The riding forces run in AsyncPhysicsTickActor at the fixed physics rate.
	bAsyncPhysicsTickEnabled = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// The frame is the only physics body. 110 x 12 x 25 cm.
	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Frame->SetStaticMesh(CubeMesh.Object);
	Frame->SetRelativeScale3D(FVector(1.1f, 0.12f, 0.25f));
	Frame->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Frame->SetSimulatePhysics(true);
	Frame->SetLinearDamping(0.01f);
	Frame->SetAngularDamping(0.3f);
	RootComponent = Frame;

	// The wheel mounts sit on the Talus model's axles: a 125.3 cm wheelbase.
	FrontWheel.MountOffset = FVector(64.f, 0.f, -5.f);
	RearWheel.MountOffset = FVector(-61.3f, 0.f, -5.f);

	// Child offsets are divided by the frame's scale so we can think in plain centimetres.
	const FVector InvFrameScale = FVector(1.f) / Frame->GetRelativeScale3D();

	auto MakeWheel = [&](const TCHAR* Name)
	{
		UStaticMeshComponent* Wheel = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Wheel->SetupAttachment(Frame);
		Wheel->SetStaticMesh(CylinderMesh.Object);
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheel->SetUsingAbsoluteScale(true);
		Wheel->SetWorldScale3D(FVector(0.74f, 0.74f, 0.06f));
		return Wheel;
	};
	FrontWheelMesh = MakeWheel(TEXT("FrontWheelMesh"));
	RearWheelMesh = MakeWheel(TEXT("RearWheelMesh"));

	RiderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RiderMesh"));
	RiderMesh->SetupAttachment(Frame);
	RiderMesh->SetStaticMesh(CylinderMesh.Object);
	RiderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RiderMesh->SetUsingAbsoluteScale(true);
	RiderMesh->SetWorldScale3D(FVector(0.35f, 0.35f, 0.9f));
	RiderMesh->SetRelativeLocation(FVector(-10.f, 0.f, 55.f) * InvFrameScale);

	// The Talus bike model rides on the frame. With it there, the grey box and wheels hide; physics is unchanged.
	BikeModel = CreateDefaultSubobject<URidgeBikeModel>(TEXT("BikeModel"));
	BikeModel->SetupAttachment(Frame);
	BikeModel->SetUsingAbsoluteScale(true);
	BikeModel->SetRelativeLocation(RidgeBike::ModelBB * InvFrameScale);
	if (BikeModel->HasModel())
	{
		Frame->SetVisibility(false, false);
		FrontWheelMesh->SetVisibility(false);
		RearWheelMesh->SetVisibility(false);
	}

	// Chase camera: turns with the bike but ignores its lean and pitch so the horizon stays level.
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Frame);
	SpringArm->SetUsingAbsoluteScale(true);
	SpringArm->bInheritPitch = false;
	SpringArm->bInheritRoll = false;
	SpringArm->bInheritYaw = true;
	SpringArm->SetRelativeRotation(FRotator(-12.f, 0.f, 0.f));
	SpringArm->TargetArmLength = 420.f;
	SpringArm->SocketOffset = FVector(0.f, 0.f, 90.f);
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 6.f;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraRotationLagSpeed = 5.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);

	AutoPossessPlayer = EAutoReceiveInput::Player0;
}

void ARidgeBike::BeginPlay()
{
	Super::BeginPlay();

	Frame->SetMassOverrideInKg(NAME_None, TotalMass, true);
	Frame->SetCenterOfMass(FVector(0.f, 0.f, CenterOfMassHeight));
	ApplyInertia();
}

void ARidgeBike::ApplyInertia()
{
	// The frame is a thin grey box, so the physics engine would make it far too easy to tip sideways and far
	// too hard to pitch. Set the inertia of a real rider on a bike instead (kg·m² converted to kg·cm²).
	const FVector Inertia = FVector(RollInertia, PitchInertia, YawInertia) * 10000.f;
	FPhysicsCommand::ExecuteWrite(Frame->GetBodyInstance()->ActorHandle, [&Inertia](const FPhysicsActorHandle& Actor)
	{
		FPhysicsInterface::SetMassSpaceInertiaTensor_AssumesLocked(Actor, Inertia);
	});
}

void ARidgeBike::SetRideInput(float InThrottle, float InBrake, float InSteer)
{
	Throttle = FMath::Clamp(InThrottle, 0.f, 1.f);
	SetBrakes(InBrake * RidgeBike::FrontBrakeShare, InBrake);
	SteerInput = FMath::Clamp(InSteer, -1.f, 1.f);
}

void ARidgeBike::SetHopHeld(bool bHeld)
{
	bHopHeld = bHeld;
}

void ARidgeBike::SetBrakes(float InFrontBrake, float InRearBrake)
{
	FrontBrake = FMath::Clamp(InFrontBrake, 0.f, 1.f);
	RearBrake = FMath::Clamp(InRearBrake, 0.f, 1.f);
}

void ARidgeBike::SetCarried(bool bInCarried)
{
	if (bCarried == bInCarried)
	{
		return;
	}
	bCarried = bInCarried;
	SetRideInput(0.f, 0.f, 0.f);
	SetHopHeld(false);
	if (bInCarried)
	{
		Frame->SetSimulatePhysics(false);
	}
	else
	{
		Frame->SetSimulatePhysics(true);
		Frame->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Frame->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	}
}

void ARidgeBike::ResetUpright()
{
	const FVector Location = GetActorLocation() + FVector(0.f, 0.f, 80.f);
	const FRotator Rotation(0.f, GetActorRotation().Yaw, 0.f);
	SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::ResetPhysics);
	Frame->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Frame->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
}

float ARidgeBike::GetForwardSpeed() const
{
	return FVector::DotProduct(Frame->GetPhysicsLinearVelocity(), Frame->GetForwardVector());
}

float ARidgeBike::GetLeanAngle() const
{
	const FVector Up = Frame->GetUpVector();
	const FVector FlatForward = Frame->GetForwardVector().GetSafeNormal2D();
	const FVector FlatRight = FVector::CrossProduct(FVector::UpVector, FlatForward);
	return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FVector::DotProduct(Up, FlatRight), -1.f, 1.f)));
}

void ARidgeBike::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (DeltaSeconds <= 0.f || !Frame->IsSimulatingPhysics())
	{
		return;
	}

	// Look at the ground under each wheel. Scene queries belong on the game thread, so the physics
	// thread gets the ground as a plane and works out the exact tyre height itself every step.
	FGroundContact Contacts[2];
	SweepGround(FrontWheel, Contacts[0]);
	SweepGround(RearWheel, Contacts[1]);

	{
		FScopeLock Lock(&SharedLock);
		SharedContacts[0] = Contacts[0];
		SharedContacts[1] = Contacts[1];
		SharedThrottle = Throttle;
		SharedFrontBrake = FrontBrake;
		SharedRearBrake = RearBrake;
		SharedSteerInput = SteerInput;
		bSharedHopHeld = bHopHeld;

		// Keep each wheel's mount offset and spin; take the rest from the latest physics step.
		const FVector FrontMount = FrontWheel.MountOffset;
		const FVector RearMount = RearWheel.MountOffset;
		const float FrontSpin = FrontWheel.SpinAngle;
		const float RearSpin = RearWheel.SpinAngle;
		FrontWheel = SharedWheels[0];
		RearWheel = SharedWheels[1];
		FrontWheel.MountOffset = FrontMount;
		RearWheel.MountOffset = RearMount;
		FrontWheel.SpinAngle = FrontSpin;
		RearWheel.SpinAngle = RearSpin;
		SteerDegrees = SharedSteerDegrees;
	}

	UpdateWheelVisual(FrontWheel, FrontWheelMesh, SteerDegrees, DeltaSeconds);
	UpdateWheelVisual(RearWheel, RearWheelMesh, 0.f, DeltaSeconds);
	if (BikeModel->HasModel())
	{
		if (Throttle > 0.05f)
		{
			CrankAngle += GetForwardSpeed() / WheelRadius * DeltaSeconds * RidgeBike::CrankPerWheel;
		}
		auto HubZ = [this](const FRidgeWheelState& Wheel)
		{
			return Wheel.MountOffset.Z - (SuspensionTravel - FMath::Min(Wheel.Compression, SuspensionTravel)) - RidgeBike::ModelBB.Z;
		};
		// The model's rear wheel is a 27.5 (35.2 cm tyre radius), so its axle sits that much lower to touch the ground.
		BikeModel->Pose(HubZ(FrontWheel), HubZ(RearWheel) - (WheelRadius - 35.2f), SteerDegrees, FrontWheel.SpinAngle, RearWheel.SpinAngle, CrankAngle);
	}

	if (GEngine && IsLocallyControlled())
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::White, FString::Printf(
			TEXT("Speed %.0f km/h   Lean %.0f deg   Fork %.0f cm   Shock %.0f cm"),
			GetForwardSpeed() * 0.036f, GetLeanAngle(), FrontWheel.Compression, RearWheel.Compression));
	}
}

void ARidgeBike::SweepGround(const FRidgeWheelState& Wheel, FGroundContact& OutContact) const
{
	const FTransform FrameTransform = Frame->GetComponentTransform();
	const FVector Up = FrameTransform.GetUnitAxis(EAxis::Z);
	const FVector Mount = FrameTransform.GetLocation() + FrameTransform.GetRotation().RotateVector(Wheel.MountOffset);

	// Sweep a wheel-sized ball from the mount to a bit past full extension, so the ground is already known
	// in the physics steps just before the tyre touches down. A ball instead of a thin ray means the tyre
	// bumps into ramp lips and edges instead of slicing through them.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RidgeBikeWheel), false, this);
	OutContact.bHit = GetWorld()->SweepSingleByChannel(Hit, Mount, Mount - Up * (SuspensionTravel + RidgeBike::GroundLookAhead),
		FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(WheelRadius), Params);
	OutContact.Point = Hit.ImpactPoint;
	OutContact.Normal = Hit.ImpactNormal;
}

void ARidgeBike::AsyncPhysicsTickActor(float DeltaTime, float SimTime)
{
	Super::AsyncPhysicsTickActor(DeltaTime, SimTime);

	FBodyInstanceAsyncPhysicsTickHandle Body = Frame->GetBodyInstanceAsyncPhysicsTickHandle();
	if (!Body || DeltaTime <= 0.f || bCarried)
	{
		return;
	}
	const float Dt = DeltaTime;

	float InThrottle, InFrontBrake, InRearBrake, InSteer;
	bool bInHopHeld;
	FGroundContact Contacts[2];
	{
		FScopeLock Lock(&SharedLock);
		InThrottle = SharedThrottle;
		InFrontBrake = SharedFrontBrake;
		InRearBrake = SharedRearBrake;
		InSteer = SharedSteerInput;
		bInHopHeld = bSharedHopHeld;
		Contacts[0] = SharedContacts[0];
		Contacts[1] = SharedContacts[1];
	}

	// Current state of the frame, straight from the physics solver.
	const FVector Position = Body->X();
	const FQuat Rotation = Body->R();
	const FVector CenterOfMass = Position + Rotation.RotateVector(Body->CenterOfMass());
	const FVector Velocity = Body->V();
	const FVector AngularVelocity = Body->W();
	const FVector Inertia = FVector(Body->I());
	const FVector Up = Rotation.GetUpVector();
	const FVector Forward = Rotation.GetForwardVector();

	auto VelocityAt = [&](const FVector& Point) { return Velocity + FVector::CrossProduct(AngularVelocity, Point - CenterOfMass); };
	auto PushAt = [&](const FVector& Force, const FVector& Point)
	{
		Body->AddForce(Force);
		Body->AddTorque(FVector::CrossProduct(Point - CenterOfMass, Force));
	};

	const float MassOnWheel = TotalMass * 0.5f;
	const float ForwardSpeed = FVector::DotProduct(Velocity, Forward);
	FRidgeWheelState Wheels[2];
	const FVector MountOffsets[2] = { FrontWheel.MountOffset, RearWheel.MountOffset };

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const bool bIsFront = Index == 0;
		FRidgeWheelState& Wheel = Wheels[Index];
		FWheelSim& Sim = WheelSim[Index];
		const FGroundContact& Contact = Contacts[Index];
		const FVector Mount = Position + Rotation.RotateVector(MountOffsets[Index]);

		// How far below the mount the hub would sit with the tyre resting on the ground plane.
		const float UpDotNormal = FVector::DotProduct(Up, Contact.Normal);
		const float HubDrop = (Contact.bHit && UpDotNormal > 0.3f)
			? (FVector::DotProduct(Mount - Contact.Point, Contact.Normal) - WheelRadius) / UpDotNormal
			: TNumericLimits<float>::Max();

		if (HubDrop > SuspensionTravel)
		{
			// In the air: the wheel droops back out to full extension.
			Sim.Compression = FMath::FInterpConstantTo(Sim.Compression, 0.f, Dt, RidgeBike::MaxExtensionRate);
			Wheel.Compression = Sim.Compression;
			continue;
		}

		const float RawCompression = SuspensionTravel - HubDrop;
		const float Overshoot = FMath::Min(8.f, FMath::Max(0.f, RawCompression - SuspensionTravel));
		const float TargetCompression = FMath::Clamp(RawCompression, 0.f, SuspensionTravel);
		Sim.Compression = FMath::FInterpConstantTo(Sim.Compression, TargetCompression, Dt,
			TargetCompression > Sim.Compression ? RidgeBike::MaxCompressionRate : RidgeBike::MaxExtensionRate);

		const FVector ContactPoint = Mount - Up * HubDrop - Contact.Normal * WheelRadius;

		// Spring + damper + bump stop. SpringRate is N/m and the damping values are N/(m/s); in Unreal units
		// (kg·cm/s² per cm) those numbers come out the same, so they are used directly.
		// Squashing is damped lightly so hits get soaked up; springing back is damped near critical so the
		// bike settles in one movement. At a fixed 120 Hz step this is stable without any frame-rate tricks.
		const float CompressionSpeed = FMath::Clamp(-FVector::DotProduct(VelocityAt(Mount), Up),
			-RidgeBike::MaxDamperSpeed, RidgeBike::MaxDamperSpeed);
		const float DamperRate = CompressionSpeed > 0.f ? CompressionDamping : ReboundDamping;
		const float DamperForce = DamperRate * CompressionSpeed;
		const float BumpStop = BumpStopStiffness * (FMath::Max(0.f, Sim.Compression - 0.85f * SuspensionTravel) + 1.5f * Overshoot);
		const float Load = FMath::Max(SpringRate * Sim.Compression + DamperForce + BumpStop, 0.f);
		PushAt(Up * Load, Mount);

		// Tyres point where the frame points. Turning is done by the steering below, which keeps the
		// front tyre from fighting it; the tyres' job is to keep the bike travelling where it points.
		const FVector WheelForward = FVector::VectorPlaneProject(Forward, Contact.Normal).GetSafeNormal();
		const FVector WheelRight = FVector::CrossProduct(Contact.Normal, WheelForward);
		const float RollSpeed = FVector::DotProduct(VelocityAt(ContactPoint), WheelForward);

		// Sideways grip works on the sideways sliding of the whole bike (measured at the centre of mass) and
		// pushes there too. That way grip never tips the bike over (the rider handles balance), and it never
		// resists the bike rotating into a turn: if each tyre resisted its own sideways motion, the two tyres
		// together would brake the steering so hard the bike could barely turn.
		const float SideSpeed = FVector::DotProduct(Velocity, WheelRight);
		const float SideForce = -SideSpeed * MassOnWheel * RidgeBike::LateralResponse;

		// Along the tyre: rolling resistance, pedalling (rear only) and this wheel's brake, worked out in
		// newtons and m/s then converted to Unreal units (x100).
		const float StopForce = FMath::Abs(RollSpeed) * MassOnWheel / Dt;
		float DriveForce = -FMath::Sign(RollSpeed) * FMath::Min(RollingResistance * Load, StopForce);
		if (!bIsFront && InThrottle > 0.f)
		{
			// Legs deliver roughly constant power, so the push drops as speed rises.
			const float PedalNewtons = FMath::Min(MaxPedalForce, PedalPower / FMath::Max(RollSpeed / 100.f, 0.5f));
			DriveForce += InThrottle * PedalNewtons * 100.f;
		}
		const float BrakeLever = bIsFront ? InFrontBrake : InRearBrake;
		if (BrakeLever > 0.f)
		{
			const float BrakeNewtons = BrakeLever * (bIsFront ? FrontBrakeForce : RearBrakeForce);
			DriveForce -= FMath::Sign(RollSpeed) * FMath::Min(BrakeNewtons * 100.f, StopForce);
		}

		// The tyre can only grip so hard for the weight on it (one friction circle for both directions).
		const float MaxGrip = TyreGrip * Load;
		const float Demand = FVector2D(DriveForce, SideForce).Size();
		const float GripScale = Demand > MaxGrip ? MaxGrip / Demand : 1.f;
		// Pedal and brake forces act at the ground, so braking pitches the bike forward like a real one.
		PushAt(WheelForward * DriveForce * GripScale, ContactPoint);
		Body->AddForce(WheelRight * SideForce * GripScale);

		Wheel.bGrounded = true;
		Wheel.Compression = Sim.Compression;
		Wheel.SuspensionForce = Load;
		Wheel.ContactPoint = ContactPoint;
		Wheel.ContactNormal = Contact.Normal;
	}

	const bool bAnyGrounded = Wheels[0].bGrounded || Wheels[1].bGrounded;
	const float YawRate = AngularVelocity.Z;

	// --- Steering: the bars ask for a turn rate that suits the speed. ---
	SmoothedSteer = FMath::FInterpTo(SmoothedSteer, InSteer, Dt, SteerResponse);
	const float WheelBase = MountOffsets[0].X - MountOffsets[1].X;
	const float MaxCurvature = FMath::Min(1.f / MinTurnRadius,
		RidgeBike::Gravity * FMath::Tan(FMath::DegreesToRadians(MaxCornerLean)) / FMath::Max(FMath::Square(ForwardSpeed), 1.f));
	const float Curvature = SmoothedSteer * MaxCurvature;
	if (bAnyGrounded)
	{
		const float TargetYawRate = Curvature * ForwardSpeed;
		const float YawAcceleration = FMath::Clamp(TurnResponse * (TargetYawRate - YawRate), -20.f, 20.f);
		Body->AddTorque(FVector::UpVector * (Inertia.Z * YawAcceleration));
	}

	// --- Balance: the rider leans to match the turn that is actually happening. ---
	// A balanced bike leans so gravity and the turning force add up along the frame: tan(lean) = a / g,
	// with a = yaw rate x speed. Using the real turn (not the bar input) means the lean follows the carve.
	const float MaxLean = FMath::DegreesToRadians(RidgeBike::MaxAssistLean);
	const float TurnLean = FMath::Clamp(FMath::Atan(YawRate * ForwardSpeed / RidgeBike::Gravity), -MaxLean, MaxLean);
	LeanTarget = FMath::FInterpTo(LeanTarget, bAnyGrounded ? TurnLean : 0.f, Dt, 20.f);

	const FVector FlatForward = Forward.GetSafeNormal2D();
	const FVector FlatRight = FVector::CrossProduct(FVector::UpVector, FlatForward);
	const FVector DesiredUp = FVector::UpVector * FMath::Cos(LeanTarget) + FlatRight * FMath::Sin(LeanTarget);
	const float LeanError = FVector::DotProduct(FVector::CrossProduct(Up, DesiredUp), Forward);
	const float RollRate = FVector::DotProduct(AngularVelocity, Forward);
	const float Authority = bAnyGrounded ? 1.f : 0.3f;
	const float RollAcceleration = FMath::Clamp(
		BalanceFrequency * BalanceFrequency * LeanError - 2.f * BalanceDamping * BalanceFrequency * RollRate, -80.f, 80.f);
	Body->AddTorque(Forward * (Inertia.X * Authority * RollAcceleration));

	ApplyHopAndAirControl(Body, Wheels[0].bGrounded && Wheels[1].bGrounded, bAnyGrounded,
		Up, Forward, Velocity, AngularVelocity, Inertia, Dt, bInHopHeld);

	// --- Air drag: 1/2 x air density x drag area x speed squared, in Unreal units. ---
	const float Drag = 0.5f * 1.2f * DragArea * Velocity.SizeSquared() / 100.f;
	Body->AddForce(-Velocity.GetSafeNormal() * Drag);

	{
		FScopeLock Lock(&SharedLock);
		SharedWheels[0] = Wheels[0];
		SharedWheels[1] = Wheels[1];
		SharedSteerDegrees = FMath::RadiansToDegrees(FMath::Atan(WheelBase * Curvature));
	}
}

void ARidgeBike::ApplyHopAndAirControl(FBodyInstanceAsyncPhysicsTickHandle& Body, bool bBothGrounded, bool bAnyGrounded,
	const FVector& Up, const FVector& Forward, const FVector& Velocity, const FVector& AngularVelocity,
	const FVector& Inertia, float Dt, bool bInHopHeld)
{
	const FVector Right = FVector::CrossProduct(Up, Forward);
	HopCooldown = FMath::Max(0.f, HopCooldown - Dt);

	// --- Bunny hop. ---
	if (bInHopHeld && bAnyGrounded)
	{
		// Crouch: the rider pushes their weight down into the bike, which squashes the suspension.
		HopPreload = FMath::Min(1.f, HopPreload + Dt / HopCrouchTime);
		Body->AddForce(-Up * (HopPreload * 0.5f * TotalMass * RidgeBike::Gravity));
	}
	else if (!bInHopHeld && bHopWasHeld)
	{
		// Let go: spring up. A deeper crouch means a higher hop (rise = speed^2 / 2g).
		if (bAnyGrounded && HopCooldown <= 0.f)
		{
			const float Height = FMath::Lerp(MinHopHeight, MaxHopHeight, HopPreload);
			const float LiftSpeed = FMath::Sqrt(2.f * RidgeBike::Gravity * Height);
			// One step of force that adds exactly LiftSpeed of upward speed.
			Body->AddForce(FVector::UpVector * (TotalMass * LiftSpeed / Dt));
			// Pull up on the bars a little so the front leaves the ground first.
			Body->AddTorque(-Right * (Inertia.Y * RidgeBike::HopNoseUpSpeed / Dt));
			HopCooldown = 0.4f;
		}
		HopPreload = 0.f;
	}
	if (!bInHopHeld)
	{
		HopPreload = 0.f;
	}
	bHopWasHeld = bInHopHeld;

	// --- In the air: the rider gently lines the bike up with where it is flying, so it lands on both wheels. ---
	if (!bAnyGrounded)
	{
		const float Horizontal = FVector(Velocity.X, Velocity.Y, 0.f).Size();
		const float PitchTarget = 0.5f * FMath::Atan2(Velocity.Z, FMath::Max(Horizontal, 50.f));   // nose up positive
		const float PitchNow = FMath::Asin(FMath::Clamp(Forward.Z, -1.f, 1.f));                    // nose up positive
		const float NoseUpRate = -FVector::DotProduct(AngularVelocity, Right);
		const float NoseUpAcceleration = 4.f * (PitchTarget - PitchNow) - 3.f * NoseUpRate;
		Body->AddTorque(-Right * (Inertia.Y * NoseUpAcceleration));
	}
}

void ARidgeBike::UpdateWheelVisual(FRidgeWheelState& Wheel, UStaticMeshComponent* Mesh, float SteerDeg, float DeltaSeconds) const
{
	const float Extension = SuspensionTravel - FMath::Min(Wheel.Compression, SuspensionTravel);
	const FVector HubLocal = Wheel.MountOffset - FVector(0.f, 0.f, Extension);
	Wheel.SpinAngle += GetForwardSpeed() / WheelRadius * DeltaSeconds;

	// Cylinder stands on its end by default; roll it 90 degrees so it faces sideways like a wheel.
	const FQuat LocalRotation = FQuat(FVector::UpVector, FMath::DegreesToRadians(SteerDeg))
		* FQuat(FVector::RightVector, Wheel.SpinAngle)
		* FQuat(FVector::ForwardVector, UE_HALF_PI);

	const FTransform FrameTransform = Frame->GetComponentTransform();
	Mesh->SetWorldLocationAndRotation(
		FrameTransform.GetLocation() + FrameTransform.GetRotation().RotateVector(HubLocal),
		FrameTransform.GetRotation() * LocalRotation);
}

void ARidgeBike::CreateInput()
{
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	PedalAction = MakeAction(TEXT("IA_Pedal"), EInputActionValueType::Axis1D);
	BrakeAction = MakeAction(TEXT("IA_Brake"), EInputActionValueType::Axis1D);
	SteerAction = MakeAction(TEXT("IA_Steer"), EInputActionValueType::Axis1D);
	ResetAction = MakeAction(TEXT("IA_Reset"), EInputActionValueType::Boolean);
	FrontBrakeAction = MakeAction(TEXT("IA_FrontBrake"), EInputActionValueType::Axis1D);
	RearBrakeAction = MakeAction(TEXT("IA_RearBrake"), EInputActionValueType::Axis1D);
	HopAction = MakeAction(TEXT("IA_Hop"), EInputActionValueType::Boolean);

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Bike"));

	MappingContext->MapKey(PedalAction, EKeys::W);
	MappingContext->MapKey(PedalAction, EKeys::Gamepad_RightTriggerAxis);
	MappingContext->MapKey(BrakeAction, EKeys::S);
	MappingContext->MapKey(BrakeAction, EKeys::Gamepad_LeftTriggerAxis);
	MappingContext->MapKey(SteerAction, EKeys::D);
	MappingContext->MapKey(SteerAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
	MappingContext->MapKey(SteerAction, EKeys::Gamepad_LeftX);
	MappingContext->MapKey(ResetAction, EKeys::R);
	MappingContext->MapKey(FrontBrakeAction, EKeys::E);
	MappingContext->MapKey(RearBrakeAction, EKeys::Q);
	MappingContext->MapKey(HopAction, EKeys::SpaceBar);
	MappingContext->MapKey(HopAction, EKeys::Gamepad_FaceButton_Bottom);
	MappingContext->MapKey(ResetAction, EKeys::Gamepad_FaceButton_Top);
}

void ARidgeBike::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!MappingContext)
	{
		CreateInput();
	}

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}

	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		Input->BindAction(PedalAction, ETriggerEvent::Triggered, this, &ARidgeBike::OnPedal);
		Input->BindAction(PedalAction, ETriggerEvent::Completed, this, &ARidgeBike::OnPedalReleased);
		Input->BindAction(BrakeAction, ETriggerEvent::Triggered, this, &ARidgeBike::OnBrake);
		Input->BindAction(BrakeAction, ETriggerEvent::Completed, this, &ARidgeBike::OnBrakeReleased);
		Input->BindAction(SteerAction, ETriggerEvent::Triggered, this, &ARidgeBike::OnSteer);
		Input->BindAction(SteerAction, ETriggerEvent::Completed, this, &ARidgeBike::OnSteerReleased);
		Input->BindAction(ResetAction, ETriggerEvent::Started, this, &ARidgeBike::OnReset);
		Input->BindAction(FrontBrakeAction, ETriggerEvent::Triggered, this, &ARidgeBike::OnFrontBrake);
		Input->BindAction(FrontBrakeAction, ETriggerEvent::Completed, this, &ARidgeBike::OnFrontBrake);
		Input->BindAction(RearBrakeAction, ETriggerEvent::Triggered, this, &ARidgeBike::OnRearBrake);
		Input->BindAction(RearBrakeAction, ETriggerEvent::Completed, this, &ARidgeBike::OnRearBrake);
		Input->BindAction(HopAction, ETriggerEvent::Started, this, &ARidgeBike::OnHopPressed);
		Input->BindAction(HopAction, ETriggerEvent::Completed, this, &ARidgeBike::OnHopReleased);
	}
}

void ARidgeBike::OnPedal(const FInputActionValue& Value) { Throttle = FMath::Clamp(Value.Get<float>(), 0.f, 1.f); }
void ARidgeBike::OnPedalReleased(const FInputActionValue& Value) { Throttle = 0.f; }
void ARidgeBike::OnBrake(const FInputActionValue& Value) { SetBrakes(Value.Get<float>() * RidgeBike::FrontBrakeShare, Value.Get<float>()); }
void ARidgeBike::OnBrakeReleased(const FInputActionValue& Value) { SetBrakes(0.f, 0.f); }
void ARidgeBike::OnSteer(const FInputActionValue& Value) { SteerInput = FMath::Clamp(Value.Get<float>(), -1.f, 1.f); }
void ARidgeBike::OnSteerReleased(const FInputActionValue& Value) { SteerInput = 0.f; }
void ARidgeBike::OnReset(const FInputActionValue& Value) { if (!bCarried) { ResetUpright(); } }
void ARidgeBike::OnFrontBrake(const FInputActionValue& Value) { FrontBrake = FMath::Clamp(Value.Get<float>(), 0.f, 1.f); }
void ARidgeBike::OnRearBrake(const FInputActionValue& Value) { RearBrake = FMath::Clamp(Value.Get<float>(), 0.f, 1.f); }
void ARidgeBike::OnHopPressed(const FInputActionValue& Value) { SetHopHeld(true); }
void ARidgeBike::OnHopReleased(const FInputActionValue& Value) { SetHopHeld(false); }
