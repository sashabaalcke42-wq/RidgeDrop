#include "RidgeFrame.h"
#include "RidgeTrailBike.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

// Frame step N1: our own 150 mm trail frame's geometry, linkage, clearances and routing ports, and the bike that shows it.
// Run from a terminal: UnrealEditor-Cmd.exe RidgeDrop.uproject -ExecCmds="Automation RunTests RidgeDrop.Frame; Quit" -nullrhi -unattended

namespace RidgeFrameTest
{
	URidgeFrame* NewFrame()
	{
		return NewObject<URidgeFrame>(GetTransientPackage());
	}

	/** TestEqual for numbers that may be float or double. */
	bool Near(FAutomationTestBase& Test, const FString& What, double Actual, double Expected, double Tolerance)
	{
		return Test.TestEqual(What, Actual, Expected, Tolerance);
	}

	/** How far a point is outside a tyre (a ring about Y at Axle), in cm: negative if inside it. */
	float OutsideTyre(const URidgeFrame& Frame, const FVector& Axle, const FVector& Point)
	{
		const float Minor = 0.5f * Frame.TyreWidth;
		const float Major = 0.5f * Frame.TyreDiameter - Minor;
		const float InPlane = FVector2D(Point.X - Axle.X, Point.Z - Axle.Z).Size();
		return FVector2D(InPlane - Major, Point.Y - Axle.Y).Size() - Minor;
	}

	/** Points all over a tube's outside surface (frame space, at rest). */
	TArray<FVector> SurfacePoints(const FRidgeFrameTube& Tube, int32 Around = 16)
	{
		TArray<FVector> Centres, Out;
		TArray<FVector2D> Sizes;
		Tube.Sample(8, Centres, Sizes);
		for (int32 I = 0; I < Centres.Num(); ++I)
		{
			const FVector Along = (Centres[FMath::Min(I + 1, Centres.Num() - 1)] - Centres[FMath::Max(I - 1, 0)]).GetSafeNormal();
			FVector Side, Up;
			RidgeFrame::SectionAxes(Along, Side, Up);
			for (int32 J = 0; J < Around; ++J)
			{
				const FVector2D P = RidgeFrame::SectionPoint(0.5f * Sizes[I].X, 0.5f * Sizes[I].Y, Tube.Squareness, 2.f * PI * J / Around);
				Out.Add(Centres[I] + Side * P.X + Up * P.Y);
			}
		}
		return Out;
	}

	/** A frame-space point on a moving piece, carried to where the linkage puts it. */
	FVector Carry(const URidgeFrame& Frame, const URidgeFrame::FLinkage& Linkage, ERidgeFrameBody Body, const FVector& Point)
	{
		switch (Body)
		{
		case ERidgeFrameBody::Chainstay: return URidgeFrame::TurnAbout(Point, Frame.MainPivot, Linkage.ChainstayTurn);
		case ERidgeFrameBody::Seatstay:
		{
			const FVector Turned = URidgeFrame::TurnAbout(Point, Frame.HorstPivot, Linkage.SeatstayTurn);
			return Turned + FVector(Linkage.Horst.X - Frame.HorstPivot.X, 0.f, Linkage.Horst.Z - Frame.HorstPivot.Z);
		}
		case ERidgeFrameBody::Rocker: return URidgeFrame::TurnAbout(Point, Frame.RockerPivot, Linkage.RockerTurn);
		default: return Point;
		}
	}

	/** An empty game world that only lives for one test. */
	struct FScratchWorld
	{
		UWorld* World = nullptr;

		FScratchWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("RidgeFrameTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
		}

		~FScratchWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeFrameGeometryTest, "RidgeDrop.Frame.GeometryMatchesSizeM",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeFrameGeometryTest::RunTest(const FString& Parameters)
{
	const URidgeFrame& Frame = *RidgeFrameTest::NewFrame();
	const FVector Rear = Frame.RearAxleAtRest();
	const FVector Front = Frame.FrontAxle();
	AddInfo(FString::Printf(TEXT("Wheelbase %.1f cm (published 122.2), effective top tube %.1f (published 59.3), BB height %.1f (published 35.0), effective seat angle %.2f"),
		Frame.Wheelbase(), Frame.EffectiveTopTube(), Frame.BBHeight(), Frame.EffectiveSeatAngleNow()));
	RidgeFrameTest::Near(*this, TEXT("Reach"), Frame.HeadTubeTop().X, 45.5, 0.001);
	RidgeFrameTest::Near(*this, TEXT("Stack"), Frame.HeadTubeTop().Z, 63.0, 0.001);
	const FVector HeadTube = Frame.HeadTubeTop() - Frame.HeadTubeBottom();
	RidgeFrameTest::Near(*this, TEXT("Head tube length"), HeadTube.Size(), 11.0, 0.001);
	RidgeFrameTest::Near(*this, TEXT("Head angle"), FMath::RadiansToDegrees(FMath::Atan2(HeadTube.Z, -HeadTube.X)), 64.0, 0.01);
	RidgeFrameTest::Near(*this, TEXT("Rear centre (bottom bracket to rear axle)"), FVector(Rear.X, 0.f, Rear.Z).Size(), 43.5, 0.001);
	RidgeFrameTest::Near(*this, TEXT("Bottom bracket drop"), Rear.Z, 2.5, 0.001);
	RidgeFrameTest::Near(*this, TEXT("Both axles at the same height"), Front.Z, Rear.Z, 0.05);
	RidgeFrameTest::Near(*this, TEXT("Fork offset: the front axle is 4.2 cm in front of the steering axis"),
		FVector::DotProduct(Front - Frame.HeadTubeTop(), Frame.SteeringForward()), 4.2, 0.001);
	RidgeFrameTest::Near(*this, TEXT("Wheelbase within 1 cm of the published 122.2"), Frame.Wheelbase(), 122.2, 1.0);
	RidgeFrameTest::Near(*this, TEXT("Effective seat angle"), Frame.EffectiveSeatAngleNow(), 77.3, 0.01);
	RidgeFrameTest::Near(*this, TEXT("Effective top tube within 1 cm of the published 59.3"), Frame.EffectiveTopTube(), 59.3, 1.0);
	RidgeFrameTest::Near(*this, TEXT("Seat tube length along the tube"), FVector::Dist(Frame.SeatCollar(), Frame.SeatTubeAt(0.f)), 39.5, 0.001);
	RidgeFrameTest::Near(*this, TEXT("Bottom bracket height within 0.5 cm of the published 35.0"), Frame.BBHeight(), 35.0, 0.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeFrameTurnTest, "RidgeDrop.Frame.SidePlaneTurnMatchesTheMaths",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeFrameTurnTest::RunTest(const FString& Parameters)
{
	// The components are turned with SidePlaneTurn; the linkage maths uses TurnAbout. They must agree.
	for (const float Angle : { -0.7f, -0.2f, 0.3f, 1.1f })
	{
		const FVector Point(12.f, 3.f, -4.f);
		const FVector ByQuat = URidgeFrame::SidePlaneTurn(Angle).RotateVector(Point);
		const FVector ByMaths = URidgeFrame::TurnAbout(Point, FVector::ZeroVector, Angle);
		TestTrue(FString::Printf(TEXT("Turn of %.1f rad"), Angle), ByQuat.Equals(ByMaths, 0.001f));
	}
	TestTrue(TEXT("A positive turn carries X up towards Z"), URidgeFrame::SidePlaneTurn(0.3f).RotateVector(FVector::XAxisVector).Z > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeFrameLinkageTest, "RidgeDrop.Frame.LinkageHoldsTogetherThroughTravel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeFrameLinkageTest::RunTest(const FString& Parameters)
{
	const URidgeFrame& Frame = *RidgeFrameTest::NewFrame();
	auto Side = [](const FVector& A, const FVector& B) { return FVector2D(A.X - B.X, A.Z - B.Z).Size(); };
	const float Chainstay = Side(Frame.HorstPivot, Frame.MainPivot);
	const float Seatstay = Side(Frame.RockerSeatstayEye, Frame.HorstPivot);
	const float RockerArm = Side(Frame.RockerSeatstayEye, Frame.RockerPivot);
	const float AxleToHorst = Side(Frame.RearAxleAtRest(), Frame.HorstPivot);
	const URidgeFrame::FLinkage Rest = Frame.Solve(0.f);
	RidgeFrameTest::Near(*this, TEXT("Shock at its full 18.5 cm length at rest"), Rest.ShockLength, 18.5, 0.05);
	TestTrue(TEXT("Rest pose is the designed pose"), Rest.RearAxle.Equals(Frame.RearAxleAtRest(), 0.001f) && Rest.RockerSeatstay.Equals(Frame.RockerSeatstayEye, 0.001f));
	float WorstStretch = 0.f;
	float LastShock = Rest.ShockLength;
	bool bShockAlwaysShortens = true;
	for (float Travel = 0.f; Travel <= 15.001f; Travel += 0.5f)
	{
		const URidgeFrame::FLinkage L = Frame.SolveForTravel(Travel);
		if (!TestTrue(FString::Printf(TEXT("Linkage solves at %.1f cm"), Travel), L.bValid))
		{
			return true;
		}
		RidgeFrameTest::Near(*this, FString::Printf(TEXT("Wheel lifted %.1f cm"), Travel), L.Travel, Travel, 0.01);
		WorstStretch = FMath::Max(WorstStretch, FMath::Abs(Side(L.Horst, Frame.MainPivot) - Chainstay));
		WorstStretch = FMath::Max(WorstStretch, FMath::Abs(Side(L.RockerSeatstay, L.Horst) - Seatstay));
		WorstStretch = FMath::Max(WorstStretch, FMath::Abs(Side(L.RockerSeatstay, Frame.RockerPivot) - RockerArm));
		WorstStretch = FMath::Max(WorstStretch, FMath::Abs(Side(L.RearAxle, L.Horst) - AxleToHorst));
		bShockAlwaysShortens &= Travel == 0.f || L.ShockLength < LastShock;
		LastShock = L.ShockLength;
	}
	AddInfo(FString::Printf(TEXT("Worst change in any link's length over the travel: %.4f cm"), WorstStretch));
	TestTrue(TEXT("No link stretches or shrinks"), WorstStretch < 0.01f);
	TestTrue(TEXT("The shock shortens all the way through the travel"), bShockAlwaysShortens);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeFrameShockTest, "RidgeDrop.Frame.ShockStrokeMatchesTravel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeFrameShockTest::RunTest(const FString& Parameters)
{
	const URidgeFrame& Frame = *RidgeFrameTest::NewFrame();
	const float Stroke = Frame.StrokeAt(15.f);
	const float Start = Frame.LeverageAt(0.5f), End = Frame.LeverageAt(14.5f);
	const URidgeFrame::FLinkage Full = Frame.SolveForTravel(15.f);
	AddInfo(FString::Printf(TEXT("15 cm of travel uses %.2f cm of stroke (average leverage %.2f); leverage %.2f at the top, %.2f at the bottom; axle moves %.2f cm %s"),
		Stroke, 15.f / Stroke, Start, End, FMath::Abs(Full.RearAxle.X - Frame.RearAxleAtRest().X),
		Full.RearAxle.X > Frame.RearAxleAtRest().X ? TEXT("forward") : TEXT("back")));
	RidgeFrameTest::Near(*this, TEXT("15 cm of wheel travel uses the shock's 5.25 cm stroke"), Stroke, 5.25, 0.15);
	TestTrue(TEXT("Leverage stays between 2.2 and 3.6"), Start < 3.6f && End > 2.2f);
	TestTrue(TEXT("Progressive: the leverage falls through the travel"), End < Start);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeFrameClearanceTest, "RidgeDrop.Frame.RearTyreClearsFrameThroughTravel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeFrameClearanceTest::RunTest(const FString& Parameters)
{
	// Sweeps the rear wheel through all 15 cm and measures the gap from its tyre to the surface of every tube that does
	// not move with it (front triangle and chainstays), to the rocker plates and to the shock's can; and from the
	// seatstays to the seat tube, which they pass either side of.
	using namespace RidgeFrameTest;
	const URidgeFrame& Frame = *NewFrame();
	TArray<TPair<const FRidgeFrameTube*, TArray<FVector>>> Surfaces;
	const TArray<FRidgeFrameTube> Tubes = Frame.GetTubes();
	for (const FRidgeFrameTube& Tube : Tubes)
	{
		Surfaces.Add({ &Tube, SurfacePoints(Tube) });
	}
	TMap<FName, float> Closest;
	float StaysToSeatTube = TNumericLimits<float>::Max();
	for (float Travel = 0.f; Travel <= 15.001f; Travel += 0.5f)
	{
		const URidgeFrame::FLinkage L = Frame.SolveForTravel(Travel);
		TArray<FVector> Stays;
		for (const TPair<const FRidgeFrameTube*, TArray<FVector>>& Each : Surfaces)
		{
			const FRidgeFrameTube& Tube = *Each.Key;
			for (const FVector& Point : Each.Value)
			{
				const FVector At = Carry(Frame, L, Tube.Body, Point);
				if (Tube.Body == ERidgeFrameBody::Seatstay)
				{
					Stays.Add(At);
					continue;
				}
				float& Gap = Closest.FindOrAdd(Tube.Name, TNumericLimits<float>::Max());
				Gap = FMath::Min(Gap, OutsideTyre(Frame, L.RearAxle, At));
			}
		}
		for (const TPair<const FRidgeFrameTube*, TArray<FVector>>& Each : Surfaces)
		{
			if (Each.Key->Name != TEXT("SeatMast") && Each.Key->Name != TEXT("LowerSeatTube") && Each.Key->Name != TEXT("TopTube"))
			{
				continue;
			}
			for (const FVector& Point : Each.Value)
			{
				for (const FVector& Stay : Stays)
				{
					StaysToSeatTube = FMath::Min(StaysToSeatTube, FVector::Dist(Stay, Point));
				}
			}
		}
		// Rocker plates (their eyes are their widest points) and the shock's 5 cm can.
		for (const FVector& Eye : { Frame.RockerSeatstayEye, Frame.RockerPivot, Frame.RockerShockEye })
		{
			const FVector At = Carry(Frame, L, ERidgeFrameBody::Rocker, Eye);
			for (const float Side : { -1.f, 1.f })
			{
				float& Gap = Closest.FindOrAdd(TEXT("Rocker"), TNumericLimits<float>::Max());
				Gap = FMath::Min(Gap, OutsideTyre(Frame, L.RearAxle, At + FVector(0.f, Side * Frame.RockerPlateY(), 0.f)) - 1.65f);
			}
		}
		for (float T = 0.f; T <= 1.f; T += 0.1f)
		{
			const FVector At = FMath::Lerp(L.RockerShock, FVector(Frame.ShockFrameEye.X, 0.f, Frame.ShockFrameEye.Z), T);
			float& Gap = Closest.FindOrAdd(TEXT("Shock"), TNumericLimits<float>::Max());
			Gap = FMath::Min(Gap, OutsideTyre(Frame, L.RearAxle, At) - 2.5f);
		}
	}
	FString Report;
	float Smallest = TNumericLimits<float>::Max();
	for (const TPair<FName, float>& Each : Closest)
	{
		Report += FString::Printf(TEXT("%s %.2f, "), *Each.Key.ToString(), Each.Value);
		Smallest = FMath::Min(Smallest, Each.Value);
	}
	AddInfo(TEXT("Smallest gap to the rear tyre over the travel (cm): ") + Report);
	AddInfo(FString::Printf(TEXT("Seatstays to seat tube and top tube: %.2f cm"), StaysToSeatTube));
	TestTrue(TEXT("The rear tyre clears everything by at least 3 mm all through the travel"), Smallest >= 0.3f);
	TestTrue(TEXT("The seatstays clear the seat tube and top tube by at least 3 mm"), StaysToSeatTube >= 0.3f);
	TestTrue(TEXT("The rocker plates clear the seat tube's sides"),
		Frame.RockerPlateY() - 0.5f * Frame.RockerPlateThickness() > 0.5f * (Frame.SeatpostDiameter + 0.4f) + 0.2f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeFramePortsTest, "RidgeDrop.Frame.RoutingPortsSitOnTheTubes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeFramePortsTest::RunTest(const FString& Parameters)
{
	const URidgeFrame& Frame = *RidgeFrameTest::NewFrame();
	const TArray<FRidgeRoutingPort> Ports = Frame.GetRoutingPorts();
	TestEqual(TEXT("Seven routing ports"), Ports.Num(), 7);
	for (const TCHAR* Name : { TEXT("HeadTubePortLeft"), TEXT("HeadTubePortRight"), TEXT("DownTubePortExit"),
		TEXT("ChainstayPortEntryLeft"), TEXT("ChainstayPortExitLeft"), TEXT("ChainstayPortEntryRight"), TEXT("ChainstayPortExitRight") })
	{
		FRidgeRoutingPort Port;
		if (!TestTrue(FString::Printf(TEXT("Port %s exists"), Name), Frame.FindPort(Name, Port)))
		{
			continue;
		}
		const bool bChainstay = FString(Name).StartsWith(TEXT("Chainstay"));
		TestTrue(FString::Printf(TEXT("%s is on the %s"), Name, bChainstay ? TEXT("chainstays") : TEXT("front triangle")),
			Port.Body == (bChainstay ? ERidgeFrameBody::Chainstay : ERidgeFrameBody::FrontTriangle));
		TestTrue(FString::Printf(TEXT("%s faces out"), Name), FMath::IsNearlyEqual(Port.Facing.Size(), 1.f, 0.001f));
		// On the left of the bike for the left ports, the right for the right ones.
		if (FString(Name).EndsWith(TEXT("Left")) || FString(Name).EndsWith(TEXT("Exit")))
		{
			TestTrue(FString::Printf(TEXT("%s is on the left"), Name), Port.Location.Y < 0.f);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s is on the right"), Name), Port.Location.Y > 0.f);
		}
		// On its tube's surface: further out than the tube's centre line by about the tube's half size.
		float Nearest = TNumericLimits<float>::Max();
		float HalfSize = 0.f;
		for (const FRidgeFrameTube& Tube : Frame.GetTubes())
		{
			TArray<FVector> Points;
			TArray<FVector2D> Sizes;
			Tube.Sample(8, Points, Sizes);
			for (int32 I = 0; I < Points.Num(); ++I)
			{
				const float D = FVector::Dist(Points[I], Port.Location);
				if (D < Nearest)
				{
					Nearest = D;
					HalfSize = 0.5f * FMath::Max(Sizes[I].X, Sizes[I].Y);
				}
			}
		}
		TestTrue(FString::Printf(TEXT("%s is on a tube's surface (%.2f cm from its centre line, half size %.2f)"), Name, Nearest, HalfSize),
			Nearest > 0.3f * HalfSize && Nearest < HalfSize + 0.3f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeFramePartTest, "RidgeDrop.Frame.IsAFictionalPart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeFramePartTest::RunTest(const FString& Parameters)
{
	URidgeFrame& Frame = *RidgeFrameTest::NewFrame();
	TestEqual(TEXT("Part type"), Frame.GetPartType(), ERidgePartType::Frame);
	TestTrue(TEXT("The frame is in the catalogue"), URidgePart::ModelsFor(ERidgePartType::Frame).Contains(Frame.Model));
	TestTrue(TEXT("Swapping to its own product works"), Frame.SetModel(Frame.Model));
	for (const TCHAR* Real : { TEXT("Norco"), TEXT("Sight"), TEXT("RockShox"), TEXT("Deluxe"), TEXT("Yari") })
	{
		TestFalse(FString::Printf(TEXT("No real brand or model name (%s)"), Real), Frame.PartName.Contains(Real) || Frame.Maker.Contains(Real));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeTrailBikeTest, "RidgeDrop.Frame.TrailBikeBuildsAndMoves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeTrailBikeTest::RunTest(const FString& Parameters)
{
	RidgeFrameTest::FScratchWorld Scratch;
	ARidgeTrailBike* Bike = Scratch.World->SpawnActor<ARidgeTrailBike>(FVector(0.f, 0.f, 35.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Bike spawned"), Bike))
	{
		return true;
	}
	Bike->Rebuild();
	auto Count = [](UProceduralMeshComponent* Mesh)
	{
		int32 Vertices = 0;
		for (int32 Section = 0; Section < Mesh->GetNumSections(); ++Section)
		{
			Vertices += Mesh->GetProcMeshSection(Section)->ProcVertexBuffer.Num();
		}
		return Vertices;
	};
	AddInfo(FString::Printf(TEXT("Vertices: front triangle %d, chainstays %d, seatstays %d, rocker %d, shock %d + %d, fork %d"),
		Count(Bike->GetFrontTriangleMesh()), Count(Bike->GetChainstayMesh()), Count(Bike->GetSeatstayMesh()), Count(Bike->GetRockerMesh()),
		Count(Bike->GetShockBodyMesh()), Count(Bike->GetShockShaftMesh()), Count(Bike->GetForkMesh())));
	TestTrue(TEXT("The front triangle is built (paint, dark parts and bolts)"), Bike->GetFrontTriangleMesh()->GetNumSections() == 3 && Count(Bike->GetFrontTriangleMesh()) > 2000);
	TestTrue(TEXT("Chainstays, seatstays (with the tyre), rocker and shock are built"),
		Count(Bike->GetChainstayMesh()) > 500 && Bike->GetSeatstayMesh()->GetNumSections() == 4 && Count(Bike->GetRockerMesh()) > 100
		&& Count(Bike->GetShockBodyMesh()) > 50 && Count(Bike->GetShockShaftMesh()) > 50);

	const FVector RestAxle = Bike->GetRearAxleLocation();
	const FVector Origin = Bike->GetActorLocation();
	TestTrue(TEXT("Rear axle where the frame puts it"), RestAxle.Equals(Origin + Bike->GetFrame()->RearAxleAtRest(), 0.01f));
	RidgeFrameTest::Near(*this, TEXT("Shock fully extended at rest"), Bike->GetShockLength(), 18.5f, 0.05f);
	for (const float Compression : { 0.25f, 0.5f, 1.f })
	{
		Bike->RearCompression = Compression;
		Bike->UpdatePose();
		const FString At = FString::Printf(TEXT("at %.0f%% travel"), Compression * 100.f);
		RidgeFrameTest::Near(*this, TEXT("Rear wheel rises ") + At, Bike->GetRearAxleLocation().Z - RestAxle.Z, 15.f * Compression, 0.02f);
		TestTrue(TEXT("Chainstays and seatstays meet at the Horst pivot ") + At, Bike->GetHorstOnChainstays().Equals(Bike->GetHorstOnSeatstays(), 0.01f));
		TestTrue(TEXT("Rocker and seatstays meet at the rocker's rear eye ") + At, Bike->GetRockerEyeOnRocker().Equals(Bike->GetRockerEyeOnSeatstays(), 0.01f));
		RidgeFrameTest::Near(*this, TEXT("Shock length follows the linkage ") + At, Bike->GetShockLength(), Bike->GetLinkage().ShockLength, 0.01f);
	}
	RidgeFrameTest::Near(*this, TEXT("Full travel uses the shock's stroke"), 18.5f - Bike->GetShockLength(), 5.25f, 0.15f);
	FVector PortAt, PortFacing;
	TestTrue(TEXT("A chainstay port moves with the chainstay"), Bike->GetPortWorld(TEXT("ChainstayPortExitLeft"), PortAt, PortFacing)
		&& !PortAt.Equals(Origin + [&]() { FRidgeRoutingPort P; Bike->GetFrame()->FindPort(TEXT("ChainstayPortExitLeft"), P); return P.Location; }(), 0.5f));
	Bike->Destroy();
	return true;
}

#endif
