#pragma once

#include "CoreMinimal.h"
#include "RidgePart.h"
#include "RidgeDrivetrainParts.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

/** Our own sprocket shape for a chainring, cog or jockey wheel with this many teeth (see RidgeDrivetrainParts.cpp). */
RIDGEDROP_API UStaticMesh* RidgeMakeSprocketMesh(int32 Teeth, float Thickness, float InnerRadius);

/** A rounded plate Length between its two end centres (like a big chain plate), for the derailleur's cage. */
RIDGEDROP_API UStaticMesh* RidgeMakeCagePlateMesh(float Length, float Height, float Waist, float Thickness);

/** Our own one-piece disc brake rotor: bolt centre, arms, carrier ring and braking track, in X-Z, Thickness thick. */
RIDGEDROP_API UStaticMesh* RidgeMakeRotorMesh(float Diameter, float TrackWidth, float Thickness, int32 Arms);

/**
 * The bottom bracket: the bearings in the frame's shell that the crankset's spindle turns in. Bolted into the frame at
 * the bottom bracket; the crankset hangs off it.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeBottomBracket : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeBottomBracket();

	/** Width of the frame's bottom bracket shell it fits (cm). DH frames use 8.3. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottom Bracket", meta = (ClampMin = "6", ClampMax = "10"))
	float ShellWidth = 8.3f;

	/** Diameter of the crank spindle it takes (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bottom Bracket", meta = (ClampMin = "2", ClampMax = "3.5"))
	float SpindleDiameter = 2.9f;
};

/**
 * One pedal, on its own axle at the end of a crank arm. It turns freely on that axle, so it stays level whichever way
 * the crank points.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgePedal : public URidgePart
{
	GENERATED_BODY()

public:
	URidgePedal();

	/** Flat platform size (cm): front to back, and across. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pedal", meta = (ClampMin = "5", ClampMax = "15"))
	float PlatformLength = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pedal", meta = (ClampMin = "5", ClampMax = "15"))
	float PlatformWidth = 10.5f;

	/** True for the left pedal (it has a left-hand thread in a real crank). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pedal")
	bool bLeft = false;
};

/**
 * The crankset: spindle, both crank arms and the chainring, turning together about the bottom bracket. Each pedal
 * bolts on at the end of its arm. Its own rotation is the crank angle.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeCrankset : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeCrankset();

	/** Crank length (cm), bottom bracket to pedal axle. A DH bike runs 16.5. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crankset", meta = (ClampMin = "15", ClampMax = "19"))
	float CrankLength = 16.5f;

	/** Teeth on the chainring. A DH bike runs one ring, usually 32 to 36 teeth; the reference model's ring is a 32. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crankset", meta = (ClampMin = "28", ClampMax = "40"))
	int32 ChainringTeeth = 32;

	/**
	 * Turns the cranks to an angle in degrees from the right arm pointing straight forward; positive pedals forward.
	 * The pedals on it turn back by the same amount, so they stay level.
	 */
	UFUNCTION(BlueprintCallable, Category = "Crankset")
	void SetCrankAngle(float Degrees);

	UFUNCTION(BlueprintPure, Category = "Crankset")
	float GetCrankAngle() const { return CrankAngle; }

	/** Puts each pedal at the end of its arm (the right arm points forward at 0). */
	void PlacePedals(URidgePedal* Left, URidgePedal* Right);

	/** Pitch circle radius of the chainring (cm): where the chain's pins sit on it. */
	float GetChainringRadius() const;

private:
	float CrankAngle = 0.f;
};

/**
 * The cassette: the stack of rear cogs on the rear hub, turning with the rear wheel. Bolted onto the rear triangle at
 * the rear axle; it spins itself to the wheel's angle. Gear 1 is the smallest cog, outermost; the highest gear is the
 * biggest, innermost.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeCassette : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeCassette();

	/** Teeth on each cog, smallest first. A DH cassette has 7 cogs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cassette")
	TArray<int32> CogTeeth = { 11, 12, 13, 15, 17, 21, 25 };

	/** The gear the chain is on: 1 = the smallest cog. The derailleur moves across and out to sit under it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cassette", meta = (ClampMin = "1", ClampMax = "7"))
	int32 Gear = 1;

	/** How far out from the wheel's middle the smallest and biggest cogs' teeth are (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cassette")
	float SmallCogOffset = 6.27f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cassette")
	float BigCogOffset = 3.9f;

	/** Teeth on the cog the chain is on. */
	UFUNCTION(BlueprintPure, Category = "Cassette")
	int32 GetCurrentCogTeeth() const;

	/** How far out from the wheel's middle the chain's cog is (cm). */
	float GetCurrentCogOffset() const;

	/** Pitch circle radius of the chain's cog (cm). */
	float GetCurrentCogRadius() const;

	/** Turns the cassette to the rear wheel's angle (degrees, positive rolls forward). */
	void SetSpinAngle(float Degrees);

	float GetSpinAngle() const { return SpinAngle; }

	// --- Freehub (P2): the cassette sits on a ratchet in the rear hub. Pedalling, its pawls catch and drive the wheel;
	// coasting, the wheel runs on ahead and the pawls click over the ratchet, so the cassette, chain and cranks stay still.

	/** Places round the ratchet where the pawls can catch: more means less dead pedal stroke before it drives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Freehub", meta = (ClampMin = "6", ClampMax = "200"))
	int32 EngagementPoints = 54;

	/**
	 * Moves the cassette on by DeltaSeconds at CassetteSpeed (degrees a second, turned by the chain) against a rear
	 * wheel turning at WheelSpeed. Returns the wheel's speed afterwards: the cassette's while the pawls drive it,
	 * unchanged while it freewheels.
	 */
	float DriveHub(float DeltaSeconds, float CassetteSpeed, float WheelSpeed);

	/** True while the pawls are caught and the chain drives the wheel. */
	bool IsDriving() const { return bDriving; }

	/** How far the wheel has run ahead of the cassette since the pawls last caught (degrees). */
	float GetHubLead() const { return HubLead; }

	/** Pawl clicks so far while freewheeling (for the hub's buzz later). */
	int32 GetClicks() const { return Clicks; }

private:
	int32 GearIndex() const;
	float SpinAngle = 0.f;
	float HubLead = 0.f;
	bool bDriving = true;
	int32 Clicks = 0;
};

/**
 * The rear derailleur: hangs from the rear triangle and holds the chain on the chosen cog. The part itself is the
 * moving body that shifts under that cog; its cage swings about the upper jockey wheel to keep the chain taut, and both
 * jockey wheels spin with the chain.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeDerailleur : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeDerailleur();

	/** Teeth on each jockey wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Derailleur", meta = (ClampMin = "10", ClampMax = "16"))
	int32 PulleyTeeth = 12;

	/** Gap between the chain's cog and the upper jockey wheel, between their pitch circles (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Derailleur", meta = (ClampMin = "0.2", ClampMax = "2"))
	float PulleyGap = 0.5f;

	/** Pitch circle radius of the jockey wheels (cm). */
	float GetPulleyRadius() const;

	/** The cage and jockey wheels (made by the bike, which hangs them on this part). */
	void SetPivots(USceneComponent* InCage, USceneComponent* InUpperPulley, USceneComponent* InLowerPulley);
	USceneComponent* GetCage() const { return Cage; }
	USceneComponent* GetUpperPulley() const { return UpperPulley; }
	USceneComponent* GetLowerPulley() const { return LowerPulley; }

	/** Swings the cage (radians, a pitch about the upper jockey wheel) and spins the jockey wheels for this much chain run (cm). */
	void SetCageAndChain(float CageAngle, float ChainTravel);

private:
	UPROPERTY() TObjectPtr<USceneComponent> Cage;
	UPROPERTY() TObjectPtr<USceneComponent> UpperPulley;
	UPROPERTY() TObjectPtr<USceneComponent> LowerPulley;
};

/**
 * The chain: whole links of half-inch pitch, laid on the path round the chainring, the cog and the jockey wheels.
 * Outer and inner links alternate, with a roller on every pin. Sits at the bottom bracket; its links are placed in the
 * bike's own space.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeChain : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeChain();

	/** Distance between pins (cm): half an inch. */
	static constexpr float Pitch = 1.27f;

	/** The chain's link parts (made by the bike, which hangs them on this part). */
	void SetLinkMeshes(UInstancedStaticMeshComponent* InOuter, UInstancedStaticMeshComponent* InInner, UInstancedStaticMeshComponent* InRollers, UInstancedStaticMeshComponent* InPinParts);
	UInstancedStaticMeshComponent* GetOuterPlates() const { return OuterPlates; }
	UInstancedStaticMeshComponent* GetInnerPlates() const { return InnerPlates; }
	UInstancedStaticMeshComponent* GetRollers() const { return Rollers; }
	UInstancedStaticMeshComponent* GetPinParts() const { return PinParts; }

	/** Fits a chain of this many links (even): two plates per link, a roller and a pin at every joint. */
	void SetLinkCount(int32 Links);
	int32 GetLinkCount() const { return LinkCount; }

	/** Lays the links on these pins (one per link, in the chain's order, in the bike's own space). */
	void LayLinks(const TArray<FVector>& InPins);
	const TArray<FVector>& GetPins() const { return Pins; }

	// --- Chain physics (C2). Where the chain runs free between two sprockets it is a heavy string under tension: it
	// sags under its own weight, swings when the bike is jolted, and slaps back. Pins on a sprocket or pulley are held.

	/** Tension in the free runs when nobody is pedalling (N): the derailleur cage's spring. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain", meta = (ClampMin = "2", ClampMax = "100"))
	float SlackTension = 20.f;

	/** How quickly a swinging run settles (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain", meta = (ClampMin = "0", ClampMax = "50"))
	float SwingDamping = 6.f;

	/** How far a run may swing from its straight line (cm) before it hits the chainstay or the chain guide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chain", meta = (ClampMin = "0.2", ClampMax = "5"))
	float MaxSwing = 2.f;

	/**
	 * Where each pin would sit on a taut chain, which straight run it is on (-1 = held on a sprocket or pulley), how far
	 * along that run (0 to 1), and how hard each run is pulled (N, or <= 0 for a run held straight, e.g. the top run
	 * while pedalling). RunStart/RunEnd are each run's ends, which move with the suspension. Lays the links at once.
	 */
	void SetPath(const TArray<FVector>& InPathPins, const TArray<int32>& InRunOf, const TArray<float>& InAlong,
		const FVector InRunStart[4], const FVector InRunEnd[4], const float InRunTension[4]);

	/** Moves the free runs on by DeltaSeconds. Felt is the acceleration the chain feels in the bike's own space (cm/s²): gravity, less the bike's own acceleration. */
	void Simulate(float DeltaSeconds, const FVector& Felt);

	/** Each pin's swing away from the taut path right now (cm). */
	const TArray<FVector>& GetSwing() const { return Swing; }
	float GetLargestSwing() const;
	const TArray<int32>& GetRunOf() const { return RunOf; }

private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> OuterPlates;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> InnerPlates;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rollers;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> PinParts;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> OuterPlateMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> InnerPlateMesh;
	int32 LinkCount = 0;
	TArray<FVector> Pins;

	void LaySwung();
	TArray<FVector> PathPins;
	TArray<int32> RunOf;
	TArray<float> Along;
	TArray<FVector> Swing;
	TArray<FVector> SwingSpeed;
	FVector RunStart[4];
	FVector RunEnd[4];
	float RunTension[4] = {};
	// The runs' ends last step and their speeds, to find how fast they are being shaken.
	FVector LastRunStart[4];
	FVector LastRunEnd[4];
	FVector RunStartSpeed[4];
	FVector RunEndSpeed[4];
	bool bHasRunHistory = false;
};
