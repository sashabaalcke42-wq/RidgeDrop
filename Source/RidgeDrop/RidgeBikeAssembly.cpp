#include "RidgeBikeAssembly.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/ChildActorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace RidgeBikeAssembly
{
	// The engine cylinder is 100 cm across and 100 cm tall along Z, centred on its pivot.
	constexpr float CylinderSize = 100.f;

	// Fork lowers: how far they reach up from the axle, and the gap between the two legs.
	constexpr float LowersLength = 35.f;
	constexpr float ForkLegSpacing = 14.f;

	// Half-widths of the rear end (cm): rear axle (157 mm hub), the two link joints, and the link plates.
	constexpr float RearAxleHalf = 7.5f;
	constexpr float LowerJointHalf = 5.f;
	constexpr float UpperJointHalf = 5.5f;
	constexpr float LowerLinkHalf = 4.f;

	const FLinearColor FrameColour(0.55f, 0.16f, 0.03f);
	const FLinearColor StanchionColour(0.75f, 0.75f, 0.72f);
	const FLinearColor DarkColour(0.03f, 0.03f, 0.03f);
	const FLinearColor DebugColour(1.f, 0.85f, 0.f);

	// The reference model is in metres with +Y forward; imported, it is in cm with the bike facing -Y and its bottom
	// bracket at (0, 18.47, -19.47). A quarter turn and a shift put it in frame space (bottom bracket at the origin).
	const FTransform ModelToFrame(FRotator(0.f, 90.f, 0.f), FVector(18.47f, 0.f, 19.47f));

	/** Which moving part of the bike a reference model part rides on, and how it is coloured. */
	enum class EReferenceGroup : uint8 { Hidden, Frame, Swingarm, LowerLink, UpperLink, Steering, ForkSlider, ShockBody, ShockLower };
	enum class EReferenceColour : uint8 { Frame, Dark, Stanchion, Spring };

	/**
	 * Sorts the reference model's parts by their part and material names (the model's parts are mostly unnamed).
	 * Wheels, rotors, cables, the chain and the maker's badge are hidden: the bike keeps its own ARidgeWheels.
	 */
	EReferenceGroup GroupFor(const FString& Name, const FString& Material, const FVector& FrameCentre, EReferenceColour& OutColour)
	{
		OutColour = EReferenceColour::Dark;
		if (Material.StartsWith(TEXT("M_Wheel")) || Material.StartsWith(TEXT("M_ShimanoBrake")) || Material.StartsWith(TEXT("M_SantaCruzBadge"))
			|| Material.StartsWith(TEXT("Cable")) || (Material.StartsWith(TEXT("M_Chain")) && !Material.StartsWith(TEXT("M_Chainguide"))))
		{
			return EReferenceGroup::Hidden;
		}
		if (Name == TEXT("Cube") || Name == TEXT("cableHoles"))
		{
			OutColour = EReferenceColour::Frame;
			return EReferenceGroup::Frame;
		}
		if (Name == TEXT("Cube_001"))
		{
			OutColour = EReferenceColour::Frame;
			return EReferenceGroup::Swingarm;
		}
		if (Name == TEXT("Cube_002"))
		{
			return EReferenceGroup::UpperLink;
		}
		if (Name == TEXT("Cube_003"))
		{
			return EReferenceGroup::LowerLink;
		}
		if (Material == TEXT("MetalOrange"))
		{
			OutColour = EReferenceColour::Spring;
			return EReferenceGroup::ShockBody;
		}
		if (Material.StartsWith(TEXT("M_FoxDHX2")))
		{
			return Name == TEXT("Cylinder_003") ? EReferenceGroup::ShockLower : EReferenceGroup::ShockBody;
		}
		if (Material.StartsWith(TEXT("M_Fox40")))
		{
			if (Name == TEXT("1Circle_004") || Name == TEXT("Circle_007") || Name == TEXT("Circle_008"))
			{
				return EReferenceGroup::ForkSlider;
			}
			if (Name == TEXT("1Circle_003"))
			{
				OutColour = EReferenceColour::Stanchion;
			}
			return EReferenceGroup::Steering;
		}
		if (Material.StartsWith(TEXT("M_BrakeCaliper")))
		{
			return FrameCentre.X > 40.f ? EReferenceGroup::ForkSlider : EReferenceGroup::Swingarm;
		}
		if (Material.StartsWith(TEXT("M_RearBrakeAdapter")) || Material.StartsWith(TEXT("M_RearDerailleur")) || Material.StartsWith(TEXT("M_Cassette")))
		{
			return EReferenceGroup::Swingarm;
		}
		if (Material.StartsWith(TEXT("M_HandleBars")) || Material.StartsWith(TEXT("M_Stem")) || Material.StartsWith(TEXT("M_BrakeLever")) || Material.StartsWith(TEXT("M_Shifter")))
		{
			return EReferenceGroup::Steering;
		}
		// Seat, cranks, pedals, chain guide and anything unrecognised stay on the front triangle.
		return EReferenceGroup::Frame;
	}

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

	USceneComponent* MakePoint(AActor* Owner, const TCHAR* Name, USceneComponent* Parent)
	{
		USceneComponent* Point = Owner->CreateDefaultSubobject<USceneComponent>(Name);
		Point->SetupAttachment(Parent);
		return Point;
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

	/** Turns a point in the bike's side plane (X-Z) about the Y axis, X towards Z, as a positive pitch does. */
	FVector Turn(const FVector& V, float Radians)
	{
		const float C = FMath::Cos(Radians);
		const float S = FMath::Sin(Radians);
		return FVector(V.X * C - V.Z * S, V.Y, V.X * S + V.Z * C);
	}

	float SideAngle(const FVector& V)
	{
		return FMath::Atan2(V.Z, V.X);
	}

	float Cross2D(const FVector& A, const FVector& B)
	{
		return A.X * B.Z - A.Z * B.X;
	}

	float WheelRadius(ERidgeWheelSize Size)
	{
		// Matches ARidgeWheel's presets: tyre ring radius plus tyre tube radius.
		return Size == ERidgeWheelSize::Size275 ? 32.55f + 3.2f : 34.3f + 3.2f;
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
	LowerLinkMount = MakeTube(this, Cylinder, TEXT("LowerLinkMount"), BottomBracket);
	ShockStrut = MakeTube(this, Cylinder, TEXT("ShockStrut"), BottomBracket);
	ShockDebugLine = MakeTube(this, Cylinder, TEXT("ShockDebugLine"), BottomBracket);
	ShockMountFrame = MakePoint(this, TEXT("ShockMountFrame"), BottomBracket);

	LowerLink = MakePoint(this, TEXT("LowerLink"), BottomBracket);
	LowerLinkPivotAxle = MakeTube(this, Cylinder, TEXT("LowerLinkPivotAxle"), LowerLink);
	LowerLinkRearL = MakeTube(this, Cylinder, TEXT("LowerLinkRearL"), LowerLink);
	LowerLinkRearR = MakeTube(this, Cylinder, TEXT("LowerLinkRearR"), LowerLink);
	LowerLinkArmL = MakeTube(this, Cylinder, TEXT("LowerLinkArmL"), LowerLink);
	LowerLinkArmR = MakeTube(this, Cylinder, TEXT("LowerLinkArmR"), LowerLink);
	LowerLinkShockBolt = MakeTube(this, Cylinder, TEXT("LowerLinkShockBolt"), LowerLink);
	LowerLinkRearEnd = MakePoint(this, TEXT("LowerLinkRearEnd"), LowerLink);
	ShockMountLink = MakePoint(this, TEXT("ShockMountLink"), LowerLink);

	UpperLink = MakePoint(this, TEXT("UpperLink"), BottomBracket);
	UpperLinkPivotAxle = MakeTube(this, Cylinder, TEXT("UpperLinkPivotAxle"), UpperLink);
	UpperLinkL = MakeTube(this, Cylinder, TEXT("UpperLinkL"), UpperLink);
	UpperLinkR = MakeTube(this, Cylinder, TEXT("UpperLinkR"), UpperLink);
	UpperLinkRearEnd = MakePoint(this, TEXT("UpperLinkRearEnd"), UpperLink);

	Swingarm = MakePoint(this, TEXT("Swingarm"), BottomBracket);
	ChainstayL = MakeTube(this, Cylinder, TEXT("ChainstayL"), Swingarm);
	ChainstayR = MakeTube(this, Cylinder, TEXT("ChainstayR"), Swingarm);
	SeatstayL = MakeTube(this, Cylinder, TEXT("SeatstayL"), Swingarm);
	SeatstayR = MakeTube(this, Cylinder, TEXT("SeatstayR"), Swingarm);
	BraceL = MakeTube(this, Cylinder, TEXT("BraceL"), Swingarm);
	BraceR = MakeTube(this, Cylinder, TEXT("BraceR"), Swingarm);
	UpperBridge = MakeTube(this, Cylinder, TEXT("UpperBridge"), Swingarm);
	LowerBridge = MakeTube(this, Cylinder, TEXT("LowerBridge"), Swingarm);
	SwingarmLowerPivot = MakePoint(this, TEXT("SwingarmLowerPivot"), Swingarm);
	SwingarmUpperPivot = MakePoint(this, TEXT("SwingarmUpperPivot"), Swingarm);

	RearWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("RearWheel"));
	RearWheel->SetupAttachment(Swingarm);
	RearWheel->SetChildActorClass(ARidgeWheel::StaticClass());

	HeadAxis = MakePoint(this, TEXT("HeadAxis"), BottomBracket);
	SteeringPivot = MakePoint(this, TEXT("SteeringPivot"), HeadAxis);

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

	ForkSlider = MakePoint(this, TEXT("ForkSlider"), SteeringPivot);
	LowerL = MakeTube(this, Cylinder, TEXT("LowerL"), ForkSlider);
	LowerR = MakeTube(this, Cylinder, TEXT("LowerR"), ForkSlider);

	FrontWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("FrontWheel"));
	FrontWheel->SetupAttachment(ForkSlider);
	FrontWheel->SetChildActorClass(ARidgeWheel::StaticClass());

	// The shock: its body hangs from the frame mount and points at the lower link mount; its lower eye slides along it.
	ShockAxis = MakePoint(this, TEXT("ShockAxis"), BottomBracket);
	ShockLowerEye = MakePoint(this, TEXT("ShockLowerEye"), ShockAxis);
}

void ARidgeBikeAssembly::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	PrepareWheels();
	BuildFrame();
	BuildLinkage();
	BuildFront();
	ApplyColours();
	BuildReferenceParts();
	UpdatePose();
}

void ARidgeBikeAssembly::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bTestMotion)
	{
		// Bars sway 20 degrees each way every 8 s; the fork works through its travel every 4 s and the rear every 6 s.
		TestMotionTime += DeltaSeconds;
		ApplyPose(
			20.f * FMath::Sin(TestMotionTime * 2.f * PI / 8.f),
			0.5f - 0.5f * FMath::Cos(TestMotionTime * 2.f * PI / 4.f),
			0.5f - 0.5f * FMath::Cos(TestMotionTime * 2.f * PI / 6.f));
	}
}

void ARidgeBikeAssembly::UpdatePose()
{
	ApplyPose(SteerAngle, ForkCompression, RearCompression);
}

void ARidgeBikeAssembly::ApplyPose(float Steer, float Compression, float Rear)
{
	// Turning is a spin about the steering axis, which is HeadAxis's Z.
	SteeringPivot->SetRelativeRotation(FRotator(0.f, FMath::Clamp(Steer, -60.f, 60.f), 0.f));
	// Compressing slides the lowers (and the front wheel with them) up the fork, which is parallel to the steering axis.
	ForkSlider->SetRelativeLocation(FVector(ForkOffset, 0.f, ForkTravel * FMath::Clamp(Compression, 0.f, 1.f)));

	// The rear: find the lower link angle that lifts the axle by the asked-for travel, then put every piece where the
	// linkage says. The rear triangle is placed by its lower joint and turned by its own angle.
	const FLinkageState State = SolveForTravel(RearTravel * FMath::Clamp(Rear, 0.f, 1.f));
	if (State.bValid)
	{
		LowerLink->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(State.LowerLinkAngle), 0.f, 0.f));
		UpperLink->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(State.UpperLinkAngle), 0.f, 0.f));
		Swingarm->SetRelativeLocationAndRotation(State.LowerRear, FRotator(FMath::RadiansToDegrees(State.SwingarmAngle), 0.f, 0.f));
	}
	PlaceTube(ShockDebugLine, ShockFrameMountLocation, GetRootComponent()->GetComponentTransform().InverseTransformPosition(ShockMountLink->GetComponentLocation()), 0.6f);
	AimShock();
}

FTransform ARidgeBikeAssembly::ShockAxisTransform() const
{
	// X runs from the frame mount towards the lower link mount, in the bike's side plane.
	const FVector LinkEye = GetRootComponent()->GetComponentTransform().InverseTransformPosition(ShockMountLink->GetComponentLocation());
	const FVector Along = LinkEye - ShockFrameMountLocation;
	return FTransform(FRotator(FMath::RadiansToDegrees(FMath::Atan2(Along.Z, Along.X)), 0.f, 0.f), ShockFrameMountLocation);
}

void ARidgeBikeAssembly::AimShock()
{
	ShockAxis->SetRelativeTransform(ShockAxisTransform());
	ShockLowerEye->SetRelativeLocation(FVector(GetShockLength(), 0.f, 0.f));
}

void ARidgeBikeAssembly::ShowGreybox(bool bShow)
{
	TArray<UStaticMeshComponent*> Parts;
	GetComponents<UStaticMeshComponent>(Parts);
	for (UStaticMeshComponent* Part : Parts)
	{
		if (!ReferenceParts.Contains(Part))
		{
			Part->SetVisibility(bShow);
		}
	}
}

void ARidgeBikeAssembly::BuildReferenceParts()
{
	for (UStaticMeshComponent* Part : ReferenceParts)
	{
		if (IsValid(Part))
		{
			Part->DestroyComponent();
		}
	}
	ReferenceParts.Reset();

	TArray<FAssetData> Assets;
	if (bUseReferenceMeshes)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		Registry.ScanPathsSynchronous({ ReferenceMeshFolder });
		Registry.GetAssetsByPath(FName(*ReferenceMeshFolder), Assets, true);
	}

	// Every part is placed by the same model-to-frame transform, then re-expressed relative to the moving part it
	// rides on, measured with everything at rest (no steer, no compression).
	const FTransform AxisRest = HeadAxis->GetRelativeTransform();
	const FTransform ShockRest(FRotator(FMath::RadiansToDegrees(FMath::Atan2(
		LowerLinkShockMount.Z - ShockFrameMountLocation.Z, LowerLinkShockMount.X - ShockFrameMountLocation.X)), 0.f, 0.f), ShockFrameMountLocation);
	auto Rest = [&](EReferenceGroup Group) -> TPair<USceneComponent*, FTransform>
	{
		switch (Group)
		{
		case EReferenceGroup::Swingarm:   return { Swingarm, FTransform(LowerLinkRearPivot) };
		case EReferenceGroup::LowerLink:  return { LowerLink, FTransform(LowerLinkFramePivot) };
		case EReferenceGroup::UpperLink:  return { UpperLink, FTransform(UpperLinkFramePivot) };
		case EReferenceGroup::Steering:   return { SteeringPivot, AxisRest };
		case EReferenceGroup::ForkSlider: return { ForkSlider, FTransform(FVector(ForkOffset, 0.f, 0.f)) * AxisRest };
		case EReferenceGroup::ShockBody:  return { ShockAxis, ShockRest };
		case EReferenceGroup::ShockLower: return { ShockLowerEye, FTransform(FVector(FVector::Dist(LowerLinkShockMount, ShockFrameMountLocation), 0.f, 0.f)) * ShockRest };
		default:                          return { BottomBracket, FTransform::Identity };
		}
	};

	for (const FAssetData& Asset : Assets)
	{
		UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset());
		if (!Mesh)
		{
			continue;
		}
		const UMaterialInterface* Material = Mesh->GetMaterial(0);
		const FVector Centre = ModelToFrame.TransformPosition(Mesh->GetBoundingBox().GetCenter());
		EReferenceColour Colour;
		const EReferenceGroup Group = GroupFor(Mesh->GetName(), Material ? Material->GetName() : FString(), Centre, Colour);
		if (Group == EReferenceGroup::Hidden)
		{
			continue;
		}

		const TPair<USceneComponent*, FTransform> Parent = Rest(Group);
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->SetStaticMesh(Mesh);
		Part->SetupAttachment(Parent.Key);
		Part->SetRelativeTransform(ModelToFrame * Parent.Value.Inverse());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);

		// Plain colours on every part: no maker's logos or decals from the model's textures.
		UMaterialInstanceDynamic* Paint = Colour == EReferenceColour::Frame ? FrameMaterial.Get()
			: Colour == EReferenceColour::Stanchion ? StanchionMaterial.Get()
			: Colour == EReferenceColour::Spring ? DebugMaterial.Get() : DarkMaterial.Get();
		for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
		{
			Part->SetMaterial(Slot, Paint);
		}
		Part->RegisterComponent();
		ReferenceParts.Add(Part);
	}

	ShowGreybox(ReferenceParts.Num() == 0);
}

ARidgeBikeAssembly::FLinkageState ARidgeBikeAssembly::SolveLinkage(float LowerLinkAngle) const
{
	// A four-bar linkage: the frame, the lower link, the rear triangle and the upper link. Turning the lower link
	// moves its rear joint; the rear triangle's upper joint must then sit where a circle about the upper link's frame
	// pivot (the upper link's length) meets a circle about the new lower joint (the rear triangle's own length).
	FLinkageState State;
	const FVector LowerRear0 = LowerLinkRearPivot - LowerLinkFramePivot;
	const FVector LowerRear = LowerLinkFramePivot + Turn(FVector(LowerRear0.X, 0.f, LowerRear0.Z), LowerLinkAngle);

	const FVector UpperFrame(UpperLinkFramePivot.X, 0.f, UpperLinkFramePivot.Z);
	const FVector UpperRear0(UpperLinkRearPivot.X, 0.f, UpperLinkRearPivot.Z);
	const FVector LowerRearStart(LowerLinkRearPivot.X, 0.f, LowerLinkRearPivot.Z);
	const float UpperLength = FVector::Dist(UpperFrame, UpperRear0);
	const float TriangleLength = FVector::Dist(LowerRearStart, UpperRear0);

	const FVector Between = LowerRear - UpperFrame;
	const float D = Between.Size();
	if (D < KINDA_SMALL_NUMBER || D > UpperLength + TriangleLength || D < FMath::Abs(UpperLength - TriangleLength))
	{
		return State;
	}
	const float Along = (UpperLength * UpperLength - TriangleLength * TriangleLength + D * D) / (2.f * D);
	const float Across = FMath::Sqrt(FMath::Max(UpperLength * UpperLength - Along * Along, 0.f));
	const FVector Dir = Between / D;
	const FVector Normal(-Dir.Z, 0.f, Dir.X);
	const FVector Mid = UpperFrame + Dir * Along;

	// Of the two places the circles meet, keep the one where the linkage is assembled the same way round as at rest.
	const float RestSide = FMath::Sign(Cross2D(UpperRear0 - LowerRearStart, UpperFrame - LowerRearStart));
	FVector UpperRear = Mid + Normal * Across;
	if (FMath::Sign(Cross2D(UpperRear - LowerRear, UpperFrame - LowerRear)) != RestSide)
	{
		UpperRear = Mid - Normal * Across;
	}

	State.bValid = true;
	State.LowerLinkAngle = LowerLinkAngle;
	State.UpperLinkAngle = FMath::UnwindRadians(SideAngle(UpperRear - UpperFrame) - SideAngle(UpperRear0 - UpperFrame));
	State.SwingarmAngle = FMath::UnwindRadians(SideAngle(UpperRear - LowerRear) - SideAngle(UpperRear0 - LowerRearStart));
	State.LowerRear = LowerRear;
	State.RearAxle = LowerRear + Turn(RearAxle() - LowerRearStart, State.SwingarmAngle);
	return State;
}

ARidgeBikeAssembly::FLinkageState ARidgeBikeAssembly::SolveForTravel(float Travel) const
{
	// The axle rises steadily as the lower link turns, so halve the search range until the rise is right.
	const float StartHeight = RearAxle().Z;
	float Low = 0.f;
	float High = LowerLinkFullAngle;
	FLinkageState Best = SolveLinkage(0.f);
	if (Travel <= 0.f || High <= 0.f)
	{
		return Best;
	}
	for (int32 Step = 0; Step < 40; ++Step)
	{
		const float Mid = 0.5f * (Low + High);
		const FLinkageState State = SolveLinkage(Mid * LowerLinkDirection);
		if (!State.bValid)
		{
			High = Mid;
			continue;
		}
		Best = State;
		if (State.RearAxle.Z - StartHeight < Travel)
		{
			Low = Mid;
		}
		else
		{
			High = Mid;
		}
	}
	return Best;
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
	// With a smaller rear wheel the rear axle sits lower than the front one by the difference in wheel radius.
	const float Height = BBDrop - (WheelRadius(ERidgeWheelSize::Size29) - WheelRadius(RearWheelSize));
	return FVector(-FMath::Sqrt(FMath::Max(FMath::Square(ChainstayLength) - FMath::Square(Height), 0.f)), 0.f, Height);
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
	PlaceTube(DownTube, HeadBottom + Up * 2.f, FVector::ZeroVector, 5.5f);
	PlaceTube(SeatTube, FVector::ZeroVector, SeatTop, 3.5f);
	PlaceTube(BBShell, Side(-4.15f), Side(4.15f), 4.5f);

	// A stub from the bottom bracket up to the lower link's frame pivot.
	PlaceTube(LowerLinkMount, FVector::ZeroVector, LowerLinkFramePivot, 3.f);

	// The top of the shock hangs from a strut under the top tube.
	ShockMountFrame->SetRelativeLocation(ShockFrameMountLocation);
	const float Along = (ShockFrameMountLocation.X - SeatTop.X) / (HeadTop.X - Up.X * 2.f - SeatTop.X);
	const FVector OnTopTube = FMath::Lerp(SeatTop, HeadTop - Up * 2.f, FMath::Clamp(Along, 0.f, 1.f));
	PlaceTube(ShockStrut, ShockFrameMountLocation, OnTopTube, 2.5f);
}

void ARidgeBikeAssembly::BuildLinkage()
{
	// Lower link: a small triangle of plates turning about its frame pivot, carrying the rear triangle's lower joint
	// and the bottom of the shock. Positions are relative to the frame pivot, at rest.
	LowerLink->SetRelativeLocation(LowerLinkFramePivot);
	const FVector LowerRear = LowerLinkRearPivot - LowerLinkFramePivot;
	const FVector ShockEye = LowerLinkShockMount - LowerLinkFramePivot;
	PlaceTube(LowerLinkPivotAxle, Side(-LowerJointHalf), Side(LowerJointHalf), 1.6f);
	PlaceTube(LowerLinkRearL, Side(-LowerLinkHalf), LowerRear + Side(-LowerLinkHalf), 2.f);
	PlaceTube(LowerLinkRearR, Side(LowerLinkHalf), LowerRear + Side(LowerLinkHalf), 2.f);
	PlaceTube(LowerLinkArmL, LowerRear + Side(-LowerLinkHalf), ShockEye + Side(-2.f), 2.f);
	PlaceTube(LowerLinkArmR, LowerRear + Side(LowerLinkHalf), ShockEye + Side(2.f), 2.f);
	PlaceTube(LowerLinkShockBolt, ShockEye + Side(-2.f), ShockEye + Side(2.f), 1.2f);
	LowerLinkRearEnd->SetRelativeLocation(LowerRear);
	ShockMountLink->SetRelativeLocation(ShockEye);

	// Upper link: two plates from the seat tube back to the seatstays.
	UpperLink->SetRelativeLocation(UpperLinkFramePivot);
	const FVector UpperRear = UpperLinkRearPivot - UpperLinkFramePivot;
	PlaceTube(UpperLinkPivotAxle, Side(-UpperJointHalf), Side(UpperJointHalf), 1.6f);
	PlaceTube(UpperLinkL, Side(-UpperJointHalf), UpperRear + Side(-UpperJointHalf), 2.2f);
	PlaceTube(UpperLinkR, Side(UpperJointHalf), UpperRear + Side(UpperJointHalf), 2.2f);
	UpperLinkRearEnd->SetRelativeLocation(UpperRear);

	// Rear triangle: one stiff piece, positioned by its lower joint. Positions are relative to that joint, at rest.
	const FVector Axle = RearAxle() - LowerLinkRearPivot;
	const FVector Upper = UpperLinkRearPivot - LowerLinkRearPivot;
	PlaceTube(ChainstayL, Side(-LowerJointHalf), Axle + Side(-RearAxleHalf), 2.6f);
	PlaceTube(ChainstayR, Side(LowerJointHalf), Axle + Side(RearAxleHalf), 2.6f);
	PlaceTube(SeatstayL, Axle + Side(-RearAxleHalf), Upper + Side(-UpperJointHalf), 2.2f);
	PlaceTube(SeatstayR, Axle + Side(RearAxleHalf), Upper + Side(UpperJointHalf), 2.2f);
	PlaceTube(BraceL, Side(-LowerJointHalf), Upper + Side(-UpperJointHalf), 2.4f);
	PlaceTube(BraceR, Side(LowerJointHalf), Upper + Side(UpperJointHalf), 2.4f);
	PlaceTube(UpperBridge, Upper + Side(-UpperJointHalf), Upper + Side(UpperJointHalf), 1.6f);
	PlaceTube(LowerBridge, Side(-LowerJointHalf), Side(LowerJointHalf), 1.6f);
	SwingarmLowerPivot->SetRelativeLocation(FVector::ZeroVector);
	SwingarmUpperPivot->SetRelativeLocation(Upper);
	RearWheel->SetRelativeLocationAndRotation(Axle, FRotator::ZeroRotator);

	// Find which way the lower link turns to lift the wheel, and how far it turns for full travel.
	const float StartHeight = RearAxle().Z;
	const FLinkageState Plus = SolveLinkage(0.01f);
	const FLinkageState Minus = SolveLinkage(-0.01f);
	LowerLinkDirection = (Plus.bValid && (!Minus.bValid || Plus.RearAxle.Z > Minus.RearAxle.Z)) ? 1.f : -1.f;
	LowerLinkFullAngle = 0.f;
	for (float Angle = 0.005f; Angle < PI; Angle += 0.005f)
	{
		const FLinkageState State = SolveLinkage(Angle * LowerLinkDirection);
		if (!State.bValid)
		{
			break;
		}
		LowerLinkFullAngle = Angle;
		if (State.RearAxle.Z - StartHeight >= RearTravel)
		{
			break;
		}
	}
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
	auto Setup = [](UChildActorComponent* Slot, ERidgeWheelPosition Position, ERidgeWheelSize Size)
	{
		ARidgeWheel* Wheel = Cast<ARidgeWheel>(Slot->GetChildActor());
		if (Wheel && (Wheel->Position != Position || Wheel->WheelSize != Size))
		{
			Wheel->Position = Position;
			Wheel->WheelSize = Size;
			Wheel->OnConstruction(Wheel->GetActorTransform());
		}
	};
	Setup(FrontWheel, ERidgeWheelPosition::Front, ERidgeWheelSize::Size29);
	Setup(RearWheel, ERidgeWheelPosition::Rear, RearWheelSize);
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
	MakeColour(DebugMaterial, DebugColour);

	for (UStaticMeshComponent* Part : { HeadTube.Get(), TopTube.Get(), DownTube.Get(), SeatTube.Get(), LowerLinkMount.Get(), ShockStrut.Get(),
		ChainstayL.Get(), ChainstayR.Get(), SeatstayL.Get(), SeatstayR.Get(), BraceL.Get(), BraceR.Get(), UpperBridge.Get(), LowerBridge.Get() })
	{
		Part->SetMaterial(0, FrameMaterial);
	}
	for (UStaticMeshComponent* Part : { StanchionL.Get(), StanchionR.Get(), LowerLinkPivotAxle.Get(), UpperLinkPivotAxle.Get(), LowerLinkShockBolt.Get() })
	{
		Part->SetMaterial(0, StanchionMaterial);
	}
	for (UStaticMeshComponent* Part : { BBShell.Get(), LowerLinkRearL.Get(), LowerLinkRearR.Get(), LowerLinkArmL.Get(), LowerLinkArmR.Get(),
		UpperLinkL.Get(), UpperLinkR.Get(), UpperCrown.Get(), LowerCrown.Get(), LowerL.Get(), LowerR.Get(), Stem.Get(),
		BarCentre.Get(), BarRiseL.Get(), BarRiseR.Get(), BarL.Get(), BarR.Get(), GripL.Get(), GripR.Get() })
	{
		Part->SetMaterial(0, DarkMaterial);
	}
	ShockDebugLine->SetMaterial(0, DebugMaterial);
}

float ARidgeBikeAssembly::GetShockLength() const
{
	return FVector::Dist(ShockMountFrame->GetComponentLocation(), ShockMountLink->GetComponentLocation());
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
