#pragma once

#include "CoreMinimal.h"
#include "RidgePart.h"
#include "RidgeFrame.generated.h"

/** Which piece of the frame something is on. Only the front triangle stays still; the rest move with the suspension. */
UENUM(BlueprintType)
enum class ERidgeFrameBody : uint8
{
	FrontTriangle,
	Chainstay,
	Seatstay,
	Rocker
};

/**
 * A hole in the frame where a hose or cable goes in or comes out (frame step N1). The brake hoses will be routed
 * through these later. Location and Facing are in the frame's space with the suspension fully extended.
 */
USTRUCT(BlueprintType)
struct FRidgeRoutingPort
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Port")
	FName Name;

	/** The middle of the opening (cm, from the bottom bracket: X forward, Y right, Z up). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Port")
	FVector Location = FVector::ZeroVector;

	/** Which way the opening faces: straight out of the tube's surface. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Port")
	FVector Facing = FVector::UpVector;

	/** The opening's radius (cm). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Port")
	float Radius = 0.5f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Port")
	ERidgeFrameBody Body = ERidgeFrameBody::FrontTriangle;
};

/**
 * One tube of the frame as a smooth centre line through a few points, with its cross-section at each point (Size.X is
 * its width across the bike, Size.Y its depth in the bike's side plane). Between the points the line and the section
 * are smoothed (Catmull-Rom), so the tube can bend and swell like a hydroformed one.
 */
struct RIDGEDROP_API FRidgeFrameTube
{
	FName Name;
	ERidgeFrameBody Body = ERidgeFrameBody::FrontTriangle;
	TArray<FVector> Points;
	TArray<FVector2D> Sizes;
	/** How square the section is: 2 is an ellipse, higher is boxier (hydroformed aluminium runs about 2.4). */
	float Squareness = 2.f;

	/** Points along the smoothed centre line, Steps between each pair of control points, and the section at each. */
	void Sample(int32 Steps, TArray<FVector>& OutPoints, TArray<FVector2D>& OutSizes) const;
};

namespace RidgeFrame
{
	/** The axes across a tube with this direction: Side (towards +Y where it can) and Up, both at right angles to it. */
	RIDGEDROP_API void SectionAxes(const FVector& Along, FVector& Side, FVector& Up);

	/** A point on a superellipse section with half sizes A (side) and B (up), at an angle round it (0 = side, 90 = up). */
	RIDGEDROP_API FVector2D SectionPoint(float A, float B, float Squareness, float Angle);
}

/**
 * The frame (frame step N1): our own 150 mm aluminium trail/enduro frame for 29" wheels, size M. Every name is
 * fictional; the geometry is measured against a real 2020 150 mm four-bar 29er (published size M figures, and the
 * pivot positions estimated from photographs, which stay outside the project).
 *
 * The frame is a four-bar ("Horst-style") linkage. The chainstays turn about the main pivot just behind and above the
 * bottom bracket; the seatstays carry the rear axle and hang between the chainstays' rear (Horst) pivot, just in front
 * of the axle, and the rocker; the rocker turns on the seat tube and pushes the shock, whose other end bolts to the
 * down tube. Positions are in the frame's own space (cm): origin at the bottom bracket, X forward, Y right, Z up, with
 * the suspension fully extended.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeFrame : public URidgePart
{
	GENERATED_BODY()

public:
	URidgeFrame();

	// --- Geometry (cm and degrees): the published size M figures. ---

	/** How far the top of the head tube is in front of the bottom bracket, and above it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "35", ClampMax = "60"))
	float Reach = 45.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "50", ClampMax = "75"))
	float Stack = 63.f;

	/** Head tube angle from the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "60", ClampMax = "70"))
	float HeadAngle = 64.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "8", ClampMax = "16"))
	float HeadTubeLength = 11.f;

	/** How far the rear axle is behind the bottom bracket (along the ground), with the suspension fully extended. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "40", ClampMax = "47"))
	float ChainstayLength = 43.5f;

	/** How far the bottom bracket is below the axles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "0", ClampMax = "5"))
	float BBDrop = 2.5f;

	/** Seat tube length, from where the seat tube's line crosses the bottom bracket's height to the top of the tube. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "33", ClampMax = "50"))
	float SeatTubeLength = 39.5f;

	/** Effective seat tube angle: from the bottom bracket to where the seat tube's line reaches the height of the stack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "70", ClampMax = "80"))
	float SeatAngle = 77.3f;

	/**
	 * The seat tube's own angle. Shallower than the effective angle: the tube's line passes in front of the bottom
	 * bracket, so the rear tyre clears it at full travel. (Estimated from the side photo: guess.)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Geometry", meta = (ClampMin = "65", ClampMax = "80"))
	float ActualSeatAngle = 72.f;

	// --- The front end and wheels it is designed round. ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Front", meta = (ClampMin = "10", ClampMax = "20"))
	float ForkTravel = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Front", meta = (ClampMin = "3", ClampMax = "6"))
	float ForkOffset = 4.2f;

	/** Fork length from the axle to the bottom of the head tube, fully extended. 58.36 puts both axles at the same height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Front", meta = (ClampMin = "50", ClampMax = "65"))
	float AxleToCrown = 58.36f;

	/** Outside diameter of the tyres (a 29 x 2.5 is about 74.4 cm), and their width. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Front", meta = (ClampMin = "65", ClampMax = "80"))
	float TyreDiameter = 74.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Front", meta = (ClampMin = "5", ClampMax = "8"))
	float TyreWidth = 6.35f;

	// --- Rear suspension (cm). The pivots are estimated from photographs (guesses) and tuned so 15 cm of wheel
	// travel uses the shock's whole 5.25 cm stroke. ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension", meta = (ClampMin = "10", ClampMax = "20"))
	float RearTravel = 15.f;

	/** The shock it takes: 185 x 52.5 mm, trunnion mounted at the rocker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension", meta = (ClampMin = "15", ClampMax = "25"))
	float ShockEyeToEye = 18.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension", meta = (ClampMin = "3", ClampMax = "8"))
	float ShockStroke = 5.25f;

	/** The chainstays' pivot on the front triangle, behind and above the bottom bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension")
	FVector MainPivot = FVector(-3.5f, 0.f, 6.2f);

	/** The pivot between the chainstays and the seatstays, just in front of and below the rear axle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension")
	FVector HorstPivot = FVector(-38.f, 0.f, 1.8f);

	/** The rocker's pivot on the seat tube. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension")
	FVector RockerPivot = FVector(3.2f, 0.f, 19.5f);

	/** Where the seatstays bolt to the back of the rocker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension")
	FVector RockerSeatstayEye = FVector(-7.3f, 0.f, 24.3f);

	/** Where the top of the shock (its trunnion) bolts to the front of the rocker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension")
	FVector RockerShockEye = FVector(10.05f, 0.f, 24.57f);

	/** Where the bottom of the shock bolts to the down tube. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Suspension")
	FVector ShockFrameEye = FVector(8.45f, 0.f, 6.14f);

	// --- Standards (cm). ---

	/** Rear hub width (12 x 148 mm), bottom bracket shell width (73 mm threaded) and seatpost diameter (34.9 mm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Standards")
	float RearSpacing = 14.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Standards")
	float BBShellWidth = 7.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frame|Standards")
	float SeatpostDiameter = 3.49f;

	// --- Points worked out from the settings (frame space, cm). ---

	FVector HeadTubeTop() const { return FVector(Reach, 0.f, Stack); }
	FVector HeadTubeBottom() const { return HeadTubeTop() + SteeringDown() * HeadTubeLength; }
	/** Unit vector down the steering axis (forward and down), and the one at right angles to it pointing forward and up. */
	FVector SteeringDown() const;
	FVector SteeringForward() const;
	FVector RearAxleAtRest() const;
	/** The front axle with the fork fully extended (or compressed by Compression of its travel). */
	FVector FrontAxle(float Compression = 0.f) const;
	float Wheelbase() const { return FrontAxle().X - RearAxleAtRest().X; }
	float BBHeight() const { return 0.5f * TyreDiameter - BBDrop; }
	/** Where the seat tube's line is at a height Z. */
	FVector SeatTubeAt(float Z) const;
	/** The top of the seat tube, where the seatpost clamps. */
	FVector SeatCollar() const;
	/** Along the ground from where the seat tube's line reaches the stack height to the top of the head tube. */
	float EffectiveTopTube() const { return Reach - SeatTubeAt(Stack).X; }
	float EffectiveSeatAngleNow() const;
	/** The seat tube's own direction, up the tube. */
	FVector SeatTubeUp() const;

	// --- The linkage. ---

	/** Where every moving pivot is for one turn of the chainstays. */
	struct FLinkage
	{
		bool bValid = false;
		/** How far each piece has turned from where it sits fully extended (radians, X towards Z in the side plane). */
		float ChainstayTurn = 0.f;
		float SeatstayTurn = 0.f;
		float RockerTurn = 0.f;
		FVector Horst = FVector::ZeroVector;
		FVector RockerSeatstay = FVector::ZeroVector;
		FVector RockerShock = FVector::ZeroVector;
		FVector RearAxle = FVector::ZeroVector;
		float ShockLength = 0.f;
		/** Rear wheel travel (straight up from fully extended). */
		float Travel = 0.f;
	};

	/** The linkage with the chainstays turned up by Lift (radians: positive lifts the rear axle). */
	FLinkage Solve(float Lift) const;

	/** The linkage with the rear wheel lifted Travel (cm) straight up. */
	FLinkage SolveForTravel(float Travel) const;

	/** Shock stroke used (cm) at this much rear wheel travel (cm). */
	float StrokeAt(float Travel) const { return ShockEyeToEye - SolveForTravel(Travel).ShockLength; }

	/** Wheel travel per shock travel around this much wheel travel. */
	float LeverageAt(float Travel) const;

	/** The rotation for a turn in the side plane (radians, X towards Z), as Unreal stores it. */
	static FQuat SidePlaneTurn(float Angle);

	/** Turns a side-plane point about Pivot by Angle (radians, X towards Z). */
	static FVector TurnAbout(const FVector& Point, const FVector& Pivot, float Angle);

	// --- Shape. ---

	/**
	 * Every tube of the frame (front triangle, chainstays, seatstays and their brace), at rest. Points and sizes are
	 * in frame space; a moving piece's tubes are shown as it sits fully extended.
	 */
	TArray<FRidgeFrameTube> GetTubes() const;

	/** The holes the hoses and cables go through, at rest. */
	TArray<FRidgeRoutingPort> GetRoutingPorts() const;

	/** One port by name (false if there is none). */
	bool FindPort(FName PortName, FRidgeRoutingPort& OutPort) const;

	/** Half the distance between the left and right chainstays and seatstays at the Horst pivot and dropouts. */
	float RearHalfWidth() const { return 0.5f * RearSpacing + 0.8f; }

	/** Lateral (Y) centre of each rocker plate, and how thick a plate is. */
	float RockerPlateY() const { return 3.4f; }
	float RockerPlateThickness() const { return 1.2f; }
	/** Lateral centre of the seatstays where they bolt to the rocker, and of the chainstays at the main pivot. */
	float SeatstayTopY() const { return 5.f; }
	float ChainstayFrontY() const { return 3.6f; }
};
