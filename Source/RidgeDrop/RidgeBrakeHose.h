#pragma once

#include "CoreMinimal.h"
#include "RidgePart.h"
#include "RidgeBrakeHose.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;

/**
 * A hydraulic brake hose from a lever's master cylinder to its caliper (hose step H1-H3). It is a rope of beads a couple
 * of centimetres apart: each bead keeps its distance to the next, and keeps the hose's own bend (a hose is stiff, so
 * it springs back to the shape it was fitted in), gravity pulls it a little, and anything solid in the world pushes it
 * aside. Some beads are held: at the lever, by clips on the frame, swingarm or fork, and at the caliper. Where the hose
 * runs inside the frame (between an entry and an exit port) it is hidden and simply follows the frame.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeBrakeHose : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeBrakeHose();

	/** Outside diameter (cm). A DH brake hose is about 5 mm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Hose", meta = (ClampMin = "0.3", ClampMax = "1"))
	float Diameter = 0.5f;

	/** How hard the hose springs back to the shape it was fitted in (0 = a limp rope, 1 = rigid). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brake Hose", meta = (ClampMin = "0", ClampMax = "1"))
	float Stiffness = 0.35f;

	/** Distance between the beads the hose is simulated as (cm). */
	static constexpr float BeadSpacing = 2.f;

	/** One point on the hose's fitted route. With a Holder, the hose is held there (it moves with that part). */
	struct FRoutePoint
	{
		FVector World = FVector::ZeroVector;
		TWeakObjectPtr<USceneComponent> Holder;
		bool bEntersFrame = false;   // the hose goes inside the frame here...
		bool bLeavesFrame = false;   // ...and comes back out here
	};

	/** The visible tube and the end fittings (made by the bike, which hangs them on this part). */
	void SetVisuals(UProceduralMeshComponent* InTube, UStaticMeshComponent* InLeverFitting, UStaticMeshComponent* InBanjo);

	/** Fits the hose along this route, as it is now: its shape here is the shape it springs back to. */
	void Fit(const TArray<FRoutePoint>& Route);

	/** Moves the hose on by DeltaSeconds: held beads go with their parts, the rest swing, sag and get pushed aside. */
	void Simulate(float DeltaSeconds);

	/** Lets the hose settle where its held beads are now, without swinging (for poses set in the editor). */
	void Settle();

	/** The beads (world space), and which are inside the frame. */
	const TArray<FVector>& GetBeads() const { return Beads; }
	bool IsInsideFrame(int32 Bead) const { return Inside.IsValidIndex(Bead) && Inside[Bead]; }
	bool IsHeld(int32 Bead) const;
	float GetLength() const;

	UProceduralMeshComponent* GetTube() const { return Tube; }

private:
	void HoldBeads();
	void SolveShape(int32 Iterations);
	void PushOutOfTheWorld();
	void Redraw();

	struct FHold
	{
		int32 Bead = 0;
		TWeakObjectPtr<USceneComponent> Holder;
		FVector Local = FVector::ZeroVector;
	};

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Tube;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LeverFitting;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Banjo;
	TArray<FVector> Beads;
	TArray<FVector> LastBeads;
	TArray<bool> Inside;
	TArray<FHold> Holds;
	TArray<float> RestBend;   // the fitted distance from each bead to the one two along
	int32 EnterBead = INDEX_NONE;
	int32 LeaveBead = INDEX_NONE;
	int32 DrawnVertices = 0;
	float LinkLength = BeadSpacing;
};
