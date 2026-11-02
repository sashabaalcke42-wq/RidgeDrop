#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeBikeAssembly.generated.h"

class ARidgeWheel;
class UChildActorComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Greybox downhill bike put together from thin tubes and two ARidgeWheels (Bike step B3): frame, swingarm,
 * dual-crown fork, stem and bars. Purely visual; the riding physics stay in ARidgeBike for now.
 *
 * The actor's origin is the bottom bracket (crank axle). The bike faces +X, +Y is its right, +Z up.
 * Every part that moves has its own pivot:
 *   HeadAxis/SteeringPivot  turns the bars, fork and front wheel about the head tube (SteerAngle)
 *   ForkSlider              slides the fork lowers and front wheel up the fork (ForkCompression)
 *   MainPivot               the swingarm and rear wheel hang off it, ready to swing once the shock is in (B4)
 * ShockMountFrame and ShockMountSwingarm mark the two ends of the rear shock for B4.
 */
UCLASS()
class RIDGEDROP_API ARidgeBikeAssembly : public AActor
{
	GENERATED_BODY()

public:
	ARidgeBikeAssembly();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Geometry (cm and degrees). Roughly a modern size L downhill bike with 29" wheels. ---

	/** Head tube angle from the ground. Lower is slacker: more stable at speed, slower to turn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "55", ClampMax = "75"))
	float HeadAngle = 63.5f;

	/** How far the top of the head tube is in front of the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "30", ClampMax = "70"))
	float Reach = 48.f;

	/** How far the top of the head tube is above the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "40", ClampMax = "80"))
	float Stack = 62.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "5", ClampMax = "25"))
	float HeadTubeLength = 11.f;

	/** Bottom bracket to rear axle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "35", ClampMax = "55"))
	float ChainstayLength = 44.5f;

	/** How far the bottom bracket sits below the rear axle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "-5", ClampMax = "10"))
	float BBDrop = 1.5f;

	/** Seat tube angle from the ground, leaning back from the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "55", ClampMax = "85"))
	float SeatTubeAngle = 72.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "25", ClampMax = "55"))
	float SeatTubeLength = 42.f;

	/** Fork length from the front axle to the bottom of the lower crown, fully extended (29" DH fork). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "40", ClampMax = "70"))
	float ForkAxleToCrown = 58.5f;

	/** How far the front axle sits in front of the steering axis (the fork's "offset" or "rake"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "10"))
	float ForkOffset = 5.2f;

	/** Fork travel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "5", ClampMax = "25"))
	float ForkTravel = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "10"))
	float StemLength = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "60", ClampMax = "90"))
	float BarWidth = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry", meta = (ClampMin = "0", ClampMax = "8"))
	float BarRise = 2.5f;

	/** Where the swingarm pivots on the frame, from the bottom bracket (X forward, Z up). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry")
	FVector MainPivotLocation = FVector(-4.f, 0.f, 10.f);

	/** Where the rear shock bolts to the front triangle. 25 cm from the swingarm mount: a 250 x 75 mm DH shock. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry")
	FVector ShockFrameMountLocation = FVector(18.15f, 0.f, 33.47f);

	/** Where the rear shock bolts to the swingarm, with the rear wheel fully extended. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Geometry")
	FVector ShockSwingarmMountLocation = FVector(-6.f, 0.f, 27.f);

	// --- Pose: how the moving parts sit right now. Changing these in the Details panel moves the bike at once. ---

	/** Handlebar turn in degrees: positive turns right. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "-60", ClampMax = "60"))
	float SteerAngle = 0.f;

	/** How far the fork is pushed in: 0 = fully extended, 1 = all of ForkTravel used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float ForkCompression = 0.f;

	/** In Play, gently turn the bars and bob the fork so both pivots can be seen working. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose")
	bool bTestMotion = true;

	/** Moves the steering and fork to SteerAngle and ForkCompression. */
	UFUNCTION(BlueprintCallable, Category = "Pose")
	void UpdatePose();

	ARidgeWheel* GetFrontWheel() const;
	ARidgeWheel* GetRearWheel() const;
	UStaticMeshComponent* GetHeadTube() const { return HeadTube; }
	USceneComponent* GetHeadAxis() const { return HeadAxis; }
	USceneComponent* GetMainPivot() const { return MainPivot; }
	USceneComponent* GetShockMountFrame() const { return ShockMountFrame; }
	USceneComponent* GetShockMountSwingarm() const { return ShockMountSwingarm; }

	/** Front and rear axle positions in the world. */
	FVector GetFrontAxleLocation() const;
	FVector GetRearAxleLocation() const;

private:
	void BuildFrame();
	void BuildSwingarm();
	void BuildFront();
	void PrepareWheels();
	void ApplyColours();
	void ApplyPose(float Steer, float Compression);

	/** Unit vector up the steering axis, and the one at right angles to it pointing forward, in frame space. */
	FVector SteeringUp() const;
	FVector SteeringForward() const;
	FVector HeadTubeTop() const { return FVector(Reach, 0.f, Stack); }
	FVector RearAxle() const;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots")
	TObjectPtr<USceneComponent> BottomBracket;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots")
	TObjectPtr<USceneComponent> HeadAxis;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots")
	TObjectPtr<USceneComponent> SteeringPivot;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots")
	TObjectPtr<USceneComponent> ForkSlider;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots")
	TObjectPtr<USceneComponent> MainPivot;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots")
	TObjectPtr<USceneComponent> ShockMountFrame;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots")
	TObjectPtr<USceneComponent> ShockMountSwingarm;

	// Frame
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> HeadTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> TopTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> DownTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> SeatTube;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> BBShell;

	// Swingarm
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> PivotAxle;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> ChainstayL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> ChainstayR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> SeatstayL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> SeatstayR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> YokeL;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> YokeR;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<UStaticMeshComponent> StayBridge;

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

	float TestMotionTime = 0.f;
};
