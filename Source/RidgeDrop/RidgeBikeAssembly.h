#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeWheel.h"
#include "RidgeBikeAssembly.generated.h"

class UChildActorComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Greybox downhill bike put together from thin tubes and two ARidgeWheels (Bike steps B3-B3b): front triangle,
 * twin-link rear suspension, dual-crown fork, stem and bars. Purely visual; the riding physics stay in ARidgeBike for now.
 *
 * DH frame, V10-referenced: the front triangle and wheel positions follow published size L geometry of a current
 * twin-link DH bike (mid flip-chip, 29" front / 27.5" rear). The link pivots are not published anywhere, so the
 * Linkage settings are estimates, tuned so 208 mm of wheel travel uses exactly the 75 mm stroke of a 250 mm shock
 * and the two links turn in opposite directions.
 *
 * The actor's origin is the bottom bracket (crank axle). The bike faces +X, +Y is its right, +Z up.
 * Every part that moves has its own pivot:
 *   HeadAxis/SteeringPivot  turns the bars, fork and front wheel about the head tube (SteerAngle)
 *   ForkSlider              slides the fork lowers and front wheel up the fork (ForkCompression)
 *   LowerLink, UpperLink    the two short links; the rear triangle (Swingarm) hangs between them (RearCompression)
 * ShockMountFrame and ShockMountLink mark the two ends of the rear shock (B4); the lower link drives the shock.
 */
UCLASS()
class RIDGEDROP_API ARidgeBikeAssembly : public AActor
{
	GENERATED_BODY()

public:
	ARidgeBikeAssembly();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Geometry (cm and degrees). Size L, V10-referenced. ---

	/** Head tube angle from the ground. Lower is slacker: more stable at speed, slower to turn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "55", ClampMax = "75"))
	float HeadAngle = 62.9f;

	/** How far the top of the head tube is in front of the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "30", ClampMax = "70"))
	float Reach = 47.4f;

	/** How far the top of the head tube is above the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "40", ClampMax = "80"))
	float Stack = 63.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "5", ClampMax = "25"))
	float HeadTubeLength = 11.5f;

	/** Bottom bracket to rear axle, in a straight line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "35", ClampMax = "55"))
	float ChainstayLength = 45.6f;

	/** How far the bottom bracket sits below the FRONT axle. With a smaller rear wheel the rear axle sits lower still. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "-5", ClampMax = "10"))
	float BBDrop = 1.9f;

	/** Actual seat tube angle from the ground (not published; estimated). The effective angle to the saddle is 77.2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "55", ClampMax = "85"))
	float SeatTubeAngle = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "25", ClampMax = "55"))
	float SeatTubeLength = 45.5f;

	/**
	 * Fork length from the front axle to the bottom of the head tube, fully extended. Includes the lower headset cup,
	 * which is why it is a little more than a 29" DH fork's own axle-to-crown. Chosen so the front axle lands 84.7 cm
	 * in front of the bottom bracket and 1.9 cm above it, as on the reference bike.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "40", ClampMax = "70"))
	float ForkAxleToCrown = 60.6f;

	/** How far the front axle sits in front of the steering axis (the fork's "offset" or "rake"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "10"))
	float ForkOffset = 5.04f;

	/** Fork travel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "5", ClampMax = "25"))
	float ForkTravel = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "10"))
	float StemLength = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "60", ClampMax = "90"))
	float BarWidth = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "8"))
	float BarRise = 2.5f;

	/** Rear wheel size. Size L of the reference bike runs a 27.5" rear with a 29" front ("mullet"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry")
	ERidgeWheelSize RearWheelSize = ERidgeWheelSize::Size275;

	// --- Linkage (cm, from the bottom bracket: X forward, Z up). ESTIMATED: these pivots are not published. ---

	/** Rear wheel travel at full compression, measured straight up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage", meta = (ClampMin = "5", ClampMax = "25"))
	float RearTravel = 20.8f;

	/** Lower link: where it bolts to the frame, just above the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector LowerLinkFramePivot = FVector(-0.3f, 0.f, 6.6f);

	/** Lower link: where the rear triangle bolts to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector LowerLinkRearPivot = FVector(1.8f, 0.f, 12.4f);

	/** Lower link: where the bottom of the shock bolts to it. The lower link drives the shock. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector LowerLinkShockMount = FVector(9.2f, 0.f, 11.73f);

	/** Upper link: where it bolts to the seat tube. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector UpperLinkFramePivot = FVector(-10.3f, 0.f, 28.3f);

	/** Upper link: where the rear triangle (seatstays) bolts to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector UpperLinkRearPivot = FVector(-20.5f, 0.f, 28.9f);

	/** Where the top of the shock bolts to the front triangle: 25 cm from the lower link mount, a 250 x 75 mm shock. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Linkage")
	FVector ShockFrameMountLocation = FVector(-1.05f, 0.f, 34.53f);

	// --- Pose: how the moving parts sit right now. Changing these in the Details panel moves the bike at once. ---

	/** Handlebar turn in degrees: positive turns right. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "-60", ClampMax = "60"))
	float SteerAngle = 0.f;

	/** How far the fork is pushed in: 0 = fully extended, 1 = all of ForkTravel used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float ForkCompression = 0.f;

	/** How far the rear suspension is pushed in: 0 = fully extended, 1 = all of RearTravel used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float RearCompression = 0.f;

	/** In Play, gently turn the bars and work both ends of the suspension so every pivot can be seen moving. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose")
	bool bTestMotion = true;

	/** Moves the steering, fork and rear linkage to SteerAngle, ForkCompression and RearCompression. */
	UFUNCTION(BlueprintCallable, Category = "Pose")
	void UpdatePose();

	/** Shock length eye to eye right now (cm): 25 fully extended, 17.5 at full travel. */
	UFUNCTION(BlueprintPure, Category = "Pose")
	float GetShockLength() const;

	ARidgeWheel* GetFrontWheel() const;
	ARidgeWheel* GetRearWheel() const;
	UStaticMeshComponent* GetHeadTube() const { return HeadTube; }
	USceneComponent* GetHeadAxis() const { return HeadAxis; }
	USceneComponent* GetLowerLink() const { return LowerLink; }
	USceneComponent* GetUpperLink() const { return UpperLink; }
	USceneComponent* GetSwingarm() const { return Swingarm; }
	USceneComponent* GetShockMountFrame() const { return ShockMountFrame; }
	USceneComponent* GetShockMountLink() const { return ShockMountLink; }

	/** The two joints between the links and the rear triangle, as seen from each side. They must always meet. */
	USceneComponent* GetLowerLinkRearEnd() const { return LowerLinkRearEnd; }
	USceneComponent* GetUpperLinkRearEnd() const { return UpperLinkRearEnd; }
	USceneComponent* GetSwingarmLowerPivot() const { return SwingarmLowerPivot; }
	USceneComponent* GetSwingarmUpperPivot() const { return SwingarmUpperPivot; }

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

	void BuildFrame();
	void BuildLinkage();
	void BuildFront();
	void PrepareWheels();
	void ApplyColours();
	void ApplyPose(float Steer, float Compression, float Rear);
	FLinkageState SolveLinkage(float LowerLinkAngle) const;
	FLinkageState SolveForTravel(float Travel) const;

	/** Unit vector up the steering axis, and the one at right angles to it pointing forward, in frame space. */
	FVector SteeringUp() const;
	FVector SteeringForward() const;
	FVector HeadTubeTop() const { return FVector(Reach, 0.f, Stack); }
	FVector RearAxle() const;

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

	// Front triangle
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> HeadTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> TopTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> DownTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> SeatTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BBShell;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerLinkMount;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> ShockStrut;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> ShockDebugLine;

	// Links
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerLinkPivotAxle;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerLinkRearL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerLinkRearR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerLinkArmL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerLinkArmR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerLinkShockBolt;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> UpperLinkPivotAxle;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> UpperLinkL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> UpperLinkR;

	// Rear triangle
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> ChainstayL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> ChainstayR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> SeatstayL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> SeatstayR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BraceL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BraceR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> UpperBridge;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerBridge;

	// Steering and fork
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> UpperCrown;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerCrown;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> StanchionL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> StanchionR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> LowerR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> Stem;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BarCentre;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BarRiseL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BarRiseR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BarL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BarR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> GripL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> GripR;

	// Wheels
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UChildActorComponent> FrontWheel;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UChildActorComponent> RearWheel;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FrameMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StanchionMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DarkMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DebugMaterial;

	/** Which way the lower link turns (+1 or -1) to lift the rear wheel, found when the linkage is built. */
	float LowerLinkDirection = 1.f;

	/** Lower link angle that gives full RearTravel, found when the linkage is built. */
	float LowerLinkFullAngle = 0.f;

	float TestMotionTime = 0.f;
};
