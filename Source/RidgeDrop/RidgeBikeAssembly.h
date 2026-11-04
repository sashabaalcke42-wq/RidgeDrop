#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeBrakeHose.h"
#include "RidgeChassisParts.h"
#include "RidgeDrivetrainParts.h"
#include "RidgeWheel.h"
#include "RidgeBikeAssembly.generated.h"

class UChildActorComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
namespace RidgeBikeAssembly { struct FChainPath; }
class UStaticMeshComponent;

/** Rear shock: the reference model's coil shock, or our own air shock. */
UENUM(BlueprintType)
enum class ERidgeShockType : uint8
{
	Coil,
	Air
};

/**
 * The downhill bike as a set of moving parts (Bike steps B3-B5): front triangle, twin-link rear suspension with a coil
 * or air shock, dual-crown fork, cockpit and two wheels. Purely visual; the riding physics stay in ARidgeBike for now.
 *
 * DH frame, V10-referenced. Every visible part comes from a third-party reference model (Reference/V10_model, imported
 * to the git-ignored /Game/ThirdParty/V10Ref by Scripts/import_v10_reference.py). The Geometry and Linkage settings
 * are measured from that model (axles, bottom bracket, steerer axis, every link pivot and both shock eyes), so each
 * part sits on the pivot it turns about. The model is a stand-in for private testing only and must be replaced by our
 * own parts before the game is shared.
 *
 * The actor's origin is the bottom bracket (crank axle). The bike faces +X, +Y is its right, +Z up.
 * Every part that moves has its own pivot:
 *   HeadAxis/SteeringPivot  turns the bars, fork and front wheel about the head tube (SteerAngle)
 *   ForkSlider              slides the fork lowers and front wheel up the fork (ForkCompression)
 *   LowerLink, UpperLink    the two short links; the rear triangle (Swingarm) hangs between them (RearCompression)
 *   Shock/ShockLowerEye the shock body aims at the lower link; its lower eye slides and the spring squashes
 *                           (coil), or the air can slides up over the gold damper body (air)
 * Bolted-on parts are their own components (URidgePart), so each can later be swapped:
 *   Fork, Handlebar         on the steering; the ForkSlider pivot on the fork is its lowers
 *   Shock                   the shock part, lying along its two eyes; Front/RearWheelPart at each axle carry the wheels
 *   BottomBracketPart       the bottom bracket in the frame's shell; the Crankset part turns in it (CrankAngle)
 *   Left/RightPedal         on the end of each crank arm, turned back the other way so the pedals stay level
 *   Cassette                on the rear axle, spinning with the rear wheel; its Gear picks the chain's cog
 *   Derailleur              under the chosen cog; its cage swings about the upper pulley to keep the chain taut as
 *                           the rear end moves, and both pulleys spin with the chain
 *   Chain                   our own: whole links on a path round the chainring, the cog and the two pulleys,
 *                           moving as the cranks turn
 */
UCLASS()
class RIDGEDROP_API ARidgeBikeAssembly : public AActor
{
	GENERATED_BODY()

public:
	ARidgeBikeAssembly();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Geometry (cm and degrees), measured from the reference model. ---

	/** Head tube angle from the ground (the model's steerer axis). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "55", ClampMax = "75"))
	float HeadAngle = 62.67f;

	/** How far the top of the head tube is in front of the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "30", ClampMax = "70"))
	float Reach = 47.88f;

	/** How far the top of the head tube is above the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "40", ClampMax = "80"))
	float Stack = 65.64f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "5", ClampMax = "25"))
	float HeadTubeLength = 11.45f;

	// Fork length, offset and travel are the fork part's own settings.

	/** Rear wheel size. Size L of the reference bike runs a 27.5" rear with a 29" front ("mullet"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry")
	ERidgeWheelSize RearWheelSize = ERidgeWheelSize::Size275;

	/**
	 * Size of the frame and fork (front triangle, links, rear triangle, shock, fork) against the reference model.
	 * 0.993 brings the model's geometry closest to the published size L figures (reach 476 / 474, wheelbase 1301 / 1303,
	 * stack 651 / 638 mm) while keeping the head angle within 0.2 degrees; the cockpit, wheels and rotors keep their
	 * real sizes. All Linkage points and the Geometry lengths above are given at the model's size and scaled by this.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "0.95", ClampMax = "1.05"))
	float FrameScale = 0.993f;

	/** Brake rotor diameter (cm), from the rotor fitted (the calipers are moved out from the model's 181 mm rotors to match). */
	float GetRotorDiameter(bool bFront) const { return (bFront ? FrontRotor : RearRotor)->Diameter; }
	URidgeRotor* GetRotor(bool bFront) const { return bFront ? FrontRotor : RearRotor; }

	// --- Drivetrain (Bike step B6). The settings are the parts' own: crank length and chainring on the crankset, the
	// gear on the cassette, the jockey wheels on the derailleur. ---

	/** Rear wheel turns per crank turn: chainring teeth over the teeth of the cog the chain is on. */
	UFUNCTION(BlueprintPure, Category = "Drivetrain")
	float GetGearRatio() const;

	/** Links in the chain: a whole, even number, fitted to the chain's path with the suspension fully extended. */
	int32 GetChainLinkCount() const { return Chain->GetLinkCount(); }

	/** Length of the chain's path right now (cm). The derailleur cage swings to keep it equal to the chain's length. */
	float GetChainPathLength() const { return ChainPathLength; }

	/** How far the derailleur cage is swung right now (degrees, as a pitch about the upper pulley). */
	float GetDerailleurCageAngle() const { return DerailleurCageAngle; }

	/** The chain's pins (where one link joins the next) right now, in the bike's own space (from the bottom bracket). */
	const TArray<FVector>& GetChainPins() const { return Chain->GetPins(); }

	/** Pitch circle radius (cm) of the chainring, the rear cog and the derailleur pulleys: where the chain's pins sit. */
	float GetChainringRadius() const;
	float GetRearCogRadius() const;
	float GetPulleyRadius() const;

	// --- Linkage (cm, from the bottom bracket: X forward, Z up). Measured from the reference model's bolt holes. ---

	/** Rear wheel travel at full compression, measured straight up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage", meta = (ClampMin = "5", ClampMax = "25"))
	float RearTravel = 20.8f;

	/** Rear axle with the suspension fully extended (where the model's dropouts are). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector RearAxleLocation = FVector(-45.74f, 0.f, -0.55f);

	/** Lower link: where it bolts to the frame, just above the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector LowerLinkFramePivot = FVector(-2.34f, 0.f, 5.63f);

	/** Lower link: where the rear triangle bolts to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector LowerLinkRearPivot = FVector(-6.43f, 0.f, -0.79f);

	/** Lower link: where the bottom of the shock bolts to it. The lower link drives the shock. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector LowerLinkShockMount = FVector(-5.1f, 0.f, 10.6f);

	/** Upper link: where it bolts to the frame under the seat mast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector UpperLinkFramePivot = FVector(2.77f, 0.f, 31.51f);

	/** Upper link: where the rear triangle bolts to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector UpperLinkRearPivot = FVector(4.11f, 0.f, 21.49f);

	/** Where the top of the shock bolts to the front triangle. The model's shock is 24.7 cm eye to eye here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector ShockFrameMountLocation = FVector(16.38f, 0.f, 22.81f);

	/** Coil (the model's shock with its spring) or Air (our own "X2-style air" piggyback shock: head, reservoir and gold body on the frame eye, the air can on the lower eye sliding up over the gold). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shock")
	ERidgeShockType ShockType = ERidgeShockType::Coil;

	/** Swaps the shock straight away, also in Play (where the Details panel cannot rebuild the bike). */
	UFUNCTION(BlueprintCallable, Category = "Shock")
	void SetShockType(ERidgeShockType NewType);

	/** Coil to air or air to coil. In Play the T key does this. */
	UFUNCTION(BlueprintCallable, Category = "Shock")
	void ToggleShockType();

	// --- Reference model (third party, git-ignored; replace before the game is shared). ---

	/** Content folder holding the imported reference model (Scripts/import_v10_reference.py). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reference")
	FString ReferenceMeshFolder = TEXT("/Game/ThirdParty/V10Ref");

	// --- Pose: how the moving parts sit right now. Changing these in the Details panel moves the bike at once. ---

	/** Handlebar turn in degrees: positive turns right. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "-60", ClampMax = "60"))
	float SteerAngle = 0.f;

	/** How far the fork is pushed in: 0 = fully extended, 1 = all of the fork's travel used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float ForkCompression = 0.f;

	/** How far the rear suspension is pushed in: 0 = fully extended, 1 = all of RearTravel used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float RearCompression = 0.f;

	/**
	 * Crank turn in degrees, from the right crank pointing straight forward. Positive pedals forward. The pedals turn
	 * the other way on their own axles, so they stay level.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "360"))
	float CrankAngle = 0.f;

	/** How hard each brake lever is pulled: 0 = let go, 1 = pulled to the bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float FrontBrake = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float RearBrake = 0.f;

	/** Which hand works the front brake. Right is usual in Australia, the UK and on motorbikes; left in most of Europe and the US. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes")
	bool bFrontBrakeOnRight = true;

	/**
	 * In Play, gently turn the bars and work both ends of the suspension so every pivot can be seen moving. The cranks
	 * turn with the rear wheel's test spin, slower by the gear ratio, as if the rider were pedalling it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose")
	bool bTestMotion = true;

	/** In test motion, how fast the rider pedals (crank turns a minute) during the 3 s of every 6 that they pedal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "150"))
	float TestCadence = 60.f;

	/** The rear wheel's speed right now (degrees a second, forward), while test motion drives it. */
	float GetRearWheelSpeed() const { return RearWheelSpeed; }

	/** Moves the steering, fork, rear linkage, shock and cranks to SteerAngle, ForkCompression, RearCompression and CrankAngle. */
	UFUNCTION(BlueprintCallable, Category = "Pose")
	void UpdatePose();

	/** Where the cranks are turned to right now (degrees), including the test motion's turning. */
	UFUNCTION(BlueprintPure, Category = "Pose")
	float GetCurrentCrankAngle() const { return CurrentCrankAngle; }

// --- Suspension physics (P1). In Play each end of the bike is a mass on its spring and damper, riding over the
	// ground under its wheel; the fork and the rear end move however the forces say. ---

	/** Leverage (wheel travel per shock travel) at the start and at the end of the travel. Falling = progressive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "1.5", ClampMax = "4.5"))
	float LeverageAtTopOut = 3.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "1.5", ClampMax = "4.5"))
	float LeverageAtBottomOut = 2.5f;

	/** Rider's weight (kg), with kit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "30", ClampMax = "150"))
	float RiderMass = 80.f;

	/** The bike's weight above the suspension (kg): frame, fork crowns, bars, cranks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "5", ClampMax = "30"))
	float SprungBikeMass = 13.f;

	/** How much of the weight is on the front wheel, riding attack position on a DH bike. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0.2", ClampMax = "0.7"))
	float FrontWeightShare = 0.4f;

	/** In Play, roll the bike over a bump this tall (cm) every few seconds, at this speed (m/s), instead of the scripted bounce. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0", ClampMax = "40"))
	float TestBumpHeight = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "1", ClampMax = "15"))
	float TestBumpSpeed = 5.f;

	/** The force pushing a wheel up through its suspension (N) when it has used this much travel (cm). Spring only. */
	float WheelSpringForce(bool bFront, float TravelUsed) const;

	/** How much travel (cm) the bike sits in with the rider standing still on it. */
	float StaticSag(bool bFront) const;

	/** Puts both ends at their sag, still. */
	void ResetSuspension();

	/** Moves both ends on by DeltaSeconds over ground this high (cm) under each wheel, and shows the new compression. */
	void StepSuspension(float DeltaSeconds, float GroundFront, float GroundRear);

	/** Travel used right now (cm) by the simulated suspension. */
	float GetSimulatedTravel(bool bFront) const { return bFront ? Ends[0].Travel : Ends[1].Travel; }

	/** Shock stroke used (cm) for this much rear wheel travel (cm), at the real shock's leverage. */
	float ShockStrokeAt(float RearWheelTravel) const;

	/** Our chainring, cogs (smallest first) and jockey wheels, built to fit the chain. */
	UStaticMeshComponent* GetOurChainring() const { return OurChainring; }
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetOurCogs() const { return OurCogs; }
	UStaticMeshComponent* GetOurPulley(bool bUpper) const { return bUpper ? OurUpperPulley : OurLowerPulley; }

	// --- Modular parts (M1): swap any part for another product, or take it off and put it back. ---

	/** Swaps a part for another of its products (see each part's Model dropdown) and rebuilds the bike round it. */
	UFUNCTION(BlueprintCallable, Category = "Parts")
	bool SwapPart(URidgePart* Part, FName NewModel);

	/** Takes a part off the bike (it and everything fitted to it disappear and stop working) or puts it back. */
	UFUNCTION(BlueprintCallable, Category = "Parts")
	void SetPartFitted(URidgePart* Part, bool bFitted);

	/** Builds the whole bike from its parts as they are now. */
	void Rebuild();
	/** The hydraulic hose from a brake lever to its caliper. */
	URidgeBrakeHose* GetBrakeHose(bool bFront) const { return bFront ? FrontHose : RearHose; }

	/** Shock length eye to eye right now (cm). */
	UFUNCTION(BlueprintPure, Category = "Pose")
	float GetShockLength() const;

	/** True when the reference model's parts are on the bike (false on a PC where it has not been imported). */
	bool HasReferenceModel() const { return ReferenceParts.Num() > 0; }

	ARidgeWheel* GetFrontWheel() const;
	ARidgeWheel* GetRearWheel() const;
	USceneComponent* GetHeadAxis() const { return HeadAxis; }
	USceneComponent* GetSteeringPivot() const { return SteeringPivot; }
	USceneComponent* GetForkSlider() const { return ForkSlider; }
	USceneComponent* GetLowerLink() const { return LowerLink; }
	USceneComponent* GetUpperLink() const { return UpperLink; }
	USceneComponent* GetSwingarm() const { return Swingarm; }
	USceneComponent* GetShockMountFrame() const { return ShockMountFrame; }
	USceneComponent* GetShockMountLink() const { return ShockMountLink; }
	USceneComponent* GetShockLowerEye() const { return ShockLowerEye; }

	/** The crank spindle (turns about the bottom bracket, with the arms and chainring) and each pedal's own axle on it. */
	USceneComponent* GetCrankSpindle() const;
	USceneComponent* GetLeftPedalAxle() const;
	USceneComponent* GetRightPedalAxle() const;

	/** The bolted-on parts (modular parts step 1). */
	URidgeBottomBracket* GetBottomBracketPart() const { return BottomBracketPart; }
	URidgeCrankset* GetCrankset() const { return Crankset; }
	URidgePedal* GetPedal(bool bLeft) const { return bLeft ? LeftPedal : RightPedal; }

	/** Every bolted-on part on the bike. */
	TArray<URidgePart*> GetParts() const;

	/**
	 * The rear derailleur on the rear triangle: its moving body (shifted under the chosen cog), the cage that swings about
	 * the upper pulley, and the two pulleys that spin as the chain runs.
	 */
	USceneComponent* GetDerailleurBody() const { return Derailleur; }
	USceneComponent* GetDerailleurCage() const { return DerailleurCage; }
	USceneComponent* GetUpperPulley() const { return UpperPulley; }
	USceneComponent* GetLowerPulley() const { return LowerPulley; }

	/** The fork, shock, handlebar and wheel parts (modular parts step 3). */
	URidgeFork* GetFork() const { return Fork; }
	URidgeShock* GetShock() const { return Shock; }
	URidgeHandlebar* GetHandlebar() const { return Handlebar; }
	URidgeWheelPart* GetWheelPart(bool bFront) const { return bFront ? FrontWheelPart : RearWheelPart; }

	/** Braking torque on a wheel right now (N m): both pads' grip on the rotor, at the pads' radius. */
	float GetBrakeTorque(bool bFront) const;

	/** A wheel turning at Speed (degrees a second) after DeltaSeconds of its brake as it is now. Never turns it backwards. */
	float BrakeWheel(bool bFront, float Speed, float DeltaSeconds) const;

	/** The brake levers on the bars (B7a). Which side each is on follows bFrontBrakeOnRight. */
	URidgeBrakeLever* GetBrakeLever(bool bFront) const { return bFront ? FrontBrakeLever : RearBrakeLever; }

	/** The rear drivetrain parts (modular parts step 2). */
	URidgeCassette* GetCassette() const { return Cassette; }
	URidgeDerailleur* GetDerailleur() const { return Derailleur; }
	URidgeChain* GetChain() const { return Chain; }

	/** The model's cassette meshes, on the cassette part. */
	TArray<UStaticMeshComponent*> GetCassetteParts() const;

	/** Our chain's links: outer plates, inner plates and rollers, one of each per pair of links. */
	UInstancedStaticMeshComponent* GetChainOuterPlates() const { return ChainOuterPlates; }
	UInstancedStaticMeshComponent* GetChainInnerPlates() const { return ChainInnerPlates; }
	UInstancedStaticMeshComponent* GetChainRollers() const { return ChainRollers; }
	UInstancedStaticMeshComponent* GetChainPinParts() const { return ChainPins; }

	/** The two joints between the links and the rear triangle, as seen from each side. They must always meet. */
	USceneComponent* GetLowerLinkRearEnd() const { return LowerLinkRearEnd; }
	USceneComponent* GetUpperLinkRearEnd() const { return UpperLinkRearEnd; }
	USceneComponent* GetSwingarmLowerPivot() const { return SwingarmLowerPivot; }
	USceneComponent* GetSwingarmUpperPivot() const { return SwingarmUpperPivot; }

	/** The reference model parts on the bike right now (not the wheels), and the squashing copy of its coil spring. */
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetReferenceParts() const { return ReferenceParts; }

	/** The reference model's wheel parts (rim, tyre, spokes, hub, rotor) fixed to one wheel's spinning part. */
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetWheelParts(const ARidgeWheel* Wheel) const { return Wheel == GetFrontWheel() ? FrontWheelParts : RearWheelParts; }

	/**
	 * Fixes the reference model's wheel parts to one of this bike's wheels and hides the wheel's own greybox.
	 * The wheels call this themselves whenever they are rebuilt, because the editor remakes them after the bike.
	 */
	void AttachWheelParts(ARidgeWheel* Wheel);
	UProceduralMeshComponent* GetSpring() const { return Spring; }

	/**
	 * Our air shock's parts. On the frame end: eyelet, head, piggyback reservoir, adjusters and the gold damper body
	 * (GetAirStanchion). On the lower eye: the air can (GetAirCan) with its valve, the lower section, neck and eyelet.
	 */
	UStaticMeshComponent* GetAirCan() const { return AirCan; }
	UStaticMeshComponent* GetAirCanLip() const { return AirCanLip; }
	UStaticMeshComponent* GetAirStanchion() const { return AirStanchion; }
	UStaticMeshComponent* GetAirReservoir() const { return AirReservoir; }
	UStaticMeshComponent* GetAirHead() const { return AirHead; }
	TArray<UStaticMeshComponent*> GetAirShockParts() const;

	/** The reference model's coil shock parts (body and lower eye; the spring is GetSpring). */
	TArray<UStaticMeshComponent*> GetCoilShockParts() const;

	/** World positions of the spring's two ends (on its seats), and its length between them. */
	FVector GetSpringTop() const;
	FVector GetSpringBottom() const;
	float GetSpringLength() const { return FVector::Dist(GetSpringTop(), GetSpringBottom()); }

	/** Front and rear axle positions in the world. */
	FVector GetFrontAxleLocation() const;
	FVector GetRearAxleLocation() const;

private:
	/** Where the linkage sits for one lower link angle. */
	struct FLinkageState
	{
		bool bValid = false;
		float LowerLinkAngle = 0.f;   // radians, about +Y as a pitch (X towards Z)
		float UpperLinkAngle = 0.f;
		float SwingarmAngle = 0.f;
		FVector LowerRear = FVector::ZeroVector;
		FVector RearAxle = FVector::ZeroVector;
	};

	/**
	 * Hangs every built-in part back on the parent this class gives it. A level saved before a part was added or
	 * renamed can still hold the old attachments (e.g. the shock's eye on the old "ShockAxis" pivot).
	 */
	void RestoreDesignedAttachments();
	void PlacePivots();
	void PrepareWheels();
	void MakePaints();
	void BuildReferenceParts();
	void BuildSpring(UStaticMesh* SpringMesh, const FTransform& ShockRest);
	void ApplyPose(float Steer, float Compression, float Rear, float Crank);
	void ApplyBrakes(float Front, float Rear);
	void BuildChain();
	void UpdateChain(float Crank);
	/** Chain path length for the rear triangle placed by SwingarmToFrame and the cage swung by CageAngle (radians); < 0 if no path. */
	float MeasureChain(const FTransform& SwingarmToFrame, float CageAngle) const;
	/** The cage angle (radians) that makes the chain path exactly the chain's length, starting the search near Guess. */
	float SolveCageAngle(const FTransform& SwingarmToFrame, float TargetLength, float Guess) const;
	/** Rear triangle placement at rest (no compression), in the bike's own space. */
	FTransform SwingarmRest() const { return FTransform(Scaled(LowerLinkRearPivot)); }
	/** Lateral (Y) planes of the chainring teeth and of the cog the chain is on. */
	float ChainringPlaneY() const;
	float CogPlaneY() const;
	void AimShock();
	void BuildAirShock();
	void ShowShockType();
	FLinkageState SolveLinkage(float LowerLinkAngle) const;
	FLinkageState SolveForTravel(float Travel) const;
	void FindLinkageRange();

	/** Unit vector up the steering axis, and the one at right angles to it pointing forward, in frame space. */
	FVector SteeringUp() const;
	FVector SteeringForward() const;
	/** A point given at the model's size, at the frame's size (in the bike's side plane). */
	FVector Scaled(const FVector& Point) const { return FVector(Point.X, 0.f, Point.Z) * FrameScale; }
	FVector HeadTubeTop() const { return FVector(Reach, 0.f, Stack) * FrameScale; }
	FTransform HeadAxisTransform() const;
	/** Where the cockpit sits at rest: on the model's own head tube, which the frame's size does not scale. */
	FTransform CockpitRestTransform() const;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> BottomBracket;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> HeadAxis;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> SteeringPivot;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> ForkSlider;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> LowerLink;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> UpperLink;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> Swingarm;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> ShockMountFrame;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> ShockMountLink;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> LowerLinkRearEnd;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> UpperLinkRearEnd;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> SwingarmLowerPivot;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> SwingarmUpperPivot;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeShock> Shock;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeFork> Fork;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeHandlebar> Handlebar;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeWheelPart> FrontWheelPart;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeWheelPart> RearWheelPart;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeBrakeLever> FrontBrakeLever;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeBrakeLever> RearBrakeLever;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> FrontLeverBlade;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> RearLeverBlade;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> ShockLowerEye;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> SpringBase;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeBottomBracket> BottomBracketPart;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeCrankset> Crankset;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgePedal> LeftPedal;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgePedal> RightPedal;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeCassette> Cassette;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeDerailleur> Derailleur;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeChain> Chain;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> DerailleurCage;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> UpperPulley;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> LowerPulley;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Chain") TObjectPtr<UInstancedStaticMeshComponent> ChainOuterPlates;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Chain") TObjectPtr<UInstancedStaticMeshComponent> ChainInnerPlates;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Chain") TObjectPtr<UInstancedStaticMeshComponent> ChainRollers;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Chain") TObjectPtr<UInstancedStaticMeshComponent> ChainPins;

	// Our "X2-style air" shock (B5), built from the engine's cylinder: frame-end parts, then lower-eye parts.
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirTopEye;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirTopTab;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirTopBushing;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirHead;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirRedTower;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirReservoir;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirBlueTower;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirBlueKnob;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirBlueKnobBolt;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirRedKnob;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirStanchion;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirORing;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirCan;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirCanLip;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirValve;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirValveCap;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirTaper;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirTaperStep;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirValvePad;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirLowerEye;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirLowerTab;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Shock") TObjectPtr<UStaticMeshComponent> AirLowerBushing;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UChildActorComponent> FrontWheel;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UChildActorComponent> RearWheel;

	/**
	 * Reference model parts and the spring, made each time the bike is built (in the editor, and again when Play
	 * starts, because Play gets a copy of the level that does not carry them). Transient: never saved into a level.
	 */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> ReferenceParts;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Spring;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FrontWheelParts;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RearWheelParts;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FrameMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StanchionMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DarkMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SpringMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TyreMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MetalMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StanchionGoldMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> AnodisedBlueMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> AnodisedRedMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BrassMaterial;

	/** The spring copy along the shock axis: where its top sits, its length at rest, and the gap below it to the lower eye. */
	float SpringTopOffset = 0.f;
	float SpringRestLength = 0.f;
	float SpringBottomGap = 0.f;

	/** Which way the lower link turns (+1 or -1) to lift the rear wheel, found when the linkage is built. */
	float LowerLinkDirection = 1.f;

	/** Lower link angle that gives full RearTravel, found when the linkage is built. */
	float LowerLinkFullAngle = 0.f;

	float TestMotionTime = 0.f;

	/** The crank angle last applied, and in test motion the rear wheel angle last seen (to follow its turning). */
	float CurrentCrankAngle = 0.f;
	float TestCrankAngle = 0.f;
	float LastRearSpinAngle = -1.f;

	/** One end of the bike on its suspension: how far the body sits above where it would be fully compressed (m), its speed. */
	struct FSuspensionEnd
	{
		float BodyHeight = 0.f;   // m, body above the ground under the wheel at full extension
		float BodySpeed = 0.f;    // m/s
		float LastGround = 0.f;   // m
		float Travel = 0.f;       // cm used right now
	};
	FSuspensionEnd Ends[2];
	float TestBumpTime = 0.f;
	/** Where the bike stood before test motion started riding it over bumps. */
	FTransform RideBase;
	bool bHasRideBase = false;
	/** Shock stroke used (cm) at 0, 5, 10 ... 100% of the rear wheel's travel, from the linkage, scaled to the real shock's stroke. */
	TArray<float> ShockStrokeTable;
	void BuildLeverage();
	void ShowFittedParts();
	bool IsPartShown(const USceneComponent* Piece) const;
	void BuildSprockets();
	void SeatSprockets(const RidgeBikeAssembly::FChainPath& Path, const TArray<FVector>& Pins, const TArray<int32>& CircleOf, float RingY, float CogY);
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> OurChainring;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> OurCogs;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> OurUpperPulley;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> OurLowerPulley;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> OurCagePlates;
	/** The brake hoses' tubes, and the model's calipers they run to. */
	UPROPERTY(Transient) TArray<TObjectPtr<UPrimitiveComponent>> HoseVisuals;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FrontCalipers;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> RearCalipers;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeBrakeHose> FrontHose;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeBrakeHose> RearHose;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeRotor> FrontRotor;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeRotor> RearRotor;
	void SpinRotors();
	void BuildHoses();
	void SettleHoses();
	TArray<URidgeBrakeHose::FRoutePoint> HoseRoute(bool bFront) const;
	float EndMass(bool bFront) const;
	float WheelDampingForce(bool bFront, float TravelUsed, float CompressionSpeed) const;

	/** True while the cranks are turning, pulling the chain's top run straight. */
	bool bChainDriven = false;
	float RearWheelSpeed = 0.f;
	float FrontWheelSpeed = 0.f;

	/** Where the bike was and how fast it went last frame, for the acceleration the chain feels. */
	FVector LastActorLocation = FVector::ZeroVector;
	FVector LastActorVelocity = FVector::ZeroVector;
	bool bHasMotionHistory = false;

	/** The chain's path length and the cage angle right now. */
	float ChainPathLength = 0.f;
	float DerailleurCageAngle = 0.f;
};
