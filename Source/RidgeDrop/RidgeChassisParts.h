#pragma once

#include "CoreMinimal.h"
#include "RidgePart.h"
#include "RidgeChassisParts.generated.h"

/**
 * The fork: crowns and stanchions turning with the bars, and the lowers sliding up the stanchions with the front wheel.
 * Bolted into the head tube; the part itself is the crowns and stanchions, the bike's ForkSlider pivot on it is the lowers.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeFork : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeFork();

	/** Travel (cm). A 29" DH fork runs 20.3. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fork", meta = (ClampMin = "5", ClampMax = "25"))
	float Travel = 20.3f;

	/** How far the front axle sits in front of the steering axis, as the crowns place it (cm, at the reference model's size). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fork", meta = (ClampMin = "0", ClampMax = "10"))
	float Offset = 3.65f;

	/**
	 * Length from the front axle to the bottom of the head tube, fully extended, including the lower headset cup (cm, at
	 * the reference model's size). Puts the front axle where the model's fork has it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fork", meta = (ClampMin = "40", ClampMax = "70"))
	float AxleToCrown = 62.98f;

	/** Spring rate (N/mm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fork", meta = (ClampMin = "1"))
	float SpringRate = 8.f;

	/** Damping at the axle (N per m/s) while the fork compresses, and while it springs back (rebound, slower). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fork", meta = (ClampMin = "0"))
	float CompressionDamping = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fork", meta = (ClampMin = "0"))
	float ReboundDamping = 800.f;
};

/**
 * The rear shock, bolted between the frame's mount and the lower link. The part itself lies along the shock from the
 * frame eye; its lower eye slides along it as the rear end moves.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeShock : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeShock();

	/** Eye-to-eye length and stroke (cm): a DH frame takes a 25 x 7.5. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "15", ClampMax = "30"))
	float EyeToEye = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "3", ClampMax = "10"))
	float Stroke = 7.5f;

	/** Coil spring rate (lb/in, as springs are sold) and air pressure (psi), for the riding physics later. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "200", ClampMax = "800"))
	float CoilSpringRate = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "50", ClampMax = "350"))
	float AirPressure = 210.f;

	/** Damping at the shock (N per m/s) while it compresses, and while it springs back (rebound, slower). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "0"))
	float CompressionDamping = 3500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "0"))
	float ReboundDamping = 7000.f;

	/** The air spring's piston area (cm²), and its main chamber's length (cm). A smaller chamber ramps up harder near the end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "5", ClampMax = "30"))
	float AirPistonArea = 15.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock", meta = (ClampMin = "8", ClampMax = "30"))
	float AirChamberLength = 10.f;
};

/** The handlebar and stem, clamped to the fork's steerer and turning with it. */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeHandlebar : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeHandlebar();

	/** Bar width end to end, and its rise (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handlebar", meta = (ClampMin = "70", ClampMax = "85"))
	float Width = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handlebar", meta = (ClampMin = "0", ClampMax = "6"))
	float Rise = 2.5f;

	/** Stem length (cm). A DH bike runs a short direct-mount stem. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Handlebar", meta = (ClampMin = "3", ClampMax = "7"))
	float StemLength = 5.f;
};

/**
 * A hydraulic brake lever, clamped to the bar inboard of the grip. The part itself sits at the blade's pivot; its Blade
 * pivot turns the blade back towards the bar as the rider pulls it.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeBrakeLever : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeBrakeLever();

	/** True for the lever working the front brake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Lever")
	bool bFront = true;

	/** How far the blade turns at a full pull (degrees). About 18 brings a one-finger blade's tip 2 cm towards the bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Lever", meta = (ClampMin = "5", ClampMax = "30"))
	float MaxPull = 18.f;

	// --- Braking (P3): finger on the blade -> oil -> caliper pistons squeeze the pads on the rotor. ---

	/** Where in the pull the pads touch the rotor (0 to 1). Before it the lever moves freely. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Lever", meta = (ClampMin = "0", ClampMax = "0.9"))
	float BitePoint = 0.35f;

	/** A finger's pull on the blade at a full squeeze (N). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Lever", meta = (ClampMin = "10", ClampMax = "200"))
	float FullPullForce = 80.f;

	/** The lever's leverage times the caliper pistons' area over the master piston's: how many times the finger's pull squeezes each pad. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Lever", meta = (ClampMin = "5", ClampMax = "60"))
	float MechanicalAdvantage = 25.f;

	/** Grip between the pads and the rotor. Sintered pads run about 0.45. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Lever", meta = (ClampMin = "0.1", ClampMax = "0.8"))
	float PadFriction = 0.45f;

	/** How hard the pads squeeze the rotor right now (N, each side). */
	float GetClampForce() const;

	/** The blade's pivot, and the axis (in this part's space) that turns its tip back towards the rider. */
	void SetBlade(USceneComponent* InBlade, const FVector& InPullAxis);

	/** Pulls the blade in: 0 = let go, 1 = pulled all the way. */
	void SetPull(float Amount);

	float GetPull() const { return Pull; }
	USceneComponent* GetBlade() const { return Blade; }

private:
	UPROPERTY() TObjectPtr<USceneComponent> Blade;
	FVector PullAxis = FVector::UpVector;
	float Pull = 0.f;
};

/**
 * A disc brake rotor, bolted to its wheel's hub (6 bolts) and turning with it. Its size sets where the caliper sits
 * and how much braking a squeeze of the lever gives.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeRotor : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeRotor();

	/** Diameter (cm). DH bikes run 20 to 22. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotor", meta = (ClampMin = "14", ClampMax = "23"))
	float Diameter = 20.3f;

	/** Width of the braking track the pads grip, and its thickness (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotor", meta = (ClampMin = "1", ClampMax = "2.5"))
	float TrackWidth = 1.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotor", meta = (ClampMin = "0.15", ClampMax = "0.3"))
	float Thickness = 0.23f;

	/** Arms from the bolt centre out to the track. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotor", meta = (ClampMin = "3", ClampMax = "8"))
	int32 Arms = 6;
};
/**
 * A wheel's mount at its axle: the part a shop would sell (rim, hub, spokes, tyre). The wheel itself (ARidgeWheel)
 * hangs off it and spins; its size is the wheel's own setting.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeWheelPart : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeWheelPart();

	/** Tyre pressure (psi), for the riding physics later. DH riders run about 25 front, 28 rear. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "10", ClampMax = "50"))
	float TyrePressure = 26.f;

	/** How hard the wheel is to spin up or stop (kg m²): rim, tyre, spokes and rotor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0.02", ClampMax = "1"))
	float Inertia = 0.25f;
};
