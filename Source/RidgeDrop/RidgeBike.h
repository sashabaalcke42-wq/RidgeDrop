#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include <atomic>
#include "RidgeBike.generated.h"

class UStaticMeshComponent;
class URidgeBikeModel;
class USceneComponent;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FBodyInstanceAsyncPhysicsTickHandle;

/** One wheel's suspension and tyre state, as of the latest physics step. */
USTRUCT(BlueprintType)
struct FRidgeWheelState
{
	GENERATED_BODY()

	/** Where the suspension attaches to the frame, in the frame's local space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheel")
	FVector MountOffset = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Wheel")
	bool bGrounded = false;

	/** 0 = fully extended, SuspensionTravel = bottomed out. In cm. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Wheel")
	float Compression = 0.f;

	/** Push from the spring and damper this frame, in force units (kg·cm/s², 100 = 1 Newton). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Wheel")
	float SuspensionForce = 0.f;

	FVector ContactPoint = FVector::ZeroVector;
	FVector ContactNormal = FVector::UpVector;
	float SpinAngle = 0.f;
};

/**
 * Greybox mountain bike. The frame is one physics body; each wheel is a sweep down from its
 * suspension mount that pushes the frame up like a spring and damper, and grips the ground
 * with a simple tyre model.
 *
 * All the bike forces run on the physics thread at a fixed rate (AsyncPhysicsTickActor, 120 Hz
 * via the project's async physics setting), so the bike rides the same at 25 fps as at 120 fps.
 * The game thread only does the ground sweeps, reads input and moves the visuals.
 *
 * Steering carves: the bars ask for a turn rate that suits the speed, the bike yaws smoothly
 * toward it, the tyres keep it travelling where it points, and the rider leans to match the
 * turn that is actually happening.
 *
 * Units are Unreal's: centimetres, kilograms, seconds.
 */
UCLASS()
class RIDGEDROP_API ARidgeBike : public APawn
{
	GENERATED_BODY()

public:
	ARidgeBike();

	virtual void Tick(float DeltaSeconds) override;
	virtual void AsyncPhysicsTickActor(float DeltaTime, float SimTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Rider controls: throttle and brake 0..1, steer -1..1. The brake is mostly rear with a little front,
	 *  so a full squeeze stops hard without throwing you over the bars. Used by input and by automatic tests. */
	UFUNCTION(BlueprintCallable, Category = "Bike")
	void SetRideInput(float InThrottle, float InBrake, float InSteer);

	/** Hold to crouch and load the suspension; let go to bunny hop. Used by input and by automatic tests. */
	UFUNCTION(BlueprintCallable, Category = "Bike")
	void SetHopHeld(bool bHeld);

	/** Squeeze each brake lever on its own, 0..1. */
	UFUNCTION(BlueprintCallable, Category = "Bike")
	void SetBrakes(float InFrontBrake, float InRearBrake);

	/** A lift (ARidgeBikeLift) is carrying the bike: physics and the riding forces are off and the lift moves the
	 *  bike. Turning it off puts physics back on, standing still. */
	UFUNCTION(BlueprintCallable, Category = "Bike")
	void SetCarried(bool bInCarried);

	UFUNCTION(BlueprintPure, Category = "Bike")
	bool IsCarried() const { return bCarried; }

	/** Puts the bike back on its wheels, a little above where it is now. */
	UFUNCTION(BlueprintCallable, Category = "Bike")
	void ResetUpright();

	UFUNCTION(BlueprintPure, Category = "Bike")
	float GetForwardSpeed() const;

	/** How far the frame leans sideways, in degrees. Positive leans right. */
	UFUNCTION(BlueprintPure, Category = "Bike")
	float GetLeanAngle() const;

	const FRidgeWheelState& GetFrontWheel() const { return FrontWheel; }
	const FRidgeWheelState& GetRearWheel() const { return RearWheel; }
	UStaticMeshComponent* GetFrame() const { return Frame; }

	/** The Talus bike model drawn over the physics body (made in Blender). */
	URidgeBikeModel* GetBikeModel() const { return BikeModel; }

	// --- Bike setup ---

	/** Bike plus rider, in kg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Setup")
	float TotalMass = 100.f;

	/** Centre of mass above the frame's middle, in cm. Rider weight sits high. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Setup")
	float CenterOfMassHeight = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Setup")
	float WheelRadius = 37.f;

	/** How hard bike + rider are to tip sideways, in kg·m². About 0.15 x mass for a rider on an MTB. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Setup")
	float RollInertia = 15.f;

	/** How hard bike + rider are to pitch nose up or down (wheelies, flips), in kg·m². About 0.24 x mass. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Setup")
	float PitchInertia = 24.f;

	/** How hard bike + rider are to spin flat (turning, 180s), in kg·m². About 0.11 x mass. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Setup")
	float YawInertia = 11.f;

	// Suspension is set up like a downhill (DH) bike: long travel and heavy damping, so landings and hits
	// get soaked up with practically no bounce. Sag (how far it sinks with the rider on) is about 30%.

	/** Downhill-style travel, in cm (200 mm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Suspension")
	float SuspensionTravel = 20.f;

	/** Spring rate per wheel, in N per m. 8200 sags about 6 cm under half of a 100 kg bike and rider. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Suspension")
	float SpringRate = 8200.f;

	/** Damping while the suspension squashes, in N per (m/s). About 0.8 of critical (critical is about 1280
	 *  for 8200 N/m and 50 kg), so hits are absorbed firmly without packing down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Suspension")
	float CompressionDamping = 1000.f;

	/** Damping while it springs back, in N per (m/s). Above critical, so after a landing it rises once and
	 *  stops, with no bounce. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Suspension")
	float ReboundDamping = 1700.f;

	/** Extra stiffness in the last 15% of travel, in N per m, so big hits ramp up instead of clanking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Suspension")
	float BumpStopStiffness = 40000.f;

	/** Tyre grip: max tyre force as a multiple of the load on that tyre. Knobbies on dry dirt: about 0.85. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Tyres")
	float TyreGrip = 0.85f;

	/** Tyre drag from squirming over dirt, as a fraction of the load on the tyre. Knobby MTB tyres on hardpack: about 0.02. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Tyres")
	float RollingResistance = 0.02f;

	/** Rider pedalling power, in watts. A fit rider holds 250-400 W and sprints near 1000 W. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Riding")
	float PedalPower = 400.f;

	/** Most push the rider can put through the rear tyre from a standstill, in newtons. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Riding")
	float MaxPedalForce = 250.f;

	/** Air drag area (drag coefficient x frontal area), in square metres. Upright MTB rider: about 0.5. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Riding")
	float DragArea = 0.5f;

	/** Strongest front brake push at the tyre, in newtons. Enough to tip you over the bars on grippy ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Riding")
	float FrontBrakeForce = 700.f;

	/** Strongest rear brake push at the tyre, in newtons. Usually more than the rear tyre can hold, so it skids. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Riding")
	float RearBrakeForce = 450.f;

	/** Lowest hop (a quick tap of Space), in cm of rise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Hop")
	float MinHopHeight = 15.f;

	/** Highest hop (a full crouch), in cm of rise. A decent rider manages 30-45 cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Hop")
	float MaxHopHeight = 40.f;

	/** How long a full crouch takes, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Hop")
	float HopCrouchTime = 0.35f;

	/** Tightest turn at walking pace, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Steering")
	float MinTurnRadius = 250.f;

	/** Lean at full steering once moving. Full steering asks for the tightest turn that needs only this
	 *  much lean at the current speed, so turns widen naturally as you go faster. Dirt grip of 0.85 tops
	 *  out near 40 degrees, so 32 leaves a margin before the tyres slide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Steering")
	float MaxCornerLean = 32.f;

	/** How quickly the bars follow your input, per second. Lower = smoother, lazier turn-in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Steering")
	float SteerResponse = 6.f;

	/** How quickly the bike's turn rate catches up with what the bars ask for, per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Steering")
	float TurnResponse = 8.f;

	/** How snappily the rider holds the lean the turn needs, in rad/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Steering")
	float BalanceFrequency = 12.f;

	/** 1 = reaches the lean without overshooting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bike|Steering")
	float BalanceDamping = 1.f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	TObjectPtr<UStaticMeshComponent> Frame;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	TObjectPtr<UStaticMeshComponent> FrontWheelMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	TObjectPtr<UStaticMeshComponent> RearWheelMesh;

	/** The Talus bike model: frame, fork, linkage, wheels and cranks that move with the riding. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	TObjectPtr<URidgeBikeModel> BikeModel;

	/** Placeholder rider body so you can see which way is up and forward. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	TObjectPtr<UStaticMeshComponent> RiderMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bike")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bike")
	FRidgeWheelState FrontWheel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bike")
	FRidgeWheelState RearWheel;

private:
	/** Set while a lift carries the bike; read on the physics thread too. */
	std::atomic<bool> bCarried{false};

	/** What the game thread found under one wheel: the ground as a flat plane near the tyre. */
	struct FGroundContact
	{
		bool bHit = false;
		FVector Point = FVector::ZeroVector;
		FVector Normal = FVector::UpVector;
	};

	/** Physics-thread-only state for one wheel. */
	struct FWheelSim
	{
		float Compression = 0.f;
	};

	void SweepGround(const FRidgeWheelState& Wheel, FGroundContact& OutContact) const;
	void UpdateWheelVisual(FRidgeWheelState& Wheel, UStaticMeshComponent* Mesh, float SteerDegrees, float DeltaSeconds) const;

	void CreateInput();
	void OnPedal(const FInputActionValue& Value);
	void OnPedalReleased(const FInputActionValue& Value);
	void OnBrake(const FInputActionValue& Value);
	void OnBrakeReleased(const FInputActionValue& Value);
	void OnSteer(const FInputActionValue& Value);
	void OnSteerReleased(const FInputActionValue& Value);
	void OnReset(const FInputActionValue& Value);
	void OnFrontBrake(const FInputActionValue& Value);
	void OnRearBrake(const FInputActionValue& Value);
	void OnHopPressed(const FInputActionValue& Value);
	void OnHopReleased(const FInputActionValue& Value);
	void ApplyHopAndAirControl(FBodyInstanceAsyncPhysicsTickHandle& Body, bool bBothGrounded, bool bAnyGrounded,
		const FVector& Up, const FVector& Forward, const FVector& Velocity, const FVector& AngularVelocity,
		const FVector& Inertia, float Dt, bool bHopHeld);
	void ApplyInertia();

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PedalAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BrakeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SteerAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ResetAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FrontBrakeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RearBrakeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HopAction;

	// Rider input, set on the game thread.
	float Throttle = 0.f;
	float FrontBrake = 0.f;
	float RearBrake = 0.f;
	float SteerInput = 0.f;
	bool bHopHeld = false;

	/** Guards everything shared between the game thread and the physics thread below. */
	mutable FCriticalSection SharedLock;

	// Game thread -> physics thread.
	float SharedThrottle = 0.f;
	float SharedFrontBrake = 0.f;
	float SharedRearBrake = 0.f;
	float SharedSteerInput = 0.f;
	bool bSharedHopHeld = false;
	FGroundContact SharedContacts[2];

	// Physics thread -> game thread.
	FRidgeWheelState SharedWheels[2];
	float SharedSteerDegrees = 0.f;

	// Physics thread only.
	FWheelSim WheelSim[2];
	float SmoothedSteer = 0.f;
	float LeanTarget = 0.f;
	/** How far into the crouch the rider is, 0..1. */
	float HopPreload = 0.f;
	bool bHopWasHeld = false;
	float HopCooldown = 0.f;

	/** Bar angle shown on the front wheel, in degrees (game thread copy). */
	float SteerDegrees = 0.f;

	/** Where the cranks are, in radians. They turn while pedalling. */
	float CrankAngle = 0.f;
};
