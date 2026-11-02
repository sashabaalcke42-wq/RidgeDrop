#include "RidgeBikeAssembly.h"

#include "Components/ChildActorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RidgeWheel.h"
#include "UObject/ConstructorHelpers.h"

namespace RidgeBikeAssembly
{
	// The engine cylinder is 100 cm across and 100 cm tall along Z, centred on its pivot.
	constexpr float CylinderSize = 100.f;

	// Fork lowers: how far they reach up from the axle, and the gap between the two legs.
	constexpr float LowersLength = 35.f;
	constexpr float ForkLegSpacing = 14.f;

	const FLinearColor FrameColour(0.55f, 0.16f, 0.03f);
	const FLinearColor StanchionColour(0.75f, 0.75f, 0.72f);
	const FLinearColor DarkColour(0.03f, 0.03f, 0.03f);

	UStaticMeshComponent* MakeTube(AActor* Owner, UStaticMesh* Mesh, const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Tube = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Tube->SetupAttachment(Parent);
		Tube->SetStaticMesh(Mesh);
		Tube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tube->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Tube->SetGenerateOverlapEvents(false);
		Tube->SetCanEverAffectNavigation(false);
		return Tube;
	}

	/** Stretches a cylinder from A to B (both in its parent's space) with the given diameter. */
	void PlaceTube(UStaticMeshComponent* Tube, const FVector& A, const FVector& B, float Diameter)
	{
		const FVector Span = B - A;
		Tube->SetRelativeTransform(FTransform(
			FRotationMatrix::MakeFromZ(Span).Rotator(),
			(A + B) * 0.5f,
			FVector(Diameter, Diameter, Span.Size()) / CylinderSize));
	}

	FVector Side(float Y)
	{
		return FVector(0.f, Y, 0.f);
	}
}

using namespace RidgeBikeAssembly;

ARidgeBikeAssembly::ARidgeBikeAssembly()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cylinder = CylinderMesh.Object;

	BottomBracket = CreateDefaultSubobject<USceneComponent>(TEXT("BottomBracket"));
	RootComponent = BottomBracket;

	HeadTube = MakeTube(this, Cylinder, TEXT("HeadTube"), BottomBracket);
	TopTube = MakeTube(this, Cylinder, TEXT("TopTube"), BottomBracket);
	DownTube = MakeTube(this, Cylinder, TEXT("DownTube"), BottomBracket);
	SeatTube = MakeTube(this, Cylinder, TEXT("SeatTube"), BottomBracket);
	BBShell = MakeTube(this, Cylinder, TEXT("BBShell"), BottomBracket);

	ShockMountFrame = CreateDefaultSubobject<USceneComponent>(TEXT("ShockMountFrame"));
	ShockMountFrame->SetupAttachment(BottomBracket);

	MainPivot = CreateDefaultSubobject<USceneComponent>(TEXT("MainPivot"));
	MainPivot->SetupAttachment(BottomBracket);

	PivotAxle = MakeTube(this, Cylinder, TEXT("PivotAxle"), MainPivot);
	ChainstayL = MakeTube(this, Cylinder, TEXT("ChainstayL"), MainPivot);
	ChainstayR = MakeTube(this, Cylinder, TEXT("ChainstayR"), MainPivot);
	SeatstayL = MakeTube(this, Cylinder, TEXT("SeatstayL"), MainPivot);
	SeatstayR = MakeTube(this, Cylinder, TEXT("SeatstayR"), MainPivot);
	YokeL = MakeTube(this, Cylinder, TEXT("YokeL"), MainPivot);
	YokeR = MakeTube(this, Cylinder, TEXT("YokeR"), MainPivot);
	StayBridge = MakeTube(this, Cylinder, TEXT("StayBridge"), MainPivot);

	ShockMountSwingarm = CreateDefaultSubobject<USceneComponent>(TEXT("ShockMountSwingarm"));
	ShockMountSwingarm->SetupAttachment(MainPivot);

	RearWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("RearWheel"));
	RearWheel->SetupAttachment(MainPivot);
	RearWheel->SetChildActorClass(ARidgeWheel::StaticClass());

	HeadAxis = CreateDefaultSubobject<USceneComponent>(TEXT("HeadAxis"));
	HeadAxis->SetupAttachment(BottomBracket);

	SteeringPivot = CreateDefaultSubobject<USceneComponent>(TEXT("SteeringPivot"));
	SteeringPivot->SetupAttachment(HeadAxis);

	UpperCrown = MakeTube(this, Cylinder, TEXT("UpperCrown"), SteeringPivot);
	LowerCrown = MakeTube(this, Cylinder, TEXT("LowerCrown"), SteeringPivot);
	StanchionL = MakeTube(this, Cylinder, TEXT("StanchionL"), SteeringPivot);
	StanchionR = MakeTube(this, Cylinder, TEXT("StanchionR"), SteeringPivot);
	Stem = MakeTube(this, Cylinder, TEXT("Stem"), SteeringPivot);
	BarCentre = MakeTube(this, Cylinder, TEXT("BarCentre"), SteeringPivot);
	BarRiseL = MakeTube(this, Cylinder, TEXT("BarRiseL"), SteeringPivot);
	BarRiseR = MakeTube(this, Cylinder, TEXT("BarRiseR"), SteeringPivot);
	BarL = MakeTube(this, Cylinder, TEXT("BarL"), SteeringPivot);
	BarR = MakeTube(this, Cylinder, TEXT("BarR"), SteeringPivot);
	GripL = MakeTube(this, Cylinder, TEXT("GripL"), SteeringPivot);
	GripR = MakeTube(this, Cylinder, TEXT("GripR"), SteeringPivot);

	ForkSlider = CreateDefaultSubobject<USceneComponent>(TEXT("ForkSlider"));
	ForkSlider->SetupAttachment(SteeringPivot);

	LowerL = MakeTube(this, Cylinder, TEXT("LowerL"), ForkSlider);
	LowerR = MakeTube(this, Cylinder, TEXT("LowerR"), ForkSlider);

	FrontWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("FrontWheel"));
	FrontWheel->SetupAttachment(ForkSlider);
	FrontWheel->SetChildActorClass(ARidgeWheel::StaticClass());
}

void ARidgeBikeAssembly::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	BuildFrame();
	BuildSwingarm();
	BuildFront();
	PrepareWheels();
	ApplyColours();
	UpdatePose();
}

void ARidgeBikeAssembly::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bTestMotion)
	{
		// Bars sway 20 degrees each way every 8 seconds; the fork bobs through all its travel every 4 seconds.
		TestMotionTime += DeltaSeconds;
		ApplyPose(20.f * FMath::Sin(TestMotionTime * 2.f * PI / 8.f), 0.5f - 0.5f * FMath::Cos(TestMotionTime * 2.f * PI / 4.f));
	}
}

void ARidgeBikeAssembly::UpdatePose()
{
	ApplyPose(SteerAngle, ForkCompression);
}

void ARidgeBikeAssembly::ApplyPose(float Steer, float Compression)
{
	// Turning is a spin about the steering axis, which is HeadAxis's Z.
	SteeringPivot->SetRelativeRotation(FRotator(0.f, FMath::Clamp(Steer, -60.f, 60.f), 0.f));
	// Compressing slides the lowers (and the front wheel with them) up the fork, which is parallel to the steering axis.
	ForkSlider->SetRelativeLocation(FVector(ForkOffset, 0.f, ForkTravel * FMath::Clamp(Compression, 0.f, 1.f)));
}

FVector ARidgeBikeAssembly::SteeringUp() const
{
	const float Angle = FMath::DegreesToRadians(HeadAngle);
	return FVector(-FMath::Cos(Angle), 0.f, FMath::Sin(Angle));
}

FVector ARidgeBikeAssembly::SteeringForward() const
{
	const float Angle = FMath::DegreesToRadians(HeadAngle);
	return FVector(FMath::Sin(Angle), 0.f, FMath::Cos(Angle));
}

FVector ARidgeBikeAssembly::RearAxle() const
{
	return FVector(-FMath::Sqrt(FMath::Max(FMath::Square(ChainstayLength) - FMath::Square(BBDrop), 0.f)), 0.f, BBDrop);
}

void ARidgeBikeAssembly::BuildFrame()
{
	const FVector Up = SteeringUp();
	const FVector HeadTop = HeadTubeTop();
	const FVector HeadBottom = HeadTop - Up * HeadTubeLength;
	const float SeatAngle = FMath::DegreesToRadians(SeatTubeAngle);
	const FVector SeatTop(-FMath::Cos(SeatAngle) * SeatTubeLength, 0.f, FMath::Sin(SeatAngle) * SeatTubeLength);

	PlaceTube(HeadTube, HeadTop, HeadBottom, 5.f);
	PlaceTube(TopTube, HeadTop - Up * 2.f, SeatTop, 4.f);
	PlaceTube(DownTube, HeadBottom + Up * 2.f, FVector::ZeroVector, 5.f);
	PlaceTube(SeatTube, FVector::ZeroVector, SeatTop, 3.5f);
	PlaceTube(BBShell, Side(-4.15f), Side(4.15f), 4.5f);

	ShockMountFrame->SetRelativeLocation(ShockFrameMountLocation);
}

void ARidgeBikeAssembly::BuildSwingarm()
{
	MainPivot->SetRelativeLocation(MainPivotLocation);

	// Everything below is in MainPivot's space, so it will all swing together about the pivot.
	const FVector Axle = RearAxle() - MainPivotLocation;
	const FVector ShockMount = ShockSwingarmMountLocation - MainPivotLocation;
	const float AxleHalf = 7.5f;
	const float PivotHalf = 5.f;
	const float MountHalf = 4.f;

	PlaceTube(PivotAxle, Side(-6.f), Side(6.f), 2.f);
	PlaceTube(ChainstayL, Side(-PivotHalf), Axle + Side(-AxleHalf), 2.6f);
	PlaceTube(ChainstayR, Side(PivotHalf), Axle + Side(AxleHalf), 2.6f);
	PlaceTube(SeatstayL, Axle + Side(-AxleHalf), ShockMount + Side(-MountHalf), 2.2f);
	PlaceTube(SeatstayR, Axle + Side(AxleHalf), ShockMount + Side(MountHalf), 2.2f);
	PlaceTube(YokeL, ShockMount + Side(-MountHalf), Side(-PivotHalf), 2.6f);
	PlaceTube(YokeR, ShockMount + Side(MountHalf), Side(PivotHalf), 2.6f);
	PlaceTube(StayBridge, ShockMount + Side(-MountHalf), ShockMount + Side(MountHalf), 2.6f);

	ShockMountSwingarm->SetRelativeLocation(ShockMount);
	RearWheel->SetRelativeLocationAndRotation(Axle, FRotator::ZeroRotator);
}

void ARidgeBikeAssembly::BuildFront()
{
	// HeadAxis sits at the top of the head tube with its Z up the steering axis and its X pointing forward.
	const FTransform AxisTransform(FRotationMatrix::MakeFromZX(SteeringUp(), SteeringForward()).Rotator(), HeadTubeTop());
	HeadAxis->SetRelativeTransform(AxisTransform);

	// From here on, positions are in steering space: Z up the steering axis, Y to the right.
	const FVector Forward = AxisTransform.InverseTransformVectorNoScale(FVector::ForwardVector);
	const FVector Up = AxisTransform.InverseTransformVectorNoScale(FVector::UpVector);
	const float LegHalf = ForkLegSpacing * 0.5f;
	const float AxleHeight = -(HeadTubeLength + ForkAxleToCrown);

	// Crowns clamp the steerer (on the axis) and the stanchions (ForkOffset in front of it).
	const FVector UpperCrownAt(ForkOffset * 0.5f, 0.f, 2.f);
	const FVector LowerCrownAt(ForkOffset * 0.5f, 0.f, -HeadTubeLength - 1.5f);
	PlaceTube(UpperCrown, UpperCrownAt + Side(-LegHalf - 2.f), UpperCrownAt + Side(LegHalf + 2.f), 3.5f);
	PlaceTube(LowerCrown, LowerCrownAt + Side(-LegHalf - 2.f), LowerCrownAt + Side(LegHalf + 2.f), 4.f);

	// Stanchions run from the top crown down into the lowers, overlapping them even at full extension.
	const float StanchionBottom = AxleHeight + LowersLength - 5.f;
	PlaceTube(StanchionL, FVector(ForkOffset, -LegHalf, 3.f), FVector(ForkOffset, -LegHalf, StanchionBottom), 3.8f);
	PlaceTube(StanchionR, FVector(ForkOffset, LegHalf, 3.f), FVector(ForkOffset, LegHalf, StanchionBottom), 3.8f);

	// Lowers and the front wheel ride on ForkSlider, which sits on the fork axis (see ApplyPose).
	PlaceTube(LowerL, FVector(0.f, -LegHalf, AxleHeight - 1.f), FVector(0.f, -LegHalf, AxleHeight + LowersLength), 4.6f);
	PlaceTube(LowerR, FVector(0.f, LegHalf, AxleHeight - 1.f), FVector(0.f, LegHalf, AxleHeight + LowersLength), 4.6f);
	// Undo the head tube's lean so the wheel stands upright in the bike's own plane.
	FrontWheel->SetRelativeLocationAndRotation(FVector(0.f, 0.f, AxleHeight), AxisTransform.GetRotation().Inverse());

	// Stem straight forward off the top crown, bars across it with a small rise either side of the clamp.
	const FVector StemBase(0.f, 0.f, 3.f);
	const FVector Clamp = StemBase + Forward * StemLength + Up * 1.5f;
	const float BarHalf = BarWidth * 0.5f;
	const FVector Rise = Up * BarRise;
	PlaceTube(Stem, StemBase, Clamp, 3.5f);
	PlaceTube(BarCentre, Clamp + Side(-10.f), Clamp + Side(10.f), 3.5f);
	PlaceTube(BarRiseL, Clamp + Side(-10.f), Clamp + Rise + Side(-20.f), 2.4f);
	PlaceTube(BarRiseR, Clamp + Side(10.f), Clamp + Rise + Side(20.f), 2.4f);
	PlaceTube(BarL, Clamp + Rise + Side(-20.f), Clamp + Rise + Side(-BarHalf), 2.2f);
	PlaceTube(BarR, Clamp + Rise + Side(20.f), Clamp + Rise + Side(BarHalf), 2.2f);
	PlaceTube(GripL, Clamp + Rise + Side(-BarHalf + 13.f), Clamp + Rise + Side(-BarHalf), 3.2f);
	PlaceTube(GripR, Clamp + Rise + Side(BarHalf - 13.f), Clamp + Rise + Side(BarHalf), 3.2f);
}

void ARidgeBikeAssembly::PrepareWheels()
{
	auto Setup = [](UChildActorComponent* Slot, ERidgeWheelPosition Position)
	{
		ARidgeWheel* Wheel = Cast<ARidgeWheel>(Slot->GetChildActor());
		if (Wheel && Wheel->Position != Position)
		{
			Wheel->Position = Position;
			Wheel->OnConstruction(Wheel->GetActorTransform());
		}
	};
	Setup(FrontWheel, ERidgeWheelPosition::Front);
	Setup(RearWheel, ERidgeWheelPosition::Rear);
}

void ARidgeBikeAssembly::ApplyColours()
{
	// Same approach as the wheel: coloured copies of the engine's basic shape material.
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMaterial)
	{
		return;
	}

	auto MakeColour = [this, BaseMaterial](TObjectPtr<UMaterialInstanceDynamic>& Material, const FLinearColor& Colour)
	{
		if (!Material)
		{
			Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		}
		Material->SetVectorParameterValue(TEXT("Color"), Colour);
	};
	MakeColour(FrameMaterial, FrameColour);
	MakeColour(StanchionMaterial, StanchionColour);
	MakeColour(DarkMaterial, DarkColour);

	for (UStaticMeshComponent* Part : { HeadTube.Get(), TopTube.Get(), DownTube.Get(), SeatTube.Get(), ChainstayL.Get(), ChainstayR.Get(),
		SeatstayL.Get(), SeatstayR.Get(), YokeL.Get(), YokeR.Get(), StayBridge.Get() })
	{
		Part->SetMaterial(0, FrameMaterial);
	}
	for (UStaticMeshComponent* Part : { StanchionL.Get(), StanchionR.Get(), PivotAxle.Get() })
	{
		Part->SetMaterial(0, StanchionMaterial);
	}
	for (UStaticMeshComponent* Part : { BBShell.Get(), UpperCrown.Get(), LowerCrown.Get(), LowerL.Get(), LowerR.Get(), Stem.Get(),
		BarCentre.Get(), BarRiseL.Get(), BarRiseR.Get(), BarL.Get(), BarR.Get(), GripL.Get(), GripR.Get() })
	{
		Part->SetMaterial(0, DarkMaterial);
	}
}

ARidgeWheel* ARidgeBikeAssembly::GetFrontWheel() const
{
	return Cast<ARidgeWheel>(FrontWheel->GetChildActor());
}

ARidgeWheel* ARidgeBikeAssembly::GetRearWheel() const
{
	return Cast<ARidgeWheel>(RearWheel->GetChildActor());
}

FVector ARidgeBikeAssembly::GetFrontAxleLocation() const
{
	return FrontWheel->GetComponentLocation();
}

FVector ARidgeBikeAssembly::GetRearAxleLocation() const
{
	return RearWheel->GetComponentLocation();
}
