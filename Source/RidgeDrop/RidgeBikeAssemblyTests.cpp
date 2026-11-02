#include "RidgeBikeAssembly.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Editor.h"
#include "Kismet/GameplayStatics.h"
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

	// Reference: measured from the V10-referenced reference model (cm). Published size L figures for comparison:
	// reach 47.4, stack 63.8, head angle 62.9, chainstay 45.6, wheelbase 130.3, front centre 84.7, BB drop 1.9, BB height 35.55.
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
	TestTrue(TEXT("Reach matches the model (47.9)"), FMath::IsNearlyEqual(HeadTop.X, 47.88f, 0.3f));
	TestTrue(TEXT("Stack matches the model (65.6)"), FMath::IsNearlyEqual(HeadTop.Z, 65.64f, 0.3f));
	TestTrue(TEXT("Head angle matches the model (62.7)"), FMath::IsNearlyEqual(HeadAngle, 62.67f, 0.2f));
	TestTrue(TEXT("Chainstay matches the model (45.7)"), FMath::IsNearlyEqual(Chainstay, 45.74f, 0.3f));
	TestTrue(TEXT("Wheelbase matches the model (131.0)"), FMath::IsNearlyEqual(Wheelbase, 131.02f, 0.3f));
	TestTrue(TEXT("Front centre matches the model (85.3)"), FMath::IsNearlyEqual(FrontAxle.X, 85.28f, 0.3f));
	TestTrue(TEXT("BB 1.2 cm below the front axle, as in the model"), FMath::IsNearlyEqual(FrontAxle.Z, 1.2f, 0.3f));
	TestTrue(TEXT("BB height 36.3"), FMath::IsNearlyEqual(-FrontGround, 36.3f, 0.3f));
	TestTrue(TEXT("Within 2 cm of the published geometry"), FMath::Abs(HeadTop.X - 47.4f) < 2.f && FMath::Abs(HeadTop.Z - 63.8f) < 2.f
		&& FMath::Abs(Wheelbase - 130.3f) < 2.f && FMath::Abs(HeadAngle - 62.9f) < 0.5f);
	TestTrue(TEXT("Both tyres stand on the same ground"), FMath::IsNearlyEqual(FrontGround, RearGround, 0.3f));
	TestTrue(TEXT("Axles in the bike's middle plane"), FMath::IsNearlyZero(FrontAxle.Y, 0.01f) && FMath::IsNearlyZero(RearAxle.Y, 0.01f));
	TestTrue(TEXT("Front wheel stands upright"), FMath::IsNearlyEqual(Front->GetActorRightVector().Y, 1.f, 1e-3f));

	// The rear shock goes between these two points in B4: 250 mm eye to eye, driven by the lower link.
	AddInfo(FString::Printf(TEXT("Shock mounts %.2f cm apart"), Bike->GetShockLength()));
	TestTrue(TEXT("Shock mounts are 24.7 cm apart, as in the model (a 250 mm shock at rest)"), FMath::IsNearlyEqual(Bike->GetShockLength(), 24.71f, 0.05f));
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
	AddInfo(FString::Printf(TEXT("Shock stroke over the full travel: %.1f mm"), (24.71f - LastShock) * 10.f));
	TestTrue(TEXT("Shock stroke is the model's 46-47 mm"), FMath::IsWithin(24.71f - LastShock, 4.4f, 4.9f));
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
	TestTrue(TEXT("Turned fork compresses along the steering axis"), FMath::IsNearlyEqual((Bike->GetFrontAxleLocation() - TurnedExtended) | Axis, Bike->ForkTravel * 0.5f, 0.01f));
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
	TestFalse(TEXT("No greybox wheel showing at the front"), Bike->GetFrontWheel()->GetTyre()->IsVisible());
	TestFalse(TEXT("No greybox wheel showing at the rear"), Bike->GetRearWheel()->GetTyre()->IsVisible());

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
	Bike->UpdatePose();
	Bike->RearCompression = 0.f;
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
		const FVector ShockAxis = (Bike->GetShockMountLink()->GetComponentLocation() - Bike->GetShockMountFrame()->GetComponentLocation()).GetSafeNormal();
		WorstSeat = FMath::Max(WorstSeat, (SpringAxis - ShockAxis).Size() * 10.f);
	}
	AddInfo(FString::Printf(TEXT("Spring %.2f cm at rest, %.2f cm at full travel (shock %.2f cm); worst seat drift %.4f cm"),
		SpringRest, Last, Bike->GetShockLength(), WorstSeat));
	TestTrue(TEXT("Spring gets shorter all the way through the travel"), bShorter);
	TestTrue(TEXT("Spring shortens by as much as the shock"), FMath::IsNearlyEqual(SpringRest - Last, 24.71f - Bike->GetShockLength(), 0.05f));
	TestTrue(TEXT("Spring ends stay on their seats, along the shock"), WorstSeat < 0.01f);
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

#endif
