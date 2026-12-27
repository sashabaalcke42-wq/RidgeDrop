#include "RidgeTrailBike.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace RidgeTrailBikeMesh
{
	/** Vertices, normals and triangles of one mesh section, built up piece by piece. */
	struct FMesh
	{
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<int32> Triangles;

		int32 Add(const FVector& Position, const FVector& Normal)
		{
			Normals.Add(Normal);
			return Vertices.Add(Position);
		}

		/** A triangle facing Out. Unreal draws A, B, C from the side (C - A) x (B - A) points to. */
		void Tri(int32 A, int32 B, int32 C, const FVector& Out)
		{
			const FVector Facing = FVector::CrossProduct(Vertices[C] - Vertices[A], Vertices[B] - Vertices[A]);
			if (FVector::DotProduct(Facing, Out) >= 0.f)
			{
				Triangles.Append({ A, B, C });
			}
			else
			{
				Triangles.Append({ A, C, B });
			}
		}

		/** A swept tube (smoothed centre line, superellipse section), closed at both ends. Origin is subtracted from every point. */
		void Tube(const FRidgeFrameTube& Tube, const FVector& Origin, int32 Sides = 24, int32 Steps = 8, bool bCaps = true)
		{
			TArray<FVector> Centres;
			TArray<FVector2D> Sizes;
			Tube.Sample(Steps, Centres, Sizes);
			const int32 Rings = Centres.Num();
			if (Rings < 2)
			{
				return;
			}
			const float Power = 2.f - 2.f / Tube.Squareness;
			const int32 First = Vertices.Num();
			TArray<FVector> Alongs;
			for (int32 Ring = 0; Ring < Rings; ++Ring)
			{
				const FVector Along = (Centres[FMath::Min(Ring + 1, Rings - 1)] - Centres[FMath::Max(Ring - 1, 0)]).GetSafeNormal();
				Alongs.Add(Along);
				FVector Side, Up;
				RidgeFrame::SectionAxes(Along, Side, Up);
				const float A = 0.5f * Sizes[Ring].X, B = 0.5f * Sizes[Ring].Y;
				for (int32 Around = 0; Around < Sides; ++Around)
				{
					const float Angle = 2.f * PI * Around / Sides;
					const FVector2D OnSection = RidgeFrame::SectionPoint(A, B, Tube.Squareness, Angle);
					const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
					const FVector Normal = (Side * (FMath::Sign(C) * FMath::Pow(FMath::Abs(C), Power) / A)
						+ Up * (FMath::Sign(S) * FMath::Pow(FMath::Abs(S), Power) / B)).GetSafeNormal(KINDA_SMALL_NUMBER, Side);
					Add(Centres[Ring] + Side * OnSection.X + Up * OnSection.Y - Origin, Normal);
				}
			}
			for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
			{
				for (int32 Around = 0; Around < Sides; ++Around)
				{
					const int32 A = First + Ring * Sides + Around;
					const int32 B = First + Ring * Sides + (Around + 1) % Sides;
					const int32 C = A + Sides;
					const int32 D = B + Sides;
					Tri(A, C, B, Normals[A] + Normals[D]);
					Tri(B, C, D, Normals[A] + Normals[D]);
				}
			}
			if (bCaps)
			{
				for (const bool bEnd : { false, true })
				{
					const int32 Ring = bEnd ? Rings - 1 : 0;
					const FVector Out = bEnd ? Alongs[Ring] : -Alongs[Ring];
					const int32 Centre = Add(Centres[Ring] - Origin, Out);
					const int32 Start = Vertices.Num();
					for (int32 Around = 0; Around < Sides; ++Around)
					{
						const FVector Rim = Vertices[First + Ring * Sides + Around];   // a copy: Add grows the array
						Add(Rim, Out);
					}
					for (int32 Around = 0; Around < Sides; ++Around)
					{
						Tri(Centre, Start + Around, Start + (Around + 1) % Sides, Out);
					}
				}
			}
		}

		/** A round bar from A to B. */
		void Cylinder(const FVector& A, const FVector& B, float Radius, int32 Sides = 20)
		{
			FRidgeFrameTube Bar;
			Bar.Points = { A, B };
			Bar.Sizes = { FVector2D(2.f * Radius), FVector2D(2.f * Radius) };
			Tube(Bar, FVector::ZeroVector, Sides, 1, true);
		}

		/** A ring round Centre about the Y axis (a tyre or a rim): Major is the ring's radius, Minor the tube's. */
		void Torus(const FVector& Centre, float Major, float Minor, int32 MajorSides = 72, int32 MinorSides = 16)
		{
			const int32 First = Vertices.Num();
			for (int32 I = 0; I < MajorSides; ++I)
			{
				const float U = 2.f * PI * I / MajorSides;
				const FVector Out(FMath::Cos(U), 0.f, FMath::Sin(U));
				for (int32 J = 0; J < MinorSides; ++J)
				{
					const float V = 2.f * PI * J / MinorSides;
					const FVector Normal = Out * FMath::Cos(V) + FVector::YAxisVector * FMath::Sin(V);
					Add(Centre + Out * Major + Normal * Minor, Normal);
				}
			}
			for (int32 I = 0; I < MajorSides; ++I)
			{
				for (int32 J = 0; J < MinorSides; ++J)
				{
					const int32 A = First + I * MinorSides + J;
					const int32 B = First + ((I + 1) % MajorSides) * MinorSides + J;
					const int32 C = First + ((I + 1) % MajorSides) * MinorSides + (J + 1) % MinorSides;
					const int32 D = First + I * MinorSides + (J + 1) % MinorSides;
					Tri(A, B, C, Normals[A] + Normals[C]);
					Tri(A, C, D, Normals[A] + Normals[C]);
				}
			}
		}

		/**
		 * A flat plate in the side plane, between Y0 and Y1, shaped as the hull round some circles (X, Z = centre,
		 * W = radius): a rocker or a dropout.
		 */
		void HullPlate(const TArray<FVector4>& Circles, float Y0, float Y1, const FVector& Origin)
		{
			TArray<FVector2D> Points;
			for (const FVector4& Circle : Circles)
			{
				for (int32 I = 0; I < 24; ++I)
				{
					const float A = 2.f * PI * I / 24;
					Points.Add(FVector2D(Circle.X + Circle.W * FMath::Cos(A), Circle.Z + Circle.W * FMath::Sin(A)));
				}
			}
			// Convex hull (monotone chain), anticlockwise with X right and Z up.
			Points.Sort([](const FVector2D& L, const FVector2D& R) { return L.X < R.X || (L.X == R.X && L.Y < R.Y); });
			TArray<FVector2D> Hull;
			auto Cross = [](const FVector2D& O, const FVector2D& A, const FVector2D& B) { return (A.X - O.X) * (B.Y - O.Y) - (A.Y - O.Y) * (B.X - O.X); };
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const int32 Start = Hull.Num();
				for (int32 K = 0; K < Points.Num(); ++K)
				{
					const FVector2D& P = Points[Pass == 0 ? K : Points.Num() - 1 - K];
					while (Hull.Num() >= Start + 2 && Cross(Hull[Hull.Num() - 2], Hull.Last(), P) <= 0.f)
					{
						Hull.Pop();
					}
					Hull.Add(P);
				}
				Hull.Pop();
			}
			const int32 Count = Hull.Num();
			if (Count < 3)
			{
				return;
			}
			auto At = [&Origin](const FVector2D& P, float Y) { return FVector(P.X, Y, P.Y) - Origin; };
			for (int32 K = 0; K < Count; ++K)
			{
				const FVector2D& P = Hull[K];
				const FVector2D& Q = Hull[(K + 1) % Count];
				const FVector2D Edge = (Q - P).GetSafeNormal();
				const FVector Out(Edge.Y, 0.f, -Edge.X);
				const int32 A = Add(At(P, Y0), Out), B = Add(At(Q, Y0), Out), C = Add(At(Q, Y1), Out), D = Add(At(P, Y1), Out);
				Tri(A, B, C, Out);
				Tri(A, C, D, Out);
			}
			FVector2D Middle = FVector2D::ZeroVector;
			for (const FVector2D& P : Hull)
			{
				Middle += P / Count;
			}
			for (const float Y : { Y0, Y1 })
			{
				const FVector Out = Y == FMath::Max(Y0, Y1) ? FVector::YAxisVector : -FVector::YAxisVector;
				const int32 Centre = Add(At(Middle, Y), Out);
				const int32 Start = Vertices.Num();
				for (const FVector2D& P : Hull)
				{
					Add(At(P, Y), Out);
				}
				for (int32 K = 0; K < Count; ++K)
				{
					Tri(Centre, Start + K, Start + (K + 1) % Count, Out);
				}
			}
		}

		/** A routing port: a raised rim round a recessed black opening, facing out of the tube. */
		void Port(const FRidgeRoutingPort& Port, const FVector& Origin)
		{
			const FVector Facing = Port.Facing.GetSafeNormal();
			const FVector U = FVector::CrossProduct(Facing, FMath::Abs(Facing.Z) < 0.9f ? FVector::UpVector : FVector::XAxisVector).GetSafeNormal();
			const FVector W = FVector::CrossProduct(Facing, U);
			const FVector Base = Port.Location - Origin;
			const float Outer = Port.Radius + 0.22f;
			constexpr int32 Sides = 16;
			auto Ring = [&](float Radius, float Height, bool bRadialNormal, float NormalSign)
			{
				const int32 Start = Vertices.Num();
				for (int32 I = 0; I < Sides; ++I)
				{
					const float A = 2.f * PI * I / Sides;
					const FVector Out = U * FMath::Cos(A) + W * FMath::Sin(A);
					Add(Base + Out * Radius + Facing * Height, bRadialNormal ? Out * NormalSign : Facing);
				}
				return Start;
			};
			auto Band = [&](int32 L, int32 R, bool bRadial, float Sign)
			{
				for (int32 I = 0; I < Sides; ++I)
				{
					const int32 J = (I + 1) % Sides;
					const FVector Out = bRadial ? Normals[L + I] : Facing * Sign;
					Tri(L + I, R + I, R + J, Out);
					Tri(L + I, R + J, L + J, Out);
				}
			};
			// Outer wall of the rim, from inside the tube to just proud of it.
			const int32 WallLow = Ring(Outer, -0.35f, true, 1.f);
			const int32 WallHigh = Ring(Outer, 0.14f, true, 1.f);
			Band(WallLow, WallHigh, true, 1.f);
			// The rim's top, then the opening's wall going down into the hole, and its floor.
			const int32 TopOuter = Ring(Outer, 0.14f, false, 1.f);
			const int32 TopInner = Ring(Port.Radius, 0.14f, false, 1.f);
			Band(TopOuter, TopInner, false, 1.f);
			const int32 HoleTop = Ring(Port.Radius, 0.14f, true, -1.f);
			const int32 HoleBottom = Ring(Port.Radius, 0.02f, true, -1.f);
			Band(HoleTop, HoleBottom, true, -1.f);
			const int32 Centre = Add(Base + Facing * 0.02f, Facing);
			const int32 Floor = Ring(Port.Radius, 0.02f, false, 1.f);
			for (int32 I = 0; I < Sides; ++I)
			{
				Tri(Centre, Floor + I, Floor + (I + 1) % Sides, Facing);
			}
		}
	};

	/** The four paints a piece can have. */
	struct FParts
	{
		FMesh Paint, Dark, Metal, Tyre;
	};

	void Commit(UProceduralMeshComponent* Mesh, const FParts& Parts, UMaterialInterface* Paint, UMaterialInterface* Dark,
		UMaterialInterface* Metal, UMaterialInterface* Tyre)
	{
		Mesh->ClearAllMeshSections();
		int32 Section = 0;
		const TPair<const FMesh*, UMaterialInterface*> Each[] = { { &Parts.Paint, Paint }, { &Parts.Dark, Dark }, { &Parts.Metal, Metal }, { &Parts.Tyre, Tyre } };
		for (const TPair<const FMesh*, UMaterialInterface*>& Piece : Each)
		{
			if (Piece.Key->Vertices.Num() == 0)
			{
				continue;
			}
			Mesh->CreateMeshSection_LinearColor(Section, Piece.Key->Vertices, Piece.Key->Triangles, Piece.Key->Normals, TArray<FVector2D>(),
				TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
			Mesh->SetMaterial(Section, Piece.Value);
			++Section;
		}
	}

	FVector Flat(const FVector& Point)
	{
		return FVector(Point.X, 0.f, Point.Z);
	}
}

ARidgeTrailBike::ARidgeTrailBike()
{
	PrimaryActorTick.bCanEverTick = true;

	BottomBracket = CreateDefaultSubobject<USceneComponent>(TEXT("BottomBracket"));
	RootComponent = BottomBracket;
	Frame = CreateDefaultSubobject<URidgeFrame>(TEXT("Frame"));
	Frame->SetupAttachment(BottomBracket);

	auto MakePivot = [this](const TCHAR* Name)
	{
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(Name);
		Pivot->SetupAttachment(Frame);
		return Pivot;
	};
	auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		return Mesh;
	};
	Chainstays = MakePivot(TEXT("Chainstays"));
	Seatstays = MakePivot(TEXT("Seatstays"));
	Rocker = MakePivot(TEXT("Rocker"));
	ShockBody = MakePivot(TEXT("ShockBody"));
	ShockShaft = MakePivot(TEXT("ShockShaft"));
	FrontTriangleMesh = MakeMesh(TEXT("FrontTriangleMesh"), Frame);
	ChainstayMesh = MakeMesh(TEXT("ChainstayMesh"), Chainstays);
	SeatstayMesh = MakeMesh(TEXT("SeatstayMesh"), Seatstays);
	RockerMesh = MakeMesh(TEXT("RockerMesh"), Rocker);
	ShockBodyMesh = MakeMesh(TEXT("ShockBodyMesh"), ShockBody);
	ShockShaftMesh = MakeMesh(TEXT("ShockShaftMesh"), ShockShaft);
	ForkMesh = MakeMesh(TEXT("ForkMesh"), Frame);
}

void ARidgeTrailBike::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ARidgeTrailBike::BeginPlay()
{
	Super::BeginPlay();
	TestMotionTime = 0.f;
	Rebuild();
}

void ARidgeTrailBike::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bTestMotion)
	{
		TestMotionTime += DeltaSeconds;
		RearCompression = 0.5f - 0.5f * FMath::Cos(2.f * PI * TestMotionTime / FMath::Max(TestMotionPeriod, 0.1f));
		UpdatePose();
	}
}

void ARidgeTrailBike::Rebuild()
{
	Frame->ApplyModel();
	MakePaints();
	BuildMeshes();
	UpdatePose();
}

void ARidgeTrailBike::MakePaints()
{
	// Plain colours made from the engine's basic shape material, as the other greybox parts are.
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base)
	{
		return;
	}
	auto MakeColour = [this, Base](TObjectPtr<UMaterialInstanceDynamic>& Material, const FLinearColor& Colour)
	{
		if (!Material)
		{
			Material = UMaterialInstanceDynamic::Create(Base, this);
		}
		Material->SetVectorParameterValue(TEXT("Color"), Colour);
	};
	MakeColour(PaintMaterial, FrameColour);
	MakeColour(DarkMaterial, FLinearColor(0.012f, 0.012f, 0.014f));
	MakeColour(MetalMaterial, FLinearColor(0.38f, 0.38f, 0.40f));
	MakeColour(TyreMaterial, FLinearColor(0.02f, 0.02f, 0.02f));
}

FVector ARidgeTrailBike::BodyOrigin(ERidgeFrameBody Body) const
{
	switch (Body)
	{
	case ERidgeFrameBody::Chainstay: return RidgeTrailBikeMesh::Flat(Frame->MainPivot);
	case ERidgeFrameBody::Seatstay: return RidgeTrailBikeMesh::Flat(Frame->HorstPivot);
	case ERidgeFrameBody::Rocker: return RidgeTrailBikeMesh::Flat(Frame->RockerPivot);
	default: return FVector::ZeroVector;
	}
}

USceneComponent* ARidgeTrailBike::BodyComponent(ERidgeFrameBody Body) const
{
	switch (Body)
	{
	case ERidgeFrameBody::Chainstay: return Chainstays;
	case ERidgeFrameBody::Seatstay: return Seatstays;
	case ERidgeFrameBody::Rocker: return Rocker;
	default: return Frame;
	}
}

void ARidgeTrailBike::BuildMeshes()
{
	using namespace RidgeTrailBikeMesh;
	const URidgeFrame& F = *Frame;
	FParts FrontParts, ChainParts, SeatParts, RockerParts, BodyParts, ShaftParts, ForkParts;
	auto PartsFor = [&](ERidgeFrameBody Body) -> FParts&
	{
		switch (Body)
		{
		case ERidgeFrameBody::Chainstay: return ChainParts;
		case ERidgeFrameBody::Seatstay: return SeatParts;
		case ERidgeFrameBody::Rocker: return RockerParts;
		default: return FrontParts;
		}
	};

	// Every tube, on the piece it belongs to, in that piece's own space.
	for (const FRidgeFrameTube& Tube : F.GetTubes())
	{
		PartsFor(Tube.Body).Paint.Tube(Tube, BodyOrigin(Tube.Body));
	}
	for (const FRidgeRoutingPort& Port : F.GetRoutingPorts())
	{
		PartsFor(Port.Body).Dark.Port(Port, BodyOrigin(Port.Body));
	}

	const FVector Y = FVector::YAxisVector;
	const FVector Down = F.SteeringDown();
	const FVector Forward = F.SteeringForward();
	const FVector Top = F.HeadTubeTop();
	const FVector Bottom = F.HeadTubeBottom();

	// Front triangle: headset cups, seat collar and seatpost, bottom bracket cups, and the bolts it carries.
	FrontParts.Dark.Cylinder(Top - Down * 0.5f, Top - Down * 1.3f, 2.65f);
	FrontParts.Dark.Cylinder(Bottom + Down * 0.5f, Bottom + Down * 1.1f, 3.3f);
	const FVector Collar = F.SeatCollar();
	const FVector SeatUp = F.SeatTubeUp();
	FrontParts.Dark.Cylinder(Collar - SeatUp * 1.4f, Collar + SeatUp * 0.3f, 0.5f * F.SeatpostDiameter + 0.55f);
	FrontParts.Dark.Cylinder(Collar - SeatUp * 2.f, Collar + SeatUp * 22.f, 0.5f * F.SeatpostDiameter);
	for (const float Side : { -1.f, 1.f })
	{
		FrontParts.Dark.Cylinder(Y * (Side * 0.5f * F.BBShellWidth), Y * (Side * (0.5f * F.BBShellWidth + 0.6f)), 2.3f);
	}
	const FVector Main = RidgeTrailBikeMesh::Flat(F.MainPivot), Horst = RidgeTrailBikeMesh::Flat(F.HorstPivot), RockerPivot = RidgeTrailBikeMesh::Flat(F.RockerPivot);
	const FVector RockerRear = RidgeTrailBikeMesh::Flat(F.RockerSeatstayEye), RockerFront = RidgeTrailBikeMesh::Flat(F.RockerShockEye), ShockEye = RidgeTrailBikeMesh::Flat(F.ShockFrameEye);
	FrontParts.Metal.Cylinder(Main - Y * (F.ChainstayFrontY() + 1.1f), Main + Y * (F.ChainstayFrontY() + 1.1f), 0.7f);
	FrontParts.Metal.Cylinder(RockerPivot - Y * (F.RockerPlateY() + 0.85f), RockerPivot + Y * (F.RockerPlateY() + 0.85f), 0.7f);
	FrontParts.Metal.Cylinder(ShockEye - Y * 2.1f, ShockEye + Y * 2.1f, 0.45f);

	// Chainstays: bosses on both pivots, and the Horst pivot's bolts.
	const float RearY = F.RearHalfWidth();
	for (const float Side : { -1.f, 1.f })
	{
		ChainParts.Paint.Cylinder(Main + Y * (Side * (F.ChainstayFrontY() - 0.9f)) - Main, Main + Y * (Side * (F.ChainstayFrontY() + 0.9f)) - Main, 1.35f);
		ChainParts.Paint.Cylinder(Horst + Y * (Side * (RearY - 1.6f)) - Main, Horst + Y * (Side * (RearY - 0.45f)) - Main, 1.25f);
		ChainParts.Metal.Cylinder(Horst + Y * (Side * (RearY - 0.45f)) - Main, Horst + Y * (Side * (RearY + 0.75f)) - Main, 0.6f);
	}

	// Seatstays: dropouts round the axle and Horst pivot, bosses at the rocker, the hub, rim and tyre.
	const FVector RearAxle = F.RearAxleAtRest();
	const FVector Dropout(RearAxle.X + 0.4f, 0.f, RearAxle.Z + 2.5f);
	for (const float Side : { -1.f, 1.f })
	{
		const float Y0 = Side * (RearY - 0.45f), Y1 = Side * (RearY + 0.45f);
		SeatParts.Paint.HullPlate({ FVector4(RearAxle.X, 0.f, RearAxle.Z, 1.9f), FVector4(Horst.X, 0.f, Horst.Z, 1.35f), FVector4(Dropout.X, 0.f, Dropout.Z, 1.1f) },
			FMath::Min(Y0, Y1), FMath::Max(Y0, Y1), Horst);
		// Outside the rocker's plates.
		SeatParts.Paint.Cylinder(RockerRear + Y * (Side * (F.SeatstayTopY() - 0.9f)) - Horst, RockerRear + Y * (Side * (F.SeatstayTopY() + 0.8f)) - Horst, 1.2f);
	}
	SeatParts.Dark.Cylinder(RearAxle - Y * (0.5f * F.RearSpacing) - Horst, RearAxle + Y * (0.5f * F.RearSpacing) - Horst, 1.6f);
	SeatParts.Metal.Cylinder(RearAxle - Y * (RearY + 0.8f) - Horst, RearAxle + Y * (RearY + 0.8f) - Horst, 0.6f);
	const float TyreMinor = 0.5f * F.TyreWidth;
	const float TyreMajor = 0.5f * F.TyreDiameter - TyreMinor;
	SeatParts.Tyre.Torus(RearAxle - Horst, TyreMajor, TyreMinor);
	SeatParts.Dark.Torus(RearAxle - Horst, 30.6f, 1.15f, 72, 10);

	// Rocker: two plates straddling the seat tube, with the seatstay and shock bolts.
	for (const float Side : { -1.f, 1.f })
	{
		const float Y0 = Side * (F.RockerPlateY() - 0.5f * F.RockerPlateThickness()), Y1 = Side * (F.RockerPlateY() + 0.5f * F.RockerPlateThickness());
		RockerParts.Dark.HullPlate({ FVector4(RockerRear.X, 0.f, RockerRear.Z, 1.45f), FVector4(RockerPivot.X, 0.f, RockerPivot.Z, 1.65f),
			FVector4(RockerFront.X, 0.f, RockerFront.Z, 1.55f) }, FMath::Min(Y0, Y1), FMath::Max(Y0, Y1), RockerPivot);
	}
	// The seatstay bolts: one each side, not one right through, because at full travel the rocker's rear eye swings
	// forward past the seat tube.
	for (const float Side : { -1.f, 1.f })
	{
		const float Inner = F.RockerPlateY() - 0.5f * F.RockerPlateThickness();
		RockerParts.Metal.Cylinder(RockerRear + Y * (Side * Inner) - RockerPivot, RockerRear + Y * (Side * (F.SeatstayTopY() + 0.95f)) - RockerPivot, 0.55f);
	}
	RockerParts.Metal.Cylinder(RockerFront - Y * (F.RockerPlateY() + 0.75f) - RockerPivot, RockerFront + Y * (F.RockerPlateY() + 0.75f) - RockerPivot, 0.5f);

	// Shock: the body hangs from the rocker's trunnion pins (its own X points down the shock to the lower eye); the
	// shaft stands up off the lower eye into it. The can's bottom is 9.2 cm down from the trunnion.
	const float CanEnd = 9.2f;
	BodyParts.Metal.Cylinder(FVector(0.f, -(F.RockerPlateY() - 0.6f), 0.f), FVector(0.f, F.RockerPlateY() - 0.6f, 0.f), 1.f);
	BodyParts.Dark.Cylinder(FVector(-1.2f, 0.f, 0.f), FVector(1.4f, 0.f, 0.f), 2.15f);
	BodyParts.Dark.Cylinder(FVector(1.2f, 0.f, 0.f), FVector(CanEnd, 0.f, 0.f), 2.5f);
	BodyParts.Metal.Cylinder(FVector(CanEnd - 0.3f, 0.f, 0.f), FVector(CanEnd + 0.15f, 0.f, 0.f), 2.55f);
	ShaftParts.Dark.Cylinder(FVector(0.f, -1.1f, 0.f), FVector(0.f, 1.1f, 0.f), 1.f);
	ShaftParts.Metal.Cylinder(FVector(0.f, -1.6f, 0.f), FVector(0.f, 1.6f, 0.f), 0.48f);
	ShaftParts.Dark.Cylinder(FVector(0.7f, 0.f, 0.f), FVector(F.ShockEyeToEye - CanEnd + 2.5f, 0.f, 0.f), 1.5f);

	// Stand-in 160 mm fork (until the fork part is built for this bike): steerer and stem cap, crown, stanchions,
	// lowers with an arch in front of the tyre, then the hub, rim and tyre.
	const FVector Axle = F.FrontAxle();
	const float CrownT = F.AxleToCrown - 1.8f;   // up the legs from the axle to the crown
	const float LegY = 5.6f;
	auto Leg = [&](float Side, float T) { return Axle + Y * (Side * LegY) - Down * T; };
	ForkParts.Dark.Cylinder(Top - Down * 1.3f, Top - Down * 4.5f, 1.6f);
	ForkParts.Dark.Cylinder(Bottom + Down * 0.8f, Leg(0.f, CrownT), 1.9f);
	{
		FRidgeFrameTube Crown;
		Crown.Points = { Leg(-1.f, CrownT) - Y * 1.2f, Leg(0.f, CrownT) - Forward * 0.6f, Leg(1.f, CrownT) + Y * 1.2f };
		Crown.Sizes = { FVector2D(3.0f, 3.4f), FVector2D(3.4f, 3.8f), FVector2D(3.0f, 3.4f) };
		Crown.Squareness = 2.6f;
		ForkParts.Dark.Tube(Crown, FVector::ZeroVector);
	}
	const float LowerTop = 38.f;
	for (const float Side : { -1.f, 1.f })
	{
		ForkParts.Metal.Cylinder(Leg(Side, LowerTop - 5.f), Leg(Side, CrownT + 1.f), 1.75f);
		ForkParts.Dark.Cylinder(Leg(Side, -1.8f), Leg(Side, LowerTop), 2.05f);
		ForkParts.Dark.Cylinder(Leg(Side, LowerTop - 0.6f), Leg(Side, LowerTop + 0.4f), 2.2f);
	}
	{
		FRidgeFrameTube Arch;
		Arch.Points = { Leg(-1.f, LowerTop - 3.f) + Forward * 0.8f, Leg(0.f, LowerTop + 0.8f) + Forward * 3.2f, Leg(1.f, LowerTop - 3.f) + Forward * 0.8f };
		Arch.Sizes = { FVector2D(2.0f, 2.2f), FVector2D(2.2f, 1.8f), FVector2D(2.0f, 2.2f) };
		Arch.Squareness = 2.4f;
		ForkParts.Dark.Tube(Arch, FVector::ZeroVector);
	}
	ForkParts.Dark.Cylinder(Axle - Y * 5.5f, Axle + Y * 5.5f, 1.6f);
	ForkParts.Metal.Cylinder(Axle - Y * (LegY + 1.f), Axle + Y * (LegY + 1.f), 0.6f);
	ForkParts.Tyre.Torus(Axle, TyreMajor, TyreMinor);
	ForkParts.Dark.Torus(Axle, 30.6f, 1.15f, 72, 10);

	Commit(FrontTriangleMesh, FrontParts, PaintMaterial, DarkMaterial, MetalMaterial, TyreMaterial);
	Commit(ChainstayMesh, ChainParts, PaintMaterial, DarkMaterial, MetalMaterial, TyreMaterial);
	Commit(SeatstayMesh, SeatParts, PaintMaterial, DarkMaterial, MetalMaterial, TyreMaterial);
	Commit(RockerMesh, RockerParts, PaintMaterial, DarkMaterial, MetalMaterial, TyreMaterial);
	Commit(ShockBodyMesh, BodyParts, PaintMaterial, DarkMaterial, MetalMaterial, TyreMaterial);
	Commit(ShockShaftMesh, ShaftParts, PaintMaterial, DarkMaterial, MetalMaterial, TyreMaterial);
	Commit(ForkMesh, ForkParts, PaintMaterial, DarkMaterial, MetalMaterial, TyreMaterial);
}

void ARidgeTrailBike::UpdatePose()
{
	using RidgeTrailBikeMesh::Flat;
	const URidgeFrame& F = *Frame;
	Linkage = F.SolveForTravel(FMath::Clamp(RearCompression, 0.f, 1.f) * F.RearTravel);
	if (!Linkage.bValid)
	{
		Linkage = F.Solve(0.f);
	}
	Chainstays->SetRelativeLocationAndRotation(Flat(F.MainPivot), URidgeFrame::SidePlaneTurn(Linkage.ChainstayTurn));
	Seatstays->SetRelativeLocationAndRotation(Linkage.Horst, URidgeFrame::SidePlaneTurn(Linkage.SeatstayTurn));
	Rocker->SetRelativeLocationAndRotation(Flat(F.RockerPivot), URidgeFrame::SidePlaneTurn(Linkage.RockerTurn));
	const FVector LowerEye = Flat(F.ShockFrameEye);
	const FVector ToLower = LowerEye - Linkage.RockerShock;
	const float Aim = FMath::Atan2(ToLower.Z, ToLower.X);
	ShockBody->SetRelativeLocationAndRotation(Linkage.RockerShock, URidgeFrame::SidePlaneTurn(Aim));
	ShockShaft->SetRelativeLocationAndRotation(LowerEye, URidgeFrame::SidePlaneTurn(Aim + PI));
}

FVector ARidgeTrailBike::GetRearAxleLocation() const
{
	return Seatstays->GetComponentTransform().TransformPosition(Frame->RearAxleAtRest() - RidgeTrailBikeMesh::Flat(Frame->HorstPivot));
}

FVector ARidgeTrailBike::GetFrontAxleLocation() const
{
	return Frame->GetComponentTransform().TransformPosition(Frame->FrontAxle());
}

FVector ARidgeTrailBike::GetHorstOnChainstays() const
{
	using RidgeTrailBikeMesh::Flat;
	return Chainstays->GetComponentTransform().TransformPosition(Flat(Frame->HorstPivot) - Flat(Frame->MainPivot));
}

FVector ARidgeTrailBike::GetHorstOnSeatstays() const
{
	return Seatstays->GetComponentLocation();
}

FVector ARidgeTrailBike::GetRockerEyeOnRocker() const
{
	using RidgeTrailBikeMesh::Flat;
	return Rocker->GetComponentTransform().TransformPosition(Flat(Frame->RockerSeatstayEye) - Flat(Frame->RockerPivot));
}

FVector ARidgeTrailBike::GetRockerEyeOnSeatstays() const
{
	using RidgeTrailBikeMesh::Flat;
	return Seatstays->GetComponentTransform().TransformPosition(Flat(Frame->RockerSeatstayEye) - Flat(Frame->HorstPivot));
}

float ARidgeTrailBike::GetShockLength() const
{
	return FVector::Dist(ShockBody->GetComponentLocation(), ShockShaft->GetComponentLocation());
}

bool ARidgeTrailBike::GetPortWorld(FName PortName, FVector& OutLocation, FVector& OutFacing) const
{
	FRidgeRoutingPort Port;
	if (!Frame->FindPort(PortName, Port))
	{
		return false;
	}
	const FTransform& Body = BodyComponent(Port.Body)->GetComponentTransform();
	OutLocation = Body.TransformPosition(Port.Location - BodyOrigin(Port.Body));
	OutFacing = Body.TransformVectorNoScale(Port.Facing);
	return true;
}
