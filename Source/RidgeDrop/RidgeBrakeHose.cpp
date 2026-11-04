#include "RidgeBrakeHose.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

namespace RidgeBrakeHose
{
	/** A smooth curve through the points (Catmull-Rom), Steps samples between each pair. */
	TArray<FVector> SmoothThrough(const TArray<FVector>& Points, int32 Steps)
	{
		TArray<FVector> Out;
		const int32 Count = Points.Num();
		for (int32 Index = 0; Index + 1 < Count; ++Index)
		{
			const FVector P0 = Points[FMath::Max(Index - 1, 0)];
			const FVector P1 = Points[Index];
			const FVector P2 = Points[Index + 1];
			const FVector P3 = Points[FMath::Min(Index + 2, Count - 1)];
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				const float T = static_cast<float>(Step) / Steps;
				const float T2 = T * T;
				const float T3 = T2 * T;
				Out.Add(0.5f * ((2.f * P1) + (-P0 + P2) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (-P0 + 3.f * P1 - 3.f * P2 + P3) * T3));
			}
		}
		if (Count > 0)
		{
			Out.Add(Points.Last());
		}
		return Out;
	}

	/** Places an engine cylinder (100 across, 100 long, centred) as a short round piece Length long along Axis. */
	void PlaceCylinder(UStaticMeshComponent* Part, const FVector& Centre, const FVector& Axis, float Across, float Length)
	{
		if (Part)
		{
			Part->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Axis.GetSafeNormal()).ToQuat(), Centre, FVector(Across, Across, Length) / 100.f));
		}
	}
}

URidgeBrakeHose::URidgeBrakeHose()
{
	PartType = ERidgePartType::BrakeHose;
	PartName = TEXT("Talus Flow hydraulic hose");
	StartAs(TEXT("Talus Flow hydraulic hose"));
	Maker = TEXT("Talus Components");
	MassGrams = 60.f;
}

void URidgeBrakeHose::SetVisuals(UProceduralMeshComponent* InTube, UStaticMeshComponent* InLeverFitting, UStaticMeshComponent* InBanjo)
{
	Tube = InTube;
	LeverFitting = InLeverFitting;
	Banjo = InBanjo;
	if (Tube)
	{
		// The tube is drawn straight from the beads, which are in the world's space.
		Tube->SetUsingAbsoluteLocation(true);
		Tube->SetUsingAbsoluteRotation(true);
		Tube->SetUsingAbsoluteScale(true);
		Tube->SetWorldTransform(FTransform::Identity);
	}
	DrawnVertices = 0;
}

bool URidgeBrakeHose::IsHeld(int32 Bead) const
{
	return Holds.ContainsByPredicate([Bead](const FHold& Hold) { return Hold.Bead == Bead; });
}

float URidgeBrakeHose::GetLength() const
{
	float Length = 0.f;
	for (int32 Bead = 1; Bead < Beads.Num(); ++Bead)
	{
		Length += FVector::Dist(Beads[Bead - 1], Beads[Bead]);
	}
	return Length;
}

void URidgeBrakeHose::Fit(const TArray<FRoutePoint>& Route)
{
	Beads.Reset();
	LastBeads.Reset();
	Inside.Reset();
	Holds.Reset();
	RestBend.Reset();
	EnterBead = LeaveBead = INDEX_NONE;
	DrawnVertices = 0;
	if (Route.Num() < 2)
	{
		Redraw();
		return;
	}

	// A smooth curve through the route, then beads evenly along it.
	constexpr int32 Steps = 12;
	TArray<FVector> Points;
	for (const FRoutePoint& Point : Route)
	{
		Points.Add(Point.World);
	}
	const TArray<FVector> Curve = RidgeBrakeHose::SmoothThrough(Points, Steps);
	TArray<float> Along;
	Along.Add(0.f);
	for (int32 Index = 1; Index < Curve.Num(); ++Index)
	{
		Along.Add(Along.Last() + FVector::Dist(Curve[Index - 1], Curve[Index]));
	}
	const float Length = Along.Last();
	const int32 Gaps = FMath::Max(FMath::RoundToInt(Length / BeadSpacing), 2);
	const float Spacing = Length / Gaps;
	LinkLength = Spacing;
	int32 Segment = 0;
	for (int32 Bead = 0; Bead <= Gaps; ++Bead)
	{
		const float At = Spacing * Bead;
		while (Segment + 2 < Along.Num() && Along[Segment + 1] < At)
		{
			++Segment;
		}
		const float Span = FMath::Max(Along[Segment + 1] - Along[Segment], KINDA_SMALL_NUMBER);
		Beads.Add(FMath::Lerp(Curve[Segment], Curve[Segment + 1], FMath::Clamp((At - Along[Segment]) / Span, 0.f, 1.f)));
	}

	// Hold the beads at the route's held points, and note where it goes in and out of the frame.
	for (int32 Point = 0; Point < Route.Num(); ++Point)
	{
		const int32 Bead = FMath::Clamp(FMath::RoundToInt(Along[Point * Steps] / Spacing), 0, Beads.Num() - 1);
		if (Route[Point].bEntersFrame)
		{
			EnterBead = Bead;
		}
		if (Route[Point].bLeavesFrame)
		{
			LeaveBead = Bead;
		}
		if (USceneComponent* Holder = Route[Point].Holder.Get())
		{
			Beads[Bead] = Route[Point].World;
			Holds.Add({ Bead, Holder, Holder->GetComponentTransform().InverseTransformPosition(Route[Point].World) });
		}
	}
	Inside.Init(false, Beads.Num());
	if (EnterBead != INDEX_NONE && LeaveBead > EnterBead)
	{
		for (int32 Bead = EnterBead + 1; Bead < LeaveBead; ++Bead)
		{
			Inside[Bead] = true;
		}
	}
	for (int32 Bead = 0; Bead + 2 < Beads.Num(); ++Bead)
	{
		RestBend.Add(FVector::Dist(Beads[Bead], Beads[Bead + 2]));
	}
	LastBeads = Beads;
	Settle();
}

void URidgeBrakeHose::HoldBeads()
{
	for (const FHold& Hold : Holds)
	{
		if (const USceneComponent* Holder = Hold.Holder.Get())
		{
			Beads[Hold.Bead] = Holder->GetComponentTransform().TransformPosition(Hold.Local);
		}
	}
	// Inside the frame the hose just follows the frame from its way in to its way out.
	if (EnterBead != INDEX_NONE && LeaveBead > EnterBead)
	{
		for (int32 Bead = EnterBead + 1; Bead < LeaveBead; ++Bead)
		{
			Beads[Bead] = FMath::Lerp(Beads[EnterBead], Beads[LeaveBead], static_cast<float>(Bead - EnterBead) / (LeaveBead - EnterBead));
		}
	}
}

void URidgeBrakeHose::SolveShape(int32 Iterations)
{
	const int32 Count = Beads.Num();
	if (Count < 3)
	{
		return;
	}
	TArray<float> Free;
	Free.SetNum(Count);
	for (int32 Bead = 0; Bead < Count; ++Bead)
	{
		Free[Bead] = (IsHeld(Bead) || Inside[Bead]) ? 0.f : 1.f;
	}
	const float Spacing = LinkLength;
	auto Pull = [this, &Free](int32 A, int32 B, float Rest, float Strength)
	{
		const float Weights = Free[A] + Free[B];
		if (Weights <= 0.f)
		{
			return;
		}
		const FVector Between = Beads[B] - Beads[A];
		const float Distance = Between.Size();
		if (Distance < KINDA_SMALL_NUMBER)
		{
			return;
		}
		const FVector Fix = Between * (Strength * (Distance - Rest) / (Distance * Weights));
		Beads[A] += Fix * Free[A];
		Beads[B] -= Fix * Free[B];
	};
	for (int32 Iteration = 0; Iteration < Iterations; ++Iteration)
	{
		// Each link keeps its length; every other bead keeps its fitted distance, which is the hose keeping its bend.
		for (int32 Bead = 0; Bead + 1 < Count; ++Bead)
		{
			Pull(Bead, Bead + 1, Spacing, 1.f);
		}
		for (int32 Bead = 0; Bead + 2 < Count; ++Bead)
		{
			Pull(Bead, Bead + 2, RestBend[Bead], Stiffness);
		}
	}
}

void URidgeBrakeHose::PushOutOfTheWorld()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// Anything solid in the world (but not the bike itself, whose parts are only for show) pushes the hose aside.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RidgeBrakeHose), false, GetOwner());
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(0.5f * Diameter);
	for (int32 Bead = 0; Bead < Beads.Num(); ++Bead)
	{
		if (IsHeld(Bead) || Inside[Bead])
		{
			continue;
		}
		FHitResult Hit;
		if (World->SweepSingleByObjectType(Hit, LastBeads[Bead], Beads[Bead], FQuat::Identity, Objects, Sphere, Params))
		{
			Beads[Bead] = Hit.bStartPenetrating
				? Beads[Bead] + Hit.Normal * (Hit.PenetrationDepth + 0.02f)
				: Hit.Location + Hit.Normal * 0.02f;
		}
	}
}

void URidgeBrakeHose::Simulate(float DeltaSeconds)
{
	if (Beads.Num() < 3 || DeltaSeconds <= 0.f)
	{
		return;
	}
	DeltaSeconds = FMath::Min(DeltaSeconds, 0.05f);
	HoldBeads();
	// Each free bead carries on as it was going (a little damped) and sags a little: the hose is light and springy.
	const FVector Sag = FVector(0.f, 0.f, -490.f) * DeltaSeconds * DeltaSeconds;
	const TArray<FVector> Before = Beads;
	for (int32 Bead = 0; Bead < Beads.Num(); ++Bead)
	{
		if (!IsHeld(Bead) && !Inside[Bead])
		{
			Beads[Bead] += (Beads[Bead] - LastBeads[Bead]) * 0.9f + Sag;
		}
	}
	LastBeads = Before;
	// Shape, then out of anything solid; twice, so the shape can't drag a bead back in.
	SolveShape(10);
	PushOutOfTheWorld();
	SolveShape(3);
	PushOutOfTheWorld();
	Redraw();
}

void URidgeBrakeHose::Settle()
{
	if (Beads.Num() < 3)
	{
		Redraw();
		return;
	}
	HoldBeads();
	SolveShape(150);
	PushOutOfTheWorld();
	LastBeads = Beads;
	Redraw();
}

void URidgeBrakeHose::Redraw()
{
	if (!Tube)
	{
		return;
	}
	// The visible pieces: up to where it goes into the frame, and from where it comes out.
	TArray<TArray<FVector>> Pieces;
	if (EnterBead != INDEX_NONE && LeaveBead > EnterBead)
	{
		Pieces.Add(TArray<FVector>(Beads.GetData(), EnterBead + 1));
		Pieces.Add(TArray<FVector>(Beads.GetData() + LeaveBead, Beads.Num() - LeaveBead));
	}
	else
	{
		Pieces.Add(Beads);
	}
	constexpr int32 Sides = 8;
	const float Radius = 0.5f * Diameter;
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	for (const TArray<FVector>& Piece : Pieces)
	{
		if (Piece.Num() < 2)
		{
			continue;
		}
		const TArray<FVector> Line = RidgeBrakeHose::SmoothThrough(Piece, 3);
		const int32 First = Vertices.Num();
		// A ring round each point, kept from twisting by carrying its side direction along the hose.
		FVector Side = FVector::CrossProduct((Line[1] - Line[0]).GetSafeNormal(), FVector::UpVector).GetSafeNormal(KINDA_SMALL_NUMBER, FVector::RightVector);
		for (int32 Index = 0; Index < Line.Num(); ++Index)
		{
			const FVector Along = (Line[FMath::Min(Index + 1, Line.Num() - 1)] - Line[FMath::Max(Index - 1, 0)]).GetSafeNormal();
			Side = (Side - Along * FVector::DotProduct(Side, Along)).GetSafeNormal(KINDA_SMALL_NUMBER, Side);
			const FVector Other = FVector::CrossProduct(Along, Side);
			for (int32 Around = 0; Around < Sides; ++Around)
			{
				const float Angle = 2.f * PI * Around / Sides;
				const FVector Out = Side * FMath::Cos(Angle) + Other * FMath::Sin(Angle);
				Vertices.Add(Line[Index] + Out * Radius);
				Normals.Add(Out);
			}
		}
		for (int32 Index = 0; Index + 1 < Line.Num(); ++Index)
		{
			for (int32 Around = 0; Around < Sides; ++Around)
			{
				const int32 A = First + Index * Sides + Around;
				const int32 B = First + Index * Sides + (Around + 1) % Sides;
				const int32 C = A + Sides;
				const int32 D = B + Sides;
				// Both ways round, so it shows whatever the winding.
				Triangles.Append({ A, C, B, B, C, D, A, B, C, B, D, C });
			}
		}
	}
	if (Vertices.Num() == 0)
	{
		Tube->ClearAllMeshSections();
		DrawnVertices = 0;
	}
	else if (Vertices.Num() != DrawnVertices || Tube->GetNumSections() == 0)
	{
		UMaterialInterface* Paint = Tube->GetMaterial(0);
		Tube->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, {}, {}, {}, false);
		Tube->SetMaterial(0, Paint);
		DrawnVertices = Vertices.Num();
	}
	else
	{
		Tube->UpdateMeshSection_LinearColor(0, Vertices, Normals, {}, {}, {});
	}

	// The fittings: a compression nut where the hose leaves the lever, a banjo where it bolts into the caliper.
	if (Beads.Num() >= 2)
	{
		const FVector Out = (Beads[1] - Beads[0]).GetSafeNormal();
		RidgeBrakeHose::PlaceCylinder(LeverFitting, Beads[0] + Out * 0.4f, Out, 0.95f, 1.6f);
		const FVector Across = GetOwner() ? GetOwner()->GetActorRightVector() : FVector::RightVector;
		RidgeBrakeHose::PlaceCylinder(Banjo, Beads.Last(), Across, 1.4f, 0.9f);
	}
}
