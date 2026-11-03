#include "RidgeBikeAssembly.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/ChildActorComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshResources.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogRidgeBike, Log, All);

namespace RidgeBikeAssembly
{
	const FLinearColor FrameColour(0.55f, 0.16f, 0.03f);
	const FLinearColor StanchionColour(0.75f, 0.75f, 0.72f);
	const FLinearColor DarkColour(0.03f, 0.03f, 0.03f);
	const FLinearColor SpringColour(1.f, 0.85f, 0.f);
	const FLinearColor TyreColour(0.015f, 0.015f, 0.015f);
	const FLinearColor MetalColour(0.6f, 0.6f, 0.62f);
	const FLinearColor StanchionGoldColour(0.8f, 0.55f, 0.18f);

	// Our air shock (cm along the shock, from its top eye). A trunnion-free 250 x 75 style shock: eyelets, a damper head
	// with a piggyback reservoir, a silver air can, and a gold-coated stanchion that slides up into the can.
	constexpr float AirEyeDiameter = 2.6f;
	constexpr float AirEyeWidth = 2.2f;
	constexpr float AirHeadStart = 0.8f;
	constexpr float AirHeadEnd = 5.2f;
	constexpr float AirHeadDiameter = 4.4f;
	constexpr float AirCanStart = 4.6f;
	constexpr float AirCanDiameter = 5.0f;
	constexpr float AirSealLength = 0.6f;
	constexpr float AirSealDiameter = 5.4f;
	constexpr float AirStanchionDiameter = 3.4f;
	constexpr float AirCapLength = 3.4f;
	constexpr float AirCapDiameter = 4.0f;
	// Stanchion left showing between the seal and the lower cap at full travel, and how far it stays inside the can at rest.
	constexpr float AirBottomOutGap = 0.5f;
	constexpr float AirStanchionOverlap = 1.5f;
	constexpr float AirReservoirDiameter = 3.2f;
	constexpr float AirReservoirLength = 7.5f;
	constexpr float AirReservoirOffset = 4.4f;
	constexpr float AirBridgeDiameter = 2.0f;

	// The reference model is in metres with +Y forward; imported, it is in cm with the bike facing -Y and its bottom
	// bracket at (0, 18.47, -19.47). A quarter turn and a shift put it in frame space (bottom bracket at the origin).
	const FTransform ModelToFrame(FRotator(0.f, 90.f, 0.f), FVector(18.47f, 0.f, 19.47f));
	const FVector ModelBottomBracket(0.f, 18.47f, -19.47f);

	// The model's crank arms, from the bottom bracket to the pedal spindles.
	constexpr float ModelCrankLength = 18.4f;

	/** Which moving part of the bike a reference model part rides on, and how it is painted. */
	enum class EGroup : uint8 { Hidden, Frame, Swingarm, LowerLink, UpperLink, Steering, ForkSlider, ShockBody, ShockLower, Spring, FrontWheel, RearWheel };
	enum class EPaint : uint8 { Frame, Dark, Stanchion, Spring, Tyre, Metal };

	/**
	 * Sorts the reference model's parts by their part and material names (the model's parts are mostly unnamed).
	 * Cables and the chain are hidden: they would stretch wrongly as the steering and suspension move.
	 * The maker's badge is hidden too.
	 */
	EGroup GroupFor(const FString& Name, const FString& Material, const FVector& FrameCentre, EPaint& OutPaint)
	{
		OutPaint = EPaint::Dark;
		if (Material.StartsWith(TEXT("M_SantaCruzBadge")) || Material.StartsWith(TEXT("Cable"))
			|| (Material.StartsWith(TEXT("M_Chain")) && !Material.StartsWith(TEXT("M_Chainguide"))))
		{
			return EGroup::Hidden;
		}
		if (Material.StartsWith(TEXT("M_Wheel")) || Material.StartsWith(TEXT("M_ShimanoBrake")))
		{
			OutPaint = Material.StartsWith(TEXT("M_ShimanoBrake")) ? EPaint::Metal : EPaint::Tyre;
			return FrameCentre.X > 20.f ? EGroup::FrontWheel : EGroup::RearWheel;
		}
		if (Name == TEXT("Cube") || Name == TEXT("cableHoles"))
		{
			OutPaint = EPaint::Frame;
			return EGroup::Frame;
		}
		if (Name == TEXT("Cube_001"))
		{
			OutPaint = EPaint::Frame;
			return EGroup::Swingarm;
		}
		if (Name == TEXT("Cube_002"))
		{
			return EGroup::UpperLink;
		}
		if (Name == TEXT("Cube_003"))
		{
			return EGroup::LowerLink;
		}
		if (Material == TEXT("MetalOrange"))
		{
			OutPaint = EPaint::Spring;
			return EGroup::Spring;
		}
		if (Material.StartsWith(TEXT("M_FoxDHX2")))
		{
			return Name == TEXT("Cylinder_003") ? EGroup::ShockLower : EGroup::ShockBody;
		}
		if (Material.StartsWith(TEXT("M_Fox40")))
		{
			if (Name == TEXT("1Circle_004") || Name == TEXT("Circle_007") || Name == TEXT("Circle_008"))
			{
				return EGroup::ForkSlider;
			}
			if (Name == TEXT("1Circle_003"))
			{
				OutPaint = EPaint::Stanchion;
			}
			return EGroup::Steering;
		}
		if (Material.StartsWith(TEXT("M_BrakeCaliper")))
		{
			return FrameCentre.X > 40.f ? EGroup::ForkSlider : EGroup::Swingarm;
		}
		if (Material.StartsWith(TEXT("M_RearBrakeAdapter")) || Material.StartsWith(TEXT("M_RearDerailleur")) || Material.StartsWith(TEXT("M_Cassette")))
		{
			return EGroup::Swingarm;
		}
		if (Material.StartsWith(TEXT("M_HandleBars")) || Material.StartsWith(TEXT("M_Stem")) || Material.StartsWith(TEXT("M_BrakeLever")) || Material.StartsWith(TEXT("M_Shifter")))
		{
			return EGroup::Steering;
		}
		// Seat, cranks, pedals, chain guide and anything unrecognised stay on the front triangle.
		return EGroup::Frame;
	}

	bool IsCrankArm(const FString& Name, const FString& Material)
	{
		return Material.StartsWith(TEXT("M_Crankset2")) && (Name == TEXT("Plane_008") || Name == TEXT("Plane_009"));
	}

	bool IsPedalPart(const FString& Name, const FString& Material)
	{
		return Material.StartsWith(TEXT("M_Pedals")) || (Material.StartsWith(TEXT("M_Crankset2")) && (Name == TEXT("Circle_001") || Name == TEXT("Circle_026")));
	}

	USceneComponent* MakePoint(AActor* Owner, const TCHAR* Name, USceneComponent* Parent)
	{
		USceneComponent* Point = Owner->CreateDefaultSubobject<USceneComponent>(Name);
		Point->SetupAttachment(Parent);
		return Point;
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

	FVector Flat(const FVector& V)
	{
		return FVector(V.X, 0.f, V.Z);
	}

	void MakeVisualOnly(UPrimitiveComponent* Part)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
	}

	/**
	 * Stretches a cylinder part into a tube of the given diameter between two points on its parent's X axis, shifted
	 * sideways by Offset. Measured from the mesh's own bounds, so it works whatever size or pivot the cylinder has.
	 */
	void PlaceTube(UStaticMeshComponent* Part, float StartX, float EndX, float Diameter, const FVector& Offset = FVector::ZeroVector)
	{
		const UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			return;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const FVector Scale(Diameter / Size.X, Diameter / Size.Y, FMath::Max(EndX - StartX, 0.01f) / Size.Z);
		// A pitch of -90 lays the cylinder's Z (its length) along X.
		const FRotator AlongX(-90.f, 0.f, 0.f);
		const FVector Centre = FVector(0.5f * (StartX + EndX), 0.f, 0.f) + Offset;
		Part->SetRelativeTransform(FTransform(AlongX, Centre - AlongX.RotateVector(Scale * Bounds.GetCenter()), Scale));
	}

	/** An eyelet: a short cylinder across the bike (along Y) at a point on its parent's X axis. */
	void PlaceEyelet(UStaticMeshComponent* Part, float X)
	{
		const UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			return;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const FVector Scale(AirEyeDiameter / Size.X, AirEyeDiameter / Size.Y, AirEyeWidth / Size.Z);
		// A roll of 90 lays the cylinder's Z across the bike.
		const FRotator Across(0.f, 0.f, 90.f);
		Part->SetRelativeTransform(FTransform(Across, FVector(X, 0.f, 0.f) - Across.RotateVector(Scale * Bounds.GetCenter()), Scale));
	}
}

using namespace RidgeBikeAssembly;

ARidgeBikeAssembly::ARidgeBikeAssembly()
{
	PrimaryActorTick.bCanEverTick = true;

	BottomBracket = CreateDefaultSubobject<USceneComponent>(TEXT("BottomBracket"));
	RootComponent = BottomBracket;

	ShockMountFrame = MakePoint(this, TEXT("ShockMountFrame"), BottomBracket);

	LowerLink = MakePoint(this, TEXT("LowerLink"), BottomBracket);
	LowerLinkRearEnd = MakePoint(this, TEXT("LowerLinkRearEnd"), LowerLink);
	ShockMountLink = MakePoint(this, TEXT("ShockMountLink"), LowerLink);

	UpperLink = MakePoint(this, TEXT("UpperLink"), BottomBracket);
	UpperLinkRearEnd = MakePoint(this, TEXT("UpperLinkRearEnd"), UpperLink);

	Swingarm = MakePoint(this, TEXT("Swingarm"), BottomBracket);
	SwingarmLowerPivot = MakePoint(this, TEXT("SwingarmLowerPivot"), Swingarm);
	SwingarmUpperPivot = MakePoint(this, TEXT("SwingarmUpperPivot"), Swingarm);

	RearWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("RearWheel"));
	RearWheel->SetupAttachment(Swingarm);
	RearWheel->SetChildActorClass(ARidgeWheel::StaticClass());

	HeadAxis = MakePoint(this, TEXT("HeadAxis"), BottomBracket);
	SteeringPivot = MakePoint(this, TEXT("SteeringPivot"), HeadAxis);
	ForkSlider = MakePoint(this, TEXT("ForkSlider"), SteeringPivot);

	FrontWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("FrontWheel"));
	FrontWheel->SetupAttachment(ForkSlider);
	FrontWheel->SetChildActorClass(ARidgeWheel::StaticClass());

	// The shock: its body hangs from the frame mount and points at the lower link mount; its lower eye slides along
	// that line, and the spring between them squashes.
	ShockAxis = MakePoint(this, TEXT("ShockAxis"), BottomBracket);
	ShockLowerEye = MakePoint(this, TEXT("ShockLowerEye"), ShockAxis);
	SpringBase = MakePoint(this, TEXT("SpringBase"), ShockAxis);

	// Our air shock, made of the engine's cylinder: the can end rides on the shock body, the stanchion end on the lower
	// eye, so the stanchion slides into the can as the eyes close up. Sized and placed in BuildAirShock.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto MakeShockPart = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Cylinder.Object);
		MakeVisualOnly(Part);
		return Part;
	};
	AirTopEye = MakeShockPart(TEXT("AirTopEye"), ShockAxis);
	AirHead = MakeShockPart(TEXT("AirHead"), ShockAxis);
	AirCan = MakeShockPart(TEXT("AirCan"), ShockAxis);
	AirCanSeal = MakeShockPart(TEXT("AirCanSeal"), ShockAxis);
	AirReservoir = MakeShockPart(TEXT("AirReservoir"), ShockAxis);
	AirReservoirBridge = MakeShockPart(TEXT("AirReservoirBridge"), ShockAxis);
	AirStanchion = MakeShockPart(TEXT("AirStanchion"), ShockLowerEye);
	AirLowerCap = MakeShockPart(TEXT("AirLowerCap"), ShockLowerEye);
	AirLowerEye = MakeShockPart(TEXT("AirLowerEye"), ShockLowerEye);
}

void ARidgeBikeAssembly::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	PrepareWheels();
	PlacePivots();
	FindLinkageRange();
	MakePaints();
	BuildReferenceParts();
	BuildAirShock();
	ShowShockType();
	UpdatePose();
}

void ARidgeBikeAssembly::BeginPlay()
{
	Super::BeginPlay();

	// Play runs on a copy of the level, which does not carry the parts made in the editor (they are transient) nor the
	// linkage range worked out there, so build them again here.
	PrepareWheels();
	PlacePivots();
	FindLinkageRange();
	MakePaints();
	BuildReferenceParts();
	BuildAirShock();
	ShowShockType();
	UpdatePose();

	if (!HasReferenceModel() && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 60.f, FColor::Red,
			FString::Printf(TEXT("Bike model not found in %s. Close Unreal and run Scripts/import_v10_reference.py (see Reference/V10_model)."), *ReferenceMeshFolder));
	}

	// T swaps coil and air while playing.
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		EnableInput(Player);
		if (InputComponent)
		{
			InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ARidgeBikeAssembly::ToggleShockType);
		}
	}
}

void ARidgeBikeAssembly::SetShockType(ERidgeShockType NewType)
{
	ShockType = NewType;
	ShowShockType();
}

void ARidgeBikeAssembly::ToggleShockType()
{
	SetShockType(ShockType == ERidgeShockType::Coil ? ERidgeShockType::Air : ERidgeShockType::Coil);
}

void ARidgeBikeAssembly::ShowShockType()
{
	const bool bAir = ShockType == ERidgeShockType::Air;
	for (UStaticMeshComponent* Part : GetCoilShockParts())
	{
		Part->SetVisibility(!bAir);
	}
	if (IsValid(Spring))
	{
		Spring->SetVisibility(!bAir);
	}
	for (UStaticMeshComponent* Part : GetAirShockParts())
	{
		Part->SetVisibility(bAir);
	}
}

TArray<UStaticMeshComponent*> ARidgeBikeAssembly::GetAirShockParts() const
{
	TArray<UStaticMeshComponent*> Parts;
	for (UStaticMeshComponent* Part : { AirTopEye.Get(), AirHead.Get(), AirCan.Get(), AirCanSeal.Get(), AirReservoir.Get(),
		AirReservoirBridge.Get(), AirStanchion.Get(), AirLowerCap.Get(), AirLowerEye.Get() })
	{
		if (IsValid(Part))
		{
			Parts.Add(Part);
		}
	}
	return Parts;
}

TArray<UStaticMeshComponent*> ARidgeBikeAssembly::GetCoilShockParts() const
{
	// The model's shock body rides on the shock axis and its lower eye on the sliding eye; nothing else of the model does.
	TArray<UStaticMeshComponent*> Parts;
	for (UStaticMeshComponent* Part : ReferenceParts)
	{
		if (IsValid(Part) && (Part->GetAttachParent() == ShockAxis || Part->GetAttachParent() == ShockLowerEye))
		{
			Parts.Add(Part);
		}
	}
	return Parts;
}

void ARidgeBikeAssembly::BuildAirShock()
{
	// The can has to stop short of the lower cap at full travel, and the stanchion has to reach up inside it at rest.
	// The shortest the shock gets is with the lower link turned for full travel.
	const float RestLength = FVector::Dist(Scaled(LowerLinkShockMount), Scaled(ShockFrameMountLocation));
	const FVector LowerFrame = Scaled(LowerLinkFramePivot);
	const FVector FullMount = LowerFrame + Turn(Scaled(LowerLinkShockMount) - LowerFrame, LowerLinkFullAngle * LowerLinkDirection);
	const float ShortLength = FMath::Min(FVector::Dist(FullMount, Scaled(ShockFrameMountLocation)), RestLength);

	const float CanEnd = FMath::Max(ShortLength - AirCapLength - AirBottomOutGap, AirCanStart + 2.f);
	// Long enough to stay inside the can at rest, short enough to stay hidden in the head at full travel.
	const float StanchionLength = FMath::Min(RestLength - AirCapLength - CanEnd + AirStanchionOverlap, ShortLength - AirCapLength - AirHeadStart);

	// On the shock body, from the top eye down.
	PlaceEyelet(AirTopEye, 0.f);
	PlaceTube(AirHead, AirHeadStart, AirHeadEnd, AirHeadDiameter);
	PlaceTube(AirCan, AirCanStart, CanEnd, AirCanDiameter);
	PlaceTube(AirCanSeal, CanEnd - AirSealLength, CanEnd, AirSealDiameter);
	// The piggyback reservoir sits beside the can on the bike's left (the brake side), joined to the head by a bridge.
	const FVector ReservoirSide(0.f, -AirReservoirOffset, 0.f);
	PlaceTube(AirReservoir, AirHeadStart + 0.4f, AirHeadStart + 0.4f + AirReservoirLength, AirReservoirDiameter, ReservoirSide);
	if (AirReservoirBridge && AirReservoirBridge->GetStaticMesh())
	{
		// A short cross tube from the head's middle out to the reservoir.
		PlaceTube(AirReservoirBridge, 0.f, AirReservoirOffset, AirBridgeDiameter);
		FTransform Bridge = AirReservoirBridge->GetRelativeTransform();
		const FQuat Turn90(FVector::UpVector, FMath::DegreesToRadians(-90.f));
		Bridge = Bridge * FTransform(Turn90);
		Bridge.AddToTranslation(FVector(0.5f * (AirHeadStart + AirHeadEnd), 0.f, 0.f));
		AirReservoirBridge->SetRelativeTransform(Bridge);
	}

	// On the lower eye (X runs on past it, so the stanchion and cap sit at negative X, back towards the top eye).
	PlaceEyelet(AirLowerEye, 0.f);
	PlaceTube(AirLowerCap, -AirCapLength, 0.f, AirCapDiameter);
	PlaceTube(AirStanchion, -AirCapLength - StanchionLength, -AirCapLength, AirStanchionDiameter);

	auto Paint = [](UStaticMeshComponent* Part, UMaterialInterface* Material)
	{
		if (Part && Material)
		{
			Part->SetMaterial(0, Material);
		}
	};
	Paint(AirTopEye, MetalMaterial);
	Paint(AirHead, DarkMaterial);
	Paint(AirCan, MetalMaterial);
	Paint(AirCanSeal, DarkMaterial);
	Paint(AirReservoir, DarkMaterial);
	Paint(AirReservoirBridge, DarkMaterial);
	Paint(AirStanchion, StanchionGoldMaterial);
	Paint(AirLowerCap, DarkMaterial);
	Paint(AirLowerEye, MetalMaterial);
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
	ForkSlider->SetRelativeLocation(FVector(ForkOffset * FrameScale, 0.f, ForkTravel * FMath::Clamp(Compression, 0.f, 1.f)));

	// The rear: find the lower link angle that lifts the axle by the asked-for travel, then put every piece where the
	// linkage says. The rear triangle is placed by its lower joint and turned by its own angle.
	const FLinkageState State = SolveForTravel(RearTravel * FMath::Clamp(Rear, 0.f, 1.f));
	if (State.bValid)
	{
		LowerLink->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(State.LowerLinkAngle), 0.f, 0.f));
		UpperLink->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(State.UpperLinkAngle), 0.f, 0.f));
		Swingarm->SetRelativeLocationAndRotation(State.LowerRear, FRotator(FMath::RadiansToDegrees(State.SwingarmAngle), 0.f, 0.f));
	}
	AimShock();
}

void ARidgeBikeAssembly::AimShock()
{
	// The shock lies along the line between its two eyes: X runs from the frame mount towards the lower link mount.
	const FVector LinkEye = GetRootComponent()->GetComponentTransform().InverseTransformPosition(ShockMountLink->GetComponentLocation());
	const FVector Along = LinkEye - Scaled(ShockFrameMountLocation);
	ShockAxis->SetRelativeTransform(FTransform(FRotator(FMath::RadiansToDegrees(SideAngle(Along)), 0.f, 0.f), Scaled(ShockFrameMountLocation)));
	const float Length = Along.Size();
	ShockLowerEye->SetRelativeLocation(FVector(Length, 0.f, 0.f));

	// The spring's top sits on a seat on the shock body and its bottom on a seat by the lower eye, so it takes up
	// whatever room is left between them.
	SpringBase->SetRelativeLocation(FVector(SpringTopOffset, 0.f, 0.f));
	if (SpringRestLength > KINDA_SMALL_NUMBER)
	{
		const float SpringLength = FMath::Max(Length - SpringBottomGap - SpringTopOffset, 0.05f * SpringRestLength);
		SpringBase->SetRelativeScale3D(FVector(SpringLength / SpringRestLength, 1.f, 1.f));
	}
}

ARidgeBikeAssembly::FLinkageState ARidgeBikeAssembly::SolveLinkage(float LowerLinkAngle) const
{
	// A four-bar linkage: the frame, the lower link, the rear triangle and the upper link. Turning the lower link
	// moves its rear joint; the rear triangle's upper joint must then sit where a circle about the upper link's frame
	// pivot (the upper link's length) meets a circle about the new lower joint (the rear triangle's own length).
	FLinkageState State;
	const FVector LowerFrame = Scaled(LowerLinkFramePivot);
	const FVector LowerRearStart = Scaled(LowerLinkRearPivot);
	const FVector LowerRear = LowerFrame + Turn(LowerRearStart - LowerFrame, LowerLinkAngle);

	const FVector UpperFrame = Scaled(UpperLinkFramePivot);
	const FVector UpperRear0 = Scaled(UpperLinkRearPivot);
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
	State.RearAxle = LowerRear + Turn(Scaled(RearAxleLocation) - LowerRearStart, State.SwingarmAngle);
	return State;
}

ARidgeBikeAssembly::FLinkageState ARidgeBikeAssembly::SolveForTravel(float Travel) const
{
	// The axle rises steadily as the lower link turns, so halve the search range until the rise is right.
	const float StartHeight = Scaled(RearAxleLocation).Z;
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

void ARidgeBikeAssembly::FindLinkageRange()
{
	// Find which way the lower link turns to lift the wheel, and how far it turns for full travel.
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
		if (State.RearAxle.Z - Scaled(RearAxleLocation).Z >= RearTravel)
		{
			break;
		}
	}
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

FTransform ARidgeBikeAssembly::HeadAxisTransform() const
{
	// At the top of the head tube with Z up the steering axis and X pointing forward.
	return FTransform(FRotationMatrix::MakeFromZX(SteeringUp(), SteeringForward()).Rotator(), HeadTubeTop());
}

void ARidgeBikeAssembly::PlacePivots()
{
	const FTransform AxisTransform = HeadAxisTransform();
	HeadAxis->SetRelativeTransform(AxisTransform);
	// Undo the head tube's lean so the front wheel stands upright in the bike's own plane. The fork is sized with the frame.
	FrontWheel->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -(HeadTubeLength + ForkAxleToCrown) * FrameScale), AxisTransform.GetRotation().Inverse());

	LowerLink->SetRelativeLocation(Scaled(LowerLinkFramePivot));
	LowerLinkRearEnd->SetRelativeLocation(Scaled(LowerLinkRearPivot) - Scaled(LowerLinkFramePivot));
	ShockMountLink->SetRelativeLocation(Scaled(LowerLinkShockMount) - Scaled(LowerLinkFramePivot));
	UpperLink->SetRelativeLocation(Scaled(UpperLinkFramePivot));
	UpperLinkRearEnd->SetRelativeLocation(Scaled(UpperLinkRearPivot) - Scaled(UpperLinkFramePivot));

	// The rear triangle is positioned by its lower joint; everything on it is relative to that joint, at rest.
	SwingarmLowerPivot->SetRelativeLocation(FVector::ZeroVector);
	SwingarmUpperPivot->SetRelativeLocation(Scaled(UpperLinkRearPivot) - Scaled(LowerLinkRearPivot));
	RearWheel->SetRelativeLocationAndRotation(Scaled(RearAxleLocation) - Scaled(LowerLinkRearPivot), FRotator::ZeroRotator);

	ShockMountFrame->SetRelativeLocation(Scaled(ShockFrameMountLocation));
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

void ARidgeBikeAssembly::MakePaints()
{
	// Plain colours made from the engine's basic shape material: the model's own textures carry the maker's logos.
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
	MakeColour(SpringMaterial, SpringColour);
	MakeColour(TyreMaterial, TyreColour);
	MakeColour(MetalMaterial, MetalColour);
	MakeColour(StanchionGoldMaterial, StanchionGoldColour);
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
	if (IsValid(Spring))
	{
		Spring->DestroyComponent();
	}
	Spring = nullptr;
	SpringRestLength = 0.f;

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ ReferenceMeshFolder });
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(FName(*ReferenceMeshFolder), Assets, true);

	struct FPart
	{
		UStaticMesh* Mesh;
		FString Name;
		FString Material;
		EGroup Group;
		EPaint Paint;
		FBox Bounds;
	};
	TArray<FPart> Parts;
	// Each wheel's rim and rotor, in the model's space: the calipers are moved out to the enlarged rotors.
	FBox RimBounds[2] = { FBox(ForceInit), FBox(ForceInit) };
	FBox RotorBounds[2] = { FBox(ForceInit), FBox(ForceInit) };
	for (const FAssetData& Asset : Assets)
	{
		UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset());
		if (!Mesh)
		{
			continue;
		}
		const UMaterialInterface* Material = Mesh->GetMaterial(0);
		const FString MaterialName = Material ? Material->GetName() : FString();
		const FBox Bounds = Mesh->GetBoundingBox();
		EPaint Paint;
		const EGroup Group = GroupFor(Mesh->GetName(), MaterialName, ModelToFrame.TransformPosition(Bounds.GetCenter()), Paint);
		// The wheels' parts go on the wheels themselves (AttachWheelParts).
		if (Group == EGroup::FrontWheel || Group == EGroup::RearWheel)
		{
			FBox* Box = Paint == EPaint::Metal ? RotorBounds : RimBounds;
			Box[Group == EGroup::FrontWheel ? 0 : 1] += Bounds;
			continue;
		}
		if (Group == EGroup::Hidden)
		{
			continue;
		}
		Parts.Add({ Mesh, Mesh->GetName(), MaterialName, Group, Paint, Bounds });
	}
	if (Parts.Num() == 0)
	{
		UE_LOG(LogRidgeBike, Error, TEXT("Bike model not found in %s: run Scripts/import_v10_reference.py (needs Reference/V10_model)."), *ReferenceMeshFolder);
		return;
	}

	// Every part is placed by the same model-to-frame transform, then re-expressed relative to the moving part it
	// rides on, measured with everything at rest (no steer, no compression).
	// The frame and fork are scaled about the bottom bracket. The cockpit (bars, stem, levers) keeps the model's size and
	// is placed relative to the model's own head tube, so it follows the head tube wherever the frame's size puts it.
	const FTransform FrameModel = ModelToFrame * FTransform(FQuat::Identity, FVector::ZeroVector, FVector(FrameScale));
	const FTransform AxisRest = HeadAxisTransform();
	const FTransform CockpitRest(AxisRest.GetRotation(), FVector(Reach, 0.f, Stack));
	const float ShockRestLength = FVector::Dist(Scaled(LowerLinkShockMount), Scaled(ShockFrameMountLocation));
	const FTransform ShockRest(FRotator(FMath::RadiansToDegrees(SideAngle(Scaled(LowerLinkShockMount) - Scaled(ShockFrameMountLocation))), 0.f, 0.f), Scaled(ShockFrameMountLocation));
	const float CrankScale = CrankLength / (ModelCrankLength * FrameScale);

	for (const FPart& Info : Parts)
	{
		if (Info.Group == EGroup::Spring)
		{
			BuildSpring(Info.Mesh, ShockRest);
			continue;
		}

		USceneComponent* Parent = BottomBracket;
		FTransform Placement;
		{
			FTransform Rest = FTransform::Identity;
			switch (Info.Group)
			{
			case EGroup::Swingarm:   Parent = Swingarm;      Rest = FTransform(Scaled(LowerLinkRearPivot)); break;
			case EGroup::LowerLink:  Parent = LowerLink;     Rest = FTransform(Scaled(LowerLinkFramePivot)); break;
			case EGroup::UpperLink:  Parent = UpperLink;     Rest = FTransform(Scaled(UpperLinkFramePivot)); break;
			case EGroup::Steering:   Parent = SteeringPivot; Rest = Info.Material.StartsWith(TEXT("M_Fox40")) ? AxisRest : CockpitRest; break;
			case EGroup::ForkSlider: Parent = ForkSlider;    Rest = FTransform(FVector(ForkOffset * FrameScale, 0.f, 0.f)) * AxisRest; break;
			case EGroup::ShockBody:  Parent = ShockAxis;     Rest = ShockRest; break;
			case EGroup::ShockLower: Parent = ShockLowerEye; Rest = FTransform(FVector(ShockRestLength, 0.f, 0.f)) * ShockRest; break;
			default: break;
			}

			// Shorter cranks: squeeze the arms towards the bottom bracket (they lie along the model's Y) and bring
			// the pedals in to match.
			FTransform Adjust = FTransform::Identity;
			if (IsCrankArm(Info.Name, Info.Material))
			{
				Adjust = FTransform(FQuat::Identity, FVector(0.f, (1.f - CrankScale) * ModelBottomBracket.Y, 0.f), FVector(1.f, CrankScale, 1.f));
			}
			else if (IsPedalPart(Info.Name, Info.Material))
			{
				Adjust.SetTranslation(FVector(0.f, (CrankScale - 1.f) * (Info.Bounds.GetCenter().Y - ModelBottomBracket.Y), 0.f));
			}
			else if (Info.Material.StartsWith(TEXT("M_BrakeCaliper")) || Info.Material.StartsWith(TEXT("M_RearBrakeAdapter")))
			{
				// Bigger rotors: move each caliper straight out from its axle by the extra rotor radius.
				const int32 Index = Info.Group == EGroup::ForkSlider ? 0 : 1;
				if (RimBounds[Index].IsValid && RotorBounds[Index].IsValid)
				{
					FVector Out = Info.Bounds.GetCenter() - RimBounds[Index].GetCenter();
					Out.X = 0.f;
					const float Diameter = Index == 0 ? FrontRotorDiameter : RearRotorDiameter;
					Adjust.SetTranslation(Out.GetSafeNormal() * 0.5f * (Diameter - RotorBounds[Index].GetSize().Z));
				}
			}
			const bool bFullSize = Info.Group == EGroup::Steering && !Info.Material.StartsWith(TEXT("M_Fox40"));
			Placement = Adjust * (bFullSize ? ModelToFrame : FrameModel) * Rest.Inverse();
		}

		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->SetStaticMesh(Info.Mesh);
		Part->SetupAttachment(Parent);
		Part->SetRelativeTransform(Placement);
		MakeVisualOnly(Part);

		// Plain colours on every part: no maker's logos or decals from the model's textures.
		UMaterialInstanceDynamic* Paint = Info.Paint == EPaint::Frame ? FrameMaterial.Get()
			: Info.Paint == EPaint::Stanchion ? StanchionMaterial.Get()
			: Info.Paint == EPaint::Tyre ? TyreMaterial.Get()
			: Info.Paint == EPaint::Metal ? MetalMaterial.Get() : DarkMaterial.Get();
		for (int32 Slot = 0; Slot < Info.Mesh->GetStaticMaterials().Num(); ++Slot)
		{
			Part->SetMaterial(Slot, Paint);
		}
		Part->RegisterComponent();
		ReferenceParts.Add(Part);
	}

	AttachWheelParts(GetFrontWheel());
	AttachWheelParts(GetRearWheel());
}

void ARidgeBikeAssembly::AttachWheelParts(ARidgeWheel* Wheel)
{
	if (!Wheel || (Wheel != GetFrontWheel() && Wheel != GetRearWheel()))
	{
		return;
	}
	const bool bFront = Wheel == GetFrontWheel();
	TArray<TObjectPtr<UStaticMeshComponent>>& WheelParts = bFront ? FrontWheelParts : RearWheelParts;
	for (UStaticMeshComponent* Part : WheelParts)
	{
		if (IsValid(Part))
		{
			Part->DestroyComponent();
		}
	}
	WheelParts.Reset();
	if (!TyreMaterial)
	{
		MakePaints();
	}

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(FName(*ReferenceMeshFolder), Assets, true);

	// This wheel's parts, and its size from its rim and tyre (not the brake rotor).
	TArray<TPair<UStaticMesh*, bool>> Meshes;
	FBox Rim(ForceInit);
	FBox Rotor(ForceInit);
	for (const FAssetData& Asset : Assets)
	{
		UStaticMesh* Mesh = Cast<UStaticMesh>(Asset.GetAsset());
		if (!Mesh)
		{
			continue;
		}
		const UMaterialInterface* Material = Mesh->GetMaterial(0);
		const FString MaterialName = Material ? Material->GetName() : FString();
		EPaint Paint;
		const EGroup Group = GroupFor(Mesh->GetName(), MaterialName, ModelToFrame.TransformPosition(Mesh->GetBoundingBox().GetCenter()), Paint);
		if (Group != (bFront ? EGroup::FrontWheel : EGroup::RearWheel))
		{
			continue;
		}
		const bool bRotor = Paint == EPaint::Metal;
		(bRotor ? Rotor : Rim) += Mesh->GetBoundingBox();
		// The model's spokes are paired and straight; the wheel laces its own (3-cross) instead.
		if (MaterialName.StartsWith(TEXT("M_Wheel_1")) && Mesh->GetBoundingBox().GetSize().Z > 30.f)
		{
			continue;
		}
		Meshes.Add({ Mesh, bRotor });
	}
	if (!Rim.IsValid)
	{
		Wheel->SetOwnPartsVisible(true);
		return;
	}
	Wheel->SetOwnPartsVisible(false, true);

	// The model's wheels are about 25% too big. Shrink each one about its axle to our tyre size, keeping its width,
	// size its rotor to the rotor setting, and fix it all to the wheel's spinning part so it turns with it.
	const float Size = 2.f * (Wheel->TyreMajorRadius + Wheel->TyreMinorRadius) / Rim.GetSize().Z;
	const float RotorSize = Rotor.IsValid ? (bFront ? FrontRotorDiameter : RearRotorDiameter) / Rotor.GetSize().Z : 1.f;
	const FRotator QuarterTurn(0.f, 90.f, 0.f);
	for (const TPair<UStaticMesh*, bool>& Entry : Meshes)
	{
		const FVector Scale = Entry.Value ? FVector(1.f, RotorSize, RotorSize) : FVector(1.f, Size, Size);
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->SetStaticMesh(Entry.Key);
		Part->SetupAttachment(Wheel->GetSpin());
		Part->SetRelativeTransform(FTransform(QuarterTurn, -QuarterTurn.RotateVector(Scale * Rim.GetCenter()), Scale));
		MakeVisualOnly(Part);
		for (int32 Slot = 0; Slot < Entry.Key->GetStaticMaterials().Num(); ++Slot)
		{
			Part->SetMaterial(Slot, Entry.Value ? MetalMaterial.Get() : TyreMaterial.Get());
		}
		Part->RegisterComponent();
		WheelParts.Add(Part);
	}
}

void ARidgeBikeAssembly::BuildSpring(UStaticMesh* SpringMesh, const FTransform& ShockRest)
{
	// A static mesh can only be stretched along its own axes, and the model's spring lies at an angle to them. So copy
	// its shape into a generated mesh laid out along the shock (X from the frame eye), which can then be squashed
	// along X alone as the shock shortens.
	const FTransform ModelToShock = ModelToFrame * FTransform(FQuat::Identity, FVector::ZeroVector, FVector(FrameScale)) * ShockRest.Inverse();
	const int32 NumSections = SpringMesh->GetNumSections(0);
	TArray<TArray<FVector>> Vertices;
	TArray<TArray<int32>> Triangles;
	TArray<TArray<FVector>> Normals;
	TArray<TArray<FVector2D>> UVs;
	float Top = TNumericLimits<float>::Max();
	float Bottom = TNumericLimits<float>::Lowest();
	for (int32 Section = 0; Section < NumSections; ++Section)
	{
		TArray<FProcMeshTangent> Tangents;
		UKismetProceduralMeshLibrary::GetSectionFromStaticMesh(SpringMesh, 0, Section,
			Vertices.AddDefaulted_GetRef(), Triangles.AddDefaulted_GetRef(), Normals.AddDefaulted_GetRef(), UVs.AddDefaulted_GetRef(), Tangents);
		for (FVector& Vertex : Vertices.Last())
		{
			Vertex = ModelToShock.TransformPosition(Vertex);
			Top = FMath::Min(Top, static_cast<float>(Vertex.X));
			Bottom = FMath::Max(Bottom, static_cast<float>(Vertex.X));
		}
		for (FVector& Normal : Normals.Last())
		{
			Normal = ModelToShock.TransformVectorNoScale(Normal);
		}
	}
	if (Bottom <= Top)
	{
		return;
	}

	SpringTopOffset = Top;
	SpringRestLength = Bottom - Top;
	SpringBottomGap = FVector::Dist(Scaled(LowerLinkShockMount), Scaled(ShockFrameMountLocation)) - Bottom;

	Spring = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
	Spring->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Spring->SetupAttachment(SpringBase);
	MakeVisualOnly(Spring);
	for (int32 Section = 0; Section < NumSections; ++Section)
	{
		for (FVector& Vertex : Vertices[Section])
		{
			Vertex.X -= Top;
		}
		Spring->CreateMeshSection_LinearColor(Section, Vertices[Section], Triangles[Section], Normals[Section], UVs[Section],
			TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		Spring->SetMaterial(Section, SpringMaterial);
	}
	Spring->RegisterComponent();
}

float ARidgeBikeAssembly::GetShockLength() const
{
	return FVector::Dist(ShockMountFrame->GetComponentLocation(), ShockMountLink->GetComponentLocation());
}

FVector ARidgeBikeAssembly::GetSpringTop() const
{
	return SpringBase->GetComponentLocation();
}

FVector ARidgeBikeAssembly::GetSpringBottom() const
{
	return SpringBase->GetComponentTransform().TransformPosition(FVector(SpringRestLength, 0.f, 0.f));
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
