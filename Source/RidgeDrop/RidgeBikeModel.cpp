#include "RidgeBikeModel.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace RidgeBikeModel
{
	/** Blender metres (+X forward, +Y left, +Z up, BB 0.351 m up) to our cm with the BB at the origin. */
	FVector FromBlender(double X, double Y, double Z)
	{
		return FVector(X * 100.0, -Y * 100.0, (Z - 0.351) * 100.0);
	}

	// The pivots from talus_pivots.json.
	const FVector Steering = FromBlender(0.5252, 0.0, 0.8740);
	const FVector FrontAxle = FromBlender(0.8190, 0.0, 0.3720);
	const FVector RearAxle = FromBlender(-0.4340, 0.0, 0.3530);
	const FVector MainPivot = FromBlender(-0.0600, 0.0, 0.4800);
	const FVector RockerFrame = FromBlender(-0.0410, 0.0, 0.6040);
	const FVector RockerStay = FromBlender(-0.17956, 0.0, 0.6840);
	const FVector ShockLower = FromBlender(0.1200, 0.0, 0.540875);
	const FVector ShockUpper = FromBlender(-0.028805, 0.0, 0.718214);
	const FVector CageSwing = FromBlender(-0.4510, -0.0680, 0.3120);
	const FVector PedalL = FromBlender(-0.1700, 0.0840, 0.3420);
	const FVector PedalR = FromBlender(0.1700, -0.0840, 0.3420);

	/** The head tube leans back 26 degrees from upright (a 64 degree head angle). */
	constexpr double SteerAxisLean = 26.0;
	/** Up along the steering axis. */
	const FVector SteerAxisUp = FVector(-FMath::Sin(FMath::DegreesToRadians(SteerAxisLean)), 0.0, FMath::Cos(FMath::DegreesToRadians(SteerAxisLean)));
	/** How far the fork lowers may slide either way from the drawn pose, in cm. */
	constexpr double ForkSlideLimit = 18.0;

	FQuat Between(const FVector& From, const FVector& To)
	{
		return FQuat::FindBetweenNormals(From.GetSafeNormal(), To.GetSafeNormal());
	}
}

URidgeBikeModel::URidgeBikeModel()
{
	using namespace RidgeBikeModel;
	PrimaryComponentTick.bCanEverTick = false;

	struct FMeshes
	{
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Frame{TEXT("/Game/Bikes/Talus/SM_Talus_Frame.SM_Talus_Frame")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Steer{TEXT("/Game/Bikes/Talus/SM_Talus_Steer.SM_Talus_Steer")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ForkLowers{TEXT("/Game/Bikes/Talus/SM_Talus_ForkLowers.SM_Talus_ForkLowers")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> WheelFront{TEXT("/Game/Bikes/Talus/SM_Talus_WheelFront.SM_Talus_WheelFront")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> WheelRear{TEXT("/Game/Bikes/Talus/SM_Talus_WheelRear.SM_Talus_WheelRear")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Chainstay{TEXT("/Game/Bikes/Talus/SM_Talus_Chainstay.SM_Talus_Chainstay")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cage{TEXT("/Game/Bikes/Talus/SM_Talus_DerailleurCage.SM_Talus_DerailleurCage")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Seatstay{TEXT("/Game/Bikes/Talus/SM_Talus_Seatstay.SM_Talus_Seatstay")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Rocker{TEXT("/Game/Bikes/Talus/SM_Talus_Rocker.SM_Talus_Rocker")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ShockBody{TEXT("/Game/Bikes/Talus/SM_Talus_ShockBody.SM_Talus_ShockBody")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ShockShaft{TEXT("/Game/Bikes/Talus/SM_Talus_ShockShaft.SM_Talus_ShockShaft")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> ShockSpring{TEXT("/Game/Bikes/Talus/SM_Talus_ShockSpring.SM_Talus_ShockSpring")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Crank{TEXT("/Game/Bikes/Talus/SM_Talus_Crank.SM_Talus_Crank")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PedalL{TEXT("/Game/Bikes/Talus/SM_Talus_PedalL.SM_Talus_PedalL")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> PedalR{TEXT("/Game/Bikes/Talus/SM_Talus_PedalR.SM_Talus_PedalR")};
		ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Chain{TEXT("/Game/Bikes/Talus/SM_Talus_Chain.SM_Talus_Chain")};
	};
	static FMeshes M;

	UStaticMesh* All[] = {M.Frame.Get(), M.Steer.Get(), M.ForkLowers.Get(), M.WheelFront.Get(), M.WheelRear.Get(),
		M.Chainstay.Get(), M.Cage.Get(), M.Seatstay.Get(), M.Rocker.Get(), M.ShockBody.Get(), M.ShockShaft.Get(),
		M.ShockSpring.Get(), M.Crank.Get(), M.PedalL.Get(), M.PedalR.Get(), M.Chain.Get()};
	bHasModel = true;
	for (UStaticMesh* Mesh : All)
	{
		bHasModel &= Mesh != nullptr;
	}

	// The frame and everything bolted to it.
	FrameMesh = MakePart(TEXT("TalusFrame"), M.Frame.Get(), this, FVector::ZeroVector);
	MakePart(TEXT("TalusChain"), M.Chain.Get(), this, FVector::ZeroVector);

	// Bars, fork and front wheel on the steering axis.
	Steer = MakeJoint(TEXT("TalusSteerJoint"), this, Steering);
	MakePart(TEXT("TalusSteer"), M.Steer.Get(), Steer, FVector::ZeroVector);
	ForkLowers = MakeJoint(TEXT("TalusForkLowersJoint"), Steer, FrontAxle - Steering);
	MakePart(TEXT("TalusForkLowers"), M.ForkLowers.Get(), ForkLowers, FVector::ZeroVector);
	FrontWheel = MakePart(TEXT("TalusWheelFront"), M.WheelFront.Get(), ForkLowers, FVector::ZeroVector);

	// The back end: chainstay on the main pivot carries the rear wheel, derailleur and seatstay.
	Chainstay = MakeJoint(TEXT("TalusChainstayJoint"), this, MainPivot);
	MakePart(TEXT("TalusChainstay"), M.Chainstay.Get(), Chainstay, FVector::ZeroVector);
	RearWheel = MakePart(TEXT("TalusWheelRear"), M.WheelRear.Get(), Chainstay, RearAxle - MainPivot);
	MakePart(TEXT("TalusDerailleurCage"), M.Cage.Get(), Chainstay, CageSwing - MainPivot);
	Seatstay = MakeJoint(TEXT("TalusSeatstayJoint"), Chainstay, RearAxle - MainPivot);
	MakePart(TEXT("TalusSeatstay"), M.Seatstay.Get(), Seatstay, FVector::ZeroVector);

	Rocker = MakeJoint(TEXT("TalusRockerJoint"), this, RockerFrame);
	MakePart(TEXT("TalusRocker"), M.Rocker.Get(), Rocker, FVector::ZeroVector);

	ShockBody = MakeJoint(TEXT("TalusShockBodyJoint"), this, ShockLower);
	MakePart(TEXT("TalusShockBody"), M.ShockBody.Get(), ShockBody, FVector::ZeroVector);
	MakePart(TEXT("TalusShockSpring"), M.ShockSpring.Get(), ShockBody, FVector::ZeroVector);
	ShockShaft = MakeJoint(TEXT("TalusShockShaftJoint"), this, ShockUpper);
	MakePart(TEXT("TalusShockShaft"), M.ShockShaft.Get(), ShockShaft, FVector::ZeroVector);

	Crank = MakeJoint(TEXT("TalusCrankJoint"), this, FVector::ZeroVector);
	MakePart(TEXT("TalusCrank"), M.Crank.Get(), Crank, FVector::ZeroVector);
	PedalL = MakePart(TEXT("TalusPedalL"), M.PedalL.Get(), Crank, RidgeBikeModel::PedalL);
	PedalR = MakePart(TEXT("TalusPedalR"), M.PedalR.Get(), Crank, RidgeBikeModel::PedalR);

	RockerStayNow = RockerStay;
	ShockUpperNow = ShockUpper;
}

UStaticMeshComponent* URidgeBikeModel::MakePart(const TCHAR* Name, UStaticMesh* Mesh, USceneComponent* Parent, const FVector& Location)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Mesh);
	Part->SetRelativeLocation(Location);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	return Part;
}

USceneComponent* URidgeBikeModel::MakeJoint(const TCHAR* Name, USceneComponent* Parent, const FVector& Location)
{
	USceneComponent* Joint = CreateDefaultSubobject<USceneComponent>(Name);
	Joint->SetupAttachment(Parent);
	Joint->SetRelativeLocation(Location);
	return Joint;
}

float URidgeBikeModel::RestRearAxleZ() { return RidgeBikeModel::RearAxle.Z; }
float URidgeBikeModel::RestFrontAxleZ() { return RidgeBikeModel::FrontAxle.Z; }
float URidgeBikeModel::FrontAxleX() { return RidgeBikeModel::FrontAxle.X; }
float URidgeBikeModel::RearAxleX() { return RidgeBikeModel::RearAxle.X; }

void URidgeBikeModel::Pose(float FrontHubZ, float RearHubZ, float SteerDegrees, float FrontSpin, float RearSpin, float CrankAngle)
{
	using namespace RidgeBikeModel;

	// Front: slide the lowers along the steering axis until the axle is at the hub height, then turn the bars.
	const double Slide = FMath::Clamp((FrontHubZ - FrontAxle.Z) / -SteerAxisUp.Z, -ForkSlideLimit, ForkSlideLimit);
	ForkLowers->SetRelativeLocation(FrontAxle - Steering - SteerAxisUp * Slide);
	Steer->SetRelativeRotation(FQuat(SteerAxisUp, FMath::DegreesToRadians(SteerDegrees)));
	FrontWheel->SetRelativeRotation(FQuat(FVector::RightVector, FrontSpin));

	// Rear: swing the chainstay about the main pivot until the axle is at the hub height.
	const FVector Arm0 = RearAxle - MainPivot;
	const double ArmLength = FVector(Arm0.X, 0.0, Arm0.Z).Size();
	const double Sine = FMath::Clamp((RearHubZ - MainPivot.Z) / ArmLength, -0.95, 0.95);
	const double Angle = UE_DOUBLE_PI - FMath::Asin(Sine);
	const FVector Axle = MainPivot + FVector(FMath::Cos(Angle), 0.0, FMath::Sin(Angle)) * ArmLength;
	const FQuat StayRotation = Between(Arm0, Axle - MainPivot);
	Chainstay->SetRelativeRotation(StayRotation);
	RearWheel->SetRelativeRotation(FQuat(FVector::RightVector, RearSpin));

	// The rocker turns about its frame pivot so the seatstay (axle to rocker) keeps its length.
	const double RockerArm = FVector::Dist(RockerStay, RockerFrame);
	const double StayLength = FVector::Dist(RockerStay, RearAxle);
	const FVector ToAxle = Axle - RockerFrame;
	const double D = FVector(ToAxle.X, 0.0, ToAxle.Z).Size();
	if (D > KINDA_SMALL_NUMBER && D < RockerArm + StayLength && D > FMath::Abs(RockerArm - StayLength))
	{
		const double Along = (RockerArm * RockerArm - StayLength * StayLength + D * D) / (2.0 * D);
		const double Height = FMath::Sqrt(FMath::Max(0.0, RockerArm * RockerArm - Along * Along));
		const FVector Dir = FVector(ToAxle.X, 0.0, ToAxle.Z) / D;
		const FVector Perp(-Dir.Z, 0.0, Dir.X);
		const FVector Mid = RockerFrame + Dir * Along;
		const FVector A = Mid + Perp * Height;
		const FVector B = Mid - Perp * Height;
		RockerStayNow = FVector::DistSquared(A, RockerStayNow) < FVector::DistSquared(B, RockerStayNow) ? A : B;
	}
	const FQuat RockerRotation = Between(RockerStay - RockerFrame, RockerStayNow - RockerFrame);
	Rocker->SetRelativeRotation(RockerRotation);

	// The seatstay hangs from the axle and points at the rocker. It rides on the chainstay, so undo that turn.
	const FQuat SeatstayRotation = Between(RockerStay - RearAxle, RockerStayNow - Axle);
	Seatstay->SetRelativeRotation(StayRotation.Inverse() * SeatstayRotation);

	// The shock runs from its frame mount to the rocker.
	ShockUpperNow = RockerFrame + RockerRotation.RotateVector(ShockUpper - RockerFrame);
	const FQuat ShockRotation = Between(ShockUpper - ShockLower, ShockUpperNow - ShockLower);
	ShockBody->SetRelativeRotation(ShockRotation);
	ShockShaft->SetRelativeLocationAndRotation(ShockUpperNow, ShockRotation);

	// Cranks turn; the pedals turn back so they stay level.
	const FQuat CrankRotation(FVector::RightVector, CrankAngle);
	Crank->SetRelativeRotation(CrankRotation);
	PedalL->SetRelativeRotation(CrankRotation.Inverse());
	PedalR->SetRelativeRotation(CrankRotation.Inverse());
}

FVector URidgeBikeModel::GetFrontAxle() const
{
	return GetComponentTransform().InverseTransformPosition(FrontWheel->GetComponentLocation());
}

FVector URidgeBikeModel::GetRearAxle() const
{
	return GetComponentTransform().InverseTransformPosition(RearWheel->GetComponentLocation());
}

float URidgeBikeModel::GetShockLength() const
{
	return FVector::Dist(RidgeBikeModel::ShockLower, ShockUpperNow);
}
