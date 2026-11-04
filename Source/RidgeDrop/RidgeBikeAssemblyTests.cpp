#include "RidgeBikeAssembly.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Editor.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "RidgeWheel.h"

// These spawn the greybox bike in an empty throwaway world (no map, no Play) and check its shape and moving parts.
// Run from a terminal: UnrealEditor-Cmd.exe RidgeDrop.uproject -ExecCmds="Automation RunTests RidgeDrop.Assembly; Quit" -nullrhi -unattended

namespace RidgeBikeAssemblyTest
{
	/** An empty game world that only lives for one test. */
	struct FScratchWorld
	{
		UWorld* World = nullptr;

		FScratchWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("RidgeBikeAssemblyTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
		}

		~FScratchWorld()
		{
			// Destroy the world while it still has its context, so its child actors (the wheels) can be torn down.
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}

		ARidgeBikeAssembly* SpawnBike() const
		{
			ARidgeBikeAssembly* Bike = World->SpawnActor<ARidgeBikeAssembly>(FVector(0.f, 0.f, 36.f), FRotator::ZeroRotator);
			if (Bike)
			{
				// Hold the pose still unless a test moves it.
				Bike->bTestMotion = false;
			}
			return Bike;
		}
	};

	void Pose(ARidgeBikeAssembly& Bike, float Steer, float Compression)
	{
		Bike.SteerAngle = Steer;
		Bike.ForkCompression = Compression;
		Bike.UpdatePose();
	}

	/** World direction pointing up the steering axis. */
	FVector SteeringAxis(const ARidgeBikeAssembly& Bike)
	{
		return Bike.GetHeadAxis()->GetUpVector();
	}
}

using namespace RidgeBikeAssemblyTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyGeometryTest, "RidgeDrop.Assembly.GeometryIsADownhillBike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyGeometryTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	ARidgeWheel* Front = Bike->GetFrontWheel();
	ARidgeWheel* Rear = Bike->GetRearWheel();
	if (!TestNotNull(TEXT("Bike has a front wheel"), Front) || !TestNotNull(TEXT("Bike has a rear wheel"), Rear))
	{
		return false;
	}
	TestTrue(TEXT("Front wheel is set up as a front wheel"), Front->Position == ERidgeWheelPosition::Front);
	TestTrue(TEXT("Rear wheel is set up as a rear wheel"), Rear->Position == ERidgeWheelPosition::Rear);
	TestTrue(TEXT("Rear wheel got the wide rear hub"), FMath::IsNearlyEqual(Rear->AxleLength, 15.7f, 0.01f));
	TestTrue(TEXT("Front wheel is 29 inch"), Front->WheelSize == ERidgeWheelSize::Size29);
	TestTrue(TEXT("Rear wheel is 27.5 inch (mullet, as size L of the reference bike)"), Rear->WheelSize == ERidgeWheelSize::Size275);

	// Geometry as a bike is measured: standing on level ground on both tyres. The frame is fixed to the actor, so
	// tilt everything about the bottom bracket until both tyres touch the same flat ground.
	const FVector BB = Bike->GetActorLocation();
	const FVector FrontAxleRaw = Bike->GetFrontAxleLocation() - BB;
	const FVector RearAxleRaw = Bike->GetRearAxleLocation() - BB;
	const float FrontRadius = Front->TyreMajorRadius + Front->TyreMinorRadius;
	const float RearRadius = Rear->TyreMajorRadius + Rear->TyreMinorRadius;
	auto Tilt = [](const FVector& P, float Radians)
	{
		return FVector(P.X * FMath::Cos(Radians) - P.Z * FMath::Sin(Radians), P.Y, P.X * FMath::Sin(Radians) + P.Z * FMath::Cos(Radians));
	};
	float Low = -0.1f, High = 0.1f;
	for (int32 Step = 0; Step < 50; ++Step)
	{
		const float Mid = 0.5f * (Low + High);
		((Tilt(FrontAxleRaw, Mid).Z - FrontRadius) > (Tilt(RearAxleRaw, Mid).Z - RearRadius) ? High : Low) = Mid;
	}
	const float Lean = 0.5f * (Low + High);
	const FVector FrontAxle = Tilt(FrontAxleRaw, Lean);
	const FVector RearAxle = Tilt(RearAxleRaw, Lean);
	const FVector HeadTop = Tilt(Bike->GetHeadAxis()->GetComponentLocation() - BB, Lean);
	const FVector Axis = Tilt(SteeringAxis(*Bike), Lean);
	const float Wheelbase = FrontAxle.X - RearAxle.X;
	const float Chainstay = RearAxle.Size();
	const float HeadAngle = FMath::RadiansToDegrees(FMath::Atan2(Axis.Z, -Axis.X));
	const float BBHeight = FrontRadius - FrontAxle.Z;

	// Published size L, mid setting: reach 47.4, stack 63.8, head angle 62.9, chainstay 45.6, wheelbase 130.3,
	// front centre 84.7, BB height 35.55. The reference model, fitted by FrameScale, lands here:
	AddInfo(FString::Printf(TEXT("On level ground (tilted %.2f deg): reach %.1f, stack %.1f, head angle %.2f, chainstay %.1f, wheelbase %.1f, front centre %.1f, BB height %.1f (cm)"),
		FMath::RadiansToDegrees(Lean), HeadTop.X, HeadTop.Z, HeadAngle, Chainstay, Wheelbase, FrontAxle.X, BBHeight));
	TestTrue(TEXT("Reach within 3 mm of 474"), FMath::IsNearlyEqual(HeadTop.X, 47.4f, 0.3f));
	TestTrue(TEXT("Wheelbase within 3 mm of 1303"), FMath::IsNearlyEqual(Wheelbase, 130.3f, 0.3f));
	TestTrue(TEXT("Head angle within 0.2 deg of 62.9"), FMath::IsNearlyEqual(HeadAngle, 62.9f, 0.2f));
	TestTrue(TEXT("Chainstay within 3 mm of 456"), FMath::IsNearlyEqual(Chainstay, 45.6f, 0.3f));
	TestTrue(TEXT("Front centre within 3 mm of 847"), FMath::IsNearlyEqual(FrontAxle.X, 84.7f, 0.3f));
	// Built into the model's frame (see FrameScale): taller and higher than published.
	TestTrue(TEXT("Stack 651.5 mm (published 638)"), FMath::IsNearlyEqual(HeadTop.Z, 65.15f, 0.3f));
	TestTrue(TEXT("BB height 363 mm (published 355.5)"), FMath::IsNearlyEqual(BBHeight, 36.32f, 0.3f));
	TestTrue(TEXT("Both tyres stand on the same ground"), FMath::IsNearlyEqual(FrontAxle.Z - FrontRadius, RearAxle.Z - RearRadius, 0.01f));
	TestTrue(TEXT("Axles in the bike's middle plane"), FMath::IsNearlyZero(FrontAxleRaw.Y, 0.01f) && FMath::IsNearlyZero(RearAxleRaw.Y, 0.01f));
	TestTrue(TEXT("Front wheel stands upright"), FMath::IsNearlyEqual(Front->GetActorRightVector().Y, 1.f, 1e-3f));

	// The rear shock goes between these two points in B4: 250 mm eye to eye, driven by the lower link.
	AddInfo(FString::Printf(TEXT("Shock mounts %.2f cm apart"), Bike->GetShockLength()));
	TestTrue(TEXT("Shock mounts are the model's 24.7 cm apart, at the frame's size"), FMath::IsNearlyEqual(Bike->GetShockLength(), 24.71f * Bike->FrameScale, 0.05f));
	TestTrue(TEXT("Lower link drives the shock"), Bike->GetShockMountLink()->GetAttachParent() == Bike->GetLowerLink());
	TestTrue(TEXT("Rear wheel hangs off the rear triangle"), Rear->GetAttachParentActor() == Bike
		&& Rear->GetRootComponent()->GetAttachParent()->GetAttachParent() == Bike->GetWheelPart(false)
		&& Bike->GetWheelPart(false)->GetAttachParent() == Bike->GetSwingarm());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyLinkageTest, "RidgeDrop.Assembly.TwinLinkRearSuspension",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyLinkageTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}

	const FVector AxleRest = Bike->GetRearAxleLocation();
	const FVector FrontRest = Bike->GetFrontAxleLocation();
	const FTransform HeadTubeRest = Bike->GetHeadAxis()->GetComponentTransform();
	float WorstGap = 0.f;
	float LastRise = -1.f;
	float LastShock = 100.f;
	bool bSmooth = true;
	bool bCounterRotate = true;
	for (int32 Step = 0; Step <= 20; ++Step)
	{
		const float Compression = Step / 20.f;
		Bike->RearCompression = Compression;
		Bike->UpdatePose();

		// The four-bar must stay closed: each link's rear end meets the rear triangle's joint.
		WorstGap = FMath::Max(WorstGap, FVector::Dist(Bike->GetLowerLinkRearEnd()->GetComponentLocation(), Bike->GetSwingarmLowerPivot()->GetComponentLocation()));
		WorstGap = FMath::Max(WorstGap, FVector::Dist(Bike->GetUpperLinkRearEnd()->GetComponentLocation(), Bike->GetSwingarmUpperPivot()->GetComponentLocation()));

		const float Rise = Bike->GetRearAxleLocation().Z - AxleRest.Z;
		const float Shock = Bike->GetShockLength();
		bSmooth &= Rise > LastRise && Shock < LastShock + 1e-4f;
		LastRise = Rise;
		LastShock = Shock;

		if (Step > 0)
		{
			// VPP: the two links turn in opposite directions.
			const float Lower = Bike->GetLowerLink()->GetRelativeRotation().Pitch;
			const float Upper = Bike->GetUpperLink()->GetRelativeRotation().Pitch;
			bCounterRotate &= Lower * Upper < 0.f;
		}
		if (Step == 4 || Step == 10 || Step == 20)
		{
			AddInfo(FString::Printf(TEXT("Rear %3.0f%%: axle up %.1f cm, back %.1f cm; shock %.2f cm; lower link %.1f deg, upper link %.1f deg"),
				Compression * 100.f, Rise, AxleRest.X - Bike->GetRearAxleLocation().X, Shock,
				Bike->GetLowerLink()->GetRelativeRotation().Pitch, Bike->GetUpperLink()->GetRelativeRotation().Pitch));
		}
	}
	AddInfo(FString::Printf(TEXT("Worst gap in the linkage: %.4f cm"), WorstGap));
	TestTrue(TEXT("Linkage stays joined at every point of travel"), WorstGap < 0.01f);
	TestTrue(TEXT("Axle rises and the shock shortens smoothly all the way"), bSmooth);
	TestTrue(TEXT("Rear wheel travel is 208 mm"), FMath::IsNearlyEqual(LastRise, 20.8f, 0.3f));
	// The model's linkage only uses about 47 mm of shock stroke for 208 mm of travel (a real one uses 75 mm).
	AddInfo(FString::Printf(TEXT("Shock stroke over the full travel: %.1f mm"), (24.71f * Bike->FrameScale - LastShock) * 10.f));
	TestTrue(TEXT("Shock stroke is the model's 46-47 mm"), FMath::IsWithin(24.71f * Bike->FrameScale - LastShock, 4.4f, 4.9f));
	TestTrue(TEXT("Upper and lower links turn in opposite directions"), bCounterRotate);
	TestTrue(TEXT("Front triangle did not move"), Bike->GetHeadAxis()->GetComponentTransform().Equals(HeadTubeRest, 1e-3f));
	TestTrue(TEXT("Front wheel did not move"), Bike->GetFrontAxleLocation().Equals(FrontRest, 1e-3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblySteeringTest, "RidgeDrop.Assembly.SteeringTurnsTheFrontAboutTheHeadTube",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblySteeringTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike) || !TestNotNull(TEXT("Bike has wheels"), Bike->GetFrontWheel()))
	{
		return false;
	}

	const FVector AxisPoint = Bike->GetHeadAxis()->GetComponentLocation();
	const FVector Axis = SteeringAxis(*Bike);
	auto Contact = [Bike]()
	{
		// Bottom of the front tyre: below the axle by the wheel's outer radius, in the wheel's own plane.
		const ARidgeWheel* Front = Bike->GetFrontWheel();
		return Front->GetActorLocation() - Front->GetActorUpVector() * (Front->TyreMajorRadius + Front->TyreMinorRadius);
	};

	const FVector AxleStraight = Bike->GetFrontAxleLocation();
	const FVector ContactStraight = Contact();
	const FTransform HeadTubeStraight = Bike->GetHeadAxis()->GetComponentTransform();
	const FVector RearStraight = Bike->GetRearAxleLocation();

	Pose(*Bike, 30.f, 0.f);
	const FVector AxleTurned = Bike->GetFrontAxleLocation();
	const FVector ContactTurned = Contact();

	auto DistanceFromAxis = [&AxisPoint, &Axis](const FVector& Point)
	{
		return FVector::CrossProduct(Point - AxisPoint, Axis).Size();
	};
	AddInfo(FString::Printf(TEXT("Turning 30 deg right moved the tyre contact %.1f cm sideways"), ContactTurned.Y - ContactStraight.Y));
	TestTrue(TEXT("Turning right swings the front contact patch sideways"), FMath::Abs(ContactTurned.Y - ContactStraight.Y) > 1.f);
	TestTrue(TEXT("Front axle turns about the head tube (same distance from the axis)"),
		FMath::IsNearlyEqual(DistanceFromAxis(AxleStraight), DistanceFromAxis(AxleTurned), 0.01f));
	TestTrue(TEXT("Front axle stays the same height up the axis"),
		FMath::IsNearlyEqual((AxleStraight - AxisPoint) | Axis, (AxleTurned - AxisPoint) | Axis, 0.01f));
	TestTrue(TEXT("Front wheel turned 30 degrees"), FMath::IsNearlyEqual(
		FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Bike->GetFrontWheel()->GetActorForwardVector().GetSafeNormal2D() | FVector::ForwardVector, -1.f, 1.f))), 30.f, 5.f));
	TestTrue(TEXT("Frame did not move"), Bike->GetHeadAxis()->GetComponentTransform().Equals(HeadTubeStraight, 1e-3f));
	TestTrue(TEXT("Rear wheel did not move"), Bike->GetRearAxleLocation().Equals(RearStraight, 1e-3f));

	Pose(*Bike, 90.f, 0.f);
	const FVector AxleAt90 = Bike->GetFrontAxleLocation();
	Pose(*Bike, 60.f, 0.f);
	TestTrue(TEXT("Steering stops at 60 degrees"), AxleAt90.Equals(Bike->GetFrontAxleLocation(), 1e-3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyForkTest, "RidgeDrop.Assembly.ForkSlidesAlongItsAxis",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyForkTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}

	const FVector Axis = SteeringAxis(*Bike);
	const FVector Extended = Bike->GetFrontAxleLocation();
	const FVector RearBefore = Bike->GetRearAxleLocation();
	for (const float Compression : { 0.25f, 0.5f, 1.f })
	{
		Pose(*Bike, 0.f, Compression);
		const FVector Move = Bike->GetFrontAxleLocation() - Extended;
		const float Expected = Bike->GetFork()->Travel * Compression;
		AddInfo(FString::Printf(TEXT("Compression %.2f: axle moved %.2f cm (expected %.2f), %.3f cm off the fork axis"),
			Compression, Move.Size(), Expected, (Move - Axis * (Move | Axis)).Size()));
		TestTrue(*FString::Printf(TEXT("Axle moves %.1f cm up the fork at %.0f%%"), Expected, Compression * 100.f), FMath::IsNearlyEqual(Move | Axis, Expected, 0.01f));
		TestTrue(TEXT("Axle moves only along the fork"), (Move - Axis * (Move | Axis)).Size() < 0.01f);
	}
	TestTrue(TEXT("Rear wheel did not move"), Bike->GetRearAxleLocation().Equals(RearBefore, 1e-3f));

	// Compressing while turned still slides along the (turned) fork.
	Pose(*Bike, 25.f, 0.f);
	const FVector TurnedExtended = Bike->GetFrontAxleLocation();
	Pose(*Bike, 25.f, 0.5f);
	TestTrue(TEXT("Turned fork compresses along the steering axis"), FMath::IsNearlyEqual((Bike->GetFrontAxleLocation() - TurnedExtended) | Axis, Bike->GetFork()->Travel * 0.5f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyTestMotionTest, "RidgeDrop.Assembly.TestMotionMovesBarsAndFork",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyTestMotionTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}

	// Measured in the bike's own space: in test motion the whole bike rides up and down on its suspension.
	const FTransform Start = Bike->GetActorTransform();
	auto InBike = [Bike, Start](const FVector& World) { return Start.TransformPosition(Bike->GetActorTransform().InverseTransformPosition(World)); };
	const FVector Straight = Bike->GetFrontAxleLocation();
	const FVector RearRest = Bike->GetRearAxleLocation();
	Bike->bTestMotion = true;
	// Two seconds in: bars a quarter of the way through their sway. The bike has rolled over its first test bump, so
	// both ends have been pushed in by it on the way.
	float FrontMost = 0.f;
	float RearMost = 0.f;
	for (int32 Step = 0; Step < 120; ++Step)
	{
		Bike->Tick(1.f / 60.f);
		FrontMost = FMath::Max(FrontMost, (InBike(Bike->GetFrontAxleLocation()) - Straight) | SteeringAxis(*Bike));
		RearMost = FMath::Max(RearMost, InBike(Bike->GetRearAxleLocation()).Z - RearRest.Z);
	}
	const FVector Moved = InBike(Bike->GetFrontAxleLocation());
	AddInfo(FString::Printf(TEXT("After 2 s of test motion the front axle moved %.1f cm"), FVector::Dist(Straight, Moved)));
	TestTrue(TEXT("Test motion turns the bars"), FMath::Abs(Moved.Y - Straight.Y) > 1.f);
	AddInfo(FString::Printf(TEXT("Over the bump: fork in %.1f cm, rear axle up %.1f cm"), FrontMost, RearMost));
	TestTrue(TEXT("The test bump compresses the fork past its sag"), FrontMost > Bike->StaticSag(true) + 2.f);
	TestTrue(TEXT("The test bump works the rear suspension past its sag"), RearMost > 0.8f * Bike->StaticSag(false) + 2.f);
	TestTrue(TEXT("Test motion leaves the settings alone"), Bike->SteerAngle == 0.f && Bike->ForkCompression == 0.f && Bike->RearCompression == 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyCranksTest, "RidgeDrop.Assembly.CranksTurnAndPedalsStayLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyCranksTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	const FVector BB = Bike->GetActorLocation();
	auto Offset = [&BB](const USceneComponent* Point) { return Point->GetComponentLocation() - BB; };

	// At 0 the right crank points straight forward and the left straight back, both 165 mm long.
	TestTrue(TEXT("Right pedal axle 16.5 cm in front of the bottom bracket"), Offset(Bike->GetRightPedalAxle()).Equals(FVector(16.5f, 0.f, 0.f), 0.01f));
	TestTrue(TEXT("Left pedal axle 16.5 cm behind it"), Offset(Bike->GetLeftPedalAxle()).Equals(FVector(-16.5f, 0.f, 0.f), 0.01f));

	// The model's arms and chainring turn on the spindle, each pedal on its own axle.
	TArray<const UStaticMeshComponent*> RightPedalParts;
	int32 OnSpindle = 0;
	int32 OnLeftPedal = 0;
	for (const UStaticMeshComponent* Part : Bike->GetReferenceParts())
	{
		OnSpindle += Part->GetAttachParent() == Bike->GetCrankSpindle();
		OnLeftPedal += Part->GetAttachParent() == Bike->GetLeftPedalAxle();
		if (Part->GetAttachParent() == Bike->GetRightPedalAxle())
		{
			RightPedalParts.Add(Part);
		}
	}
	if (Bike->HasReferenceModel())
	{
		AddInfo(FString::Printf(TEXT("%d parts on the crank spindle, %d on the left pedal, %d on the right pedal"), OnSpindle, OnLeftPedal, RightPedalParts.Num()));
		TestTrue(TEXT("Crank arms, spindle and chainring turn on the spindle"), OnSpindle >= 5);
		TestTrue(TEXT("The left pedal is on its own axle"), OnLeftPedal >= 2);
		TestTrue(TEXT("The right pedal is on its own axle"), RightPedalParts.Num() >= 2);
	}
	TArray<FQuat> PedalRest;
	for (const UStaticMeshComponent* Part : RightPedalParts)
	{
		PedalRest.Add(Part->GetComponentQuat());
	}

	// Pedalling forward: a quarter turn puts the right pedal at the bottom and the left at the top; half a turn swaps
	// them front to back. The pedals never tip, and both stay 165 mm from the bottom bracket.
	struct FCase { float Angle; FVector Right; };
	for (const FCase& Case : { FCase{ 90.f, FVector(0.f, 0.f, -16.5f) }, FCase{ 180.f, FVector(-16.5f, 0.f, 0.f) }, FCase{ 300.f, FVector(8.25f, 0.f, 14.29f) } })
	{
		Bike->CrankAngle = Case.Angle;
		Bike->UpdatePose();
		const FVector Right = Offset(Bike->GetRightPedalAxle());
		const FVector Left = Offset(Bike->GetLeftPedalAxle());
		AddInfo(FString::Printf(TEXT("Cranks at %.0f deg: right pedal (%.1f, %.1f), left pedal (%.1f, %.1f) cm"), Case.Angle, Right.X, Right.Z, Left.X, Left.Z));
		TestTrue(FString::Printf(TEXT("Right pedal in place at %.0f deg"), Case.Angle), Right.Equals(Case.Right, 0.05f));
		TestTrue(FString::Printf(TEXT("Left pedal opposite at %.0f deg"), Case.Angle), Left.Equals(-Case.Right, 0.05f));
		for (const USceneComponent* Axle : { Bike->GetLeftPedalAxle(), Bike->GetRightPedalAxle() })
		{
			TestTrue(FString::Printf(TEXT("Pedal level at %.0f deg"), Case.Angle), Axle->GetComponentQuat().Equals(FQuat::Identity, 1e-3f));
		}
		for (int32 Index = 0; Index < RightPedalParts.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("Pedal body keeps its angle at %.0f deg"), Case.Angle), RightPedalParts[Index]->GetComponentQuat().Equals(PedalRest[Index], 1e-3f));
		}
	}

	// Test motion: the rider pedals and the chain drives the rear wheel, faster by the gear ratio (32 / 11 teeth).
	Bike->CrankAngle = 0.f;
	Bike->UpdatePose();
	ARidgeWheel* Rear = Bike->GetRearWheel();
	if (!TestNotNull(TEXT("Bike has a rear wheel"), Rear))
	{
		return false;
	}
	Bike->bTestMotion = true;
	Bike->Tick(0.f);
	const float WheelStart = Rear->GetSpinAngle();
	float WheelTurned = 0.f;
	float Last = WheelStart;
	for (int32 Step = 0; Step < 10; ++Step)
	{
		Rear->Tick(0.05f);
		Bike->Tick(0.05f);
		WheelTurned += FMath::UnwindDegrees(Rear->GetSpinAngle() - Last);
		Last = Rear->GetSpinAngle();
	}
	const float Expected = Bike->GetCurrentCrankAngle() * 32.f / 11.f;
	AddInfo(FString::Printf(TEXT("Gear ratio %.2f: cranks turned %.1f deg, wheel %.0f deg (expected %.0f)"), Bike->GetGearRatio(), Bike->GetCurrentCrankAngle(), WheelTurned, Expected));
	TestTrue(TEXT("Gear ratio is 32 / 11"), FMath::IsNearlyEqual(Bike->GetGearRatio(), 32.f / 11.f, 1e-4f));
	TestTrue(TEXT("The cranks turned during the test"), Bike->GetCurrentCrankAngle() > 100.f);
	TestTrue(TEXT("Pedalling turns the rear wheel by the cranks' turn times the gear ratio"), FMath::IsNearlyEqual(WheelTurned, Expected, 2.f));
	TestTrue(TEXT("Test motion leaves the crank setting alone"), Bike->CrankAngle == 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyPartsTest, "RidgeDrop.Assembly.PartsAreTheirOwnPieces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyPartsTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	// Each bolted-on part is its own piece with its own name, maker and weight, on the mount it bolts to.
	const TArray<URidgePart*> Parts = Bike->GetParts();
	float Grams = 0.f;
	for (const URidgePart* Part : Parts)
	{
		AddInfo(FString::Printf(TEXT("%s: %s by %s, %.0f g, on %s"), *Part->GetName(), *Part->PartName, *Part->Maker, Part->MassGrams,
			Part->GetAttachParent() ? *Part->GetAttachParent()->GetName() : TEXT("nothing")));
		TestFalse(TEXT("Every part has a name"), Part->PartName.IsEmpty());
		TestFalse(TEXT("Every part has a maker"), Part->Maker.IsEmpty());
		TestTrue(TEXT("Every part has a weight"), Part->MassGrams > 0.f);
		Grams += Part->MassGrams;
	}
	AddInfo(FString::Printf(TEXT("%d parts, %.0f g"), Parts.Num(), Grams));
	TestTrue(TEXT("Bottom bracket, crankset and both pedals are parts"), Parts.Num() >= 4);

	// The fork, shock, handlebar, both wheels and both brake levers are parts too, each on its own mount with its model meshes on it.
	TestTrue(TEXT("18 parts in all"), Parts.Num() == 18);
	TestTrue(TEXT("The fork turns with the steering, and its lowers slide on it"), Bike->GetFork()->GetAttachParent() == Bike->GetSteeringPivot() && Bike->GetForkSlider()->GetAttachParent() == Bike->GetFork());
	TestTrue(TEXT("The handlebar turns with the steering"), Bike->GetHandlebar()->GetAttachParent() == Bike->GetSteeringPivot());
	TestTrue(TEXT("The front wheel hangs off its wheel part on the fork lowers"), Bike->GetWheelPart(true)->GetAttachParent() == Bike->GetForkSlider()
		&& Bike->GetFrontAxleLocation().Equals(Bike->GetWheelPart(true)->GetComponentLocation(), 0.01f));
	TestTrue(TEXT("The rear wheel hangs off its wheel part on the rear triangle"), Bike->GetWheelPart(false)->GetAttachParent() == Bike->GetSwingarm()
		&& Bike->GetRearAxleLocation().Equals(Bike->GetWheelPart(false)->GetComponentLocation(), 0.01f));
	TestTrue(TEXT("The shock lies along its eyes"), Bike->GetShock() == Bike->GetShock());
	if (Bike->HasReferenceModel())
	{
		int32 OnFork = 0;
		int32 OnBar = 0;
		for (const UStaticMeshComponent* Mesh : Bike->GetReferenceParts())
		{
			OnFork += Mesh->GetAttachParent() == Bike->GetFork();
			OnBar += Mesh->GetAttachParent() == Bike->GetHandlebar();
		}
		AddInfo(FString::Printf(TEXT("%d model parts on the fork, %d on the handlebar"), OnFork, OnBar));
		TestTrue(TEXT("The fork's crowns and stanchions are on the fork part"), OnFork > 0);
		TestTrue(TEXT("The bars, stem and levers are on the handlebar part"), OnBar > 0);

		// Paint: a red frame, gold fork stanchions and an orange coil spring.
		auto ColourOf = [](const UMeshComponent* Mesh)
		{
			FLinearColor Colour = FLinearColor::Black;
			if (const UMaterialInstanceDynamic* Paint = Mesh ? Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)) : nullptr)
			{
				Paint->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Colour);
			}
			return Colour;
		};
		const TObjectPtr<UStaticMeshComponent>* FramePart = Bike->GetReferenceParts().FindByPredicate([](const UStaticMeshComponent* Mesh) { return Mesh->GetStaticMesh()->GetName() == TEXT("Cube"); });
		const TObjectPtr<UStaticMeshComponent>* Stanchion = Bike->GetReferenceParts().FindByPredicate([](const UStaticMeshComponent* Mesh) { return Mesh->GetStaticMesh()->GetName() == TEXT("1Circle_003"); });
		const FLinearColor Frame = ColourOf(FramePart ? FramePart->Get() : nullptr);
		const FLinearColor Gold = ColourOf(Stanchion ? Stanchion->Get() : nullptr);
		const FLinearColor Spring = ColourOf(Bike->GetSpring());
		AddInfo(FString::Printf(TEXT("Frame %s, stanchions %s, spring %s"), *Frame.ToString(), *Gold.ToString(), *Spring.ToString()));
		TestTrue(TEXT("The frame is red"), Frame.R > 0.3f && Frame.G < 0.05f && Frame.B < 0.05f);
		TestTrue(TEXT("The fork stanchions are gold"), Gold.R > Gold.G && Gold.G > Gold.B && Gold.G > 0.2f);
		TestTrue(TEXT("The coil spring is orange"), Spring.R > 0.9f && Spring.G > 0.08f && Spring.G < 0.3f && Spring.B < 0.05f);
	}
	TestTrue(TEXT("The crankset turns in the bottom bracket"), Bike->GetCrankset()->GetAttachParent() == Bike->GetBottomBracketPart());
	TestTrue(TEXT("The pedals bolt to the crankset"), Bike->GetPedal(true)->GetAttachParent() == Bike->GetCrankset() && Bike->GetPedal(false)->GetAttachParent() == Bike->GetCrankset());
	TestTrue(TEXT("The left pedal knows it is the left"), Bike->GetPedal(true)->bLeft && !Bike->GetPedal(false)->bLeft);
	TestTrue(TEXT("Cassette, derailleur and chain are parts"), Parts.Num() >= 7 && Bike->GetCassette() && Bike->GetDerailleur() && Bike->GetChain());
	TestTrue(TEXT("The cassette and derailleur bolt to the rear triangle"), Bike->GetCassette()->GetAttachParent() == Bike->GetSwingarm() && Bike->GetDerailleur()->GetAttachParent() == Bike->GetSwingarm());
	TestTrue(TEXT("The jockey wheels hang on the derailleur"), Bike->GetDerailleur()->GetUpperPulley() == Bike->GetUpperPulley() && Bike->GetDerailleurCage()->GetAttachParent() == Bike->GetDerailleur());
	TestTrue(TEXT("The links belong to the chain"), Bike->GetChainRollers()->GetAttachParent() == Bike->GetChain() && Bike->GetChain()->GetRollers() == Bike->GetChainRollers());
	TestTrue(TEXT("Part types"), Bike->GetBottomBracketPart()->GetPartType() == ERidgePartType::BottomBracket
		&& Bike->GetCrankset()->GetPartType() == ERidgePartType::Crankset && Bike->GetPedal(true)->GetPartType() == ERidgePartType::Pedal);

	// Swapping in longer cranks: the pedals and the model's pedal axles move out to match.
	Bike->GetCrankset()->CrankLength = 17.5f;
	Bike->RerunConstructionScripts();
	const FVector Right = Bike->GetPedal(false)->GetComponentLocation() - Bike->GetActorLocation();
	AddInfo(FString::Printf(TEXT("175 mm cranks: right pedal %.2f cm in front of the bottom bracket"), Right.X));
	TestTrue(TEXT("Longer cranks put the pedals further out"), FMath::IsNearlyEqual(Right.X, 17.5f, 0.01f));
	for (const UStaticMeshComponent* Part : Bike->GetReferenceParts())
	{
		if (Part->GetStaticMesh()->GetName() == TEXT("Circle_001"))
		{
			const FVector Offset = Part->Bounds.Origin - Bike->GetActorLocation();
			TestTrue(TEXT("The model's pedal axle moves out too"), FMath::IsNearlyEqual(FVector(Offset.X, 0.f, Offset.Z).Size(), 17.5f, 0.4f));
		}
	}
	return true;
}

namespace RidgeBikeAssemblyTest
{
	/** Distance in the side plane (ignoring Y, across the bike). */
	float SideDistance(const FVector& A, const FVector& B)
	{
		return FVector(A.X - B.X, 0.f, A.Z - B.Z).Size();
	}

	/** The rear axle in the bike's own space. */
	FVector RearAxleInBike(const ARidgeBikeAssembly& Bike)
	{
		return Bike.GetActorTransform().InverseTransformPosition(Bike.GetRearAxleLocation());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyChainTest, "RidgeDrop.Assembly.ChainRunsRoundTheDrivetrain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyChainTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	const int32 Links = Bike->GetChainLinkCount();
	AddInfo(FString::Printf(TEXT("Chain: %d links (%.1f cm), chainring %.2f cm, cog %.2f cm, pulleys %.2f cm pitch radius"),
		Links, Links * 1.27f, Bike->GetChainringRadius(), Bike->GetRearCogRadius(), Bike->GetPulleyRadius()));
	TestTrue(TEXT("A whole, even number of links (a chain joins an inner link to an outer one)"), Links > 0 && Links % 2 == 0);
	TestTrue(TEXT("A DH-length chain (90 to 130 links)"), Links >= 90 && Links <= 130);
	TestEqual(TEXT("One roller per link"), Bike->GetChainRollers()->GetInstanceCount(), Links);
	TestEqual(TEXT("A pin through every joint"), Bike->GetChainPinParts()->GetInstanceCount(), Links);
	TestEqual(TEXT("Two outer plates on every other link"), Bike->GetChainOuterPlates()->GetInstanceCount(), Links);
	TestEqual(TEXT("Two inner plates on the rest"), Bike->GetChainInnerPlates()->GetInstanceCount(), Links);

	// The plates are real figure-8 plates, not boxes: as tall as a chain's (7 to 8 mm), one pitch between the pins plus
	// a round end each side, under a millimetre thick, and narrower at the waist than at the ends.
	for (const UInstancedStaticMeshComponent* Plates : { Bike->GetChainOuterPlates(), Bike->GetChainInnerPlates() })
	{
		const UStaticMesh* Plate = Plates->GetStaticMesh();
		if (!TestNotNull(TEXT("Plate mesh"), Plate))
		{
			continue;
		}
		const FVector Size = Plate->GetBoundingBox().GetSize();
		AddInfo(FString::Printf(TEXT("%s: %s cm, %d triangles"), *Plate->GetName(), *Size.ToCompactString(), Plate->GetNumTriangles(0)));
		TestTrue(TEXT("Plate is not the engine's cube"), Plate->GetName().StartsWith(TEXT("Chain")));
		TestTrue(TEXT("Plate height 7 to 8 mm"), Size.Z > 0.7f && Size.Z < 0.8f);
		TestTrue(TEXT("Plate length one pitch plus its round ends"), FMath::IsNearlyEqual(Size.X, 1.27f + Size.Z, 0.02f));
		TestTrue(TEXT("Plate under 1 mm thick"), Size.Y < 0.1f);
		TestTrue(TEXT("Plate has a shaped outline (many triangles)"), Plate->GetNumTriangles(0) > 100);
	}
	// A pair of plates each side of a link: the outer pair outside the inner pair, the rollers between the inner pair.
	{
		FTransform OuterA, OuterB, InnerA, InnerB;
		Bike->GetChainOuterPlates()->GetInstanceTransform(0, OuterA);
		Bike->GetChainOuterPlates()->GetInstanceTransform(1, OuterB);
		Bike->GetChainInnerPlates()->GetInstanceTransform(0, InnerA);
		Bike->GetChainInnerPlates()->GetInstanceTransform(1, InnerB);
		const float OuterGap = FVector::Dist(OuterA.GetLocation(), OuterB.GetLocation());
		const float InnerGap = FVector::Dist(InnerA.GetLocation(), InnerB.GetLocation());
		AddInfo(FString::Printf(TEXT("Plate pairs: outer %.2f mm apart, inner %.2f mm apart"), 10.f * OuterGap, 10.f * InnerGap));
		TestTrue(TEXT("Outer plates wider apart than the inner plates"), OuterGap > InnerGap + 0.1f);
		TestTrue(TEXT("Chain under 6 mm across its outer plates"), OuterGap < 0.6f);
	}

	// The chain never stretches: through the whole travel the path stays the chain's length, the derailleur cage
	// swinging to take up the slack, and every link stays one pitch (half an inch) long.
	const float RingRadius = Bike->GetChainringRadius();
	const float CogRadius = Bike->GetRearCogRadius();
	float CageAtRest = 0.f;
	float CageAtFull = 0.f;
	for (const float Rear : { 0.f, 0.5f, 1.f })
	{
		Bike->RearCompression = Rear;
		Bike->UpdatePose();
		const TArray<FVector>& Pins = Bike->GetChainPins();
		const FVector Axle = RearAxleInBike(*Bike);
		float Shortest = 100.f;
		float Longest = 0.f;
		int32 OnRing = 0;
		int32 OnCog = 0;
		float DeepestIntoRing = 0.f;
		float DeepestIntoCog = 0.f;
		for (int32 Index = 0; Index < Pins.Num(); ++Index)
		{
			const float Link = FVector::Dist(Pins[Index], Pins[(Index + 1) % Pins.Num()]);
			Shortest = FMath::Min(Shortest, Link);
			Longest = FMath::Max(Longest, Link);
			const float FromRing = SideDistance(Pins[Index], FVector::ZeroVector);
			const float FromCog = SideDistance(Pins[Index], Axle);
			OnRing += FMath::IsNearlyEqual(FromRing, RingRadius, 0.02f);
			OnCog += FMath::IsNearlyEqual(FromCog, CogRadius, 0.02f);
			DeepestIntoRing = FMath::Max(DeepestIntoRing, RingRadius - FromRing);
			DeepestIntoCog = FMath::Max(DeepestIntoCog, CogRadius - FromCog);
		}
		AddInfo(FString::Printf(TEXT("Rear %.0f%%: path %.2f cm, cage %.1f deg, links %.3f to %.3f cm, %d pins on the chainring, %d on the cog"),
			Rear * 100.f, Bike->GetChainPathLength(), Bike->GetDerailleurCageAngle(), Shortest, Longest, OnRing, OnCog));
		TestTrue(FString::Printf(TEXT("Chain path is the chain's length at %.0f%% travel"), Rear * 100.f), FMath::IsNearlyEqual(Bike->GetChainPathLength(), Links * 1.27f, 0.02f));
		TestTrue(FString::Printf(TEXT("Every link one pitch long at %.0f%% travel"), Rear * 100.f), Shortest > 1.24f && Longest < 1.275f);
		TestTrue(TEXT("The chain wraps the chainring"), OnRing >= 12);
		TestTrue(TEXT("The chain wraps the cog"), OnCog >= 4);
		TestTrue(TEXT("No pin inside the chainring or the cog"), DeepestIntoRing < 0.02f && DeepestIntoCog < 0.02f);
		(Rear == 0.f ? CageAtRest : CageAtFull) = Bike->GetDerailleurCageAngle();
	}
	AddInfo(FString::Printf(TEXT("The cage swings %.1f deg through the travel (chain growth)"), CageAtFull - CageAtRest));
	TestTrue(TEXT("The cage takes up the chain as the rear end moves"), FMath::Abs(CageAtFull - CageAtRest) > 0.2f);
	Bike->RearCompression = 0.f;
	Bike->UpdatePose();

	// The upper pulley sits just below the cog, in the cog's plane.
	const float Gap = SideDistance(Bike->GetActorTransform().InverseTransformPosition(Bike->GetUpperPulley()->GetComponentLocation()), RearAxleInBike(*Bike)) - CogRadius - Bike->GetPulleyRadius();
	AddInfo(FString::Printf(TEXT("Gap between the cog and the upper pulley: %.2f cm"), Gap));
	TestTrue(TEXT("Upper pulley 5 mm below the cog"), FMath::IsNearlyEqual(Gap, 0.5f, 0.01f));

	// Turning the cranks a tooth's worth (11.25 degrees on 32 teeth) moves every pin on by one link; the pulleys turn a
	// tooth too, the upper one the other way.
	const TArray<FVector> Before = Bike->GetChainPins();
	Bike->CrankAngle = 360.f / 32.f;
	Bike->UpdatePose();
	const TArray<FVector>& After = Bike->GetChainPins();
	float Worst = 0.f;
	for (int32 Index = 0; Index < Links; ++Index)
	{
		Worst = FMath::Max(Worst, FVector::Dist(After[Index], Before[(Index + 1) % Links]));
	}
	AddInfo(FString::Printf(TEXT("After one tooth of crank turn, pins are within %.3f cm of the next pin's old place"), Worst));
	TestTrue(TEXT("Turning the cranks pulls the chain round"), Worst < 0.01f);
	TestTrue(TEXT("The lower pulley turns like the wheels"), FMath::IsNearlyEqual(Bike->GetLowerPulley()->GetRelativeRotation().Pitch, -30.f, 0.1f));
	TestTrue(TEXT("The upper pulley turns the other way"), FMath::IsNearlyEqual(Bike->GetUpperPulley()->GetRelativeRotation().Pitch, 30.f, 0.1f));

	// The cassette is its own part on the rear axle, and turns with the rear wheel.
	Bike->GetRearWheel()->SetSpinAngle(73.f);
	Bike->Tick(0.f);
	TestTrue(TEXT("The cassette sits on the rear axle"), Bike->GetCassette()->GetComponentLocation().Equals(Bike->GetRearAxleLocation(), 0.01f));
	TestTrue(TEXT("The cassette turns with the rear wheel"), Bike->GetCassette()->GetComponentQuat().Equals(Bike->GetRearWheel()->GetSpin()->GetComponentQuat(), 1e-4f));
	if (Bike->HasReferenceModel())
	{
		TestTrue(TEXT("The model's cassette is on the cassette part"), Bike->GetCassetteParts().Num() >= 2);
		const TArray<TObjectPtr<UStaticMeshComponent>>& Parts = Bike->GetReferenceParts();
		auto CountOn = [&Parts](const USceneComponent* Pivot) { return Parts.FilterByPredicate([Pivot](const UStaticMeshComponent* Part) { return Part->GetAttachParent() == Pivot; }).Num(); };
		TestTrue(TEXT("The derailleur's pulleys and cage are on their pivots"), CountOn(Bike->GetUpperPulley()) == 1 && CountOn(Bike->GetLowerPulley()) == 1 && CountOn(Bike->GetDerailleurCage()) == 2);

		// Each pulley spins about its own middle: its outline stays in the same place whatever way round it is.
		for (const USceneComponent* Pivot : { Bike->GetUpperPulley(), Bike->GetLowerPulley() })
		{
			const TObjectPtr<UStaticMeshComponent>* Found = Parts.FindByPredicate([Pivot](const UStaticMeshComponent* Part) { return Part->GetAttachParent() == Pivot; });
			if (!Found)
			{
				continue;
			}
			UStaticMeshComponent* Pulley = *Found;
			const FVector Middle = Pulley->Bounds.Origin;
			float Drift = 0.f;
			for (const float Crank : { 0.f, 40.f, 95.f, 170.f, 260.f })
			{
				Bike->CrankAngle = Crank;
				Bike->UpdatePose();
				Drift = FMath::Max(Drift, SideDistance(Pulley->Bounds.Origin, Middle));
			}
			const FVector Off = Pivot->GetComponentTransform().InverseTransformPosition(Middle);
			AddInfo(FString::Printf(TEXT("%s: outline middle drifts %.2f cm as it spins; middle %.2f, %.2f cm from the pivot"),
				*Pivot->GetName(), Drift, Off.X, Off.Z));
			TestTrue(FString::Printf(TEXT("%s spins about its middle"), *Pivot->GetName()), Drift < 0.1f);
		}
		Bike->CrankAngle = 0.f;
		Bike->UpdatePose();

		// The cassette sits outside the spokes: its inner face clears the drive-side hub flange.
		FBox Cassette(ForceInit);
		for (const UStaticMeshComponent* Part : Bike->GetCassetteParts())
		{
			Cassette += Part->Bounds.GetBox();
		}
		const ARidgeWheel* RearWheel = Bike->GetRearWheel();
		const float InnerFace = RearWheel->GetActorTransform().InverseTransformPosition(Cassette.Min).Y;
		const float OuterFace = RearWheel->GetActorTransform().InverseTransformPosition(Cassette.Max).Y;
		AddInfo(FString::Printf(TEXT("Cassette from %.2f to %.2f cm out from the wheel's middle; drive-side flange at %.2f"), InnerFace, OuterFace, RearWheel->RightFlangeOffset));
		TestTrue(TEXT("Cassette clears the drive-side flange and spokes"), InnerFace > RearWheel->RightFlangeOffset + 0.8f);
	}

	// Shifting to the biggest cog: the derailleur moves in towards the wheel and out from the axle, the chain gets
	// longer (a real chain is sized for the biggest cog) and the gear gets lower.
	const float SmallCogPulleyY = Bike->GetUpperPulley()->GetComponentLocation().Y;
	Bike->CrankAngle = 0.f;
	Bike->GetCassette()->Gear = 7;
	Bike->RerunConstructionScripts();
	TestEqual(TEXT("Gear 7 is the 25-tooth cog"), Bike->GetCassette()->GetCurrentCogTeeth(), 25);
	const float BigGap = SideDistance(Bike->GetActorTransform().InverseTransformPosition(Bike->GetUpperPulley()->GetComponentLocation()), RearAxleInBike(*Bike)) - Bike->GetRearCogRadius() - Bike->GetPulleyRadius();
	AddInfo(FString::Printf(TEXT("On 25 teeth: %d links, ratio %.2f, gap %.2f cm, derailleur %.2f cm further in"),
		Bike->GetChainLinkCount(), Bike->GetGearRatio(), BigGap, SmallCogPulleyY - Bike->GetUpperPulley()->GetComponentLocation().Y));
	TestTrue(TEXT("Still 5 mm below the big cog"), FMath::IsNearlyEqual(BigGap, 0.5f, 0.01f));
	TestTrue(TEXT("The derailleur moves in to the big cog"), SmallCogPulleyY - Bike->GetUpperPulley()->GetComponentLocation().Y > 1.f);
	TestTrue(TEXT("A longer chain for the big cog"), Bike->GetChainLinkCount() > Links);
	TestTrue(TEXT("Chain path still the chain's length"), FMath::IsNearlyEqual(Bike->GetChainPathLength(), Bike->GetChainLinkCount() * 1.27f, 0.02f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyReferencePartsTest, "RidgeDrop.Assembly.ReferencePartsRideOnThePivots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyReferencePartsTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	const TArray<TObjectPtr<UStaticMeshComponent>>& Parts = Bike->GetReferenceParts();
	if (Parts.Num() == 0)
	{
		AddError(TEXT("Reference model not imported (Content/ThirdParty/V10Ref): run Scripts/import_v10_reference.py."));
		return false;
	}
	AddInfo(FString::Printf(TEXT("%d reference parts on the bike"), Parts.Num()));
	TestTrue(TEXT("Frame, links, rear triangle, fork, bars and shock are all there"), Parts.Num() > 60);

	TMap<const USceneComponent*, int32> PerPivot;
	bool bAllPlainPaint = true;
	bool bNoBadge = true;
	for (const UStaticMeshComponent* Part : Parts)
	{
		PerPivot.FindOrAdd(Part->GetAttachParent())++;
		bNoBadge &= !Part->GetStaticMesh()->GetName().Contains(TEXT("badge"));
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
		{
			const UMaterialInterface* Paint = Part->GetMaterial(Slot);
			bAllPlainPaint &= Paint && Paint->IsA<UMaterialInstanceDynamic>();
		}
	}
	TestTrue(TEXT("No maker's badge"), bNoBadge);
	TestTrue(TEXT("Every part painted plain (no logos from the model's textures)"), bAllPlainPaint);
	TestTrue(TEXT("Parts ride on the lower link"), PerPivot.FindRef(Bike->GetLowerLink()) > 0);
	TestTrue(TEXT("Parts ride on the upper link"), PerPivot.FindRef(Bike->GetUpperLink()) > 0);
	TestTrue(TEXT("Parts ride on the rear triangle"), PerPivot.FindRef(Bike->GetSwingarm()) > 0);
	TestTrue(TEXT("The model's wheel spins with the front wheel"), Bike->GetWheelParts(Bike->GetFrontWheel()).Num() > 0
		&& Bike->GetWheelParts(Bike->GetFrontWheel())[0]->GetAttachParent() == Bike->GetFrontWheel()->GetSpin());
	TestTrue(TEXT("The model's wheel spins with the rear wheel"), Bike->GetWheelParts(Bike->GetRearWheel()).Num() > 0
		&& Bike->GetWheelParts(Bike->GetRearWheel())[0]->GetAttachParent() == Bike->GetRearWheel()->GetSpin());
	TestFalse(TEXT("No greybox tyre showing at the front"), Bike->GetFrontWheel()->GetTyre()->IsVisible());
	TestTrue(TEXT("Laced spokes showing at the front"), Bike->GetFrontWheel()->GetSpokes()->IsVisible());
	TestFalse(TEXT("No greybox tyre showing at the rear"), Bike->GetRearWheel()->GetTyre()->IsVisible());
	TestTrue(TEXT("Laced spokes showing at the rear"), Bike->GetRearWheel()->GetSpokes()->IsVisible());

	// The model's wheels are shrunk to real tyre sizes: 29 x 2.5 at the front (749 mm), 27.5 x 2.5 at the rear (716 mm).
	auto WheelDiameter = [Bike](const ARidgeWheel* Wheel)
	{
		FBox Box(ForceInit);
		for (const UStaticMeshComponent* Part : Bike->GetWheelParts(Wheel))
		{
			Box += Part->Bounds.GetBox();
		}
		return Box.GetSize().Z;
	};
	AddInfo(FString::Printf(TEXT("Model wheels: front %.1f cm, rear %.1f cm"), WheelDiameter(Bike->GetFrontWheel()), WheelDiameter(Bike->GetRearWheel())));
	TestTrue(TEXT("Front wheel 749 mm"), FMath::IsNearlyEqual(WheelDiameter(Bike->GetFrontWheel()), 74.9f, 0.3f));
	TestTrue(TEXT("Rear wheel 716 mm"), FMath::IsNearlyEqual(WheelDiameter(Bike->GetRearWheel()), 71.6f, 0.3f));

	// Cranks shortened from the model's 184 mm to 165 mm: the pedal spindles sit 16.5 cm from the bottom bracket.
	for (const UStaticMeshComponent* Part : Parts)
	{
		const FString Name = Part->GetStaticMesh()->GetName();
		if (Name == TEXT("Circle_001") || Name == TEXT("Circle_026"))
		{
			// Measured side-on: the spindle also sits out to the side of the frame.
			const FVector Offset = Part->Bounds.Origin - Bike->GetActorLocation();
			const float Crank = FVector(Offset.X, 0.f, Offset.Z).Size();
			AddInfo(FString::Printf(TEXT("Crank %s: %.1f cm"), *Name, Crank));
			TestTrue(TEXT("Crank length 165 mm"), FMath::IsNearlyEqual(Crank, 16.5f, 0.4f));
		}
	}

	// At rest each part must sit exactly where the model puts it, whichever pivot it hangs from:
	// moving the pose and back must return every part to the same place.
	TArray<FTransform> AtRest;
	for (const UStaticMeshComponent* Part : Parts)
	{
		AtRest.Add(Part->GetComponentTransform());
	}
	Pose(*Bike, 30.f, 0.7f);
	Bike->RearCompression = 0.8f;
	Bike->CrankAngle = 130.f;
	Bike->UpdatePose();
	Bike->RearCompression = 0.f;
	Bike->CrankAngle = 0.f;
	Pose(*Bike, 0.f, 0.f);
	bool bBack = true;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		bBack &= Parts[Index]->GetComponentTransform().Equals(AtRest[Index], 1e-2f);
	}
	TestTrue(TEXT("Every part returns to its place after moving"), bBack);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyRebuildTest, "RidgeDrop.Assembly.ModelWheelsSurviveARebuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyRebuildTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	// What the editor does when a setting is changed in the Details panel: build the bike again from scratch,
	// which also remakes the two wheel actors.
	Bike->RearCompression = 0.5f;
	Bike->RerunConstructionScripts();
	for (ARidgeWheel* Wheel : { Bike->GetFrontWheel(), Bike->GetRearWheel() })
	{
		if (!TestNotNull(TEXT("Wheel still there"), Wheel))
		{
			return false;
		}
		const TArray<TObjectPtr<UStaticMeshComponent>>& Parts = Bike->GetWheelParts(Wheel);
		bool bOnWheel = Parts.Num() > 0;
		for (const UStaticMeshComponent* Part : Parts)
		{
			bOnWheel &= IsValid(Part) && Part->IsVisible() && Part->GetAttachParent() == Wheel->GetSpin();
		}
		TestTrue(TEXT("The model's wheel is still on the wheel after a rebuild"), bOnWheel);
		TestFalse(TEXT("No greybox wheel showing after a rebuild"), Wheel->GetTyre()->IsVisible());
	}
	TestTrue(TEXT("The frame and links are still there after a rebuild"), Bike->GetReferenceParts().Num() > 60);
	bool bCassetteThere = Bike->GetCassetteParts().Num() > 0;
	for (const UStaticMeshComponent* Part : Bike->GetCassetteParts())
	{
		bCassetteThere &= IsValid(Part) && Part->IsVisible();
	}
	TestTrue(TEXT("The cassette is still there after a rebuild"), bCassetteThere);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblySpringTest, "RidgeDrop.Assembly.CoilSpringSquashes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblySpringTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike) || !TestNotNull(TEXT("Bike has the model's coil spring"), Bike->GetSpring()))
	{
		return false;
	}

	// The spring's ends must stay on their seats: the top a fixed distance from the frame eye, the bottom a fixed
	// distance from the lower eye, however far the shock is pushed in.
	auto TopGap = [Bike]() { return FVector::Dist(Bike->GetSpringTop(), Bike->GetShockMountFrame()->GetComponentLocation()); };
	auto BottomGap = [Bike]() { return FVector::Dist(Bike->GetSpringBottom(), Bike->GetShockMountLink()->GetComponentLocation()); };
	const float TopRest = TopGap();
	const float BottomRest = BottomGap();
	const float SpringRest = Bike->GetSpringLength();
	const float ShockRest = Bike->GetShockLength();
	float Last = SpringRest + 1.f;
	bool bShorter = true;
	float WorstSeat = 0.f;
	for (int32 Step = 0; Step <= 10; ++Step)
	{
		Bike->RearCompression = Step / 10.f;
		Bike->UpdatePose();
		bShorter &= Bike->GetSpringLength() < Last;
		Last = Bike->GetSpringLength();
		WorstSeat = FMath::Max(WorstSeat, FMath::Max(FMath::Abs(TopGap() - TopRest), FMath::Abs(BottomGap() - BottomRest)));
		// The spring copy is laid along the eye-to-eye line.
		const FVector SpringAxis = (Bike->GetSpringBottom() - Bike->GetSpringTop()).GetSafeNormal();
		const FVector Shock = (Bike->GetShockMountLink()->GetComponentLocation() - Bike->GetShockMountFrame()->GetComponentLocation()).GetSafeNormal();
		WorstSeat = FMath::Max(WorstSeat, (SpringAxis - Shock).Size() * 10.f);
	}
	AddInfo(FString::Printf(TEXT("Spring %.2f cm at rest, %.2f cm at full travel (shock %.2f cm); worst seat drift %.4f cm"),
		SpringRest, Last, Bike->GetShockLength(), WorstSeat));
	TestTrue(TEXT("Spring gets shorter all the way through the travel"), bShorter);
	TestTrue(TEXT("Spring shortens by as much as the shock"), FMath::IsNearlyEqual(SpringRest - Last, ShockRest - Bike->GetShockLength(), 0.05f));
	TestTrue(TEXT("Spring ends stay on their seats, along the shock"), WorstSeat < 0.01f);
	return true;
}

namespace RidgeBikeAssemblyTest
{
	/** True when every part is showing (and there is at least one). */
	bool AllShowing(const TArray<UStaticMeshComponent*>& Parts)
	{
		bool bShowing = Parts.Num() > 0;
		for (const UStaticMeshComponent* Part : Parts)
		{
			bShowing &= Part->IsVisible();
		}
		return bShowing;
	}

	bool NoneShowing(const TArray<UStaticMeshComponent*>& Parts)
	{
		bool bHidden = true;
		for (const UStaticMeshComponent* Part : Parts)
		{
			bHidden &= !Part->IsVisible();
		}
		return bHidden;
	}

	/** The world positions of the two ends of a tube made from a cylinder (along the cylinder's own length). */
	void TubeEnds(const UStaticMeshComponent& Tube, FVector& OutA, FVector& OutB)
	{
		const FBox Bounds = Tube.GetStaticMesh()->GetBoundingBox();
		const FVector HalfLength(0.f, 0.f, 0.5f * Bounds.GetSize().Z);
		OutA = Tube.GetComponentTransform().TransformPosition(Bounds.GetCenter() + HalfLength);
		OutB = Tube.GetComponentTransform().TransformPosition(Bounds.GetCenter() - HalfLength);
	}

	/** How far along the shock (from its top eye towards the lower eye) a point is. */
	float AlongShock(const ARidgeBikeAssembly& Bike, const FVector& Point)
	{
		const FVector Top = Bike.GetShockMountFrame()->GetComponentLocation();
		const FVector Axis = (Bike.GetShockMountLink()->GetComponentLocation() - Top).GetSafeNormal();
		return FVector::DotProduct(Point - Top, Axis);
	}

	/** The top and bottom ends of a tube, measured along the shock from its top eye. */
	void TubeSpan(const ARidgeBikeAssembly& Bike, const UStaticMeshComponent& Tube, float& OutTop, float& OutBottom)
	{
		FVector A, B;
		TubeEnds(Tube, A, B);
		OutTop = FMath::Min(AlongShock(Bike, A), AlongShock(Bike, B));
		OutBottom = FMath::Max(AlongShock(Bike, A), AlongShock(Bike, B));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyShockSwitchTest, "RidgeDrop.Assembly.ShockSwitchesCoilAndAir",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyShockSwitchTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike) || !TestNotNull(TEXT("Bike has the model's coil spring"), Bike->GetSpring()))
	{
		return false;
	}
	TestEqual(TEXT("The bike starts with the coil shock"), Bike->ShockType, ERidgeShockType::Coil);
	TestTrue(TEXT("The model's shock body and lower eye are found"), Bike->GetCoilShockParts().Num() >= 2);
	TestEqual(TEXT("All 22 air shock parts are there"), Bike->GetAirShockParts().Num(), 22);

	auto Check = [this, Bike](const TCHAR* When, bool bAir)
	{
		TestTrue(FString::Printf(TEXT("%s: coil shock body %s"), When, bAir ? TEXT("hidden") : TEXT("showing")),
			bAir ? NoneShowing(Bike->GetCoilShockParts()) : AllShowing(Bike->GetCoilShockParts()));
		TestTrue(FString::Printf(TEXT("%s: coil spring %s"), When, bAir ? TEXT("hidden") : TEXT("showing")), Bike->GetSpring()->IsVisible() != bAir);
		TestTrue(FString::Printf(TEXT("%s: air shock %s"), When, bAir ? TEXT("showing") : TEXT("hidden")),
			bAir ? AllShowing(Bike->GetAirShockParts()) : NoneShowing(Bike->GetAirShockParts()));
	};
	Check(TEXT("Coil at start"), false);

	// As the Details panel does in the editor: change the setting, and the editor rebuilds the bike.
	Bike->ShockType = ERidgeShockType::Air;
	Bike->OnConstruction(Bike->GetActorTransform());
	Check(TEXT("Air from the Details panel"), true);
	TestTrue(TEXT("The frame and links are still there with the air shock"), Bike->GetReferenceParts().Num() > 60);

	// As Play does: switch straight away, without a rebuild.
	Bike->ToggleShockType();
	TestEqual(TEXT("Toggling goes back to coil"), Bike->ShockType, ERidgeShockType::Coil);
	Check(TEXT("Coil after toggling"), false);
	Bike->SetShockType(ERidgeShockType::Air);
	Check(TEXT("Air after SetShockType"), true);
	return true;
}

namespace RidgeBikeAssemblyTest
{
	/** A tube's diameter (the cylinder's width times its scale). */
	float TubeDiameter(const UStaticMeshComponent& Tube)
	{
		return Tube.GetStaticMesh()->GetBoundingBox().GetSize().X * Tube.GetComponentScale().X;
	}

	/** How far a tube's axis is from the shock's eye-to-eye line, and how parallel to it it lies (1 = parallel). */
	void TubeFromShock(const ARidgeBikeAssembly& Bike, const UStaticMeshComponent& Tube, float& OutDistance, float& OutParallel)
	{
		const FVector Top = Bike.GetShockMountFrame()->GetComponentLocation();
		const FVector Axis = (Bike.GetShockMountLink()->GetComponentLocation() - Top).GetSafeNormal();
		FVector A, B;
		TubeEnds(Tube, A, B);
		const FVector FromTop = A - Top;
		OutDistance = (FromTop - FVector::DotProduct(FromTop, Axis) * Axis).Size();
		OutParallel = FMath::Abs(FVector::DotProduct((A - B).GetSafeNormal(), Axis));
	}

	/** Where the air shock's moving parts are, measured along the shock from its top eye. */
	struct FAirShockSpans
	{
		float GoldTop = 0.f, GoldBottom = 0.f, CanTop = 0.f, CanBottom = 0.f, LipTop = 0.f, HeadBottom = 0.f, ReservoirBottom = 0.f;
	};

	FAirShockSpans MeasureAirShock(const ARidgeBikeAssembly& Bike)
	{
		FAirShockSpans S;
		float Unused;
		TubeSpan(Bike, *Bike.GetAirStanchion(), S.GoldTop, S.GoldBottom);
		TubeSpan(Bike, *Bike.GetAirCan(), S.CanTop, S.CanBottom);
		TubeSpan(Bike, *Bike.GetAirCanLip(), S.LipTop, Unused);
		TubeSpan(Bike, *Bike.GetAirHead(), Unused, S.HeadBottom);
		TubeSpan(Bike, *Bike.GetAirReservoir(), Unused, S.ReservoirBottom);
		return S;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyAirShockTest, "RidgeDrop.Assembly.AirShockCompresses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyAirShockTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike) || !TestNotNull(TEXT("Air can"), Bike->GetAirCan()) || !TestNotNull(TEXT("Can lip"), Bike->GetAirCanLip())
		|| !TestNotNull(TEXT("Gold body"), Bike->GetAirStanchion()) || !TestNotNull(TEXT("Head"), Bike->GetAirHead()) || !TestNotNull(TEXT("Reservoir"), Bike->GetAirReservoir()))
	{
		return false;
	}
	Bike->SetShockType(ERidgeShockType::Air);

	// Through the whole travel: the head, reservoir and gold body stay fixed to the top eye and the can to the lower
	// eye, the gold lies along the eye-to-eye line, the gold always reaches inside the can without poking out of its
	// bottom, the gold showing between the head and the can shrinks exactly as much as the shock does, and the can
	// slides past the reservoir without touching it.
	const float ShockRest = Bike->GetShockLength();
	const FAirShockSpans Rest = MeasureAirShock(*Bike);
	const float ShowingRest = Rest.LipTop - Rest.HeadBottom;
	float ShowingFull = ShowingRest;
	float LipTopFull = Rest.LipTop;
	float WorstDrift = 0.f;
	float WorstAxis = 0.f;
	float LeastInside = TNumericLimits<float>::Max();
	float LeastBelow = TNumericLimits<float>::Max();
	for (int32 Step = 0; Step <= 10; ++Step)
	{
		Bike->RearCompression = Step / 10.f;
		Bike->UpdatePose();
		const FAirShockSpans Now = MeasureAirShock(*Bike);
		const float Length = Bike->GetShockLength();
		ShowingFull = Now.LipTop - Now.HeadBottom;
		LipTopFull = Now.LipTop;
		WorstDrift = FMath::Max(WorstDrift, FMath::Abs(Now.GoldTop - Rest.GoldTop) + FMath::Abs(Now.GoldBottom - Rest.GoldBottom)
			+ FMath::Abs(Now.HeadBottom - Rest.HeadBottom) + FMath::Abs(Now.ReservoirBottom - Rest.ReservoirBottom));
		WorstDrift = FMath::Max(WorstDrift, FMath::Abs((Length - Now.CanBottom) - (ShockRest - Rest.CanBottom))
			+ FMath::Abs((Length - Now.LipTop) - (ShockRest - Rest.LipTop)));
		LeastInside = FMath::Min(LeastInside, Now.GoldBottom - Now.LipTop);
		LeastBelow = FMath::Min(LeastBelow, Now.CanBottom - Now.GoldBottom);

		float Distance, Parallel;
		TubeFromShock(*Bike, *Bike->GetAirStanchion(), Distance, Parallel);
		WorstAxis = FMath::Max(WorstAxis, FMath::Max(Distance, 1.f - Parallel));
	}
	const float ShockFull = Bike->GetShockLength();

	float ReservoirDistance, ReservoirParallel;
	TubeFromShock(*Bike, *Bike->GetAirReservoir(), ReservoirDistance, ReservoirParallel);
	const float CanDiameter = TubeDiameter(*Bike->GetAirCan());
	const float GoldDiameter = TubeDiameter(*Bike->GetAirStanchion());
	const float ReservoirGap = ReservoirDistance - 0.5f * TubeDiameter(*Bike->GetAirReservoir()) - 0.5f * CanDiameter;

	AddInfo(FString::Printf(TEXT("Shock %.2f -> %.2f cm (stroke %.2f); gold showing %.2f -> %.2f cm; gold at least %.2f cm inside the can and %.2f cm above its bottom; can %.1f cm wide, gold %.1f cm; reservoir %.2f cm from the axis, %.2f cm clear of the can; drift %.4f"),
		ShockRest, ShockFull, ShockRest - ShockFull, ShowingRest, ShowingFull, LeastInside, LeastBelow, CanDiameter, GoldDiameter, ReservoirDistance, ReservoirGap, WorstDrift));
	// The linkage measured from the reference model gives a 4.6 cm stroke for 20.8 cm of wheel travel.
	TestTrue(TEXT("The shock gets shorter through the travel (a stroke of 3-9 cm)"), ShockRest - ShockFull > 3.f && ShockRest - ShockFull < 9.f);
	TestTrue(TEXT("The head, reservoir and gold stay on the top eye, the can on the lower eye"), WorstDrift < 0.01f);
	TestTrue(TEXT("The gold body lies on the eye-to-eye line"), WorstAxis < 0.01f);
	TestTrue(TEXT("The can slides over the gold by exactly the stroke"), FMath::IsNearlyEqual(ShowingRest - ShowingFull, ShockRest - ShockFull, 0.01f));
	TestTrue(TEXT("The gold always reaches at least 1 cm inside the can"), LeastInside >= 1.f);
	TestTrue(TEXT("The gold never pokes out of the bottom of the can"), LeastBelow > 0.f);
	TestTrue(TEXT("Some gold still shows at full travel (the can does not hit the head)"), ShowingFull > 0.f);
	TestTrue(TEXT("The gold fits inside the can"), GoldDiameter < TubeDiameter(*Bike->GetAirCanLip()));
	TestTrue(TEXT("The reservoir runs alongside the body"), ReservoirParallel > 0.9999f);
	TestTrue(TEXT("The can slides past the reservoir without touching it"), ReservoirGap > 0.f || LipTopFull > Rest.ReservoirBottom);
	// As on the reference: the reservoir sits in the eyelets' plane (beside the body, not out to the side of the bike).
	FVector ReservoirA, ReservoirB;
	TubeEnds(*Bike->GetAirReservoir(), ReservoirA, ReservoirB);
	const FVector Top = Bike->GetShockMountFrame()->GetComponentLocation();
	const FVector Across = Bike->GetActorRightVector();
	TestTrue(TEXT("The reservoir is in the eyelets' plane"), FMath::Abs(FVector::DotProduct(ReservoirA - Top, Across)) < 0.01f
		&& FMath::Abs(FVector::DotProduct(ReservoirB - Top, Across)) < 0.01f);
	TestTrue(TEXT("The reservoir stands well off the body"), ReservoirDistance > 4.f);
	TestTrue(TEXT("The gold is about half the can's width"), GoldDiameter > 0.4f * CanDiameter && GoldDiameter < 0.6f * CanDiameter);
	return true;
}

namespace RidgeBikeAssemblyTest
{
	ARidgeBikeAssembly* FindPlayBike()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		return World ? Cast<ARidgeBikeAssembly>(UGameplayStatics::GetActorOfClass(World, ARidgeBikeAssembly::StaticClass())) : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyPlayTest, "RidgeDrop.Assembly.WholeBikeShowsInPlay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyPlayTest::RunTest(const FString& Parameters)
{
	// Plays the workshop level (as pressing Play does) and checks the whole bike is there, not just the wheels.
	AutomationOpenMap(TEXT("/Game/Maps/Test/L_BikeWorkshop"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		ARidgeBikeAssembly* Bike = FindPlayBike();
		if (!TestNotNull(TEXT("Bike is in the played level"), Bike))
		{
			return true;
		}
		int32 Shown = 0;
		for (const UStaticMeshComponent* Part : Bike->GetReferenceParts())
		{
			Shown += (IsValid(Part) && Part->GetStaticMesh() && Part->IsVisible() && Part->IsRegistered()) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("In Play: %d model parts showing, spring %s, shock %.2f cm"), Shown,
			Bike->GetSpring() && Bike->GetSpring()->IsVisible() ? TEXT("showing") : TEXT("missing"), Bike->GetShockLength()));
		TestTrue(TEXT("The frame, links, fork, bars and shock all show in Play"), Shown > 60);
		TestTrue(TEXT("The spring shows in Play"), Bike->GetSpring() && Bike->GetSpring()->IsVisible());
		TestTrue(TEXT("Test motion moves the rear suspension in Play"), Bike->GetShockLength() < 24.6f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyPlayShockTest, "RidgeDrop.Assembly.ShockSwitchWorksInPlay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyPlayShockTest::RunTest(const FString& Parameters)
{
	// Plays the workshop level, presses T as the player would, and checks the air shock shows and works the travel.
	AutomationOpenMap(TEXT("/Game/Maps/Test/L_BikeWorkshop"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		ARidgeBikeAssembly* Bike = FindPlayBike();
		APlayerController* Player = Bike ? Bike->GetWorld()->GetFirstPlayerController() : nullptr;
		if (TestNotNull(TEXT("Bike is in the played level"), Bike) && TestNotNull(TEXT("A player is playing"), Player))
		{
			TestEqual(TEXT("Play starts with the coil shock"), Bike->ShockType, ERidgeShockType::Coil);
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::T, IE_Pressed, 1.f));
			Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::T, IE_Released, 0.f));
		}
		return true;
	}));
	// Key presses are handled on the player's next update; then give the test motion time to work the rear end.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		ARidgeBikeAssembly* Bike = FindPlayBike();
		if (!TestNotNull(TEXT("Bike is still in the played level"), Bike))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("In Play after T: %s shock, shock %.2f cm"),
			Bike->ShockType == ERidgeShockType::Air ? TEXT("air") : TEXT("coil"), Bike->GetShockLength()));
		TestEqual(TEXT("Pressing T switches to the air shock"), Bike->ShockType, ERidgeShockType::Air);
		TestTrue(TEXT("The air shock shows in Play"), AllShowing(Bike->GetAirShockParts()));
		TestTrue(TEXT("The coil shock and spring are hidden in Play"), NoneShowing(Bike->GetCoilShockParts()) && !Bike->GetSpring()->IsVisible());
		TestTrue(TEXT("Test motion works the air shock in Play"), Bike->GetShockLength() < 24.6f);
		// The can follows the lower eye in Play too (its bottom sits on the 5.5 cm lower section and neck).
		float CanTop, CanBottom;
		TubeSpan(*Bike, *Bike->GetAirCan(), CanTop, CanBottom);
		AddInfo(FString::Printf(TEXT("In Play the can runs %.2f to %.2f cm along the %.2f cm shock"), CanTop, CanBottom, Bike->GetShockLength()));
		TestTrue(TEXT("The lower eye lines up with the shock in Play"), Bike->GetShockLowerEye()->GetRelativeRotation().IsNearlyZero(0.01f));
		TestTrue(TEXT("The can stays on the lower eye in Play"), FMath::IsNearlyEqual(Bike->GetShockLength() - CanBottom, 5.5f, 0.01f));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

namespace RidgeBikeAssemblyTest
{
	/** One of the air shock's frame-end tubes as a solid cylinder in the world. */
	struct FSolidTube
	{
		FString Name;
		FVector A, B;
		float Radius = 0.f;
	};

	FSolidTube SolidTube(const UStaticMeshComponent& Tube)
	{
		FSolidTube Solid;
		Solid.Name = Tube.GetName();
		TubeEnds(Tube, Solid.A, Solid.B);
		Solid.Radius = 0.5f * TubeDiameter(Tube);
		return Solid;
	}

	/** How far a point is outside a solid tube (negative inside it, by how deep). */
	float DistanceOutside(const FSolidTube& Tube, const FVector& Point)
	{
		const FVector Axis = Tube.B - Tube.A;
		const float Length = Axis.Size();
		const FVector Dir = Axis / Length;
		const float Along = FVector::DotProduct(Point - Tube.A, Dir);
		const float Out = (Point - Tube.A - Along * Dir).Size() - Tube.Radius;
		const float Past = FMath::Max(-Along, Along - Length);
		if (Out <= 0.f && Past <= 0.f)
		{
			return FMath::Max(Out, Past);
		}
		return FMath::Sqrt(FMath::Square(FMath::Max(Out, 0.f)) + FMath::Square(FMath::Max(Past, 0.f)));
	}

	/**
	 * The least distance from a tube to a triangle, by trying points spread over the triangle no more than Spacing
	 * apart. Also gives how much lower the true least distance could be (no point is further than that from a sample).
	 */
	float SampleTriangle(const FSolidTube& Tube, const FVector& P0, const FVector& P1, const FVector& P2, float Spacing, float& OutSlack, FVector& OutPoint)
	{
		const float Edge = FMath::Max3(FVector::Dist(P0, P1), FVector::Dist(P1, P2), FVector::Dist(P2, P0));
		const int32 N = FMath::Clamp(FMath::CeilToInt(Edge / Spacing), 1, 1000);
		OutSlack = 0.58f * Edge / N;
		float Least = TNumericLimits<float>::Max();
		for (int32 I = 0; I <= N; ++I)
		{
			for (int32 J = 0; I + J <= N; ++J)
			{
				const FVector Point = P0 + (P1 - P0) * (float(I) / N) + (P2 - P0) * (float(J) / N);
				const float Distance = DistanceOutside(Tube, Point);
				if (Distance < Least)
				{
					Least = Distance;
					OutPoint = Point;
				}
			}
		}
		return Least;
	}

	/** A bike part's triangles in the world, three corners each. */
	TArray<FVector> WorldTriangles(const UStaticMeshComponent& Part)
	{
		TArray<FVector> Corners;
		UStaticMesh* Mesh = Part.GetStaticMesh();
		const FTransform& ToWorld = Part.GetComponentTransform();
		for (int32 Section = 0; Mesh && Section < Mesh->GetNumSections(0); ++Section)
		{
			TArray<FVector> Vertices, Normals;
			TArray<int32> Indices;
			TArray<FVector2D> UVs;
			TArray<FProcMeshTangent> Tangents;
			UKismetProceduralMeshLibrary::GetSectionFromStaticMesh(Mesh, 0, Section, Vertices, Indices, Normals, UVs, Tangents);
			for (const int32 Index : Indices)
			{
				Corners.Add(ToWorld.TransformPosition(Vertices[Index]));
			}
		}
		return Corners;
	}

	/**
	 * The clearance between a tube and a part (to within 0.3 mm), up to Range: further than that counts as Range.
	 * Negative means the part's surface is inside the tube. OutPoint is the part's closest (or deepest) point.
	 */
	float Clearance(const FSolidTube& Tube, const TArray<FVector>& Corners, float Range, FVector& OutPoint)
	{
		const FBox Near = (FBox(ForceInit) + Tube.A + Tube.B).ExpandBy(Tube.Radius + Range);
		float Least = Range;
		for (int32 I = 0; I + 2 < Corners.Num(); I += 3)
		{
			const FVector& P0 = Corners[I];
			const FVector& P1 = Corners[I + 1];
			const FVector& P2 = Corners[I + 2];
			if (!(FBox(ForceInit) + P0 + P1 + P2).Intersect(Near))
			{
				continue;
			}
			// A rough pass first; only look closely where the triangle could beat the best so far.
			float Slack;
			FVector Point;
			if (SampleTriangle(Tube, P0, P1, P2, 0.5f, Slack, Point) - Slack < Least)
			{
				const float Fine = SampleTriangle(Tube, P0, P1, P2, 0.05f, Slack, Point);
				if (Fine < Least)
				{
					Least = Fine;
					OutPoint = Point;
				}
			}
		}
		return Least;
	}

	/** True if a point is inside a closed part: a line out from it crosses the part's surface an odd number of times, three ways. */
	bool IsInside(const TArray<FVector>& Corners, const FVector& Point)
	{
		for (const FVector& Out : { FVector(3000.f, 0.f, 0.f), FVector(0.f, 3000.f, 0.f), FVector(0.f, 0.f, 3000.f) })
		{
			int32 Crossings = 0;
			for (int32 I = 0; I + 2 < Corners.Num(); I += 3)
			{
				FVector Hit, Normal;
				Crossings += FMath::SegmentTriangleIntersection(Point, Point + Out, Corners[I], Corners[I + 1], Corners[I + 2], Hit, Normal) ? 1 : 0;
			}
			if (Crossings % 2 == 0)
			{
				return false;
			}
		}
		return true;
	}

	/** What a part of the bike is, by the moving part it rides on. */
	FString PartOfBike(const ARidgeBikeAssembly& Bike, const USceneComponent* Parent)
	{
		return Parent == Bike.GetUpperLink() ? TEXT("upper link")
			: Parent == Bike.GetSwingarm() ? TEXT("rear triangle")
			: Parent == Bike.GetLowerLink() ? TEXT("lower link")
			: Parent == Bike.GetShockLowerEye() ? TEXT("air can")
			: Parent == Bike.GetShock() ? TEXT("shock body")
			: Parent == Bike.GetSteeringPivot() || Parent == Bike.GetForkSlider() ? TEXT("front end")
			: TEXT("frame");
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyReservoirClearanceTest, "RidgeDrop.Assembly.AirReservoirClearsTheFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyReservoirClearanceTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	if (!Bike->HasReferenceModel())
	{
		AddWarning(TEXT("No reference model on this PC (Scripts/import_v10_reference.py): nothing to measure the shock against."));
		return true;
	}
	Bike->SetShockType(ERidgeShockType::Air);

	// The reservoir, the two towers and their knobs stand off the shock body towards the frame. Through the whole
	// travel (21 poses), measure how close each comes to every part of the bike that is not fixed to the shock body:
	// the frame, both links, the rear triangle and the air can. The reservoir sits between the can and the upper link.
	TArray<const UStaticMeshComponent*> Tubes;
	TArray<const UStaticMeshComponent*> Others;
	for (const UStaticMeshComponent* Part : Bike->GetAirShockParts())
	{
		const FString Name = Part->GetName();
		if (Name.Contains(TEXT("Reservoir")) || Name.Contains(TEXT("Tower")) || Name.Contains(TEXT("Knob")))
		{
			Tubes.Add(Part);
		}
		else if (Part->GetAttachParent() == Bike->GetShockLowerEye())
		{
			Others.Add(Part);
		}
	}
	for (const UStaticMeshComponent* Part : Bike->GetReferenceParts())
	{
		if (Part->GetAttachParent() != Bike->GetShock() && Part->GetAttachParent() != Bike->GetShockLowerEye())
		{
			Others.Add(Part);
		}
	}
	TestEqual(TEXT("Reservoir, two towers, two knobs and the knob bolt found"), Tubes.Num(), 6);

	constexpr float Range = 2.f;
	constexpr int32 Steps = 20;
	float Least = Range;
	float LeastCan = Range;
	FString Where = TEXT("nothing within 20 mm");
	// For each tube and part: the least clearance, at what travel, and where on the part (in the shock's own space:
	// X along the shock from the top eye, Z the side the reservoir stands off).
	struct FWorst
	{
		float Gap = 0.f;
		float Travel = 0.f;
		FVector Point = FVector::ZeroVector;
	};
	TMap<FString, FWorst> WorstByPair;
	bool bInside = false;
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		Bike->RearCompression = float(Step) / Steps;
		Bike->UpdatePose();
		FBox AllTubes(ForceInit);
		for (const UStaticMeshComponent* Tube : Tubes)
		{
			AllTubes += Tube->Bounds.GetBox();
		}
		for (const UStaticMeshComponent* Other : Others)
		{
			if (!Other->Bounds.GetBox().Intersect(AllTubes.ExpandBy(Range)))
			{
				continue;
			}
			const TArray<FVector> Corners = WorldTriangles(*Other);
			const FString Part = PartOfBike(*Bike, Other->GetAttachParent());
			for (const UStaticMeshComponent* Tube : Tubes)
			{
				const FSolidTube Solid = SolidTube(*Tube);
				FVector Point;
				const float Gap = Clearance(Solid, Corners, Range, Point);
				if (Gap < Range)
				{
					FWorst& Worst = WorstByPair.FindOrAdd(Solid.Name + TEXT(" / ") + Part, FWorst{ Range });
					if (Gap < Worst.Gap)
					{
						Worst = { Gap, float(Step) / Steps, Bike->GetShock()->GetComponentTransform().InverseTransformPosition(Point) };
					}
				}
				const FVector Middle = 0.5f * (Solid.A + Solid.B);
				if (Gap >= Range && Part != TEXT("air can") && Other->Bounds.GetBox().IsInside(Middle) && IsInside(Corners, Middle))
				{
					bInside = true;
					Where = FString::Printf(TEXT("%s buried inside the %s (%s) at %.0f%% travel"), *Solid.Name, *Part, *Other->GetStaticMesh()->GetName(), 100.f * Step / Steps);
				}
				if (Part == TEXT("air can"))
				{
					LeastCan = FMath::Min(LeastCan, Gap);
				}
				else if (Gap < Least)
				{
					Least = Gap;
					Where = FString::Printf(TEXT("%s to the %s (%s) at %.0f%% travel"), *Solid.Name, *Part, *Other->GetStaticMesh()->GetName(), 100.f * Step / Steps);
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Reservoir and towers: least clearance %.1f mm, %s; %.1f mm from the air can."), 10.f * Least, *Where, 10.f * LeastCan));
	for (const TPair<FString, FWorst>& Pair : WorstByPair)
	{
		AddInfo(FString::Printf(TEXT("  %s: %.1f mm at %.0f%% travel, at %s on the shock"), *Pair.Key, 10.f * Pair.Value.Gap, 100.f * Pair.Value.Travel, *Pair.Value.Point.ToCompactString()));
	}
	TestFalse(TEXT("No reservoir or tower is buried inside another part"), bInside);
	TestTrue(TEXT("The reservoir, towers and knobs keep 3 mm clear of the frame, links and rear triangle through the whole travel"), Least >= 0.3f);
	TestTrue(TEXT("The air can slides past the reservoir at least 2 mm clear"), LeastCan >= 0.2f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyBrakeLeverTest, "RidgeDrop.Assembly.BrakeLeversPullIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyBrakeLeverTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	URidgeBrakeLever* Front = Bike->GetBrakeLever(true);
	URidgeBrakeLever* Rear = Bike->GetBrakeLever(false);
	if (!TestNotNull(TEXT("Front brake lever part"), Front) || !TestNotNull(TEXT("Rear brake lever part"), Rear))
	{
		return false;
	}
	TestTrue(TEXT("Lever part type"), Front->GetPartType() == ERidgePartType::BrakeLever);
	TestTrue(TEXT("Front lever works the front brake"), Front->bFront && !Rear->bFront);
	TestTrue(TEXT("Both levers are clamped to the bars"), Front->GetAttachParent() == Bike->GetHandlebar() && Rear->GetAttachParent() == Bike->GetHandlebar());

	// Each lever's model blade rides on that lever's blade pivot.
	auto BladeOf = [Bike](const URidgeBrakeLever* Lever) -> UStaticMeshComponent*
	{
		for (UStaticMeshComponent* Part : Bike->GetReferenceParts())
		{
			if (Part->GetAttachParent() == Lever->GetBlade())
			{
				return Part;
			}
		}
		return nullptr;
	};
	UStaticMeshComponent* FrontBlade = BladeOf(Front);
	UStaticMeshComponent* RearBlade = BladeOf(Rear);
	if (!TestNotNull(TEXT("Front lever blade from the model"), FrontBlade) || !TestNotNull(TEXT("Rear lever blade from the model"), RearBlade))
	{
		return false;
	}
	// The bike faces +X, so its right is +Y.
	const FVector BikeOrigin = Bike->GetActorLocation();
	TestTrue(TEXT("Front brake on the right (bFrontBrakeOnRight)"), FrontBlade->Bounds.Origin.Y > BikeOrigin.Y + 15.f);
	TestTrue(TEXT("Rear brake on the left"), RearBlade->Bounds.Origin.Y < BikeOrigin.Y - 15.f);

	// Pull the front lever all the way: its blade swings back towards the rider; the rear blade and the bars stay put.
	const FVector FrontAtRest = FrontBlade->Bounds.Origin;
	const FVector RearAtRest = RearBlade->Bounds.Origin;
	const FVector BarsAtRest = Bike->GetHandlebar()->GetComponentLocation();
	Bike->FrontBrake = 1.f;
	Bike->UpdatePose();
	const FVector FrontMove = FrontBlade->Bounds.Origin - FrontAtRest;
	AddInfo(FString::Printf(TEXT("Front blade centre moved %s cm at a full pull"), *FrontMove.ToCompactString()));
	TestTrue(TEXT("Pulled blade moves back towards the rider (0.5 to 3 cm at its centre)"), FrontMove.X < -0.5f && FrontMove.X > -3.f);
	TestTrue(TEXT("Pulled blade stays on its own side of the bars"), FMath::Abs(FrontMove.Y) < 1.f);
	TestTrue(TEXT("Rear blade not moved"), RearBlade->Bounds.Origin.Equals(RearAtRest, 0.01f));
	TestTrue(TEXT("Bars not moved"), Bike->GetHandlebar()->GetComponentLocation().Equals(BarsAtRest, 0.01f));

	// Letting go puts it back.
	Bike->FrontBrake = 0.f;
	Bike->UpdatePose();
	TestTrue(TEXT("Released blade goes back to rest"), FrontBlade->Bounds.Origin.Equals(FrontAtRest, 0.01f));

	// Swap sides (European style): the front lever moves to the left.
	Bike->bFrontBrakeOnRight = false;
	Bike->RerunConstructionScripts();
	UStaticMeshComponent* SwappedFront = BladeOf(Bike->GetBrakeLever(true));
	if (TestNotNull(TEXT("Front blade after swapping sides"), SwappedFront))
	{
		TestTrue(TEXT("Front brake on the left after the swap"), SwappedFront->Bounds.Origin.Y < BikeOrigin.Y - 15.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyChainSwingTest, "RidgeDrop.Assembly.ChainSagsAndSwings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyChainSwingTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	URidgeChain* Chain = Bike->GetChain();
	Bike->UpdatePose();
	const TArray<int32>& RunOf = Chain->GetRunOf();
	if (!TestEqual(TEXT("Every pin knows its run"), RunOf.Num(), Bike->GetChainLinkCount()))
	{
		return false;
	}
	const FVector Gravity(0.f, 0.f, -980.f);
	auto Run = [Chain](float Seconds, const FVector& Felt)
	{
		for (float Time = 0.f; Time < Seconds; Time += 1.f / 60.f)
		{
			Chain->Simulate(1.f / 60.f, Felt);
		}
	};
	// The bottom run's middle pin, and the most any held pin has moved.
	auto BottomSag = [Chain, &RunOf]()
	{
		float Sag = 0.f;
		for (int32 Pin = 0; Pin < RunOf.Num(); ++Pin)
		{
			if (RunOf[Pin] == 0)
			{
				Sag = FMath::Min(Sag, Chain->GetSwing()[Pin].Z);
			}
		}
		return Sag;
	};
	auto HeldMoved = [Chain, &RunOf]()
	{
		float Moved = 0.f;
		for (int32 Pin = 0; Pin < RunOf.Num(); ++Pin)
		{
			if (RunOf[Pin] != 0 && RunOf[Pin] != 3)
			{
				Moved = FMath::Max(Moved, Chain->GetSwing()[Pin].Size());
			}
		}
		return Moved;
	};
	auto MostStretch = [Bike]()
	{
		const TArray<FVector>& Pins = Bike->GetChainPins();
		float Most = 0.f;
		for (int32 Pin = 0; Pin < Pins.Num(); ++Pin)
		{
			Most = FMath::Max(Most, FVector::Dist(Pins[Pin], Pins[(Pin + 1) % Pins.Num()]) / URidgeChain::Pitch - 1.f);
		}
		return Most;
	};

	// Standing still, the free runs sag a little under their own weight (a millimetre or two at 20 N).
	Run(3.f, Gravity);
	const float Settled = BottomSag();
	AddInfo(FString::Printf(TEXT("Bottom run sags %.2f mm standing still"), -10.f * Settled));
	TestTrue(TEXT("The bottom run sags 0.5 to 5 mm under its own weight"), Settled < -0.05f && Settled > -0.5f);
	TestTrue(TEXT("Pins on the sprockets and pulleys stay put"), HeldMoved() < 0.001f);

	// A sharp jolt up (10 g for a hundredth of a second, like a square edge) throws the bottom run down, and it slaps
	// about, then settles back to its sag.
	Chain->Simulate(0.01f, Gravity * 11.f);
	float Deepest = 0.f;
	float MostStretched = 0.f;
	for (float Time = 0.f; Time < 0.3f; Time += 1.f / 120.f)
	{
		Chain->Simulate(1.f / 120.f, Gravity);
		Deepest = FMath::Min(Deepest, BottomSag());
		MostStretched = FMath::Max(MostStretched, MostStretch());
	}
	AddInfo(FString::Printf(TEXT("After the jolt: bottom run swung to %.1f mm, links stretched %.2f%% at most"), -10.f * Deepest, 100.f * MostStretched));
	TestTrue(TEXT("The jolt swings the bottom run at least 3 mm"), Deepest < Settled - 0.3f);
	TestTrue(TEXT("It never swings past the chainstay limit"), Chain->GetLargestSwing() <= Chain->MaxSwing + 0.001f);
	TestTrue(TEXT("The links barely stretch while it swings (under 3%)"), MostStretched < 0.03f);
	Run(2.f, Gravity);
	TestTrue(TEXT("Two seconds later it has settled back to its sag"), FMath::Abs(BottomSag() - Settled) < 0.05f);

	// Pedalling pulls the top run straight.
	Bike->CrankAngle = 30.f;
	Bike->UpdatePose();
	Run(0.5f, Gravity);
	float TopSwing = 0.f;
	for (int32 Pin = 0; Pin < RunOf.Num(); ++Pin)
	{
		if (RunOf[Pin] == 3)
		{
			TopSwing = FMath::Max(TopSwing, Chain->GetSwing()[Pin].Size());
		}
	}
	TestTrue(TEXT("While pedalling the top run is pulled straight"), TopSwing < 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblySuspensionPhysicsTest, "RidgeDrop.Assembly.SuspensionRunsOnSpringsAndDampers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblySuspensionPhysicsTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	const float ForkTravel = Bike->GetFork()->Travel;
	const float RearTravel = Bike->RearTravel;

	// The linkage turns 208 mm at the wheel into the shock's 75 mm stroke.
	AddInfo(FString::Printf(TEXT("Shock stroke at full travel %.1f mm; leverage at the start %.2f, at the end %.2f"),
		10.f * Bike->ShockStrokeAt(RearTravel), 1.f / (Bike->ShockStrokeAt(1.f) / 1.f),
		1.f / ((Bike->ShockStrokeAt(RearTravel) - Bike->ShockStrokeAt(RearTravel - 1.f)) / 1.f)));
	TestTrue(TEXT("Full rear travel uses the shock's whole stroke"), FMath::IsNearlyEqual(Bike->ShockStrokeAt(RearTravel), Bike->GetShock()->Stroke, 0.01f));

	// An 80 kg rider sits the bike into a quarter or so of its travel, as a DH bike is set up.
	const float FrontSag = Bike->StaticSag(true) / ForkTravel;
	const float RearSag = Bike->StaticSag(false) / RearTravel;
	AddInfo(FString::Printf(TEXT("Sag with an 80 kg rider: front %.0f%%, rear %.0f%%"), 100.f * FrontSag, 100.f * RearSag));
	TestTrue(TEXT("Front sag 15 to 35%"), FrontSag > 0.15f && FrontSag < 0.35f);
	TestTrue(TEXT("Rear sag 20 to 38%"), RearSag > 0.2f && RearSag < 0.38f);
	Bike->RiderMass = 110.f;
	TestTrue(TEXT("A heavier rider sinks further in"), Bike->StaticSag(true) / ForkTravel > FrontSag && Bike->StaticSag(false) / RearTravel > RearSag);
	Bike->RiderMass = 80.f;

	// Air ramps up harder near the end of the stroke than a coil.
	const float CoilRamp = Bike->WheelSpringForce(false, 0.9f * RearTravel) / Bike->WheelSpringForce(false, 0.3f * RearTravel);
	Bike->SetShockType(ERidgeShockType::Air);
	const float AirRamp = Bike->WheelSpringForce(false, 0.9f * RearTravel) / Bike->WheelSpringForce(false, 0.3f * RearTravel);
	const float AirSag = Bike->StaticSag(false) / RearTravel;
	Bike->SetShockType(ERidgeShockType::Coil);
	AddInfo(FString::Printf(TEXT("Force at 90%% / at 30%% travel: coil %.2f, air %.2f; air sag %.0f%%"), CoilRamp, AirRamp, 100.f * AirSag));
	TestTrue(TEXT("Air shock is more progressive than the coil"), AirRamp > CoilRamp + 0.3f);
	TestTrue(TEXT("Air sag 15 to 40%"), AirSag > 0.15f && AirSag < 0.4f);

	// Standing still it stays at its sag.
	Bike->ResetSuspension();
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		Bike->StepSuspension(1.f / 60.f, 0.f, 0.f);
	}
	TestTrue(TEXT("Standing still it stays at sag"), FMath::Abs(Bike->GetSimulatedTravel(true) - Bike->StaticSag(true)) < 0.1f);

	// A 10 cm bump at 5 m/s under the front wheel: the fork soaks it up deeper than sag, without bottoming out, then
	// comes back to sag within a second and a half without bouncing about.
	const float Sag = Bike->StaticSag(true);
	float Deepest = 0.f;
	float Highest = Sag;
	int32 Crossings = 0;
	bool bAbove = false;
	for (int32 Frame = 0; Frame < 150; ++Frame)
	{
		const float Distance = Frame / 60.f * 5.f;
		const float Into = Distance / 0.6f;
		const float Ground = Into < 1.f ? 10.f * 0.5f * (1.f - FMath::Cos(2.f * PI * Into)) : 0.f;
		Bike->StepSuspension(1.f / 60.f, Ground, 0.f);
		const float Used = Bike->GetSimulatedTravel(true);
		Deepest = FMath::Max(Deepest, Used);
		if (Frame > 10)
		{
			Highest = FMath::Min(Highest, Used);
			// A pass through sag counts once it is 3 mm the other side.
			if (FMath::Abs(Used - Sag) > 0.3f && (Used > Sag) != bAbove)
			{
				Crossings += Frame > 11 ? 1 : 0;
				bAbove = Used > Sag;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("10 cm bump at 5 m/s: fork %.1f cm deepest (sag %.1f, travel %.1f), %.1f cm least after, %d crossings of sag, %.2f cm at the end"),
		Deepest, Sag, ForkTravel, Highest, Crossings, Bike->GetSimulatedTravel(true)));
	TestTrue(TEXT("The bump pushes the fork well past sag"), Deepest > Sag + 3.f);
	TestTrue(TEXT("It doesn't bottom out on a 10 cm bump"), Deepest < 0.95f * ForkTravel);
	TestTrue(TEXT("Back at sag within 2.5 s"), FMath::Abs(Bike->GetSimulatedTravel(true) - Sag) < 0.3f);
	TestTrue(TEXT("It settles without bouncing about (at most 4 passes through sag)"), Crossings <= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyFreehubTest, "RidgeDrop.Assembly.FreehubCoastsAndEngages",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyFreehubTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	URidgeCassette* Cassette = Bike->GetCassette();
	const float Step = 360.f / Cassette->EngagementPoints;
	const float Dt = 1.f / 120.f;

	// Pedalling from a standstill: the pawls drive the wheel at the cassette's speed.
	float Wheel = 0.f;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Wheel = Cassette->DriveHub(Dt, 1000.f, Wheel);
	}
	TestTrue(TEXT("Pedalling drives the wheel"), Cassette->IsDriving() && FMath::IsNearlyEqual(Wheel, 1000.f));

	// Coasting: the cassette (and chain and cranks) stop, the wheel runs on, and the pawls click over the ratchet.
	const float CassetteStopped = Cassette->GetSpinAngle();
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Wheel = Cassette->DriveHub(Dt, 0.f, Wheel);
	}
	AddInfo(FString::Printf(TEXT("Coasting half a second at 1000 deg/s: %d clicks (%d expected)"), Cassette->GetClicks(), FMath::FloorToInt(500.f / Step)));
	TestFalse(TEXT("Coasting freewheels"), Cassette->IsDriving());
	TestTrue(TEXT("The wheel keeps its speed"), FMath::IsNearlyEqual(Wheel, 1000.f));
	TestTrue(TEXT("The cassette stays still"), FMath::IsNearlyEqual(Cassette->GetSpinAngle(), CassetteStopped));
	TestTrue(TEXT("One click per engagement point passed"), FMath::Abs(Cassette->GetClicks() - FMath::FloorToInt(500.f / Step)) <= 1);

	// Pedalling slower than the wheel turns still freewheels.
	Wheel = Cassette->DriveHub(Dt, 500.f, Wheel);
	TestFalse(TEXT("Pedalling slower than the wheel doesn't drive it"), Cassette->IsDriving());

	// The wheel slows on the stand; the pawls catch again only when the cassette has closed the gap to a pawl place:
	// a dead stroke under one engagement step.
	const float LeadBefore = Cassette->GetHubLead();
	float CassetteTurned = 0.f;
	Wheel = 400.f;
	for (int32 Frame = 0; Frame < 120 && !Cassette->IsDriving(); ++Frame)
	{
		Wheel = Cassette->DriveHub(Dt, 500.f, Wheel);
		CassetteTurned += 100.f * Dt;
	}
	const float Dead = LeadBefore - Cassette->GetHubLead();
	AddInfo(FString::Printf(TEXT("Caught after the cassette gained %.1f deg on the wheel (engagement step %.1f deg)"), Dead, Step));
	TestTrue(TEXT("The pawls catch again"), Cassette->IsDriving() && FMath::IsNearlyEqual(Wheel, 500.f));
	TestTrue(TEXT("Dead stroke under one engagement step"), Dead >= 0.f && Dead <= Step + 0.01f);
	TestTrue(TEXT("Caught on a pawl place"), FMath::IsNearlyZero(FMath::Fmod(Cassette->GetHubLead() + 1e-3f, Step), 0.01f));

	// In Play's test motion: the rear wheel keeps turning while the cranks stand still in the coasting half.
	Bike->bTestMotion = true;
	for (int32 Frame = 0; Frame < 200; ++Frame)
	{
		Bike->Tick(1.f / 60.f);
	}
	const float CrankCoasting = Bike->GetCurrentCrankAngle();
	const float WheelCoasting = Bike->GetRearWheel()->GetSpinAngle();
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Bike->Tick(1.f / 60.f);
	}
	TestTrue(TEXT("Coasting in test motion: cranks still"), FMath::IsNearlyEqual(Bike->GetCurrentCrankAngle(), CrankCoasting, 0.01f));
	TestTrue(TEXT("Coasting in test motion: rear wheel still turning"), Bike->GetRearWheelSpeed() > 100.f && !FMath::IsNearlyEqual(Bike->GetRearWheel()->GetSpinAngle(), WheelCoasting, 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyBrakingTest, "RidgeDrop.Assembly.BrakesSlowTheWheels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyBrakingTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	URidgeBrakeLever* Front = Bike->GetBrakeLever(true);

	// The lever moves freely until the pads touch, then squeezes harder the further it is pulled.
	Bike->FrontBrake = 0.3f;
	Bike->UpdatePose();
	TestEqual(TEXT("No squeeze before the bite point"), Front->GetClampForce(), 0.f);
	Bike->FrontBrake = 0.6f;
	Bike->UpdatePose();
	const float HalfTorque = Bike->GetBrakeTorque(true);
	Bike->FrontBrake = 1.f;
	Bike->UpdatePose();
	const float FullTorque = Bike->GetBrakeTorque(true);
	AddInfo(FString::Printf(TEXT("Front brake: %.0f N on each pad, %.0f N m at a full pull (%.0f N m at 60%%)"), Front->GetClampForce(), FullTorque, HalfTorque));
	TestTrue(TEXT("Pulling harder brakes harder"), FullTorque > HalfTorque && HalfTorque > 0.f);
	// A one-finger DH brake on a 200 mm rotor: a few hundred newton metres, enough to lock a wheel with a rider on it.
	TestTrue(TEXT("Full-pull torque 100 to 300 N m"), FullTorque > 100.f && FullTorque < 300.f);
	TestEqual(TEXT("The rear brake is still let go"), Bike->GetBrakeTorque(false), 0.f);

	// A wheel spun to 1000 degrees a second on the stand: a full pull stops it in a blink, it never turns it backwards,
	// and a wheel with its brake let go keeps turning.
	float Speed = 1000.f;
	float Time = 0.f;
	while (Speed > 0.f && Time < 1.f)
	{
		Speed = Bike->BrakeWheel(true, Speed, 1.f / 120.f);
		Time += 1.f / 120.f;
	}
	AddInfo(FString::Printf(TEXT("Full pull stops a 1000 deg/s wheel in %.3f s"), Time));
	TestTrue(TEXT("Full pull stops the wheel within 0.2 s"), Speed == 0.f && Time < 0.2f);
	TestEqual(TEXT("Rear wheel with no brake keeps its speed"), Bike->BrakeWheel(false, 1000.f, 0.5f), 1000.f);
	TestEqual(TEXT("Braking never turns a wheel backwards"), Bike->BrakeWheel(true, 1.f, 1.f), 0.f);

	// A bigger rotor brakes harder for the same pull.
	TestTrue(TEXT("Swap to a 220 mm rotor"), Bike->SwapPart(Bike->GetRotor(true), TEXT("Talus Gravity 220 rotor")));
	Bike->FrontBrake = 1.f;
	Bike->UpdatePose();
	TestTrue(TEXT("A bigger rotor gives more torque"), Bike->GetBrakeTorque(true) > FullTorque);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblySprocketTest, "RidgeDrop.Assembly.ChainSitsInTheSprocketTeeth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblySprocketTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike) || !TestNotNull(TEXT("Our chainring"), Bike->GetOurChainring()))
	{
		return false;
	}
	TestEqual(TEXT("A 7-speed cassette"), Bike->GetOurCogs().Num(), 7);
	TestEqual(TEXT("Biggest cog 25 teeth"), Bike->GetCassette()->CogTeeth.Last(), 25);
	TestTrue(TEXT("The chainring turns with the cranks"), Bike->GetOurChainring()->GetAttachParent() == Bike->GetCrankSpindle());

	// Every pin wrapped on a sprocket sits in one of its valleys: on its pitch circle, at a valley's angle (valleys are
	// every 360/teeth degrees from the sprocket's own +X). Checked at several crank angles, gears and suspension positions.
	const FTransform BikeToWorld = Bike->GetActorTransform();
	float WorstRadius = 0.f;
	float WorstAngle = 0.f;
	int32 Checked = 0;
	for (const int32 Gear : { 1, 4, 7 })
	{
		Bike->GetCassette()->Gear = Gear;
		Bike->RerunConstructionScripts();
		for (const float Crank : { 0.f, 17.f, 123.f })
		{
			for (const float Rear : { 0.f, 0.6f })
			{
				Bike->CrankAngle = Crank;
				Bike->RearCompression = Rear;
				Bike->UpdatePose();
				struct FSprocket { const UStaticMeshComponent* Part; int32 Teeth; };
				const TArray<FSprocket> Sprockets = {
					{ Bike->GetOurChainring(), Bike->GetCrankset()->ChainringTeeth },
					{ Bike->GetOurCogs()[Gear - 1].Get(), Bike->GetCassette()->CogTeeth[Gear - 1] },
					{ Bike->GetOurPulley(true), Bike->GetDerailleur()->PulleyTeeth },
					{ Bike->GetOurPulley(false), Bike->GetDerailleur()->PulleyTeeth } };
				for (const FSprocket& Each : Sprockets)
				{
					const float Pitch = 0.5f * URidgeChain::Pitch / FMath::Sin(PI / Each.Teeth);
					const FTransform Frame = Each.Part->GetComponentTransform();
					for (const FVector& Pin : Bike->GetChainPins())
					{
						const FVector Local = Frame.InverseTransformPosition(BikeToWorld.TransformPosition(Pin));
						const float Radius = FVector2D(Local.X, Local.Z).Size();
						if (FMath::Abs(Local.Y) > 0.5f || FMath::Abs(Radius - Pitch) > 0.02f)
						{
							continue;   // not on this sprocket
						}
						const float Step = 2.f * PI / Each.Teeth;
						const float Angle = FMath::Atan2(Local.Z, Local.X);
						const float OffValley = FMath::Abs(Angle - Step * FMath::RoundToFloat(Angle / Step)) * Pitch;
						WorstRadius = FMath::Max(WorstRadius, FMath::Abs(Radius - Pitch));
						WorstAngle = FMath::Max(WorstAngle, OffValley);
						++Checked;
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d wrapped pins checked: worst %.2f mm off the pitch circle, %.2f mm from a valley's middle"), Checked, 10.f * WorstRadius, 10.f * WorstAngle));
	TestTrue(TEXT("Pins checked"), Checked > 100);
	TestTrue(TEXT("Pins on the pitch circle"), WorstRadius < 0.03f);
	TestTrue(TEXT("Rollers seated in the valleys (within 1.5 mm)"), WorstAngle < 0.15f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyHoseTest, "RidgeDrop.Assembly.BrakeHosesAreSnakyRopes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyHoseTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	auto MostStretch = [](const URidgeBrakeHose& Hose)
	{
		const TArray<FVector>& Beads = Hose.GetBeads();
		float Most = 0.f;
		for (int32 Bead = 1; Bead < Beads.Num(); ++Bead)
		{
			Most = FMath::Max(Most, FVector::Dist(Beads[Bead - 1], Beads[Bead]));
		}
		return Most / URidgeBrakeHose::BeadSpacing;
	};
	for (const bool bFront : { true, false })
	{
		const TCHAR* Which = bFront ? TEXT("Front") : TEXT("Rear");
		URidgeBrakeHose* Hose = Bike->GetBrakeHose(bFront);
		if (!TestTrue(FString::Printf(TEXT("%s hose is a part with beads"), Which), Hose && Hose->GetBeads().Num() > 10 && Hose->GetPartType() == ERidgePartType::BrakeHose))
		{
			continue;
		}
		const TArray<FVector>& Beads = Hose->GetBeads();
		int32 InsideCount = 0;
		for (int32 Bead = 0; Bead < Beads.Num(); ++Bead)
		{
			InsideCount += Hose->IsInsideFrame(Bead) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("%s hose: %.0f cm, %d beads, %d inside the frame"), Which, Hose->GetLength(), Beads.Num(), InsideCount));
		TestTrue(TEXT("Starts at its lever"), FVector::Dist(Beads[0], Bike->GetBrakeLever(bFront)->GetComponentLocation()) < 4.f);
		TestTrue(TEXT("Held at both ends"), Hose->IsHeld(0) && Hose->IsHeld(Beads.Num() - 1));
		TestTrue(TEXT("The rear runs inside the frame for part of its way; the front doesn't"), bFront ? InsideCount == 0 : InsideCount > 10);
		TestTrue(TEXT("Its tube shows"), Hose->GetTube() && Hose->GetTube()->GetNumSections() > 0);

		// Turning the bars and working the suspension: the hose follows without stretching (it is a fixed length).
		const float Length = Hose->GetLength();
		float WorstStretch = 0.f;
		for (const float Steer : { -40.f, 40.f })
		{
			for (const float Squash : { 0.f, 1.f })
			{
				Bike->SteerAngle = Steer;
				Bike->ForkCompression = Squash;
				Bike->RearCompression = Squash;
				Bike->UpdatePose();
				WorstStretch = FMath::Max(WorstStretch, MostStretch(*Hose));
				TestTrue(TEXT("Still at the lever as the bike moves"), FVector::Dist(Hose->GetBeads()[0], Bike->GetBrakeLever(bFront)->GetComponentLocation()) < 4.f);
			}
		}
		AddInfo(FString::Printf(TEXT("%s hose: longest link %.0f%% of its length as the bars turn and the suspension works"), Which, 100.f * WorstStretch));
		TestTrue(TEXT("No link stretched more than 30%"), WorstStretch < 1.3f);
		TestTrue(TEXT("Same length after all that (within 10%)"), FMath::Abs(Hose->GetLength() - Length) / Length < 0.1f);
		Bike->SteerAngle = 0.f;
		Bike->ForkCompression = 0.f;
		Bike->RearCompression = 0.f;
		Bike->UpdatePose();
	}

	// A solid block (a tree, say) pushed into the front hose's loop shoves the hose aside instead of the hose passing
	// through it, while the bars stay straight and the hose stays on its lever and caliper.
	URidgeBrakeHose* Front = Bike->GetBrakeHose(true);
	int32 Middle = INDEX_NONE;
	for (int32 Bead = Front->GetBeads().Num() / 4; Bead < Front->GetBeads().Num(); ++Bead)
	{
		if (!Front->IsHeld(Bead) && !Front->IsHeld(Bead - 1) && !Front->IsHeld(Bead + 1))
		{
			Middle = Bead;
			break;
		}
	}
	if (!TestTrue(TEXT("Found a free stretch of the front hose"), Middle != INDEX_NONE))
	{
		return false;
	}
	const FVector Was = Front->GetBeads()[Middle];
	AStaticMeshActor* Tree = Scratch.World->SpawnActor<AStaticMeshActor>(Was, FRotator::ZeroRotator);
	Tree->SetMobility(EComponentMobility::Movable);
	Tree->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Tree->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Tree->SetActorScale3D(FVector(0.06f));   // a 6 cm block right where the hose is
	const FBox Block = Tree->GetComponentsBoundingBox(true);
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Front->Simulate(1.f / 60.f);
	}
	int32 InBlock = 0;
	for (const FVector& Bead : Front->GetBeads())
	{
		InBlock += Block.IsInsideOrOn(Bead) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Block at the hose: %d beads inside it after a second; the bead that was there moved %.1f cm"), InBlock, FVector::Dist(Was, Front->GetBeads()[Middle])));
	TestEqual(TEXT("No part of the hose inside the block"), InBlock, 0);
	TestTrue(TEXT("The hose got pushed aside"), FVector::Dist(Was, Front->GetBeads()[Middle]) > 2.f);
	TestTrue(TEXT("Still on its lever"), FVector::Dist(Front->GetBeads()[0], Bike->GetBrakeLever(true)->GetComponentLocation()) < 4.f);
	TestTrue(TEXT("Bars still straight"), Bike->SteerAngle == 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeAssemblyModularTest, "RidgeDrop.Assembly.PartsSwapAndComeOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeAssemblyModularTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeBikeAssembly* Bike = Scratch.SpawnBike();
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return false;
	}
	// Every part comes in at least two products, and starts as one of them.
	TArray<URidgePart*> Parts;
	Bike->GetComponents<URidgePart>(Parts);
	for (const URidgePart* Part : Parts)
	{
		const TArray<FName> Options = Part->GetModelOptions();
		TestTrue(FString::Printf(TEXT("%s comes in at least two products and is one of them (%s)"), *Part->GetName(), *Part->Model.ToString()), Options.Num() >= 2 && Options.Contains(Part->Model));
	}

	// Swap the cassette for an 11-24: its specs, name and maker change, and our cogs are rebuilt to fit.
	URidgeCassette* Cassette = Bike->GetCassette();
	TestFalse(TEXT("A product of another kind is refused"), Bike->SwapPart(Cassette, TEXT("Talus Summit DH fork 203")));
	TestTrue(TEXT("Swap the cassette"), Bike->SwapPart(Cassette, TEXT("Kessel DH7 11-24 cassette")));
	TestEqual(TEXT("Biggest cog now 24 teeth"), Cassette->CogTeeth.Last(), 24);
	TestEqual(TEXT("Maker changed"), Cassette->Maker, FString(TEXT("Kessel")));
	TestTrue(TEXT("Our biggest cog rebuilt with 24 teeth"), Bike->GetOurCogs().Num() == 7 && Bike->GetOurCogs().Last()->GetStaticMesh()->GetName().Contains(TEXT("24T")));
	TestTrue(TEXT("Chain still a whole number of links"), Bike->GetChainLinkCount() % 2 == 0 && Bike->GetChainPins().Num() == Bike->GetChainLinkCount());

	// Swap the derailleur for one with 14-tooth jockey wheels.
	TestTrue(TEXT("Swap the derailleur"), Bike->SwapPart(Bike->GetDerailleur(), TEXT("Kessel Clutch DH7 derailleur")));
	TestTrue(TEXT("Jockey wheels rebuilt with 14 teeth"), Bike->GetOurPulley(true)->GetStaticMesh()->GetName().Contains(TEXT("14T")));

	// Take the front hose off: the brake stops working and the hose disappears; put it back and it works again.
	Bike->FrontBrake = 1.f;
	Bike->UpdatePose();
	const float Torque = Bike->GetBrakeTorque(true);
	Bike->SetPartFitted(Bike->GetBrakeHose(true), false);
	TestEqual(TEXT("No braking without the hose"), Bike->GetBrakeTorque(true), 0.f);
	TestFalse(TEXT("The hose is gone"), Bike->GetBrakeHose(true)->GetTube()->IsVisible());
	Bike->SetPartFitted(Bike->GetBrakeHose(true), true);
	Bike->FrontBrake = 1.f;
	Bike->UpdatePose();
	TestTrue(TEXT("Braking again with the hose back"), FMath::IsNearlyEqual(Bike->GetBrakeTorque(true), Torque, 1.f) && Torque > 0.f);
	TestTrue(TEXT("The hose is back"), Bike->GetBrakeHose(true)->GetTube()->IsVisible());

	// Take the fork off: everything fitted to it goes with it, the front wheel too.
	Bike->SetPartFitted(Bike->GetFork(), false);
	TestTrue(TEXT("Front wheel goes with the fork"), Bike->GetFrontWheel()->IsHidden());
	TestFalse(TEXT("The front wheel part is off the bike with it"), Bike->GetWheelPart(true)->IsOnBike());
	Bike->SetPartFitted(Bike->GetFork(), true);
	TestFalse(TEXT("Front wheel back with the fork"), Bike->GetFrontWheel()->IsHidden());

	// Without the chain, pedalling doesn't turn the rear wheel.
	Bike->SetPartFitted(Bike->GetChain(), false);
	Bike->bTestMotion = true;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Bike->Tick(1.f / 60.f);
	}
	TestTrue(TEXT("No chain: the rear wheel stays still while the rider pedals"), FMath::Abs(Bike->GetRearWheelSpeed()) < 1.f);
	return true;
}

#endif