#include "RidgeFrame.h"

namespace RidgeFrame
{
	/** Angle of a side-plane direction (radians, from X towards Z). */
	float SideAngle(const FVector& Direction)
	{
		return FMath::Atan2(Direction.Z, Direction.X);
	}

	float SideDistance(const FVector& A, const FVector& B)
	{
		return FVector2D(A.X - B.X, A.Z - B.Z).Size();
	}

	/**
	 * Where two circles in the side plane cross (centres A and B, radii RA and RB), taking the crossing nearer Near.
	 * False if they do not meet.
	 */
	bool CircleCrossing(const FVector& A, float RA, const FVector& B, float RB, const FVector& Near, FVector& Out)
	{
		const FVector2D PA(A.X, A.Z), PB(B.X, B.Z);
		const float D = (PB - PA).Size();
		if (D < KINDA_SMALL_NUMBER)
		{
			return false;
		}
		const float AlongA = (RA * RA - RB * RB + D * D) / (2.f * D);
		const float H2 = RA * RA - AlongA * AlongA;
		if (H2 < 0.f)
		{
			return false;
		}
		const FVector2D Unit = (PB - PA) / D;
		const FVector2D Mid = PA + Unit * AlongA;
		const FVector2D Across(-Unit.Y, Unit.X);
		const FVector2D C1 = Mid + Across * FMath::Sqrt(H2);
		const FVector2D C2 = Mid - Across * FMath::Sqrt(H2);
		const FVector2D N(Near.X, Near.Z);
		const FVector2D Best = (C1 - N).SizeSquared() < (C2 - N).SizeSquared() ? C1 : C2;
		Out = FVector(Best.X, 0.f, Best.Y);
		return true;
	}

	/** Catmull-Rom through P1..P2 with neighbours P0 and P3. */
	FVector CatmullRom(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, float T)
	{
		const float T2 = T * T, T3 = T2 * T;
		return 0.5f * ((2.f * P1) + (P2 - P0) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (3.f * P1 - P0 - 3.f * P2 + P3) * T3);
	}
}

void FRidgeFrameTube::Sample(int32 Steps, TArray<FVector>& OutPoints, TArray<FVector2D>& OutSizes) const
{
	OutPoints.Reset();
	OutSizes.Reset();
	const int32 Count = Points.Num();
	if (Count == 0)
	{
		return;
	}
	if (Count == 1)
	{
		OutPoints.Add(Points[0]);
		OutSizes.Add(Sizes.IsValidIndex(0) ? Sizes[0] : FVector2D(1.f));
		return;
	}
	Steps = FMath::Max(Steps, 1);
	auto SizeAt = [this](int32 Index) { return Sizes.IsValidIndex(Index) ? Sizes[Index] : (Sizes.Num() ? Sizes.Last() : FVector2D(1.f)); };
	for (int32 Index = 0; Index + 1 < Count; ++Index)
	{
		const FVector& P0 = Points[FMath::Max(Index - 1, 0)];
		const FVector& P1 = Points[Index];
		const FVector& P2 = Points[Index + 1];
		const FVector& P3 = Points[FMath::Min(Index + 2, Count - 1)];
		// Straight segments (two points) stay straight; the ends of longer tubes carry on their neighbour's direction.
		const FVector Before = Index == 0 ? P1 - (P2 - P1) : P0;
		const FVector After = Index + 2 >= Count ? P2 + (P2 - P1) : P3;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const float T = static_cast<float>(Step) / Steps;
			OutPoints.Add(RidgeFrame::CatmullRom(Before, P1, P2, After, T));
			OutSizes.Add(FMath::Lerp(SizeAt(Index), SizeAt(Index + 1), FMath::SmoothStep(0.f, 1.f, T)));
		}
	}
	OutPoints.Add(Points.Last());
	OutSizes.Add(SizeAt(Count - 1));
}

URidgeFrame::URidgeFrame()
{
	PartType = ERidgePartType::Frame;
	PartName = TEXT("Northline Tamarack 150 frame M");
	StartAs(TEXT("Northline Tamarack 150 frame M"));
	Maker = TEXT("Northline");
	MassGrams = 3450.f;   // a 150 mm aluminium frame, without the shock
}

FVector URidgeFrame::SteeringDown() const
{
	const float Angle = FMath::DegreesToRadians(HeadAngle);
	return FVector(FMath::Cos(Angle), 0.f, -FMath::Sin(Angle));
}

FVector URidgeFrame::SteeringForward() const
{
	const float Angle = FMath::DegreesToRadians(HeadAngle);
	return FVector(FMath::Sin(Angle), 0.f, FMath::Cos(Angle));
}

FVector URidgeFrame::RearAxleAtRest() const
{
	// The rear centre is measured straight from the bottom bracket to the axle.
	return FVector(-FMath::Sqrt(FMath::Max(ChainstayLength * ChainstayLength - BBDrop * BBDrop, 1.f)), 0.f, BBDrop);
}

FVector URidgeFrame::FrontAxle(float Compression) const
{
	const float Length = AxleToCrown - FMath::Clamp(Compression, 0.f, 1.f) * ForkTravel;
	return HeadTubeBottom() + SteeringDown() * Length + SteeringForward() * ForkOffset;
}

FVector URidgeFrame::SeatTubeAt(float Z) const
{
	// The effective seat angle fixes where the line is at the stack's height; the tube's own angle sets its slope.
	const float AtStack = -Stack / FMath::Tan(FMath::DegreesToRadians(SeatAngle));
	return FVector(AtStack + (Stack - Z) / FMath::Tan(FMath::DegreesToRadians(ActualSeatAngle)), 0.f, Z);
}

FVector URidgeFrame::SeatTubeUp() const
{
	const float Angle = FMath::DegreesToRadians(ActualSeatAngle);
	return FVector(-FMath::Cos(Angle), 0.f, FMath::Sin(Angle));
}

FVector URidgeFrame::SeatCollar() const
{
	return SeatTubeAt(0.f) + SeatTubeUp() * SeatTubeLength;
}

float URidgeFrame::EffectiveSeatAngleNow() const
{
	return FMath::RadiansToDegrees(FMath::Atan2(Stack, -SeatTubeAt(Stack).X));
}

FQuat URidgeFrame::SidePlaneTurn(float Angle)
{
	// A turn about +Y by -Angle carries X towards +Z.
	return FQuat(FVector::YAxisVector, -Angle);
}

FVector URidgeFrame::TurnAbout(const FVector& Point, const FVector& Pivot, float Angle)
{
	const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
	const float X = Point.X - Pivot.X, Z = Point.Z - Pivot.Z;
	return FVector(Pivot.X + X * C - Z * S, Point.Y, Pivot.Z + X * S + Z * C);
}

URidgeFrame::FLinkage URidgeFrame::Solve(float Lift) const
{
	FLinkage Out;
	// The chainstays turn about the main pivot; their rear end is behind it, so a turn of -Lift (Z towards X) lifts it.
	Out.ChainstayTurn = -Lift;
	Out.Horst = TurnAbout(HorstPivot, MainPivot, Out.ChainstayTurn);
	Out.Horst.Y = 0.f;
	const float SeatstayReach = RidgeFrame::SideDistance(RockerSeatstayEye, HorstPivot);
	const float RockerReach = RidgeFrame::SideDistance(RockerSeatstayEye, RockerPivot);
	if (!RidgeFrame::CircleCrossing(Out.Horst, SeatstayReach, RockerPivot, RockerReach, RockerSeatstayEye, Out.RockerSeatstay))
	{
		return Out;
	}
	Out.SeatstayTurn = RidgeFrame::SideAngle(Out.RockerSeatstay - Out.Horst) - RidgeFrame::SideAngle(RockerSeatstayEye - HorstPivot);
	Out.RockerTurn = RidgeFrame::SideAngle(Out.RockerSeatstay - RockerPivot) - RidgeFrame::SideAngle(RockerSeatstayEye - RockerPivot);
	Out.SeatstayTurn = FMath::UnwindRadians(Out.SeatstayTurn);
	Out.RockerTurn = FMath::UnwindRadians(Out.RockerTurn);
	Out.RearAxle = Out.Horst + (TurnAbout(RearAxleAtRest(), HorstPivot, Out.SeatstayTurn) - FVector(HorstPivot.X, 0.f, HorstPivot.Z));
	Out.RockerShock = TurnAbout(RockerShockEye, RockerPivot, Out.RockerTurn);
	Out.RockerShock.Y = 0.f;
	Out.ShockLength = RidgeFrame::SideDistance(Out.RockerShock, ShockFrameEye);
	Out.Travel = Out.RearAxle.Z - RearAxleAtRest().Z;
	Out.bValid = true;
	return Out;
}

URidgeFrame::FLinkage URidgeFrame::SolveForTravel(float Travel) const
{
	if (Travel <= 0.f)
	{
		return Solve(0.f);
	}
	// Turn the chainstays up in small steps until the wheel has risen far enough, then home in on the exact turn.
	float Low = 0.f, High = 0.f;
	FLinkage AtHigh = Solve(0.f);
	while (AtHigh.bValid && AtHigh.Travel < Travel && High < 1.2f)
	{
		Low = High;
		High += 0.05f;
		AtHigh = Solve(High);
	}
	if (!AtHigh.bValid || AtHigh.Travel < Travel)
	{
		return Solve(Low);
	}
	for (int32 Step = 0; Step < 40; ++Step)
	{
		const float Mid = 0.5f * (Low + High);
		const FLinkage AtMid = Solve(Mid);
		if (AtMid.bValid && AtMid.Travel < Travel)
		{
			Low = Mid;
		}
		else
		{
			High = Mid;
		}
	}
	return Solve(0.5f * (Low + High));
}

float URidgeFrame::LeverageAt(float Travel) const
{
	const float Step = 0.5f;
	const float From = FMath::Max(Travel - Step, 0.f);
	const float To = FMath::Min(From + 2.f * Step, RearTravel);
	const float Stroke = StrokeAt(To) - StrokeAt(From);
	return Stroke > KINDA_SMALL_NUMBER ? (To - From) / Stroke : 0.f;
}

TArray<FRidgeFrameTube> URidgeFrame::GetTubes() const
{
	TArray<FRidgeFrameTube> Tubes;
	auto Add = [&Tubes](FName Name, ERidgeFrameBody Body, float Squareness, TArray<FVector> Points, TArray<FVector2D> Sizes)
	{
		FRidgeFrameTube& Tube = Tubes.AddDefaulted_GetRef();
		Tube.Name = Name;
		Tube.Body = Body;
		Tube.Squareness = Squareness;
		Tube.Points = MoveTemp(Points);
		Tube.Sizes = MoveTemp(Sizes);
	};
	const FVector Top = HeadTubeTop();
	const FVector Down = SteeringDown();
	const FVector Forward = SteeringForward();
	const FVector Bottom = HeadTubeBottom();
	constexpr ERidgeFrameBody Front = ERidgeFrameBody::FrontTriangle;

	// Head tube: tapered for a 44 mm upper and 56 mm lower headset, both inside the tube (cm).
	Add(TEXT("HeadTube"), Front, 2.f,
		{ Top - Down * 0.6f, Top + Down * (0.5f * HeadTubeLength), Bottom + Down * 0.6f },
		{ FVector2D(5.0f, 5.0f), FVector2D(5.5f, 5.5f), FVector2D(6.4f, 6.4f) });

	// Top tube: from just under the top of the head tube back to the seat tube, slightly arched; flattened at the head
	// tube where it is welded on, rounder in the middle.
	const FVector TopFront = Top + Down * 2.4f - Forward * 1.2f;
	const FVector TopRear = SeatTubeAt(31.5f);
	Add(TEXT("TopTube"), Front, 2.3f,
		{ TopFront, FMath::Lerp(TopFront, TopRear, 0.5f) + FVector(0.f, 0.f, 0.6f), TopRear },
		{ FVector2D(4.0f, 4.8f), FVector2D(3.6f, 3.4f), FVector2D(3.8f, 4.2f) });

	// Down tube: big and boxy at the head tube, straight, then a kink near the shock mount down to the shell.
	const FVector DownFront = Top + Down * 8.2f - Forward * 1.4f;
	const FVector Kink(17.1f, 0.f, 7.6f);   // guess: where the side photo shows the down tube bend
	Add(TEXT("DownTube"), Front, 2.4f,
		{ DownFront, FMath::Lerp(DownFront, Kink, 0.55f), Kink, FVector(7.f, 0.f, 2.6f), FVector(0.5f, 0.f, 0.6f) },
		{ FVector2D(5.6f, 6.2f), FVector2D(5.0f, 4.8f), FVector2D(5.4f, 4.4f), FVector2D(6.0f, 4.4f), FVector2D(5.6f, 4.2f) });

	// Seat tube: a straight mast round the 34.9 mm seatpost down to the top tube, then a hydroformed lower tube that
	// swells round the rocker's pivot and curves into the top of the shell.
	const float SeatOutside = SeatpostDiameter + 0.4f;
	Add(TEXT("SeatMast"), Front, 2.f,
		{ SeatCollar(), SeatTubeAt(30.f) },
		{ FVector2D(SeatOutside, SeatOutside), FVector2D(SeatOutside, SeatOutside) });
	Add(TEXT("LowerSeatTube"), Front, 2.3f,
		{ SeatTubeAt(33.f), SeatTubeAt(22.f) + FVector(0.6f, 0.f, 0.f), FVector(3.4f, 0.f, 11.f), FVector(3.2f, 0.f, 3.2f), FVector(1.5f, 0.f, 0.5f) },
		{ FVector2D(SeatOutside, SeatOutside), FVector2D(4.6f, 4.4f), FVector2D(5.0f, 4.6f), FVector2D(5.4f, 4.8f), FVector2D(5.4f, 4.8f) });

	// Bottom bracket shell (73 mm threaded) across the bike.
	Add(TEXT("BBShell"), Front, 2.f,
		{ FVector(0.f, -0.5f * BBShellWidth, 0.f), FVector(0.f, 0.5f * BBShellWidth, 0.f) },
		{ FVector2D(4.3f, 4.3f), FVector2D(4.3f, 4.3f) });

	// The lug the chainstays pivot on, behind and above the shell, narrow enough to sit between them.
	const float LugWidth = 2.f * (ChainstayFrontY() - 0.9f);
	Add(TEXT("MainPivotLug"), Front, 2.6f,
		{ FVector(1.0f, 0.f, 1.5f), MainPivot },
		{ FVector2D(LugWidth, 4.0f), FVector2D(LugWidth, 3.0f) });

	// The rocker's pivot boss, on the front of the seat tube between the rocker plates.
	const float BossWidth = 2.f * (RockerPlateY() - 0.5f * RockerPlateThickness()) - 0.1f;
	Add(TEXT("RockerBoss"), Front, 2.6f,
		{ FVector(RockerPivot.X - 2.4f, 0.f, RockerPivot.Z - 1.2f), RockerPivot },
		{ FVector2D(BossWidth, 3.0f), FVector2D(BossWidth, 2.6f) });

	// The shock's lower mount: two tabs standing up off the down tube either side of the shock's eyelet.
	for (const float Side : { -1.f, 1.f })
	{
		Add(Side < 0.f ? FName(TEXT("ShockTabLeft")) : FName(TEXT("ShockTabRight")), Front, 3.f,
			{ FVector(ShockFrameEye.X, Side * 1.5f, 3.6f), FVector(ShockFrameEye.X, Side * 1.5f, ShockFrameEye.Z) },
			{ FVector2D(0.5f, 2.6f), FVector2D(0.5f, 2.4f) });
	}

	// Chainstays: inside the chainring at the main pivot, flaring out round the tyre to the Horst pivot.
	const float RearY = RearHalfWidth() - 0.9f;
	for (const float Side : { -1.f, 1.f })
	{
		Add(Side < 0.f ? FName(TEXT("ChainstayLeft")) : FName(TEXT("ChainstayRight")), ERidgeFrameBody::Chainstay, 2.4f,
			{ FVector(MainPivot.X, Side * ChainstayFrontY(), MainPivot.Z), FVector(-9.f, Side * 5.2f, 5.0f),
			  FVector(-22.f, Side * 6.6f, 3.5f), FVector(HorstPivot.X, Side * RearY, HorstPivot.Z) },
			{ FVector2D(1.8f, 2.6f), FVector2D(1.6f, 2.8f), FVector2D(1.5f, 2.4f), FVector2D(1.4f, 2.2f) });
	}

	// Seatstays: from the dropouts straight up to the rocker, either side of the seat tube.
	const FVector Dropout(RearAxleAtRest().X + 0.4f, 0.f, RearAxleAtRest().Z + 2.5f);
	const FVector Upper(RockerSeatstayEye.X, 0.f, RockerSeatstayEye.Z);
	auto AlongStay = [&Dropout, &Upper](float T) { return FMath::Lerp(Dropout, Upper, T); };
	auto StayY = [this](float T) { return FMath::Lerp(RearHalfWidth(), SeatstayTopY(), T); };
	for (const float Side : { -1.f, 1.f })
	{
		TArray<FVector> Points;
		for (const float T : { 0.f, 0.25f, 0.65f, 0.9f, 1.f })
		{
			Points.Add(AlongStay(T) + FVector(0.f, Side * StayY(T), 0.f));
		}
		Add(Side < 0.f ? FName(TEXT("SeatstayLeft")) : FName(TEXT("SeatstayRight")), ERidgeFrameBody::Seatstay, 2.2f, MoveTemp(Points),
			{ FVector2D(1.6f, 2.0f), FVector2D(1.5f, 2.2f), FVector2D(1.6f, 2.4f), FVector2D(1.7f, 2.6f), FVector2D(1.8f, 2.6f) });
	}
	// No brace between the seatstays: over the tyre it would have to sit just behind the seat tube, and the rocker
	// carries the stays' tops forward past the seat tube at full travel. The rear axle and the rocker tie them together.
	return Tubes;
}

namespace RidgeFrame
{
	/** The frame across a tube at a sample: Side (towards +Y where it can) and Up, at right angles to the tube. */
	void SectionAxes(const FVector& Along, FVector& Side, FVector& Up)
	{
		Side = FVector::YAxisVector - Along * FVector::DotProduct(FVector::YAxisVector, Along);
		if (Side.SizeSquared() < 0.01f)
		{
			Side = FVector::XAxisVector - Along * FVector::DotProduct(FVector::XAxisVector, Along);
		}
		Side.Normalize();
		Up = FVector::CrossProduct(Along, Side).GetSafeNormal();
	}

	/** A point on a superellipse section of half sizes A (side) and B (up), at an angle round it. */
	FVector2D SectionPoint(float A, float B, float Squareness, float Angle)
	{
		const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
		const float Power = 2.f / Squareness;
		return FVector2D(A * FMath::Sign(C) * FMath::Pow(FMath::Abs(C), Power), B * FMath::Sign(S) * FMath::Pow(FMath::Abs(S), Power));
	}
}

TArray<FRidgeRoutingPort> URidgeFrame::GetRoutingPorts() const
{
	TArray<FRidgeRoutingPort> Ports;
	const TArray<FRidgeFrameTube> Tubes = GetTubes();
	// A port on a tube's surface: Fraction along it, at an angle round its section (0 = the +Y side, 90 = up).
	auto PortOn = [&Ports, &Tubes](FName Name, FName TubeName, float Fraction, float AngleDegrees, float Radius)
	{
		const FRidgeFrameTube* Tube = Tubes.FindByPredicate([TubeName](const FRidgeFrameTube& Each) { return Each.Name == TubeName; });
		if (!Tube)
		{
			return;
		}
		TArray<FVector> Points;
		TArray<FVector2D> Sizes;
		Tube->Sample(8, Points, Sizes);
		const int32 Index = FMath::Clamp(FMath::RoundToInt(Fraction * (Points.Num() - 1)), 1, Points.Num() - 2);
		const FVector Along = (Points[Index + 1] - Points[Index - 1]).GetSafeNormal();
		FVector Side, Up;
		RidgeFrame::SectionAxes(Along, Side, Up);
		const float Angle = FMath::DegreesToRadians(AngleDegrees);
		const FVector2D OnSection = RidgeFrame::SectionPoint(0.5f * Sizes[Index].X, 0.5f * Sizes[Index].Y, Tube->Squareness, Angle);
		FRidgeRoutingPort& Port = Ports.AddDefaulted_GetRef();
		Port.Name = Name;
		Port.Body = Tube->Body;
		Port.Location = Points[Index] + Side * OnSection.X + Up * OnSection.Y;
		Port.Facing = (Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle)).GetSafeNormal();
		Port.Radius = Radius;
	};
	// Hoses and the dropper/derailleur lines go in either side of the down tube just behind the head tube...
	PortOn(TEXT("HeadTubePortLeft"), TEXT("DownTube"), 0.08f, 180.f, 0.6f);
	PortOn(TEXT("HeadTubePortRight"), TEXT("DownTube"), 0.08f, 0.f, 0.6f);
	// ...come out of the down tube's left side by the shock mount (where the photos show the rear brake hose leave)...
	PortOn(TEXT("DownTubePortExit"), TEXT("DownTube"), 0.62f, 180.f, 0.55f);
	// ...and run inside the chainstays: rear brake on the left, derailleur on the right (drive side).
	PortOn(TEXT("ChainstayPortEntryLeft"), TEXT("ChainstayLeft"), 0.15f, 150.f, 0.45f);
	PortOn(TEXT("ChainstayPortExitLeft"), TEXT("ChainstayLeft"), 0.88f, 180.f, 0.45f);
	PortOn(TEXT("ChainstayPortEntryRight"), TEXT("ChainstayRight"), 0.15f, 30.f, 0.45f);
	PortOn(TEXT("ChainstayPortExitRight"), TEXT("ChainstayRight"), 0.88f, 0.f, 0.45f);
	return Ports;
}

bool URidgeFrame::FindPort(FName PortName, FRidgeRoutingPort& OutPort) const
{
	for (const FRidgeRoutingPort& Port : GetRoutingPorts())
	{
		if (Port.Name == PortName)
		{
			OutPort = Port;
			return true;
		}
	}
	return false;
}
