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

	const FVector FrontAxle = Bike->GetFrontAxleLocation();
	const FVector RearAxle = Bike->GetRearAxleLocation();
	const float Wheelbase = FVector::Dist2D(FrontAxle, RearAxle);
	const FVector BB = Bike->GetActorLocation();
	const float HeadAngle = FMath::RadiansToDegrees(FMath::Atan2(SteeringAxis(*Bike).Z, -SteeringAxis(*Bike).X));
	AddInfo(FString::Printf(TEXT("Wheelbase %.1f cm, head angle %.1f deg, BB %.1f cm below the rear axle and %.1f cm below the front axle"),
		Wheelbase, HeadAngle, RearAxle.Z - BB.Z, FrontAxle.Z - BB.Z));
	TestTrue(TEXT("Wheelbase is 127-131 cm"), FMath::IsWithin(Wheelbase, 127.f, 131.f));
	TestTrue(TEXT("Head angle is 63.5 deg"), FMath::IsNearlyEqual(HeadAngle, 63.5f, 0.05f));
	TestTrue(TEXT("Both axles are level within 1 cm"), FMath::Abs(FrontAxle.Z - RearAxle.Z) < 1.f);
	TestTrue(TEXT("Axles in the bike's middle plane"), FMath::IsNearlyZero(FrontAxle.Y - BB.Y, 0.01f) && FMath::IsNearlyZero(RearAxle.Y - BB.Y, 0.01f));
	TestTrue(TEXT("Front wheel stands upright"), FMath::IsNearlyEqual(Front->GetActorRightVector().Y, 1.f, 1e-3f));

	// The rear shock goes between these two points in B4: 250 mm eye to eye.
	const float ShockLength = FVector::Dist(Bike->GetShockMountFrame()->GetComponentLocation(), Bike->GetShockMountSwingarm()->GetComponentLocation());
	AddInfo(FString::Printf(TEXT("Shock mounts %.1f cm apart"), ShockLength));
	TestTrue(TEXT("Shock mounts fit a 250 mm shock"), FMath::IsNearlyEqual(ShockLength, 25.f, 0.1f));
	TestTrue(TEXT("Swingarm shock mount moves with the swingarm"), Bike->GetShockMountSwingarm()->GetAttachParent() == Bike->GetMainPivot());
	TestTrue(TEXT("Rear wheel hangs off the main pivot"), Rear->GetAttachParentActor() == Bike
		&& Rear->GetRootComponent()->GetAttachParent()->GetAttachParent() == Bike->GetMainPivot());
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
	Bike->bTestMotion = true;
	// Two seconds in: bars a quarter of the way through their sway, fork fully compressed.
	for (int32 Step = 0; Step < 20; ++Step)
	{
		Bike->Tick(0.1f);
	}
	const FVector Moved = Bike->GetFrontAxleLocation();
	AddInfo(FString::Printf(TEXT("After 2 s of test motion the front axle moved %.1f cm"), FVector::Dist(Straight, Moved)));
	TestTrue(TEXT("Test motion turns the bars"), FMath::Abs(Moved.Y - Straight.Y) > 1.f);
	TestTrue(TEXT("Test motion compresses the fork"), ((Moved - Straight) | SteeringAxis(*Bike)) > 15.f);
	TestTrue(TEXT("Test motion leaves the settings alone"), Bike->SteerAngle == 0.f && Bike->ForkCompression == 0.f);
	return true;
}

#endif
