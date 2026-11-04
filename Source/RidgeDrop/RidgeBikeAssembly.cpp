#include "RidgeBikeAssembly.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/ChildActorComponent.h"
#include "Components/InputComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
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
	// Deep red frame, gold fork stanchions (the same bronze gold as the air shock's body) and an orange coil spring.
	const FLinearColor FrameColour(0.45f, 0.008f, 0.008f);
	const FLinearColor StanchionColour(0.62f, 0.32f, 0.09f);
	const FLinearColor DarkColour(0.03f, 0.03f, 0.03f);
	const FLinearColor SpringColour(1.f, 0.16f, 0.f);
	const FLinearColor TyreColour(0.015f, 0.015f, 0.015f);
	const FLinearColor MetalColour(0.6f, 0.6f, 0.62f);
	// Kashima-style bronze gold, anodised blue and red, and ivory bushings.
	const FLinearColor StanchionGoldColour(0.62f, 0.32f, 0.09f);
	const FLinearColor AnodisedBlueColour(0.02f, 0.25f, 0.85f);
	const FLinearColor AnodisedRedColour(0.75f, 0.03f, 0.03f);
	const FLinearColor BrassColour(0.85f, 0.78f, 0.6f);

	// Our "X2-style air" shock (no logos or text), measured from photos and checked against CAD renders of a 222.3 mm
	// piggyback air shock, its lengths scaled to the bike's 250 mm eye-to-eye. In cm along the shock from its top eye. The
	// frame end carries the head with flat eyelet tab, two towers with a figure-8 pair of blue and red knobs, the piggyback
	// reservoir in the eyelets' plane (beside the body) and the gold damper body; the lower end carries the air can
	// (seal rings, main can, a narrower lower section and a neck into the flat tab), which slides up over the gold.
	// A longer shock of the same family only gets longer, so the round parts keep the CAD shock's real diameters
	// (AirRealSize undoes the length scaling). At the scaled-up size the reservoir could not pass between the can and the
	// upper link. The eyelets and bushings are sized to the frame's mounts instead.
	constexpr float AirRealSize = 222.3f / 250.f;
	constexpr float AirEyeDiameter = 3.0f;
	constexpr float AirEyeWidth = 2.2f;
	constexpr float AirTabLength = 1.6f;
	constexpr float AirBushingDiameter = 2.0f;
	constexpr float AirBushingWidth = 2.6f;
	constexpr float AirHeadStart = 1.2f;
	constexpr float AirHeadEnd = 4.2f;
	constexpr float AirHeadDiameter = 4.4f * AirRealSize;
	constexpr float AirStanchionDiameter = 3.2f * AirRealSize;
	// Gold showing below the head at rest (if the stroke leaves room), and the least left showing at full travel.
	constexpr float AirGoldShowingAtRest = 7.5f;
	constexpr float AirBottomOutGap = 0.5f;
	constexpr float AirORingDiameter = 3.4f * AirRealSize;
	constexpr float AirORingLength = 0.25f;
	// The towers rise from the head in the eyelets' plane; the reservoir runs from the second tower along the body.
	constexpr float AirBlueTowerX = 1.3f;
	constexpr float AirRedTowerX = 3.4f;
	constexpr float AirTowerDiameter = 2.7f * AirRealSize;
	constexpr float AirKnobDiameter = 2.7f * AirRealSize;
	constexpr float AirKnobThickness = 0.4f;
	constexpr float AirReservoirDiameter = 3.4f * AirRealSize;
	constexpr float AirReservoirLength = 6.5f;
	// The reservoir's axis from the body's: the can just slides past it, and it stays clear of the upper link.
	constexpr float AirReservoirOffset = 4.5f;
	// Which way (along the shock's Z) the towers and reservoir stand off the body: -1 faces them away from the seat tube.
	constexpr float AirReservoirSide = -1.f;
	constexpr float AirCanDiameter = 6.2f * AirRealSize;
	constexpr float AirLipDiameter = 5.0f * AirRealSize;
	constexpr float AirLipLength = 0.7f;
	// Below the main can, measured from the lower eye: a narrower lower section, then the neck into the tab.
	constexpr float AirTaperLength = 5.5f;
	constexpr float AirTaperDiameter = 5.6f * AirRealSize;
	constexpr float AirNeckLength = 2.8f;
	constexpr float AirNeckDiameter = 3.6f * AirRealSize;
	constexpr float AirValveDiameter = 0.7f;
	constexpr float AirValveLength = 1.4f;

	// The reference model is in metres with +Y forward; imported, it is in cm with the bike facing -Y and its bottom
	// bracket at (0, 18.47, -19.47). A quarter turn and a shift put it in frame space (bottom bracket at the origin).
	const FTransform ModelToFrame(FRotator(0.f, 90.f, 0.f), FVector(18.47f, 0.f, 19.47f));
	const FVector ModelBottomBracket(0.f, 18.47f, -19.47f);

	// The model's crank arms, from the bottom bracket to the pedal spindles.
	constexpr float ModelCrankLength = 18.4f;

	// The drivetrain. The model's derailleur is on the smallest cog with its upper pulley a little too close to it for a
	// real chain to pass, so the derailleur is moved to sit its PulleyGap below whichever cog is chosen (a real
	// derailleur's slanted parallelogram does the same as it shifts). Model space: X across the bike (+ right), Y back, Z up.
	constexpr float ChainPitch = URidgeChain::Pitch;
	const FVector ModelUpperPulley(4.78f, 63.31f, -24.03f);
	const FVector ModelLowerPulley(4.78f, 66.375f, -32.795f);
	constexpr float ModelChainringX = 4.915f;
	// The model's cassette sits too far in, among the spokes; it is moved this far out from the wheel's middle (the
	// cassette part's cog offsets include this).
	constexpr float CassetteOutboard = 0.7f;
	// Our derailleur cage: its plates sit this far either side of the chain's middle, and the derailleur's body clears
	// the chain's middle by this much.
	constexpr float CagePlateOffset = 0.45f;
	constexpr float DerailleurClearance = 0.75f;

	/**
	 * The chain's path in the bike's side plane: four circles in the order the chain runs through them when pedalling
	 * (chainring, lower pulley, upper pulley, cog), joined by straight runs. Each circle has a signed radius: + where the
	 * chain wraps it turning like the wheels roll forward (the chainring, the cog and the lower pulley), - where it
	 * wraps the other way (the upper pulley, which the chain snakes round in an S).
	 */
	struct FChainPath
	{
		FVector Centre[4];
		float Rho[4] = {};
		float In[4] = {};      // angle (radians, atan2 of Z over X) where the chain arrives on each circle
		float Out[4] = {};     // and where it leaves
		float Arc[4] = {};     // length wrapped round each circle
		float Run[4] = {};     // length of the straight run from each circle to the next
		float Length = 0.f;
	};

	/**
	 * Chain length per radian round a sprocket. The pins sit on the pitch circle a chord (one pitch) apart, which is a
	 * little more than the arc between them, so a wrapped chain covers slightly more angle per length than the circle's radius says.
	 */
	float WrapRadius(float Radius)
	{
		const float Half = FMath::Min(0.5f * ChainPitch / FMath::Max(FMath::Abs(Radius), KINDA_SMALL_NUMBER), 1.f);
		return ChainPitch / (2.f * FMath::Asin(Half));
	}

	FVector OnCircle(const FChainPath& Path, int32 Index, float Angle)
	{
		return Path.Centre[Index] + FMath::Abs(Path.Rho[Index]) * FVector(FMath::Cos(Angle), 0.f, FMath::Sin(Angle));
	}

	bool SolveChainPath(FChainPath& Path)
	{
		// Each straight run touches both its circles: it leaves one at centre + rho * N and meets the next at its
		// centre + rho * N, where N is the run's direction turned a quarter turn (X towards Z).
		FVector Leave[4];
		FVector Arrive[4];
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 Next = (Index + 1) % 4;
			const FVector Between = Path.Centre[Next] - Path.Centre[Index];
			const float Distance = FVector(Between.X, 0.f, Between.Z).Size();
			const float RhoChange = Path.Rho[Next] - Path.Rho[Index];
			if (Distance <= FMath::Abs(RhoChange) + KINDA_SMALL_NUMBER)
			{
				return false;
			}
			const float Heading = FMath::Atan2(Between.Z, Between.X) + FMath::Asin(RhoChange / Distance);
			const FVector Normal(-FMath::Sin(Heading), 0.f, FMath::Cos(Heading));
			Leave[Index] = Path.Centre[Index] + Path.Rho[Index] * Normal;
			Arrive[Next] = Path.Centre[Next] + Path.Rho[Next] * Normal;
			Path.Run[Index] = FMath::Sqrt(Distance * Distance - RhoChange * RhoChange);
		}
		Path.Length = 0.f;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector ToIn = Arrive[Index] - Path.Centre[Index];
			const FVector ToOut = Leave[Index] - Path.Centre[Index];
			Path.In[Index] = FMath::Atan2(ToIn.Z, ToIn.X);
			Path.Out[Index] = FMath::Atan2(ToOut.Z, ToOut.X);
			// Wrapping like the wheels roll forward turns the angle down; the other way turns it up.
			const float Turned = Path.Rho[Index] > 0.f ? Path.In[Index] - Path.Out[Index] : Path.Out[Index] - Path.In[Index];
			Path.Arc[Index] = WrapRadius(Path.Rho[Index]) * FMath::Fmod(Turned + 4.f * PI, 2.f * PI);
			Path.Length += Path.Arc[Index] + Path.Run[Index];
		}
		return true;
	}

	/**
	 * The point Distance along the chain from where it arrives on the chainring. Its Y (across the bike) is the
	 * chainring's plane on the chainring and the cog's plane from the lower pulley round to the cog; the two runs
	 * between them slant across.
	 */
	FVector ChainPoint(const FChainPath& Path, float Distance, float RingY, float CogY)
	{
		float Left = FMath::Fmod(Distance, Path.Length);
		if (Left < 0.f)
		{
			Left += Path.Length;
		}
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float PlaneY = Index == 0 ? RingY : CogY;
			if (Left <= Path.Arc[Index])
			{
				const float Angle = Path.In[Index] - FMath::Sign(Path.Rho[Index]) * Left / WrapRadius(Path.Rho[Index]);
				return OnCircle(Path, Index, Angle) + FVector(0.f, PlaneY, 0.f);
			}
			Left -= Path.Arc[Index];
			if (Left <= Path.Run[Index] || Index == 3)
			{
				const int32 Next = (Index + 1) % 4;
				const float Alpha = FMath::Clamp(Left / FMath::Max(Path.Run[Index], KINDA_SMALL_NUMBER), 0.f, 1.f);
				const FVector From = OnCircle(Path, Index, Path.Out[Index]);
				const FVector To = OnCircle(Path, Next, Path.In[Next]);
				const float FromY = Index == 0 ? RingY : CogY;
				const float ToY = Next == 0 ? RingY : CogY;
				return FMath::Lerp(From, To, Alpha) + FVector(0.f, FMath::Lerp(FromY, ToY, Alpha), 0.f);
			}
			Left -= Path.Run[Index];
		}
		return Path.Centre[0];
	}

	/**
	 * Which straight run the point Distance along the chain is on (0: chainring to lower pulley, 1: lower to upper
	 * pulley, 2: upper pulley to cog, 3: cog to chainring), and how far along it (0 to 1); -1 if it is round a circle.
	 */
	/** Which circle (0 chainring, 1 lower pulley, 2 upper pulley, 3 cog) the point Distance along the chain is on, or -1 on a straight run. */
	int32 ChainCircle(const FChainPath& Path, float Distance)
	{
		float Left = FMath::Fmod(Distance, Path.Length);
		if (Left < 0.f)
		{
			Left += Path.Length;
		}
		for (int32 Index = 0; Index < 4; ++Index)
		{
			if (Left <= Path.Arc[Index])
			{
				return Index;
			}
			Left -= Path.Arc[Index] + Path.Run[Index];
			if (Left < 0.f)
			{
				return -1;
			}
		}
		return -1;
	}

	int32 ChainRun(const FChainPath& Path, float Distance, float& OutAlong)
	{
		OutAlong = 0.f;
		float Left = FMath::Fmod(Distance, Path.Length);
		if (Left < 0.f)
		{
			Left += Path.Length;
		}
		for (int32 Index = 0; Index < 4; ++Index)
		{
			if (Left <= Path.Arc[Index])
			{
				return -1;
			}
			Left -= Path.Arc[Index];
			if (Left <= Path.Run[Index] || Index == 3)
			{
				OutAlong = FMath::Clamp(Left / FMath::Max(Path.Run[Index], KINDA_SMALL_NUMBER), 0.f, 1.f);
				return Index;
			}
			Left -= Path.Run[Index];
		}
		return -1;
	}
	/** Which moving part of the bike a reference model part rides on, and how it is painted. */
	enum class EGroup : uint8 { Hidden, Frame, Swingarm, LowerLink, UpperLink, Steering, ForkSlider, ShockBody, ShockLower, Spring, FrontWheel, RearWheel, Crank, LeftPedal, RightPedal,
		Cassette, DerailleurBody, DerailleurCage, UpperPulley, LowerPulley, LeftLeverBlade, RightLeverBlade };
	enum class EPaint : uint8 { Frame, Dark, Stanchion, Spring, Tyre, Metal };

	bool IsCrankArm(const FString& Name, const FString& Material)
	{
		return Material.StartsWith(TEXT("M_Crankset2")) && (Name == TEXT("Plane_008") || Name == TEXT("Plane_009"));
	}

	/** A pedal, or the end of its axle sticking out of the crank arm. */
	bool IsPedalPart(const FString& Name, const FString& Material)
	{
		return Material.StartsWith(TEXT("M_Pedals")) || (Material.StartsWith(TEXT("M_Crankset2")) && (Name == TEXT("Circle_001") || Name == TEXT("Circle_026")));
	}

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
		// The model's chainring, cogs and jockey wheels don't fit a real half-inch chain (its ring is too big for 32 teeth,
		// its cassette too small for a DH 7-speed): ours are built to fit the chain instead (BuildSprockets).
		if ((Material.StartsWith(TEXT("M_Cassette")) && (Name == TEXT("1Circle_028") || Name == TEXT("Circle_027")))
			|| Material.StartsWith(TEXT("M_Crankset1"))
			|| (Material.StartsWith(TEXT("M_RearDerailleur")) && (Name == TEXT("Gear") || Name == TEXT("Gear_004"))))
		{
			return EGroup::Hidden;
		}
		// The derailleur: the pulleys spin, the cage plates swing, the parallelogram's outer end moves to the chosen cog,
		// and the part bolted to the frame at the axle stays put.
		if (Material.StartsWith(TEXT("M_RearDerailleur")))
		{
			if (Name == TEXT("Gear_004"))
			{
				return EGroup::UpperPulley;
			}
			if (Name == TEXT("Gear"))
			{
				return EGroup::LowerPulley;
			}
			// The model's cage plates sit in the chain's way; ours are built round our pulleys (BuildSprockets).
			if (Name == TEXT("Plane_014") || Name == TEXT("Plane_015"))
			{
				return EGroup::Hidden;
			}
			if (Name == TEXT("1Plane_016") || Name == TEXT("1Plane_017") || Name == TEXT("Circle_030"))
			{
				return EGroup::DerailleurBody;
			}
			return EGroup::Swingarm;
		}
		if (Material.StartsWith(TEXT("M_RearBrakeAdapter")) || Material.StartsWith(TEXT("M_Cassette")))
		{
			return EGroup::Swingarm;
		}
		// The lever blades turn on their own pivots; the rest of each lever (clamp, master cylinder) stays on the bars.
		if (Material.StartsWith(TEXT("M_BrakeLever")) && (Name == TEXT("Cube_018") || Name == TEXT("Cube_036")))
		{
			return FrameCentre.Y > 0.f ? EGroup::RightLeverBlade : EGroup::LeftLeverBlade;
		}
		if (Material.StartsWith(TEXT("M_HandleBars")) || Material.StartsWith(TEXT("M_Stem")) || Material.StartsWith(TEXT("M_BrakeLever")) || Material.StartsWith(TEXT("M_Shifter")))
		{
			return EGroup::Steering;
		}
		// Each pedal on its own axle (the right one is on +Y); the arms, spindle and chainring turn together.
		if (IsPedalPart(Name, Material))
		{
			return FrameCentre.Y > 0.f ? EGroup::RightPedal : EGroup::LeftPedal;
		}
		if (Material.StartsWith(TEXT("M_Crankset")))
		{
			return EGroup::Crank;
		}
		// Seat, chain guide and anything unrecognised stay on the front triangle.
		return EGroup::Frame;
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
	 * Stretches a cylinder part into a tube of the given diameter from point A to point B (in its parent's space).
	 * Measured from the mesh's own bounds, so it works whatever size or pivot the cylinder has.
	 */
	void PlaceTubeBetween(UStaticMeshComponent* Part, const FVector& A, const FVector& B, float Diameter)
	{
		const UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			return;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const FVector Scale(Diameter / Size.X, Diameter / Size.Y, FMath::Max(FVector::Dist(A, B), 0.01f) / Size.Z);
		// The cylinder's length is its Z; turn that to point from A to B.
		const FRotator Along = FRotationMatrix::MakeFromZ((B - A).GetSafeNormal()).Rotator();
		Part->SetRelativeTransform(FTransform(Along, 0.5f * (A + B) - Along.RotateVector(Scale * Bounds.GetCenter()), Scale));
	}

	/** A tube along its parent's X axis from StartX to EndX, shifted sideways by Offset. */
	void PlaceTube(UStaticMeshComponent* Part, float StartX, float EndX, float Diameter, const FVector& Offset = FVector::ZeroVector)
	{
		PlaceTubeBetween(Part, FVector(StartX, 0.f, 0.f) + Offset, FVector(EndX, 0.f, 0.f) + Offset, Diameter);
	}

	/** A box part (the engine cube) with the given size, centred on a point in its parent's space. */
	void PlaceBox(UStaticMeshComponent* Part, const FVector& Centre, const FVector& Size)
	{
		const UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			return;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Scale = Size / Bounds.GetSize();
		Part->SetRelativeTransform(FTransform(FRotator::ZeroRotator, Centre - Scale * Bounds.GetCenter(), Scale));
	}

	/** An eyelet or bushing: a short cylinder across the bike (along Y), centred on a point on its parent's X axis. */
	void PlaceEyelet(UStaticMeshComponent* Part, float X, float Diameter = AirEyeDiameter, float Width = AirEyeWidth)
	{
		PlaceTubeBetween(Part, FVector(X, -0.5f * Width, 0.f), FVector(X, 0.5f * Width, 0.f), Diameter);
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

	// Each wheel hangs off its own wheel part at the axle.
	RearWheelPart = CreateDefaultSubobject<URidgeWheelPart>(TEXT("RearWheelPart"));
	RearWheelPart->SetupAttachment(Swingarm);
	RearWheelPart->SetModel(TEXT("Talus Gravity DH wheel 27.5"));
	RearWheelPart->TyrePressure = 28.f;
	RearWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("RearWheel"));
	RearWheel->SetupAttachment(RearWheelPart);
	RearWheel->SetChildActorClass(ARidgeWheel::StaticClass());

	// The fork turns with the bars; its lowers (ForkSlider) slide up it. The handlebar clamps to it too.
	HeadAxis = MakePoint(this, TEXT("HeadAxis"), BottomBracket);
	SteeringPivot = MakePoint(this, TEXT("SteeringPivot"), HeadAxis);
	Fork = CreateDefaultSubobject<URidgeFork>(TEXT("Fork"));
	Fork->SetupAttachment(SteeringPivot);
	Handlebar = CreateDefaultSubobject<URidgeHandlebar>(TEXT("Handlebar"));
	Handlebar->SetupAttachment(SteeringPivot);
	ForkSlider = MakePoint(this, TEXT("ForkSlider"), Fork);

	// A brake lever on each side of the bars, its blade turning on its own pivot.
	FrontBrakeLever = CreateDefaultSubobject<URidgeBrakeLever>(TEXT("FrontBrakeLever"));
	FrontBrakeLever->SetupAttachment(Handlebar);
	FrontLeverBlade = MakePoint(this, TEXT("FrontLeverBlade"), FrontBrakeLever);
	RearBrakeLever = CreateDefaultSubobject<URidgeBrakeLever>(TEXT("RearBrakeLever"));
	RearBrakeLever->SetupAttachment(Handlebar);
	RearBrakeLever->bFront = false;
	RearLeverBlade = MakePoint(this, TEXT("RearLeverBlade"), RearBrakeLever);

	// A hydraulic hose from each lever to its caliper.
	FrontHose = CreateDefaultSubobject<URidgeBrakeHose>(TEXT("FrontHose"));
	FrontHose->SetupAttachment(FrontBrakeLever);
	RearHose = CreateDefaultSubobject<URidgeBrakeHose>(TEXT("RearHose"));
	RearHose->SetupAttachment(RearBrakeLever);

	FrontWheelPart = CreateDefaultSubobject<URidgeWheelPart>(TEXT("FrontWheelPart"));
	FrontWheelPart->SetupAttachment(ForkSlider);
	FrontWheelPart->TyrePressure = 25.f;
	FrontWheel = CreateDefaultSubobject<UChildActorComponent>(TEXT("FrontWheel"));
	FrontWheel->SetupAttachment(FrontWheelPart);
	FrontWheel->SetChildActorClass(ARidgeWheel::StaticClass());

	// A rotor bolted to each wheel's hub; it turns with the wheel (SpinRotors).
	FrontRotor = CreateDefaultSubobject<URidgeRotor>(TEXT("FrontRotor"));
	FrontRotor->SetupAttachment(FrontWheelPart);
	RearRotor = CreateDefaultSubobject<URidgeRotor>(TEXT("RearRotor"));
	RearRotor->SetupAttachment(RearWheelPart);

	// The shock part: its body hangs from the frame mount and points at the lower link mount; its lower eye slides
	// along that line, and the spring between them squashes.
	Shock = CreateDefaultSubobject<URidgeShock>(TEXT("Shock"));
	Shock->SetupAttachment(BottomBracket);
	ShockLowerEye = MakePoint(this, TEXT("ShockLowerEye"), Shock);
	SpringBase = MakePoint(this, TEXT("SpringBase"), Shock);

	// Bolted-on parts: the bottom bracket in the frame's shell, the crankset turning in it, a pedal on each arm.
	BottomBracketPart = CreateDefaultSubobject<URidgeBottomBracket>(TEXT("BottomBracketPart"));
	BottomBracketPart->SetupAttachment(BottomBracket);
	Crankset = CreateDefaultSubobject<URidgeCrankset>(TEXT("Crankset"));
	Crankset->SetupAttachment(BottomBracketPart);
	LeftPedal = CreateDefaultSubobject<URidgePedal>(TEXT("LeftPedal"));
	LeftPedal->SetupAttachment(Crankset);
	RightPedal = CreateDefaultSubobject<URidgePedal>(TEXT("RightPedal"));
	RightPedal->SetupAttachment(Crankset);

	// The rear drivetrain parts: the cassette on the rear axle, the derailleur on the rear triangle (its cage swings
	// about the upper pulley), and the chain.
	Cassette = CreateDefaultSubobject<URidgeCassette>(TEXT("Cassette"));
	Cassette->SetupAttachment(Swingarm);
	Derailleur = CreateDefaultSubobject<URidgeDerailleur>(TEXT("Derailleur"));
	Derailleur->SetupAttachment(Swingarm);
	DerailleurCage = MakePoint(this, TEXT("DerailleurCage"), Derailleur);
	UpperPulley = MakePoint(this, TEXT("UpperPulley"), DerailleurCage);
	LowerPulley = MakePoint(this, TEXT("LowerPulley"), DerailleurCage);
	Derailleur->SetPivots(DerailleurCage, UpperPulley, LowerPulley);
	Chain = CreateDefaultSubobject<URidgeChain>(TEXT("Chain"));
	Chain->SetupAttachment(BottomBracket);

	// Our air shock, made of the engine's cylinder (and cube for the flat eyelet tabs): the head, reservoir, adjusters
	// and gold body ride on the shock axis, the air can on the lower eye, so the can slides up over the gold as the eyes
	// close up. Sized in BuildAirShock.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakeShockMesh = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		MakeVisualOnly(Part);
		return Part;
	};
	auto MakeShockPart = [&](const TCHAR* Name, USceneComponent* Parent) { return MakeShockMesh(Name, Parent, Cylinder.Object); };
	auto MakeShockBox = [&](const TCHAR* Name, USceneComponent* Parent) { return MakeShockMesh(Name, Parent, Cube.Object); };
	AirTopEye = MakeShockPart(TEXT("AirTopEye"), Shock);
	AirTopTab = MakeShockBox(TEXT("AirTopTab"), Shock);
	AirTopBushing = MakeShockPart(TEXT("AirTopBushing"), Shock);
	AirHead = MakeShockPart(TEXT("AirHead"), Shock);
	AirRedTower = MakeShockPart(TEXT("AirRedTower"), Shock);
	AirReservoir = MakeShockPart(TEXT("AirReservoir"), Shock);
	AirBlueTower = MakeShockPart(TEXT("AirBlueTower"), Shock);
	AirBlueKnob = MakeShockPart(TEXT("AirBlueKnob"), Shock);
	AirBlueKnobBolt = MakeShockPart(TEXT("AirBlueKnobBolt"), Shock);
	AirRedKnob = MakeShockPart(TEXT("AirRedKnob"), Shock);
	AirStanchion = MakeShockPart(TEXT("AirStanchion"), Shock);
	AirORing = MakeShockPart(TEXT("AirORing"), Shock);
	AirCan = MakeShockPart(TEXT("AirCan"), ShockLowerEye);
	AirCanLip = MakeShockPart(TEXT("AirCanLip"), ShockLowerEye);
	AirValve = MakeShockPart(TEXT("AirValve"), ShockLowerEye);
	AirValveCap = MakeShockPart(TEXT("AirValveCap"), ShockLowerEye);
	AirTaper = MakeShockPart(TEXT("AirTaper"), ShockLowerEye);
	AirTaperStep = MakeShockPart(TEXT("AirTaperStep"), ShockLowerEye);
	AirValvePad = MakeShockPart(TEXT("AirValvePad"), ShockLowerEye);
	AirLowerEye = MakeShockPart(TEXT("AirLowerEye"), ShockLowerEye);
	AirLowerTab = MakeShockBox(TEXT("AirLowerTab"), ShockLowerEye);
	AirLowerBushing = MakeShockPart(TEXT("AirLowerBushing"), ShockLowerEye);

	// The chain's links, on the chain part: one instance of each per link pair, placed in the bike's own space.
	auto MakeChainPart = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* Part = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Part->SetupAttachment(Chain);
		Part->SetStaticMesh(Mesh);
		MakeVisualOnly(Part);
		return Part;
	};
	ChainOuterPlates = MakeChainPart(TEXT("ChainOuterPlates"), Cube.Object);
	ChainInnerPlates = MakeChainPart(TEXT("ChainInnerPlates"), Cube.Object);
	ChainRollers = MakeChainPart(TEXT("ChainRollers"), Cylinder.Object);
	ChainPins = MakeChainPart(TEXT("ChainPins"), Cylinder.Object);
	Chain->SetLinkMeshes(ChainOuterPlates, ChainInnerPlates, ChainRollers, ChainPins);
}

void ARidgeBikeAssembly::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Rebuild();
}

void ARidgeBikeAssembly::BeginPlay()
{
	Super::BeginPlay();

	// Play runs on a copy of the level, which does not carry the parts made in the editor (they are transient) nor the
	// linkage range worked out there, so build them again here.
	Rebuild();

	// Tick after the rear wheel, so the cassette follows its spin in the same frame.
	if (ARidgeWheel* Wheel = GetRearWheel())
	{
		AddTickPrerequisiteActor(Wheel);
	}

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
	for (UStaticMeshComponent* Part : { AirTopEye.Get(), AirTopTab.Get(), AirTopBushing.Get(), AirHead.Get(), AirRedTower.Get(),
		AirReservoir.Get(), AirBlueTower.Get(), AirBlueKnob.Get(), AirBlueKnobBolt.Get(), AirRedKnob.Get(), AirStanchion.Get(),
		AirORing.Get(), AirCan.Get(), AirCanLip.Get(), AirValve.Get(), AirValveCap.Get(), AirTaper.Get(), AirTaperStep.Get(),
		AirValvePad.Get(), AirLowerEye.Get(), AirLowerTab.Get(), AirLowerBushing.Get() })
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
		if (IsValid(Part) && (Part->GetAttachParent() == Shock || Part->GetAttachParent() == ShockLowerEye))
		{
			Parts.Add(Part);
		}
	}
	return Parts;
}

void ARidgeBikeAssembly::BuildAirShock()
{
	// The air can has to stop short of the head at full travel and the gold body has to stay inside the can at rest.
	// The shortest the shock gets is with the lower link turned for full travel.
	const float RestLength = FVector::Dist(Scaled(LowerLinkShockMount), Scaled(ShockFrameMountLocation));
	const FVector LowerFrame = Scaled(LowerLinkFramePivot);
	const FVector FullMount = LowerFrame + Turn(Scaled(LowerLinkShockMount) - LowerFrame, LowerLinkFullAngle * LowerLinkDirection);
	const float ShortLength = FMath::Min(FVector::Dist(FullMount, Scaled(ShockFrameMountLocation)), RestLength);

	// How far the can's open top is from the lower eye: as much gold showing at rest as the reference shows, but always
	// some left at full travel. The gold body ends just above the lower section at full travel, so it never pokes out.
	const float CanOpen = FMath::Max(FMath::Min(RestLength - AirHeadEnd - AirGoldShowingAtRest, ShortLength - AirHeadEnd - AirBottomOutGap),
		AirTaperLength + AirLipLength + 2.f);
	const float CanTop = CanOpen - AirLipLength;
	const float GoldEnd = FMath::Max(ShortLength - AirTaperLength - 0.3f, AirHeadEnd + 1.f);

	// On the frame end: eyelet with its wide bushing and flat tab, the head lobe, the gold body with its sag O-ring.
	PlaceEyelet(AirTopEye, 0.f);
	PlaceEyelet(AirTopBushing, 0.f, AirBushingDiameter, AirBushingWidth);
	PlaceBox(AirTopTab, FVector(0.5f * (AirTabLength + AirHeadStart), 0.f, 0.f), FVector(AirTabLength + AirHeadStart, AirEyeWidth, AirEyeDiameter));
	PlaceTube(AirHead, AirHeadStart, AirHeadEnd, AirHeadDiameter);
	PlaceTube(AirStanchion, AirHeadEnd, GoldEnd, AirStanchionDiameter);
	PlaceTube(AirORing, AirHeadEnd + 0.5f, AirHeadEnd + 0.5f + AirORingLength, AirORingDiameter);

	// Two towers rise from the head in the eyelets' plane, side by side so they read as a figure-8, each capped by an
	// equal knob facing away from the body (blue over the eyelet, red next to it). The piggyback reservoir runs from
	// the red tower back along the body, far enough out that the can slides past it.
	// The towers start at the outside of the eyelet, clear of the frame's mounting bolt through it.
	const float TowerBase = AirReservoirSide * 0.5f * AirEyeDiameter;
	const float TowerTop = AirReservoirSide * (AirReservoirOffset + 0.6f);
	const float KnobTop = TowerTop + AirReservoirSide * AirKnobThickness;
	PlaceTubeBetween(AirBlueTower, FVector(AirBlueTowerX, 0.f, TowerBase), FVector(AirBlueTowerX, 0.f, TowerTop), AirTowerDiameter);
	PlaceTubeBetween(AirRedTower, FVector(AirRedTowerX, 0.f, TowerBase), FVector(AirRedTowerX, 0.f, TowerTop), AirTowerDiameter);
	PlaceTubeBetween(AirBlueKnob, FVector(AirBlueTowerX, 0.f, TowerTop), FVector(AirBlueTowerX, 0.f, KnobTop), AirKnobDiameter);
	PlaceTubeBetween(AirRedKnob, FVector(AirRedTowerX, 0.f, TowerTop), FVector(AirRedTowerX, 0.f, KnobTop), AirKnobDiameter);
	PlaceTubeBetween(AirBlueKnobBolt, FVector(AirBlueTowerX, 0.f, KnobTop), FVector(AirBlueTowerX, 0.f, KnobTop + AirReservoirSide * 0.25f), 0.9f);
	PlaceTube(AirReservoir, AirRedTowerX, AirRedTowerX + AirReservoirLength, AirReservoirDiameter, FVector(0.f, 0.f, AirReservoirSide * AirReservoirOffset));

	// On the lower eye (X runs on past it, so the can sits at negative X, back towards the top eye): eyelet with its
	// bushing and flat tab, the neck, the narrower lower section, the main can and its stepped seal rings, and the air
	// valve sticking straight out sideways from a flat pad near the can's open end.
	PlaceEyelet(AirLowerEye, 0.f);
	PlaceEyelet(AirLowerBushing, 0.f, AirBushingDiameter, AirBushingWidth);
	PlaceBox(AirLowerTab, FVector(-0.5f * (AirTabLength + 0.6f), 0.f, 0.f), FVector(AirTabLength + 0.6f, AirEyeWidth, AirEyeDiameter));
	PlaceTube(AirTaperStep, -AirNeckLength, -AirTabLength + 0.2f, AirNeckDiameter);
	PlaceTube(AirTaper, -AirTaperLength, -AirNeckLength, AirTaperDiameter);
	PlaceTube(AirCan, -CanTop, -AirTaperLength, AirCanDiameter);
	PlaceTube(AirCanLip, -CanOpen, -CanTop, AirLipDiameter);
	const float ValveX = -CanTop + 1.f;
	const float CanRadius = 0.5f * AirCanDiameter;
	PlaceTubeBetween(AirValvePad, FVector(ValveX, -CanRadius + 0.3f, 0.f), FVector(ValveX, -CanRadius - 0.2f, 0.f), 1.6f);
	PlaceTubeBetween(AirValve, FVector(ValveX, -CanRadius - 0.2f, 0.f), FVector(ValveX, -CanRadius - 0.2f - AirValveLength, 0.f), AirValveDiameter);
	PlaceTubeBetween(AirValveCap, FVector(ValveX, -CanRadius - 0.2f - AirValveLength, 0.f), FVector(ValveX, -CanRadius - 0.8f - AirValveLength, 0.f), AirValveDiameter + 0.25f);

	auto Paint = [](UStaticMeshComponent* Part, UMaterialInterface* Material)
	{
		if (Part && Material)
		{
			Part->SetMaterial(0, Material);
		}
	};
	for (UStaticMeshComponent* Part : { AirTopEye.Get(), AirTopTab.Get(), AirHead.Get(), AirBlueTower.Get(), AirRedTower.Get(),
		AirReservoir.Get(), AirORing.Get(), AirCan.Get(), AirCanLip.Get(), AirValvePad.Get(), AirValve.Get(), AirValveCap.Get(),
		AirTaper.Get(), AirTaperStep.Get(), AirLowerEye.Get(), AirLowerTab.Get() })
	{
		Paint(Part, DarkMaterial);
	}
	Paint(AirTopBushing, BrassMaterial);
	Paint(AirLowerBushing, BrassMaterial);
	Paint(AirBlueKnob, AnodisedBlueMaterial);
	Paint(AirBlueKnobBolt, MetalMaterial);
	Paint(AirRedKnob, AnodisedRedMaterial);
	Paint(AirStanchion, StanchionGoldMaterial);
}

void ARidgeBikeAssembly::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Out of test motion the cassette simply turns with the rear wheel, as if its pawls were caught (the wheel ticks
	// first, see BeginPlay).
	if (!bTestMotion)
	{
		if (const ARidgeWheel* Wheel = GetRearWheel())
		{
			Cassette->SetSpinAngle(Wheel->GetSpinAngle());
		}
	}

	if (bTestMotion)
	{
		// Bars sway 20 degrees each way every 8 s; the suspension rides over test bumps (or, without them, the fork
		// works through its travel every 4 s and the rear every 6 s).
		TestMotionTime += DeltaSeconds;
		// The rider pedals at TestCadence for 3 s, then coasts for 3 s. The cranks pull the chain, the chain turns the
		// cassette, and the freehub drives the rear wheel or lets it run on (the wheel is up on a stand, so it slows
		// gently while coasting).
		const float Cadence = FMath::Fmod(TestMotionTime, 6.f) < 3.f ? TestCadence : 0.f;
		TestCrankAngle = FMath::Fmod(TestCrankAngle + Cadence * 6.f * DeltaSeconds, 360.f);
		if (ARidgeWheel* Wheel = GetRearWheel())
		{
			Wheel->bTestSpin = false;
			RearWheelSpeed *= FMath::Exp(-0.15f * DeltaSeconds);
			// Without the chain (or with the cranks off) pedalling turns nothing.
			const bool bDrive = Chain->IsOnBike() && Crankset->IsOnBike() && Cassette->IsOnBike();
			RearWheelSpeed = Cassette->DriveHub(DeltaSeconds, bDrive ? Cadence * 6.f * GetGearRatio() : 0.f, RearWheelSpeed);
			// The rear brake only slows it while freewheeling (the test rider's legs win while pedalling).
			if (!Cassette->IsDriving())
			{
				RearWheelSpeed = BrakeWheel(false, RearWheelSpeed, DeltaSeconds);
			}
			Wheel->SetSpinAngle(Wheel->GetSpinAngle() + RearWheelSpeed * DeltaSeconds);
		}
		// The front wheel is given a spin by hand at the start of every 3 s, then its brake slows it.
		if (ARidgeWheel* Front = GetFrontWheel())
		{
			Front->bTestSpin = false;
			if (FMath::Fmod(TestMotionTime, 3.f) < DeltaSeconds)
			{
				FrontWheelSpeed = 720.f;
			}
			FrontWheelSpeed = BrakeWheel(true, FrontWheelSpeed * FMath::Exp(-0.15f * DeltaSeconds), DeltaSeconds);
			Front->SetSpinAngle(Front->GetSpinAngle() + FrontWheelSpeed * DeltaSeconds);
		}
		float FrontUsed = 0.5f - 0.5f * FMath::Cos(TestMotionTime * 2.f * PI / 4.f);
		float RearUsed = 0.5f - 0.5f * FMath::Cos(TestMotionTime * 2.f * PI / 6.f);
		if (TestBumpHeight > 0.f)
		{
			// Roll over a bump every 3 s: the front wheel meets it first, the rear a wheelbase later. The suspension
			// works out how far each end moves.
			TestBumpTime += DeltaSeconds;
			const float Wheelbase = FVector::Dist(FrontWheelPart->GetComponentLocation(), RearWheelPart->GetComponentLocation()) / 100.f;
			const float Spacing = 3.f * TestBumpSpeed;
			auto GroundAt = [this, Spacing](float Distance)
			{
				// A smooth bump 60 cm long.
				const float Into = FMath::Fmod(FMath::Max(Distance, 0.f), Spacing) / 0.6f;
				return Into < 1.f ? TestBumpHeight * 0.5f * (1.f - FMath::Cos(2.f * PI * Into)) : 0.f;
			};
			const float Distance = TestBumpTime * TestBumpSpeed;
			StepSuspension(DeltaSeconds, GroundAt(Distance), GroundAt(Distance - Wheelbase));
			FrontUsed = Ends[0].Travel / FMath::Max(Fork->Travel, 1.f);
			RearUsed = Ends[1].Travel / FMath::Max(RearTravel, 1.f);
			// The frame rides on its suspension: the whole bike sinks into its sag and lifts and pitches over the bumps,
			// so the tyres stay on the ground (turning about the rear axle by the difference between the two ends).
			if (!bHasRideBase)
			{
				RideBase = GetActorTransform();
				bHasRideBase = true;
			}
			const FVector Pivot = Scaled(RearAxleLocation);
			const float RearUp = 100.f * Ends[1].BodyHeight;
			const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(100.f * (Ends[0].BodyHeight - Ends[1].BodyHeight), 100.f * Wheelbase));
			SetActorTransform(FTransform(-Pivot) * FTransform(FRotator(Pitch, 0.f, 0.f)) * FTransform(Pivot + FVector(0.f, 0.f, RearUp)) * RideBase);
		}
		ApplyPose(20.f * FMath::Sin(TestMotionTime * 2.f * PI / 8.f), FrontUsed, RearUsed, TestCrankAngle);
		// The front brake squeezes on and off in the second half of each hand spin, stopping the front wheel; the rear
		// brake in the last second of each coast, stopping the rear.
		const float FrontPhase = FMath::Fmod(TestMotionTime, 3.f);
		const float RearPhase = FMath::Fmod(TestMotionTime, 6.f);
		ApplyBrakes(FrontPhase > 1.5f ? 0.6f * FMath::Sin(PI * (FrontPhase - 1.5f) / 1.5f) : 0.f, RearPhase > 5.f ? 0.6f * FMath::Sin(PI * (RearPhase - 5.f)) : 0.f);
	}
	else
	{
		LastRearSpinAngle = -1.f;
	}

	// The chain feels gravity, less however the bike itself is speeding up or slowing down (in the bike's own space).
	const FVector Location = GetActorLocation();
	FVector Accel = FVector::ZeroVector;
	if (bHasMotionHistory && DeltaSeconds > 0.f)
	{
		const FVector Velocity = (Location - LastActorLocation) / DeltaSeconds;
		Accel = (Velocity - LastActorVelocity) / DeltaSeconds;
		LastActorVelocity = Velocity;
	}
	LastActorLocation = Location;
	bHasMotionHistory = true;
	Chain->Simulate(DeltaSeconds, GetActorTransform().InverseTransformVectorNoScale(FVector(0.f, 0.f, -980.f) - Accel));

	SpinRotors();

	// The hoses move with their levers, clips and calipers, swing a little, and get pushed aside by anything solid.
	FrontHose->Simulate(DeltaSeconds);
	RearHose->Simulate(DeltaSeconds);
}

void ARidgeBikeAssembly::UpdatePose()
{
	ApplyPose(SteerAngle, ForkCompression, RearCompression, CrankAngle);
	ApplyBrakes(FrontBrake, RearBrake);
	SpinRotors();
	SettleHoses();
}

void ARidgeBikeAssembly::ApplyBrakes(float Front, float Rear)
{
	FrontBrakeLever->SetPull(Front);
	RearBrakeLever->SetPull(Rear);
}

void ARidgeBikeAssembly::ApplyPose(float Steer, float Compression, float Rear, float Crank)
{
	// The crankset turns itself and keeps its pedals level. Turning cranks pull the chain's top run straight.
	bChainDriven = !FMath::IsNearlyEqual(Crank, CurrentCrankAngle);
	CurrentCrankAngle = Crank;
	Crankset->SetCrankAngle(Crank);

	// Turning is a spin about the steering axis, which is HeadAxis's Z.
	SteeringPivot->SetRelativeRotation(FRotator(0.f, FMath::Clamp(Steer, -60.f, 60.f), 0.f));
	// Compressing slides the lowers (and the front wheel with them) up the fork, which is parallel to the steering axis.
	ForkSlider->SetRelativeLocation(FVector(Fork->Offset * FrameScale, 0.f, Fork->Travel * FMath::Clamp(Compression, 0.f, 1.f)));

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
	UpdateChain(Crank);
}

float ARidgeBikeAssembly::GetChainringRadius() const
{
	return Crankset->GetChainringRadius();
}

float ARidgeBikeAssembly::GetGearRatio() const
{
	return static_cast<float>(Crankset->ChainringTeeth) / FMath::Max(Cassette->GetCurrentCogTeeth(), 1);
}

TArray<UStaticMeshComponent*> ARidgeBikeAssembly::GetCassetteParts() const
{
	TArray<UStaticMeshComponent*> Parts;
	for (UStaticMeshComponent* Part : ReferenceParts)
	{
		if (IsValid(Part) && Part->GetAttachParent() == Cassette)
		{
			Parts.Add(Part);
		}
	}
	return Parts;
}

USceneComponent* ARidgeBikeAssembly::GetCrankSpindle() const
{
	return Crankset;
}

USceneComponent* ARidgeBikeAssembly::GetLeftPedalAxle() const
{
	return LeftPedal;
}

USceneComponent* ARidgeBikeAssembly::GetRightPedalAxle() const
{
	return RightPedal;
}

TArray<URidgePart*> ARidgeBikeAssembly::GetParts() const
{
	TArray<URidgePart*> Parts;
	GetComponents<URidgePart>(Parts);
	return Parts;
}

float ARidgeBikeAssembly::GetRearCogRadius() const
{
	return Cassette->GetCurrentCogRadius();
}

float ARidgeBikeAssembly::GetPulleyRadius() const
{
	return Derailleur->GetPulleyRadius();
}

float ARidgeBikeAssembly::ChainringPlaneY() const
{
	return ModelChainringX * FrameScale;
}

float ARidgeBikeAssembly::CogPlaneY() const
{
	// The cassette sits on the rear axle, in the middle of the bike; its cogs are out to the side by their own offsets.
	return Cassette->GetCurrentCogOffset();
}

namespace RidgeBikeAssembly
{
	/** The four circles of the chain's path, for the rear triangle placed by SwingarmToFrame and the cage swung by CageAngle. */
	FChainPath ChainCircles(const FTransform& SwingarmToFrame, const FVector& Upper, const FVector& LowerFromUpper, const FVector& Axle,
		float CageAngle, float RingRadius, float PulleyRadius, float CogRadius)
	{
		FChainPath Path;
		Path.Centre[0] = FVector::ZeroVector;
		Path.Centre[1] = Flat(SwingarmToFrame.TransformPosition(Upper + Turn(LowerFromUpper, CageAngle)));
		Path.Centre[2] = Flat(SwingarmToFrame.TransformPosition(Upper));
		Path.Centre[3] = Flat(SwingarmToFrame.TransformPosition(Axle));
		Path.Rho[0] = RingRadius;
		Path.Rho[1] = PulleyRadius;
		Path.Rho[2] = -PulleyRadius;
		Path.Rho[3] = CogRadius;
		return Path;
	}
}

float ARidgeBikeAssembly::MeasureChain(const FTransform& SwingarmToFrame, float CageAngle) const
{
	// The pulleys are placed through the derailleur's own pivots (in the rear triangle's space), with the cage swung.
	FChainPath Path = ChainCircles(SwingarmToFrame, Derailleur->GetRelativeLocation() + DerailleurCage->GetRelativeLocation(),
		LowerPulley->GetRelativeLocation(), Scaled(RearAxleLocation) - Scaled(LowerLinkRearPivot), CageAngle,
		GetChainringRadius(), GetPulleyRadius(), GetRearCogRadius());
	return SolveChainPath(Path) ? Path.Length : -1.f;
}

float ARidgeBikeAssembly::SolveCageAngle(const FTransform& SwingarmToFrame, float TargetLength, float Guess) const
{
	// Swinging the cage moves the lower pulley round the upper one and lengthens or shortens the path. Step out from
	// the guess both ways until the path passes the chain's length, then halve the step until they match.
	auto Error = [&](float Angle)
	{
		const float Length = MeasureChain(SwingarmToFrame, Angle);
		return Length < 0.f ? TNumericLimits<float>::Max() : Length - TargetLength;
	};
	if (FMath::Abs(Error(Guess)) < 1e-4f)
	{
		return Guess;
	}
	constexpr float StepSize = 0.02f;
	constexpr float MaxSwing = 1.4f;
	for (float Step = StepSize; Step <= MaxSwing; Step += StepSize)
	{
		for (const float Side : { 1.f, -1.f })
		{
			float Low = Guess + Side * (Step - StepSize);
			float High = Guess + Side * Step;
			float LowError = Error(Low);
			const float HighError = Error(High);
			if (LowError == TNumericLimits<float>::Max() || HighError == TNumericLimits<float>::Max() || FMath::Sign(LowError) == FMath::Sign(HighError))
			{
				continue;
			}
			for (int32 Halving = 0; Halving < 30; ++Halving)
			{
				const float Mid = 0.5f * (Low + High);
				const float MidError = Error(Mid);
				if (FMath::Sign(MidError) == FMath::Sign(LowError))
				{
					Low = Mid;
					LowError = MidError;
				}
				else
				{
					High = Mid;
				}
			}
			return 0.5f * (Low + High);
		}
	}
	return Guess;
}

void ARidgeBikeAssembly::BuildChain()
{
	// Whole links: the even number that best fits the path with the suspension extended and the cage as the model has
	// it. The cage then swings a little to take up the difference, and more as the rear end moves.
	const float RestLength = MeasureChain(SwingarmRest(), 0.f);
	Chain->SetLinkCount(RestLength > 0.f ? 2 * FMath::RoundToInt(RestLength / (2.f * ChainPitch)) : 0);
	DerailleurCageAngle = Chain->GetLinkCount() > 0 ? SolveCageAngle(SwingarmRest(), Chain->GetLinkCount() * ChainPitch, 0.f) : 0.f;
	if (RestLength <= 0.f)
	{
		UE_LOG(LogRidgeBike, Warning, TEXT("The chain has no path: the derailleur pulley overlaps the cog or the chainring."));
	}
	ChainOuterPlates->SetMaterial(0, MetalMaterial);
	ChainInnerPlates->SetMaterial(0, DarkMaterial);
	ChainRollers->SetMaterial(0, DarkMaterial);
	ChainPins->SetMaterial(0, MetalMaterial);
}

void ARidgeBikeAssembly::UpdateChain(float Crank)
{
	const int32 Links = Chain->GetLinkCount();
	if (Links < 4)
	{
		return;
	}
	// Swing the cage until the path is the chain's length again (the rear end moving changes the distance from the
	// chainring to the cog), then lay the links along it.
	const FTransform SwingarmToFrame = Swingarm->GetRelativeTransform();
	DerailleurCageAngle = SolveCageAngle(SwingarmToFrame, Links * ChainPitch, DerailleurCageAngle);

	FChainPath Path = ChainCircles(SwingarmToFrame, Derailleur->GetRelativeLocation() + DerailleurCage->GetRelativeLocation(),
		LowerPulley->GetRelativeLocation(), Scaled(RearAxleLocation) - Scaled(LowerLinkRearPivot), DerailleurCageAngle,
		GetChainringRadius(), GetPulleyRadius(), GetRearCogRadius());
	if (!SolveChainPath(Path))
	{
		return;
	}
	ChainPathLength = Path.Length;

	// Each crank turn pulls one chainring's worth of links round, and the jockey wheels turn with the chain.
	const float Travel = Crank / 360.f * Crankset->ChainringTeeth * ChainPitch;
	Derailleur->SetCageAndChain(DerailleurCageAngle, Travel);

	const float Spacing = Path.Length / Links;
	const float RingY = ChainringPlaneY();
	const float CogY = CogPlaneY();
	TArray<FVector> Pins;
	TArray<int32> RunOf;
	TArray<int32> CircleOf;
	TArray<float> Along;
	Pins.SetNum(Links);
	CircleOf.SetNum(Links);
	RunOf.SetNum(Links);
	Along.SetNum(Links);
	for (int32 Link = 0; Link < Links; ++Link)
	{
		Pins[Link] = ChainPoint(Path, Travel + Link * Spacing, RingY, CogY);
		RunOf[Link] = ChainRun(Path, Travel + Link * Spacing, Along[Link]);
		CircleOf[Link] = ChainCircle(Path, Travel + Link * Spacing);
	}
	// The free runs: the bottom one (chainring to lower pulley) is only pulled by the cage spring, and so is the top
	// one (cog to chainring) unless the rider is pedalling, which pulls it straight. The two short runs in the cage
	// are held by the pulleys.
	FVector RunStart[4];
	FVector RunEnd[4];
	for (int32 Run = 0; Run < 4; ++Run)
	{
		const int32 Next = (Run + 1) % 4;
		RunStart[Run] = OnCircle(Path, Run, Path.Out[Run]) + FVector(0.f, Run == 0 ? RingY : CogY, 0.f);
		RunEnd[Run] = OnCircle(Path, Next, Path.In[Next]) + FVector(0.f, Next == 0 ? RingY : CogY, 0.f);
	}
	const float RunTension[4] = { Chain->SlackTension, 0.f, 0.f, bChainDriven ? 0.f : Chain->SlackTension };
	Chain->SetPath(Pins, RunOf, Along, RunStart, RunEnd, RunTension);
	SeatSprockets(Path, Pins, CircleOf, RingY, CogY);
}

void ARidgeBikeAssembly::AimShock()
{
	// The shock lies along the line between its two eyes: X runs from the frame mount towards the lower link mount.
	const FVector LinkEye = GetRootComponent()->GetComponentTransform().InverseTransformPosition(ShockMountLink->GetComponentLocation());
	const FVector Along = LinkEye - Scaled(ShockFrameMountLocation);
	Shock->SetRelativeTransform(FTransform(FRotator(FMath::RadiansToDegrees(SideAngle(Along)), 0.f, 0.f), Scaled(ShockFrameMountLocation)));
	const float Length = Along.Size();
	// Location and rotation both: a level saved before the shock became a part can hold a stale turn on the eye.
	ShockLowerEye->SetRelativeLocationAndRotation(FVector(Length, 0.f, 0.f), FRotator::ZeroRotator);

	// The spring's top sits on a seat on the shock body and its bottom on a seat by the lower eye, so it takes up
	// whatever room is left between them.
	SpringBase->SetRelativeLocationAndRotation(FVector(SpringTopOffset, 0.f, 0.f), FRotator::ZeroRotator);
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

void ARidgeBikeAssembly::RestoreDesignedAttachments()
{
	// The class default's own components carry the designed hierarchy: match each of ours to its parent there by name.
	TArray<USceneComponent*> Mine;
	GetComponents<USceneComponent>(Mine);
	for (USceneComponent* Component : Mine)
	{
		const USceneComponent* Archetype = Cast<USceneComponent>(Component->GetArchetype());
		const USceneComponent* DesignedParent = Archetype && Archetype != Component ? Archetype->GetAttachParent() : nullptr;
		if (!DesignedParent || Component->CreationMethod != EComponentCreationMethod::Native)
		{
			continue;
		}
		USceneComponent* const* Parent = Mine.FindByPredicate([DesignedParent](const USceneComponent* Candidate) { return Candidate->GetFName() == DesignedParent->GetFName(); });
		if (Parent && Component->GetAttachParent() != *Parent)
		{
			Component->AttachToComponent(*Parent, FAttachmentTransformRules::KeepRelativeTransform);
		}
	}
}

FTransform ARidgeBikeAssembly::CockpitRestTransform() const
{
	return FTransform(HeadAxisTransform().GetRotation(), FVector(Reach, 0.f, Stack));
}

void ARidgeBikeAssembly::PlacePivots()
{
	const FTransform AxisTransform = HeadAxisTransform();
	HeadAxis->SetRelativeTransform(AxisTransform);
	// Undo the head tube's lean so the front wheel stands upright in the bike's own plane. The fork is sized with the frame.
	Fork->SetRelativeTransform(FTransform::Identity);
	FrontWheelPart->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -(HeadTubeLength + Fork->AxleToCrown) * FrameScale), AxisTransform.GetRotation().Inverse());
	FrontWheel->SetRelativeTransform(FTransform::Identity);
	// The cockpit keeps its real size, placed against the model's own (unscaled) head tube.
	Handlebar->SetRelativeTransform(CockpitRestTransform() * AxisTransform.Inverse());

	LowerLink->SetRelativeLocation(Scaled(LowerLinkFramePivot));
	LowerLinkRearEnd->SetRelativeLocation(Scaled(LowerLinkRearPivot) - Scaled(LowerLinkFramePivot));
	ShockMountLink->SetRelativeLocation(Scaled(LowerLinkShockMount) - Scaled(LowerLinkFramePivot));
	UpperLink->SetRelativeLocation(Scaled(UpperLinkFramePivot));
	UpperLinkRearEnd->SetRelativeLocation(Scaled(UpperLinkRearPivot) - Scaled(UpperLinkFramePivot));

	// The rear triangle is positioned by its lower joint; everything on it is relative to that joint, at rest.
	SwingarmLowerPivot->SetRelativeLocation(FVector::ZeroVector);
	SwingarmUpperPivot->SetRelativeLocation(Scaled(UpperLinkRearPivot) - Scaled(LowerLinkRearPivot));
	RearWheelPart->SetRelativeLocationAndRotation(Scaled(RearAxleLocation) - Scaled(LowerLinkRearPivot), FRotator::ZeroRotator);
	RearWheel->SetRelativeTransform(FTransform::Identity);

	ShockMountFrame->SetRelativeLocation(Scaled(ShockFrameMountLocation));

	// With the cranks at 0 the right arm points straight forward and the left straight back.
	BottomBracketPart->SetRelativeLocation(FVector::ZeroVector);
	Crankset->SetRelativeLocation(FVector::ZeroVector);
	Crankset->PlacePedals(LeftPedal, RightPedal);

	// The cassette on the rear axle, turned like the wheel.
	Cassette->SetRelativeLocation(Scaled(RearAxleLocation) - Scaled(LowerLinkRearPivot));
	if (const ARidgeWheel* Wheel = GetRearWheel())
	{
		Cassette->SetSpinAngle(Wheel->GetSpinAngle());
	}

	// The derailleur, in the rear triangle's space at rest. Its body moves the model's pulleys into the chosen cog's plane
	// and out along the line from the axle to the upper pulley, to leave PulleyGap between the cog and the upper pulley.
	const FVector ModelUpper = ModelToFrame.TransformPosition(ModelUpperPulley) * FrameScale;
	const FVector ModelLower = ModelToFrame.TransformPosition(ModelLowerPulley) * FrameScale;
	const FVector AxleRest = Scaled(RearAxleLocation);
	const FVector Out = (Flat(ModelUpper) - AxleRest).GetSafeNormal();
	const FVector Wanted = AxleRest + Out * (GetRearCogRadius() + GetPulleyRadius() + Derailleur->PulleyGap);
	Derailleur->SetRelativeLocation(Wanted - Flat(ModelUpper) + FVector(0.f, CogPlaneY() - ModelUpper.Y, 0.f));
	DerailleurCage->SetRelativeLocation(Flat(ModelUpper) - Scaled(LowerLinkRearPivot));
	UpperPulley->SetRelativeLocation(FVector::ZeroVector);
	LowerPulley->SetRelativeLocation(Flat(ModelLower - ModelUpper));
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
	MakeColour(AnodisedBlueMaterial, AnodisedBlueColour);
	MakeColour(AnodisedRedMaterial, AnodisedRedColour);
	MakeColour(BrassMaterial, BrassColour);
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
	for (UPrimitiveComponent* Tube : HoseVisuals)
	{
		if (IsValid(Tube))
		{
			Tube->DestroyComponent();
		}
	}
	HoseVisuals.Reset();
	FrontCalipers.Reset();
	RearCalipers.Reset();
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
	FBox CassetteBounds(ForceInit);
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
		if (Group == EGroup::Cassette)
		{
			CassetteBounds += Bounds;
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
	const float CrankLength = Crankset->CrankLength;
	const float CrankScale = CrankLength / (ModelCrankLength * FrameScale);

	// Each lever's blade pivots at its inboard end and swings its tip straight back towards the rider. The levers sit
	// where the model's blades are, at the cockpit's real size, measured on the bars at rest.
	FTransform BladeRest[2] = { CockpitRest, CockpitRest }; // [0] left, [1] right
	for (const FPart& Info : Parts)
	{
		if (Info.Group != EGroup::LeftLeverBlade && Info.Group != EGroup::RightLeverBlade)
		{
			continue;
		}
		const int32 Side = Info.Group == EGroup::RightLeverBlade ? 1 : 0;
		const FVector BarsMin = CockpitRest.InverseTransformPosition(ModelToFrame.TransformPosition(Info.Bounds.Min));
		const FVector BarsMax = CockpitRest.InverseTransformPosition(ModelToFrame.TransformPosition(Info.Bounds.Max));
		const FVector Centre = 0.5f * (BarsMin + BarsMax);
		// Along the bar (the bike's Y): the end nearer the stem is the pivot, the other end the tip.
		const bool bMinIsInboard = FMath::Abs(BarsMin.Y) < FMath::Abs(BarsMax.Y);
		const FVector Pivot(Centre.X, bMinIsInboard ? BarsMin.Y : BarsMax.Y, Centre.Z);
		const FVector Tip(Centre.X, bMinIsInboard ? BarsMax.Y : BarsMin.Y, Centre.Z);
		const FVector Back = CockpitRest.InverseTransformVector(-FVector::ForwardVector);
		URidgeBrakeLever* Lever = (Side == 1) == bFrontBrakeOnRight ? FrontBrakeLever : RearBrakeLever;
		Lever->SetRelativeLocationAndRotation(Pivot, FQuat::Identity);
		Lever->SetBlade(Lever->bFront ? FrontLeverBlade : RearLeverBlade, (Tip - Pivot).GetSafeNormal() ^ Back);
		BladeRest[Side] = FTransform(Pivot) * CockpitRest;
	}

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
			case EGroup::Steering:
				// The fork's crowns and stanchions are on the fork part, the bars, stem and levers on the handlebar.
				Parent = Info.Material.StartsWith(TEXT("M_Fox40")) ? static_cast<USceneComponent*>(Fork) : Handlebar;
				Rest = Info.Material.StartsWith(TEXT("M_Fox40")) ? AxisRest : CockpitRest;
				break;
			case EGroup::LeftLeverBlade:
			case EGroup::RightLeverBlade:
			{
				const bool bRight = Info.Group == EGroup::RightLeverBlade;
				Parent = bRight == bFrontBrakeOnRight ? FrontLeverBlade : RearLeverBlade;
				Rest = BladeRest[bRight ? 1 : 0];
				break;
			}
			case EGroup::ForkSlider: Parent = ForkSlider;    Rest = FTransform(FVector(Fork->Offset * FrameScale, 0.f, 0.f)) * AxisRest; break;
			case EGroup::ShockBody:  Parent = Shock;     Rest = ShockRest; break;
			case EGroup::ShockLower: Parent = ShockLowerEye; Rest = FTransform(FVector(ShockRestLength, 0.f, 0.f)) * ShockRest; break;
			case EGroup::Crank:      Parent = Crankset;      break;
			case EGroup::LeftPedal:  Parent = LeftPedal;     Rest = FTransform(FVector(-CrankLength, 0.f, 0.f)); break;
			case EGroup::RightPedal: Parent = RightPedal;    Rest = FTransform(FVector(CrankLength, 0.f, 0.f)); break;
			// The derailleur's pivots where the model has them, unturned: the body's shift then carries its parts under the cog.
			case EGroup::DerailleurBody: Parent = Derailleur;     Rest = FTransform(Scaled(LowerLinkRearPivot)); break;
			case EGroup::DerailleurCage: Parent = DerailleurCage; Rest = FTransform(Scaled(LowerLinkRearPivot) + DerailleurCage->GetRelativeLocation()); break;
			case EGroup::UpperPulley:    Parent = UpperPulley;    Rest = FTransform(Scaled(LowerLinkRearPivot) + DerailleurCage->GetRelativeLocation()); break;
			case EGroup::LowerPulley:    Parent = LowerPulley;    Rest = FTransform(Scaled(LowerLinkRearPivot) + DerailleurCage->GetRelativeLocation() + LowerPulley->GetRelativeLocation()); break;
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
			else if (Info.Material.StartsWith(TEXT("M_RearDerailleur")))
			{
				// The derailleur's body and knuckle go outboard of the chain and our outer cage plate: the body moves
				// across with the chosen cog, the knuckle clears the smallest cog.
				const float InnerFace = Info.Group == EGroup::DerailleurBody
					? ModelUpperPulley.X + DerailleurClearance / FrameScale
					: (Cassette->SmallCogOffset + DerailleurClearance) / FrameScale;
				Adjust.SetTranslation(FVector(FMath::Max(InnerFace - Info.Bounds.Min.X, 0.f), 0.f, 0.f));
			}
			else if (Info.Material.StartsWith(TEXT("M_BrakeCaliper")) || Info.Material.StartsWith(TEXT("M_RearBrakeAdapter")))
			{
				// Bigger rotors: move each caliper straight out from its axle by the extra rotor radius.
				const int32 Index = Info.Group == EGroup::ForkSlider ? 0 : 1;
				if (RimBounds[Index].IsValid && RotorBounds[Index].IsValid)
				{
					FVector Out = Info.Bounds.GetCenter() - RimBounds[Index].GetCenter();
					Out.X = 0.f;
					const float Diameter = GetRotorDiameter(Index == 0);
					Adjust.SetTranslation(Out.GetSafeNormal() * 0.5f * (Diameter - RotorBounds[Index].GetSize().Z));
				}
			}
			const bool bFullSize = (Info.Group == EGroup::Steering && !Info.Material.StartsWith(TEXT("M_Fox40")))
				|| Info.Group == EGroup::LeftLeverBlade || Info.Group == EGroup::RightLeverBlade;
			Placement = Adjust * (bFullSize ? ModelToFrame : FrameModel) * Rest.Inverse();
			if (Info.Group == EGroup::Cassette)
			{
				// The cassette keeps its real size, centred on the cassette part at the axle and clear of the spokes.
				Parent = Cassette;
				const FVector Centre(-CassetteOutboard, CassetteBounds.GetCenter().Y, CassetteBounds.GetCenter().Z);
				Placement = FTransform(ModelToFrame.GetRotation(), -ModelToFrame.GetRotation().RotateVector(Centre));
			}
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
		if (Info.Material.StartsWith(TEXT("M_BrakeCaliper")))
		{
			(Parent == ForkSlider ? FrontCalipers : RearCalipers).Add(Part);
		}
	}

	AttachWheelParts(GetFrontWheel());
	AttachWheelParts(GetRearWheel());
	BuildSprockets();
	BuildHoses();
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
	// The model's rotor is replaced by our rotor part, set in the model rotor's plane.
	if (Rotor.IsValid)
	{
		GetRotor(bFront)->SetRelativeLocation(FVector(0.f, Rotor.GetCenter().X - Rim.GetCenter().X, 0.f));
	}
	const FRotator QuarterTurn(0.f, 90.f, 0.f);
	for (const TPair<UStaticMesh*, bool>& Entry : Meshes)
	{
		if (Entry.Value)
		{
			continue;
		}
		const FVector Scale(1.f, Size, Size);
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

void ARidgeBikeAssembly::BuildLeverage()
{
	// How far the shock moves for each step of rear wheel travel. The links' pivots are only estimated from photos
	// (they give the model's 46.5 mm stroke and a falling rate), so the physics uses a set leverage curve instead: the
	// leverage falls evenly from LeverageAtTopOut to LeverageAtBottomOut (a progressive bike), scaled so the full
	// wheel travel uses exactly the shock's stroke.
	constexpr int32 Samples = 20;
	ShockStrokeTable.SetNum(Samples + 1);
	ShockStrokeTable[0] = 0.f;
	for (int32 Sample = 1; Sample <= Samples; ++Sample)
	{
		const float Middle = (Sample - 0.5f) / Samples;
		const float Leverage = FMath::Lerp(LeverageAtTopOut, LeverageAtBottomOut, Middle);
		ShockStrokeTable[Sample] = ShockStrokeTable[Sample - 1] + RearTravel / Samples / FMath::Max(Leverage, 0.5f);
	}
	const float Scale = Shock->Stroke / FMath::Max(ShockStrokeTable.Last(), KINDA_SMALL_NUMBER);
	for (float& Stroke : ShockStrokeTable)
	{
		Stroke *= Scale;
	}
}
float ARidgeBikeAssembly::ShockStrokeAt(float RearWheelTravel) const
{
	if (ShockStrokeTable.Num() < 2)
	{
		return Shock->Stroke * RearWheelTravel / FMath::Max(RearTravel, 1.f);
	}
	const float Position = FMath::Clamp(RearWheelTravel / RearTravel, 0.f, 1.f) * (ShockStrokeTable.Num() - 1);
	const int32 Below = FMath::Min(FMath::FloorToInt(Position), ShockStrokeTable.Num() - 2);
	return FMath::Lerp(ShockStrokeTable[Below], ShockStrokeTable[Below + 1], Position - Below);
}

namespace
{
	/** How fast the shock shortens per cm of rear wheel travel, here. */
	float ShockRatio(const ARidgeBikeAssembly& Bike, float RearWheelTravel)
	{
		const float Low = FMath::Clamp(RearWheelTravel - 0.1f, 0.f, Bike.RearTravel - 0.2f);
		return (Bike.ShockStrokeAt(Low + 0.2f) - Bike.ShockStrokeAt(Low)) / 0.2f;
	}

	/** A rubber bump stop over the last 8% of the travel (N for cm of travel used). */
	float BumpStop(float TravelUsed, float Travel)
	{
		const float Into = TravelUsed - 0.92f * Travel;
		return Into > 0.f ? 1500.f * Into + 6000.f * Into * Into : 0.f;
	}
}

float ARidgeBikeAssembly::EndMass(bool bFront) const
{
	return (RiderMass + SprungBikeMass) * (bFront ? FrontWeightShare : 1.f - FrontWeightShare);
}

float ARidgeBikeAssembly::WheelSpringForce(bool bFront, float TravelUsed) const
{
	TravelUsed = FMath::Max(TravelUsed, 0.f);
	if (bFront)
	{
		return Fork->SpringRate * 10.f * TravelUsed + BumpStop(TravelUsed, Fork->Travel);
	}
	// At the shock: a coil is linear; air ramps up as its chamber squeezes, less the negative chamber's pull at the start.
	const float Stroke = FMath::Min(ShockStrokeAt(TravelUsed), Shock->Stroke);
	float AtShock;
	if (ShockType == ERidgeShockType::Air)
	{
		const float PistonForce = Shock->AirPressure * 6894.76f * Shock->AirPistonArea * 1e-4f;
		const float Chamber = Shock->AirChamberLength;
		constexpr float Negative = 4.f;
		AtShock = PistonForce * (Chamber / FMath::Max(Chamber - Stroke, 0.5f) - Negative / (Negative + Stroke));
	}
	else
	{
		AtShock = Shock->CoilSpringRate * 0.175127f * 10.f * Stroke;
	}
	return AtShock * ShockRatio(*this, TravelUsed) + BumpStop(TravelUsed, RearTravel);
}

float ARidgeBikeAssembly::WheelDampingForce(bool bFront, float TravelUsed, float CompressionSpeed) const
{
	if (bFront)
	{
		return (CompressionSpeed > 0.f ? Fork->CompressionDamping : Fork->ReboundDamping) * CompressionSpeed;
	}
	const float Ratio = ShockRatio(*this, TravelUsed);
	return (CompressionSpeed > 0.f ? Shock->CompressionDamping : Shock->ReboundDamping) * Ratio * Ratio * CompressionSpeed;
}

float ARidgeBikeAssembly::StaticSag(bool bFront) const
{
	const float Weight = EndMass(bFront) * 9.81f;
	float Low = 0.f;
	float High = bFront ? Fork->Travel : RearTravel;
	for (int32 Step = 0; Step < 40; ++Step)
	{
		const float Mid = 0.5f * (Low + High);
		(WheelSpringForce(bFront, Mid) < Weight ? Low : High) = Mid;
	}
	return 0.5f * (Low + High);
}

void ARidgeBikeAssembly::ResetSuspension()
{
	for (int32 End = 0; End < 2; ++End)
	{
		const float Sag = StaticSag(End == 0);
		Ends[End].BodyHeight = -0.01f * Sag;
		Ends[End].BodySpeed = 0.f;
		Ends[End].LastGround = 0.f;
		Ends[End].Travel = Sag;
	}
}

void ARidgeBikeAssembly::StepSuspension(float DeltaSeconds, float GroundFront, float GroundRear)
{
	if (DeltaSeconds <= 0.f)
	{
		return;
	}
	DeltaSeconds = FMath::Min(DeltaSeconds, 0.1f);
	// Each end: the wheel stays on the ground (the tyre is taken as stiff), the body above it is pushed up by the
	// spring and damper and pulled down by its weight. Small steps keep the stiff bump stop steady.
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(DeltaSeconds * 1000.f));
	const float Step = DeltaSeconds / Steps;
	const float Ground[2] = { 0.01f * GroundFront, 0.01f * GroundRear };
	for (int32 End = 0; End < 2; ++End)
	{
		const bool bFront = End == 0;
		FSuspensionEnd& Each = Ends[End];
		const float Travel = 0.01f * (bFront ? Fork->Travel : RearTravel);
		const float Mass = EndMass(bFront);
		const float GroundSpeed = (Ground[End] - Each.LastGround) / DeltaSeconds;
		for (int32 Sub = 1; Sub <= Steps; ++Sub)
		{
			const float GroundNow = FMath::Lerp(Each.LastGround, Ground[End], static_cast<float>(Sub) / Steps);
			const float Used = GroundNow - Each.BodyHeight;
			float Push = 0.f;
			if (Used > 0.f)
			{
				// The wheel is on the ground: spring plus damper (which only pushes while the wheel is down).
				Push = FMath::Max(WheelSpringForce(bFront, 100.f * Used) + WheelDampingForce(bFront, 100.f * Used, GroundSpeed - Each.BodySpeed), 0.f);
			}
			Each.BodySpeed += (Push / Mass - 9.81f) * Step;
			Each.BodyHeight += Each.BodySpeed * Step;
			// Fully bottomed out: the frame can't go any lower than the wheel lets it.
			if (GroundNow - Each.BodyHeight > Travel)
			{
				Each.BodyHeight = GroundNow - Travel;
				Each.BodySpeed = FMath::Max(Each.BodySpeed, GroundSpeed);
			}
		}
		Each.LastGround = Ground[End];
		Each.Travel = 100.f * FMath::Clamp(Ground[End] - Each.BodyHeight, 0.f, Travel);
	}
}

float ARidgeBikeAssembly::GetBrakeTorque(bool bFront) const
{
	// Two pads, one each side of the rotor, grip it a centimetre in from its edge.
	const URidgeRotor* Rotor = GetRotor(bFront);
	if (!Rotor->IsOnBike())
	{
		return 0.f;   // nothing for the pads to grip
	}
	const float PadRadius = 0.01f * (0.5f * Rotor->Diameter - 0.5f * Rotor->TrackWidth);
	const URidgeBrakeLever* Lever = GetBrakeLever(bFront);
	// Without the lever or its hose there is nothing to push the oil to the caliper.
	if (!Lever->IsOnBike() || !GetBrakeHose(bFront)->IsOnBike())
	{
		return 0.f;
	}
	return 2.f * Lever->PadFriction * Lever->GetClampForce() * PadRadius;
}

float ARidgeBikeAssembly::BrakeWheel(bool bFront, float Speed, float DeltaSeconds) const
{
	const float Slowing = FMath::RadiansToDegrees(GetBrakeTorque(bFront) / FMath::Max(GetWheelPart(bFront)->Inertia, 0.01f)) * DeltaSeconds;
	return Speed > 0.f ? FMath::Max(Speed - Slowing, 0.f) : FMath::Min(Speed + Slowing, 0.f);
}

void ARidgeBikeAssembly::BuildSprockets()
{
	// Our own chainring, cogs and jockey wheels, sized to the chain. They hang on the parts that turn them (so they
	// belong to those parts), and UpdateChain turns each so the chain's rollers sit in its valleys.
	auto Make = [this](USceneComponent* Parent, int32 Teeth, float Thickness, float InnerRadius, UMaterialInterface* Paint)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->SetStaticMesh(RidgeMakeSprocketMesh(Teeth, Thickness, InnerRadius));
		Part->SetupAttachment(Parent);
		MakeVisualOnly(Part);
		Part->SetMaterial(0, Paint);
		Part->RegisterComponent();
		ReferenceParts.Add(Part);
		return Part;
	};
	OurChainring = Make(Crankset, Crankset->ChainringTeeth, 0.22f, 2.2f, DarkMaterial);
	for (URidgeRotor* Rotor : { FrontRotor.Get(), RearRotor.Get() })
	{
		UStaticMeshComponent* Disc = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Disc->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Disc->SetStaticMesh(RidgeMakeRotorMesh(Rotor->Diameter, Rotor->TrackWidth, Rotor->Thickness, Rotor->Arms));
		Disc->SetupAttachment(Rotor);
		MakeVisualOnly(Disc);
		Disc->SetMaterial(0, MetalMaterial);
		Disc->RegisterComponent();
		HoseVisuals.Add(Disc);
	}
	OurCogs.Reset();
	for (const int32 Teeth : Cassette->CogTeeth)
	{
		OurCogs.Add(Make(Cassette, Teeth, 0.18f, FMath::Max(0.5f * URidgeChain::Pitch / FMath::Sin(PI / Teeth) - 1.2f, 1.75f), MetalMaterial));
	}
	OurUpperPulley = Make(UpperPulley, Derailleur->PulleyTeeth, 0.25f, 0.5f, DarkMaterial);
	// The cage: a plate each side of the pulleys, round each pulley's teeth and a little narrower between them.
	const float PulleyTip = 0.5f * URidgeChain::Pitch / FMath::Sin(PI / FMath::Max(Derailleur->PulleyTeeth, 6)) + 0.55f;
	UStaticMesh* Plate = RidgeMakeCagePlateMesh(LowerPulley->GetRelativeLocation().Size(), 2.f * PulleyTip, 1.5f * PulleyTip, 0.15f);
	OurCagePlates.Reset();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->SetStaticMesh(Plate);
		Part->SetupAttachment(DerailleurCage);
		MakeVisualOnly(Part);
		Part->SetMaterial(0, DarkMaterial);
		Part->RegisterComponent();
		ReferenceParts.Add(Part);
		OurCagePlates.Add(Part);
	}
	OurLowerPulley = Make(LowerPulley, Derailleur->PulleyTeeth, 0.25f, 0.5f, DarkMaterial);
}

void ARidgeBikeAssembly::SeatSprockets(const FChainPath& Path, const TArray<FVector>& Pins, const TArray<int32>& CircleOf, float RingY, float CogY)
{
	// Turn each sprocket so a valley sits under the first pin on it (the teeth repeat, so this is the same as turning it
	// with the chain). All the cogs turn together.
	float Angle[4] = {};
	for (int32 Circle = 0; Circle < 4; ++Circle)
	{
		const int32 Pin = CircleOf.IndexOfByKey(Circle);
		if (Pin != INDEX_NONE)
		{
			const FVector From = Pins[Pin] - Path.Centre[Circle];
			Angle[Circle] = FMath::RadiansToDegrees(FMath::Atan2(From.Z, From.X));
		}
	}
	const FTransform Bike = GetActorTransform();
	auto Seat = [&Bike](UStaticMeshComponent* Part, const FVector& Centre, float Degrees)
	{
		if (IsValid(Part))
		{
			Part->SetWorldTransform(FTransform(FRotator(Degrees, 0.f, 0.f), Centre) * Bike);
		}
	};
	Seat(OurChainring, Path.Centre[0] + FVector(0.f, RingY, 0.f), Angle[0]);
	Seat(OurLowerPulley, Path.Centre[1] + FVector(0.f, CogY, 0.f), Angle[1]);
	Seat(OurUpperPulley, Path.Centre[2] + FVector(0.f, CogY, 0.f), Angle[2]);
	const FVector Between = Path.Centre[1] - Path.Centre[2];
	const float CageTurn = FMath::RadiansToDegrees(FMath::Atan2(Between.Z, Between.X));
	for (int32 Side = 0; Side < OurCagePlates.Num(); ++Side)
	{
		Seat(OurCagePlates[Side], 0.5f * (Path.Centre[1] + Path.Centre[2]) + FVector(0.f, CogY + (Side == 0 ? -CagePlateOffset : CagePlateOffset), 0.f), CageTurn);
	}
	const int32 Cogs = OurCogs.Num();
	for (int32 Cog = 0; Cog < Cogs; ++Cog)
	{
		const float Offset = FMath::Lerp(Cassette->SmallCogOffset, Cassette->BigCogOffset, Cogs > 1 ? static_cast<float>(Cog) / (Cogs - 1) : 0.f);
		Seat(OurCogs[Cog], Path.Centre[3] + FVector(0.f, Offset, 0.f), Angle[3]);
	}
}

void ARidgeBikeAssembly::BuildHoses()
{
	// Each hose's visible tube and its two fittings, hung on the hose part; then fit it along its route as it is now.
	for (URidgeBrakeHose* Hose : { FrontHose.Get(), RearHose.Get() })
	{
		UProceduralMeshComponent* Tube = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
		Tube->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Tube->SetupAttachment(Hose);
		Tube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tube->RegisterComponent();
		Tube->SetMaterial(0, DarkMaterial);
		UStaticMeshComponent* Fittings[2];
		for (UStaticMeshComponent*& Fitting : Fittings)
		{
			Fitting = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			Fitting->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			Fitting->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
			Fitting->SetupAttachment(Hose);
			MakeVisualOnly(Fitting);
			Fitting->SetMaterial(0, MetalMaterial);
			Fitting->RegisterComponent();
			HoseVisuals.Add(Fitting);
		}
		HoseVisuals.Add(Tube);
		Hose->SetVisuals(Tube, Fittings[0], Fittings[1]);
		Hose->Fit(HoseRoute(Hose == FrontHose));
	}
}

TArray<URidgeBrakeHose::FRoutePoint> ARidgeBikeAssembly::HoseRoute(bool bFront) const
{
	TArray<URidgeBrakeHose::FRoutePoint> Route;
	const TArray<TObjectPtr<UStaticMeshComponent>>& Calipers = bFront ? FrontCalipers : RearCalipers;
	URidgeBrakeLever* Lever = GetBrakeLever(bFront);
	if (Calipers.Num() == 0 || !Lever)
	{
		return Route;
	}
	const FTransform Bike = GetActorTransform();
	auto Add = [&Route](const FVector& World, USceneComponent* Holder = nullptr, bool bEnters = false, bool bLeaves = false)
	{
		URidgeBrakeHose::FRoutePoint Point;
		Point.World = World;
		Point.Holder = Holder;
		Point.bEntersFrame = bEnters;
		Point.bLeavesFrame = bLeaves;
		Route.Add(Point);
	};

	// It leaves the lever's master cylinder (just inboard of the blade's pivot) heading forward and down...
	const FTransform LeverFrame = Lever->GetComponentTransform();
	const float Inboard = Lever->GetRelativeLocation().Y > 0.f ? -1.f : 1.f;
	Add(LeverFrame.TransformPosition(FVector(0.5f, 2.f * Inboard, -0.8f)), Lever);
	Add(LeverFrame.TransformPosition(FVector(5.f, 3.f * Inboard, -6.f)));

	// ...and bolts into the top of the caliper.
	FBox Caliper(ForceInit);
	for (const UStaticMeshComponent* Part : Calipers)
	{
		Caliper += Part->Bounds.GetBox();
	}
	const FVector Entry(Caliper.GetCenter().X, Caliper.GetCenter().Y, Caliper.Max.Z);
	const FVector Up = Bike.GetUnitAxis(EAxis::Z);
	const FVector Back = -Bike.GetUnitAxis(EAxis::X);

	if (bFront)
	{
		// Front: a loop in front of the bars, then a clip on the back of the fork lower, so it slides with the lower.
		const FVector Axis = HeadAxis->GetUpVector();
		const FVector Guide = Entry + Axis * 16.f + Back * 1.5f;
		Add(0.5f * (LeverFrame.TransformPosition(FVector(5.f, 3.f * Inboard, -6.f)) + Guide) - Back * 7.f);
		Add(Guide, ForkSlider);
	}
	else
	{
		// Rear: into the frame through a port on the down tube's left side just behind the head tube, inside down to
		// the bottom bracket, out of a port there, then clipped along the rear triangle's lower stay.
		const FVector HeadTop = HeadTubeTop();
		const FVector HeadBottom = HeadTop - HeadAxisTransform().GetRotation().GetUpVector() * HeadTubeLength * FrameScale;
		constexpr float PortSide = -3.f;
		// A loop ahead of the head tube gives the bars room to turn.
		Add(Bike.TransformPosition(HeadTop + FVector(9.f, -6.f, 1.f)));
		Add(Bike.TransformPosition(FMath::Lerp(HeadBottom, FVector::ZeroVector, 0.12f) + FVector(0.f, PortSide, 0.f)), BottomBracket, true, false);
		Add(Bike.TransformPosition(FVector(-5.f, PortSide - 1.f, 8.f)), BottomBracket, false, true);
		// A little slack loop under the main pivot, so the rear end can swing up without pulling the hose tight.
		Add(Bike.TransformPosition(FVector(-10.f, PortSide - 4.f, -3.f)));
		const FTransform Stay = Swingarm->GetComponentTransform();
		const FVector Axle = RearWheelPart->GetRelativeLocation();
		Add(Stay.TransformPosition(0.3f * Axle + FVector(0.f, PortSide - 3.f, 4.f)), Swingarm);
		Add(Stay.TransformPosition(0.65f * Axle + FVector(0.f, PortSide - 3.5f, 4.f)), Swingarm);
	}
	Add(Entry + Up * 4.f + Back * 1.f);
	Add(Entry, Calipers[0]);
	return Route;
}

void ARidgeBikeAssembly::SettleHoses()
{
	for (URidgeBrakeHose* Hose : { FrontHose.Get(), RearHose.Get() })
	{
		Hose->Settle();
	}
}

void ARidgeBikeAssembly::Rebuild()
{
	// Any part swapped for another product takes its specs first; then the whole bike is built round the parts.
	TArray<URidgePart*> Parts;
	GetComponents<URidgePart>(Parts);
	for (URidgePart* Part : Parts)
	{
		Part->ApplyModel();
	}
	RestoreDesignedAttachments();
	PrepareWheels();
	PlacePivots();
	FindLinkageRange();
	BuildLeverage();
	ResetSuspension();
	MakePaints();
	BuildReferenceParts();
	BuildAirShock();
	BuildChain();
	ShowShockType();
	UpdatePose();
	ShowFittedParts();
}

bool ARidgeBikeAssembly::SwapPart(URidgePart* Part, FName NewModel)
{
	if (!Part || Part->GetOwner() != this || !Part->SetModel(NewModel))
	{
		return false;
	}
	Rebuild();
	return true;
}

void ARidgeBikeAssembly::SetPartFitted(URidgePart* Part, bool bFitted)
{
	if (Part && Part->GetOwner() == this)
	{
		Part->bFitted = bFitted;
		ShowFittedParts();
		if (bFitted)
		{
			// Back on: rebuild, so everything that was hidden for its own reasons (the shock type not in use...) is again.
			Rebuild();
		}
	}
}

void ARidgeBikeAssembly::ShowFittedParts()
{
	// A part taken off takes everything fitted to it with it: hide every piece below it, and the wheels hanging there.
	static const FName HiddenTag(TEXT("RidgeOffTheBike"));
	TArray<URidgePart*> Parts;
	GetComponents<URidgePart>(Parts);
	TArray<USceneComponent*> Below;
	for (URidgePart* Part : Parts)
	{
		const bool bShow = Part->IsOnBike();
		Below.Reset();
		Part->GetChildrenComponents(true, Below);
		for (USceneComponent* Each : Below)
		{
			if (UPrimitiveComponent* Piece = Cast<UPrimitiveComponent>(Each))
			{
				if (!bShow && !Piece->ComponentHasTag(HiddenTag))
				{
					Piece->ComponentTags.Add(HiddenTag);
					Piece->SetVisibility(false);
					Piece->SetHiddenInGame(true);
				}
				else if (bShow && Piece->ComponentHasTag(HiddenTag) && IsPartShown(Piece))
				{
					Piece->ComponentTags.Remove(HiddenTag);
					Piece->SetVisibility(true);
					Piece->SetHiddenInGame(false);
				}
			}
			if (UChildActorComponent* Holder = Cast<UChildActorComponent>(Each))
			{
				if (AActor* Child = Holder->GetChildActor())
				{
					Child->SetActorHiddenInGame(!bShow);
#if WITH_EDITOR
					Child->SetIsTemporarilyHiddenInEditor(!bShow);
#endif
				}
			}
		}
	}
	// The model's wheel parts hang on the wheels' spinning parts, which belong to the wheel actors hidden above.
}

bool ARidgeBikeAssembly::IsPartShown(const USceneComponent* Piece) const
{
	// Shown again only if no part it hangs from is still off the bike.
	for (const USceneComponent* Each = Piece; Each; Each = Each->GetAttachParent())
	{
		if (const URidgePart* Part = Cast<URidgePart>(Each))
		{
			return Part->IsOnBike();
		}
	}
	return true;
}

void ARidgeBikeAssembly::SpinRotors()
{
	// Each rotor turns with its wheel, the way the wheel's own spinning part does.
	if (const ARidgeWheel* Wheel = GetFrontWheel())
	{
		FrontRotor->SetRelativeRotation(FRotator(-Wheel->GetSpinAngle(), 0.f, 0.f));
	}
	if (const ARidgeWheel* Wheel = GetRearWheel())
	{
		RearRotor->SetRelativeRotation(FRotator(-Wheel->GetSpinAngle(), 0.f, 0.f));
	}
}
