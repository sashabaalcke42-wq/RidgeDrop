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

	/** Angle of a spoke around the axle, in degrees from 0 to 360, taken from where it sits. */
	float SpokeAngle(const UInstancedStaticMeshComponent& Spokes, int32 Index)
	{
		FTransform Instance;
		Spokes.GetInstanceTransform(Index, Instance, false);
		const FVector Location = Instance.GetLocation();
		float Degrees = FMath::RadiansToDegrees(FMath::Atan2(Location.Z, Location.X));
		return Degrees < 0.f ? Degrees + 360.f : Degrees;
	}
}

using namespace RidgeWheelTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelBuildsSpokesTest, "RidgeDrop.Wheel.BuildsOneSpokePerSetting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelBuildsSpokesTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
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
	FScratchWorld Scratch;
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

		// The spoke runs along its own Z axis, so its far end is half its length out from its middle.
		FTransform Instance;
		Spokes.GetInstanceTransform(Index, Instance, false);
		const FVector Tip = Instance.TransformPosition(FVector(0.f, 0.f, 50.f));
		const FVector Root = Instance.TransformPosition(FVector(0.f, 0.f, -50.f));
		const float Outer = FMath::Max(FVector(Tip.X, 0.f, Tip.Z).Size(), FVector(Root.X, 0.f, Root.Z).Size());
		const float Inner = FMath::Min(FVector(Tip.X, 0.f, Tip.Z).Size(), FVector(Root.X, 0.f, Root.Z).Size());
		WorstLengthError = FMath::Max(WorstLengthError, FMath::Max(FMath::Abs(Outer - Wheel->RimRadius), FMath::Abs(Inner - Wheel->HubRadius)));
	}
	AddInfo(FString::Printf(TEXT("%d spokes, every %.2f deg: worst gap error %.4f deg, worst end error %.4f cm"), Count, Step, WorstGapError, WorstLengthError));
	TestTrue(TEXT("Spokes are evenly spaced"), WorstGapError < 0.01f);
	TestTrue(TEXT("Spokes run from the hub to the rim"), WorstLengthError < 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelSizeTest, "RidgeDrop.Wheel.RimAndTyreAreTheRightSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelSizeTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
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
	CheckRing(TEXT("Tyre"), Wheel->GetTyre(), 75.f);
	CheckRing(TEXT("Rim"), Wheel->GetRim(), 2.f * (30.6f + 1.5f));
	TestTrue(TEXT("Spokes have no collision"), Wheel->GetSpokes()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Axle has no collision"), Wheel->GetAxle()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeWheelSpinsTest, "RidgeDrop.Wheel.TickSpinsWheelNotAxle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeWheelSpinsTest::RunTest(const FString& Parameters)
{
	FScratchWorld Scratch;
	ARidgeWheel* Wheel = Scratch.SpawnWheel();
	if (!TestNotNull(TEXT("Wheel spawned"), Wheel))
	{
		return false;
	}

	const FQuat AxleBefore = Wheel->GetAxle()->GetComponentQuat();
	const FVector SpokeTipBefore = Wheel->GetSpin()->GetComponentTransform().TransformPosition(FVector(0.f, 0.f, 30.f));

	// A quarter of a second at 360 deg/s is a quarter turn.
	Wheel->Tick(0.25f);
	TestTrue(TEXT("Wheel turned 90 degrees"), FMath::IsNearlyEqual(Wheel->GetSpinAngle(), 90.f, 0.01f));
	TestTrue(TEXT("Axle did not turn"), Wheel->GetAxle()->GetComponentQuat().Equals(AxleBefore, 1e-4f));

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

#endif
