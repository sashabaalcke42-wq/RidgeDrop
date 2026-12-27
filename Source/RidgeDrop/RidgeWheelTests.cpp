#include "RidgeWheel.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

// These spawn the wheel in an empty throwaway world (no map, no Play) and check how it is built and how it turns.
// Run from a terminal: UnrealEditor-Cmd.exe RidgeDrop.uproject -ExecCmds="Automation RunTests RidgeDrop.Wheel; Quit" -nullrhi -unattended

namespace RidgeWheelTest
{
	/** An empty game world that only lives for one test. */
	struct FScratchWorld
	{
		UWorld* World = nullptr;

		FScratchWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("RidgeWheelTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
		}

		~FScratchWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		ARidgeWheel* SpawnWheel() const
		{
			return World->SpawnActor<ARidgeWheel>(FVector(0.f, 0.f, 60.f), FRotator::ZeroRotator);
		}
	};

	/** A spoke's two ends, in the wheel's space: its hub end (near the axle) and its rim end. */
	void SpokeEnds(const UInstancedStaticMeshComponent& Spokes, int32 Index, FVector& OutHub, FVector& OutRim)
	{
		// The spoke runs along its own Z axis, so its ends are half its length out from its middle.
		FTransform Instance;
		Spokes.GetInstanceTransform(Index, Instance, false);
		const FVector A = Instance.TransformPosition(FVector(0.f, 0.f, 50.f));
		const FVector B = Instance.TransformPosition(FVector(0.f, 0.f, -50.f));
		const bool bAOut = FVector(A.X, 0.f, A.Z).Size() > FVector(B.X, 0.f, B.Z).Size();
		OutRim = bAOut ? A : B;
		OutHub = bAOut ? B : A;
	}

	float AngleOf(const FVector& Point)
	{
		const float Degrees = FMath::RadiansToDegrees(FMath::Atan2(Point.Z, Point.X));
		return Degrees < 0.f ? Degrees + 360.f : Degrees;
	}

	/** Angle of a spoke's rim hole around the axle, in degrees from 0 to 360. */
	float SpokeAngle(const UInstancedStaticMeshComponent& Spokes, int32 Index)
	{
		FVector Hub, Rim;
		SpokeEnds(Spokes, Index, Hub, Rim);
		return AngleOf(Rim);
	}

	/** Do two spokes cross, seen side-on (projected onto the wheel's plane)? Sharing an end does not count. */
	bool SpokesCross(const FVector& A0, const FVector& A1, const FVector& B0, const FVector& B1)
	{
		auto Side = [](const FVector& P, const FVector& Q, const FVector& R) { return (Q.X - P.X) * (R.Z - P.Z) - (Q.Z - P.Z) * (R.X - P.X); };
		const float D1 = Side(A0, A1, B0);
		const float D2 = Side(A0, A1, B1);
		const float D3 = Side(B0, B1, A0);
		const float D4 = Side(B0, B1, A1);
		return D1 * D2 < 0.f && D3 * D4 < 0.f;
	}
}

using namespace RidgeWheelTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelBuildsSpokesTest, "RidgeDrop.Wheel.BuildsOneSpokePerSetting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelBuildsSpokesTest::RunTest(const FString& Parameters)
{
	RidgeWheelTest::FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}

	TestEqual(TEXT("Default wheel has 32 spokes"), Wheel->GetSpokes()->GetInstanceCount(), Wheel->SpokeCount);
	TestEqual(TEXT("SpokeCount default is 32"), Wheel->SpokeCount, 32);

	// What the editor does when SpokeCount is changed in the Details panel: run construction again.
	Wheel->SpokeCount = 36;
	Wheel->OnConstruction(Wheel->GetActorTransform());
	TestEqual(TEXT("Changing SpokeCount to 36 rebuilds 36 spokes, not 32 + 36"), Wheel->GetSpokes()->GetInstanceCount(), 36);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelSpokeLayoutTest, "RidgeDrop.Wheel.SpokesAreEvenAndReachTheRim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelSpokeLayoutTest::RunTest(const FString& Parameters)
{
	RidgeWheelTest::FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}

	const UInstancedStaticMeshComponent& Spokes = *Wheel->GetSpokes();
	const int32 Count = Spokes.GetInstanceCount();
	const float Step = 360.f / Count;
	float WorstGapError = 0.f;
	float WorstLengthError = 0.f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Gap = FMath::Fmod(SpokeAngle(Spokes, (Index + 1) % Count) - SpokeAngle(Spokes, Index) + 360.f, 360.f);
		WorstGapError = FMath::Max(WorstGapError, FMath::Abs(Gap - Step));

		FVector Hub, Rim;
		SpokeEnds(Spokes, Index, Hub, Rim);
		const float Outer = FVector(Rim.X, 0.f, Rim.Z).Size();
		const float Inner = FVector(Hub.X, 0.f, Hub.Z).Size();
		WorstLengthError = FMath::Max(WorstLengthError, FMath::Max(FMath::Abs(Outer - Wheel->RimRadius), FMath::Abs(Inner - Wheel->HubRadius)));
	}
	AddInfo(FString::Printf(TEXT("%d spokes, every %.2f deg: worst gap error %.4f deg, worst end error %.4f cm"), Count, Step, WorstGapError, WorstLengthError));
	TestTrue(TEXT("Rim holes are evenly spaced"), WorstGapError < 0.01f);
	TestTrue(TEXT("Spokes run from the hub to the rim"), WorstLengthError < 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelLacingTest, "RidgeDrop.Wheel.ThreeCrossLacing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelLacingTest::RunTest(const FString& Parameters)
{
	RidgeWheelTest::FScratchWorld Scratch;
	for (const ERidgeWheelPosition Position : { ERidgeWheelPosition::Front, ERidgeWheelPosition::Rear })
	{
		ARidgeWheel* Wheel = Scratch.SpawnWheel();
		if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
		{
			return false;
		}
		Wheel->Position = Position;
		Wheel->OnConstruction(Wheel->GetActorTransform());
		const TCHAR* Which = Position == ERidgeWheelPosition::Front ? TEXT("front") : TEXT("rear");

		const UInstancedStaticMeshComponent& Spokes = *Wheel->GetSpokes();
		const int32 Count = Spokes.GetInstanceCount();
		TArray<FVector> Hubs, Rims;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			SpokeEnds(Spokes, Index, Hubs.AddDefaulted_GetRef(), Rims.AddDefaulted_GetRef());
		}

		// Standard spoke length: sqrt(d^2 + R^2 + r^2 - 2 R r cos(720 x X / N)), R = ERD / 2, r = flange PCD / 2,
		// d = the flange's distance from the middle of the rim, X = crosses, N = spokes.
		const float Cross = FMath::DegreesToRadians(720.f * Wheel->LacingCross / Count);
		auto Expected = [Wheel, Cross](float FlangeOffset)
		{
			return FMath::Sqrt(FMath::Square(FlangeOffset) + FMath::Square(Wheel->RimRadius) + FMath::Square(Wheel->HubRadius)
				- 2.f * Wheel->RimRadius * Wheel->HubRadius * FMath::Cos(Cross));
		};

		int32 WrongCrossings = 0;
		float WorstLength = 0.f;
		int32 LeftCount = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const bool bLeft = Hubs[Index].Y < 0.f;
			LeftCount += bLeft ? 1 : 0;
			int32 Crossings = 0;
			for (int32 Other = 0; Other < Count; ++Other)
			{
				if (Other != Index && (Hubs[Other].Y < 0.f) == bLeft && SpokesCross(Hubs[Index], Rims[Index], Hubs[Other], Rims[Other]))
				{
					++Crossings;
				}
			}
			WrongCrossings += Crossings != Wheel->LacingCross ? 1 : 0;
			const float Length = FVector::Dist(Hubs[Index], Rims[Index]);
			WorstLength = FMath::Max(WorstLength, FMath::Abs(Length - Expected(bLeft ? Wheel->LeftFlangeOffset : Wheel->RightFlangeOffset)));
		}
		AddInfo(FString::Printf(TEXT("%s: %d spokes (%d left), %d-cross; spoke lengths %.1f mm left / %.1f mm right; worst length error %.3f mm; %d spokes with the wrong number of crossings"),
			Which, Count, LeftCount, Wheel->LacingCross, Expected(Wheel->LeftFlangeOffset) * 10.f, Expected(Wheel->RightFlangeOffset) * 10.f, WorstLength * 10.f, WrongCrossings));
		TestEqual(*FString::Printf(TEXT("%s: 32 spokes"), Which), Count, 32);
		TestEqual(*FString::Printf(TEXT("%s: 16 spokes on each flange"), Which), LeftCount, 16);
		TestEqual(*FString::Printf(TEXT("%s: every spoke crosses exactly 3 from its own flange"), Which), WrongCrossings, 0);
		TestTrue(*FString::Printf(TEXT("%s: spoke lengths within 1 mm of the spoke formula"), Which), WorstLength < 0.1f);
		if (Position == ERidgeWheelPosition::Rear)
		{
			TestTrue(TEXT("Rear wheel is dished: drive-side flange closer to the middle"), Wheel->RightFlangeOffset < Wheel->LeftFlangeOffset);
		}

		// The spokes turn with the wheel.
		const FVector Before = Spokes.GetComponentTransform().TransformPosition(Rims[0]);
		Wheel->Tick(0.25f);
		const FVector After = Spokes.GetComponentTransform().TransformPosition(Rims[0]);
		TestTrue(*FString::Printf(TEXT("%s: spokes turn with the wheel"), Which), FVector::Dist(Before, After) > 10.f);

		// Radial lacing: no crossings at all.
		Wheel->LacingCross = 0;
		Wheel->OnConstruction(Wheel->GetActorTransform());
		FVector H0, R0;
		SpokeEnds(Spokes, 0, H0, R0);
		TestTrue(*FString::Printf(TEXT("%s: radial spokes point straight out"), Which), FMath::Abs(FMath::FindDeltaAngleDegrees(AngleOf(H0), AngleOf(R0))) < 0.01f);
	}
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelSizeTest, "RidgeDrop.Wheel.RimAndTyreAreTheRightSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelSizeTest::RunTest(const FString& Parameters)
{
	RidgeWheelTest::FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}

	auto CheckRing = [this](const TCHAR* Name, UProceduralMeshComponent* Mesh, float OuterDiameter)
	{
		const FProcMeshSection* Section = Mesh->GetProcMeshSection(0);
		if (!TestNotNull(*FString::Printf(TEXT("%s has a mesh"), Name), Section))
		{
			return;
		}
		float Outer = 0.f;
		for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
		{
			Outer = FMath::Max(Outer, FVector(Vertex.Position.X, 0.f, Vertex.Position.Z).Size());
		}

		// Every triangle must face outwards, or the ring is drawn inside out.
		int32 InsideOut = 0;
		const TArray<uint32>& Indices = Section->ProcIndexBuffer;
		for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
		{
			const FProcMeshVertex& A = Section->ProcVertexBuffer[Indices[Index]];
			const FVector B = Section->ProcVertexBuffer[Indices[Index + 1]].Position;
			const FVector C = Section->ProcVertexBuffer[Indices[Index + 2]].Position;
			if ((((C - A.Position) ^ (B - A.Position)) | A.Normal) <= 0.f)
			{
				++InsideOut;
			}
		}
		AddInfo(FString::Printf(TEXT("%s: %.1f cm across, %d triangles"), Name, Outer * 2.f, Indices.Num() / 3));
		TestTrue(*FString::Printf(TEXT("%s is %.1f cm across"), Name, OuterDiameter), FMath::IsNearlyEqual(Outer * 2.f, OuterDiameter, 0.1f));
		TestEqual(*FString::Printf(TEXT("%s triangles facing inwards"), Name), InsideOut, 0);
		TestTrue(*FString::Printf(TEXT("%s has no collision"), Name), Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	};
	CheckRing(TEXT("Tyre"), Wheel->GetTyre(), 74.9f);
	CheckRing(TEXT("Rim"), Wheel->GetRim(), 2.f * (30.6f + 1.5f));
	TestTrue(TEXT("Spokes have no collision"), Wheel->GetSpokes()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Axle has no collision"), Wheel->GetAxle()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelSpinsTest, "RidgeDrop.Wheel.TickSpinsWheelNotAxle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelSpinsTest::RunTest(const FString& Parameters)
{
	RidgeWheelTest::FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}

	const FQuat AxleBefore = Wheel->GetAxle()->GetComponentQuat();
	const FQuat RotorBefore = Wheel->GetRotor()->GetComponentQuat();
	const FVector SpokeTipBefore = Wheel->GetSpin()->GetComponentTransform().TransformPosition(FVector(0.f, 0.f, 30.f));

	// A quarter of a second at 360 deg/s is a quarter turn.
	Wheel->Tick(0.25f);
	TestTrue(TEXT("Wheel turned 90 degrees"), FMath::IsNearlyEqual(Wheel->GetSpinAngle(), 90.f, 0.01f));
	TestTrue(TEXT("Axle did not turn"), Wheel->GetAxle()->GetComponentQuat().Equals(AxleBefore, 1e-4f));
	TestTrue(TEXT("Brake rotor turned with the wheel"), FMath::IsNearlyEqual(FMath::RadiansToDegrees(Wheel->GetRotor()->GetComponentQuat().AngularDistance(RotorBefore)), 90.f, 0.1f));

	// Rolling forward, the top of the wheel moves forward (+X) and then down to the front.
	const FVector SpokeTipAfter = Wheel->GetSpin()->GetComponentTransform().TransformPosition(FVector(0.f, 0.f, 30.f));
	AddInfo(FString::Printf(TEXT("Top of the wheel moved from %s to %s"), *SpokeTipBefore.ToString(), *SpokeTipAfter.ToString()));
	TestTrue(TEXT("Positive spin rolls the wheel forward"), SpokeTipAfter.X > SpokeTipBefore.X + 25.f);

	// Many turns later the angle still reads back correctly, past the +-90 limit of a rotator's pitch.
	Wheel->SetSpinAngle(725.f);
	TestTrue(TEXT("SetSpinAngle wraps to 0..360"), FMath::IsNearlyEqual(Wheel->GetSpinAngle(), 5.f, 0.01f));

	Wheel->bTestSpin = false;
	Wheel->Tick(0.25f);
	TestTrue(TEXT("With test spin off the wheel stays put"), FMath::IsNearlyEqual(Wheel->GetSpinAngle(), 5.f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelRotorTest, "RidgeDrop.Wheel.HasBrakeRotorOnTheLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelRotorTest::RunTest(const FString& Parameters)
{
	RidgeWheelTest::FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}

	UStaticMeshComponent* Rotor = Wheel->GetRotor();
	if (!TestNotNull(TEXT("Wheel has a brake rotor"), Rotor))
	{
		return false;
	}
	TestTrue(TEXT("Rotor is fixed to the spinning part of the wheel"), Rotor->GetAttachParent() == Wheel->GetSpin());
	TestTrue(TEXT("Rotor has no collision"), Rotor->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

	// The disc is the 100 cm engine cylinder squashed flat and turned to face along the axle.
	const FVector Size = Rotor->Bounds.BoxExtent * 2.f;
	const FVector Middle = Rotor->Bounds.Origin - Wheel->GetActorLocation();
	AddInfo(FString::Printf(TEXT("Rotor: %.1f cm across, %.2f cm thick, %.1f cm to the side"), Size.X, Size.Y, Middle.Y));
	TestTrue(TEXT("Rotor is 20.3 cm across"), FMath::IsNearlyEqual(Size.X, 20.3f, 0.1f) && FMath::IsNearlyEqual(Size.Z, 20.3f, 0.1f));
	TestTrue(TEXT("Rotor is 0.2 cm thick"), FMath::IsNearlyEqual(Size.Y, 0.2f, 0.01f));
	TestTrue(TEXT("Rotor sits 3.5 cm out on the left (-Y)"), FMath::IsNearlyEqual(Middle.Y, -3.5f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelPresetsTest, "RidgeDrop.Wheel.SizeAndPositionPresets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelPresetsTest::RunTest(const FString& Parameters)
{
	RidgeWheelTest::FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}

	auto TyreDiameter = [Wheel]()
	{
		float Outer = 0.f;
		for (const FProcMeshVertex& Vertex : Wheel->GetTyre()->GetProcMeshSection(0)->ProcVertexBuffer)
		{
			Outer = FMath::Max(Outer, FVector(Vertex.Position.X, 0.f, Vertex.Position.Z).Size());
		}
		return Outer * 2.f;
	};
	auto Rebuild = [Wheel]() { Wheel->OnConstruction(Wheel->GetActorTransform()); };

	TestTrue(TEXT("29\" tyre is 749 mm across (29 x 2.5)"), FMath::IsNearlyEqual(TyreDiameter(), 74.9f, 0.05f));

	Wheel->WheelSize = ERidgeWheelSize::Size275;
	Rebuild();
	AddInfo(FString::Printf(TEXT("27.5\": tyre %.1f cm across"), TyreDiameter()));
	TestTrue(TEXT("27.5\" tyre is 716 mm across (27.5 x 2.5)"), FMath::IsNearlyEqual(TyreDiameter(), 71.6f, 0.05f));
	TestTrue(TEXT("27.5\" spokes end at the smaller rim (565 mm ERD)"), FMath::IsNearlyEqual(Wheel->RimRadius, 28.25f, 0.01f));

	// A preset only overwrites sizes when it changes: a hand-tuned tyre survives a rebuild.
	Wheel->TyreMinorRadius = 3.6f;
	Rebuild();
	TestTrue(TEXT("Hand-set tyre size is kept on rebuild"), FMath::IsNearlyEqual(Wheel->TyreMinorRadius, 3.6f, 0.001f));

	Wheel->WheelSize = ERidgeWheelSize::Size29;
	Rebuild();
	TestTrue(TEXT("Back to 29\": 749 mm again"), FMath::IsNearlyEqual(TyreDiameter(), 74.9f, 0.05f));

	Wheel->Position = ERidgeWheelPosition::Rear;
	Rebuild();
	const float AxleLength = Wheel->GetAxle()->Bounds.BoxExtent.Y * 2.f;
	AddInfo(FString::Printf(TEXT("Rear: axle %.1f cm, rotor %.1f cm"), AxleLength, Wheel->GetRotor()->Bounds.BoxExtent.X * 2.f));
	TestTrue(TEXT("Rear axle is 15.7 cm (157 mm DH spacing)"), FMath::IsNearlyEqual(AxleLength, 15.7f, 0.05f));
	TestTrue(TEXT("Rear rotor is 20 cm"), FMath::IsNearlyEqual(Wheel->GetRotor()->Bounds.BoxExtent.X * 2.f, 20.f, 0.1f));
	TestEqual(TEXT("Rear wheel still has all its spokes"), Wheel->GetSpokes()->GetInstanceCount(), Wheel->SpokeCount);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelSpokeBlurTest, "RidgeDrop.Wheel.FastSpokesBlurIntoADisc",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelSpokeBlurTest::RunTest(const FString& Parameters)
{
	using namespace RidgeWheelTest;
	RidgeWheelTest::FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}
	// Slowly turning: the spokes show and the blur disc doesn't.
	Wheel->TestSpinSpeedDegPerSec = 90.f;
	for (int32 Frame = 0; Frame < 5; ++Frame)
	{
		Wheel->Tick(1.f / 30.f);
	}
	AddInfo(FString::Printf(TEXT("Slow: %.0f deg/s"), Wheel->GetSpinSpeed()));
	TestTrue(TEXT("The wheel knows how fast it turns"), FMath::IsNearlyEqual(Wheel->GetSpinSpeed(), 90.f, 1.f));
	TestTrue(TEXT("Slow: spokes show"), Wheel->GetSpokes()->IsVisible());
	TestFalse(TEXT("Slow: no blur disc"), Wheel->GetSpokeBlur()->IsVisible());
	TestFalse(TEXT("Slow: no tread band"), Wheel->GetTreadBlur()->IsVisible());

	// Fast (about 25 km/h on a 29er): the spokes give way to the disc, which spans the spokes.
	Wheel->TestSpinSpeedDegPerSec = 1000.f;
	for (int32 Frame = 0; Frame < 5; ++Frame)
	{
		Wheel->Tick(1.f / 30.f);
	}
	TestFalse(TEXT("Fast: spokes give way"), Wheel->GetSpokes()->IsVisible());
	TestTrue(TEXT("Fast: blur disc shows"), Wheel->GetSpokeBlur()->IsVisible());
	TestTrue(TEXT("Fast: tread band shows, just over the tyre"), Wheel->GetTreadBlur()->IsVisible() && Wheel->GetTreadBlur()->Bounds.BoxExtent.Z > Wheel->TyreMajorRadius + Wheel->TyreMinorRadius);
	TestTrue(TEXT("Fast: disc reaches the rim"), FMath::IsNearlyEqual(Wheel->GetSpokeBlur()->Bounds.BoxExtent.Z, Wheel->RimRadius, 1.f));
	TestTrue(TEXT("Fast: disc has the see-through material"), Wheel->GetSpokeBlur()->GetMaterial(0) && Wheel->GetSpokeBlur()->GetMaterial(0)->GetBaseMaterial()->GetName() == TEXT("M_SpokeBlur"));
	return true;
}

#endif