#include "RidgeBikeAssembly.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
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
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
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

	// Reference: size L, mid setting, of the V10-referenced DH frame (published geometry, mm).
	const FVector BB = Bike->GetActorLocation();
	const FVector FrontAxle = Bike->GetFrontAxleLocation() - BB;
	const FVector RearAxle = Bike->GetRearAxleLocation() - BB;
	const FVector HeadTop = Bike->GetHeadAxis()->GetComponentLocation() - BB;
	const float Wheelbase = FrontAxle.X - RearAxle.X;
	const float Chainstay = RearAxle.Size();
	const float HeadAngle = FMath::RadiansToDegrees(FMath::Atan2(SteeringAxis(*Bike).Z, -SteeringAxis(*Bike).X));
	const float FrontGround = FrontAxle.Z - (Front->TyreMajorRadius + Front->TyreMinorRadius);
	const float RearGround = RearAxle.Z - (Rear->TyreMajorRadius + Rear->TyreMinorRadius);
	AddInfo(FString::Printf(TEXT("Reach %.1f, stack %.1f, head angle %.2f, chainstay %.1f, wheelbase %.1f, front centre %.1f, BB drop %.1f, BB height %.1f (cm)"),
		HeadTop.X, HeadTop.Z, HeadAngle, Chainstay, Wheelbase, FrontAxle.X, FrontAxle.Z, -FrontGround));
	TestTrue(TEXT("Reach 474 mm"), FMath::IsNearlyEqual(HeadTop.X, 47.4f, 0.3f));
	TestTrue(TEXT("Stack 638 mm"), FMath::IsNearlyEqual(HeadTop.Z, 63.8f, 0.3f));
	TestTrue(TEXT("Head angle 62.9 deg"), FMath::IsNearlyEqual(HeadAngle, 62.9f, 0.2f));
	TestTrue(TEXT("Chainstay 456 mm"), FMath::IsNearlyEqual(Chainstay, 45.6f, 0.3f));
	TestTrue(TEXT("Wheelbase 1303 mm"), FMath::IsNearlyEqual(Wheelbase, 130.3f, 0.3f));
	TestTrue(TEXT("Front centre 847 mm"), FMath::IsNearlyEqual(FrontAxle.X, 84.7f, 0.3f));
	TestTrue(TEXT("BB drop 19 mm below the front axle"), FMath::IsNearlyEqual(FrontAxle.Z, 1.9f, 0.3f));
	TestTrue(TEXT("BB height 355 mm"), FMath::IsNearlyEqual(-FrontGround, 35.55f, 0.3f));
	TestTrue(TEXT("Both tyres stand on the same ground"), FMath::IsNearlyEqual(FrontGround, RearGround, 0.3f));
	TestTrue(TEXT("Axles in the bike's middle plane"), FMath::IsNearlyZero(FrontAxle.Y, 0.01f) && FMath::IsNearlyZero(RearAxle.Y, 0.01f));
	TestTrue(TEXT("Front wheel stands upright"), FMath::IsNearlyEqual(Front->GetActorRightVector().Y, 1.f, 1e-3f));

	// The rear shock goes between these two points in B4: 250 mm eye to eye, driven by the lower link.
	AddInfo(FString::Printf(TEXT("Shock mounts %.2f cm apart"), Bike->GetShockLength()));
	TestTrue(TEXT("Shock mounts fit a 250 mm shock"), FMath::IsNearlyEqual(Bike->GetShockLength(), 25.f, 0.1f));
	TestTrue(TEXT("Lower link drives the shock"), Bike->GetShockMountLink()->GetAttachParent() == Bike->GetLowerLink());
	TestTrue(TEXT("Rear wheel hangs off the rear triangle"), Rear->GetAttachParentActor() == Bike
		&& Rear->GetRootComponent()->GetAttachParent()->GetAttachParent() == Bike->GetSwingarm());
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
	const FTransform HeadTubeRest = Bike->GetHeadTube()->GetComponentTransform();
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
	TestTrue(TEXT("Shock goes from 250 to 175 mm (75 mm stroke)"), FMath::IsNearlyEqual(LastShock, 17.5f, 0.2f));
	TestTrue(TEXT("Upper and lower links turn in opposite directions"), bCounterRotate);
	TestTrue(TEXT("Front triangle did not move"), Bike->GetHeadTube()->GetComponentTransform().Equals(HeadTubeRest, 1e-3f));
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
	const FTransform HeadTubeStraight = Bike->GetHeadTube()->GetComponentTransform();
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
	TestTrue(TEXT("Frame did not move"), Bike->GetHeadTube()->GetComponentTransform().Equals(HeadTubeStraight, 1e-3f));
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
		const float Expected = Bike->ForkTravel * Compression;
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
	TestTrue(TEXT("Turned fork compresses along the steering axis"), FMath::IsNearlyEqual((Bike->GetFrontAxleLocation() - TurnedExtended) | Axis, 10.f, 0.01f));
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

	const FVector Straight = Bike->GetFrontAxleLocation();
	const FVector RearRest = Bike->GetRearAxleLocation();
	Bike->bTestMotion = true;
	// Two seconds in: bars a quarter of the way through their sway, fork fully compressed, rear three-quarters in.
	for (int32 Step = 0; Step < 20; ++Step)
	{
		Bike->Tick(0.1f);
	}
	const FVector Moved = Bike->GetFrontAxleLocation();
	AddInfo(FString::Printf(TEXT("After 2 s of test motion the front axle moved %.1f cm"), FVector::Dist(Straight, Moved)));
	TestTrue(TEXT("Test motion turns the bars"), FMath::Abs(Moved.Y - Straight.Y) > 1.f);
	TestTrue(TEXT("Test motion compresses the fork"), ((Moved - Straight) | SteeringAxis(*Bike)) > 15.f);
	TestTrue(TEXT("Test motion works the rear suspension"), Bike->GetRearAxleLocation().Z - RearRest.Z > 10.f);
	TestTrue(TEXT("Test motion leaves the settings alone"), Bike->SteerAngle == 0.f && Bike->ForkCompression == 0.f && Bike->RearCompression == 0.f);
	return true;
}

#endif
