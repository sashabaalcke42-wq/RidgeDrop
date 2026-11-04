#include "RidgeDrivetrainParts.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/StrongObjectPtr.h"

namespace RidgeDrivetrainParts
{
	// A half-inch downhill chain (cm), as a caliper would measure one. Each link is a pair of plates, one each side:
	// the inner links' plates sit either side of the rollers, the outer links' plates outside those, riveted by the pins.
	constexpr float InnerWidth = 0.235f;        // between the inner plates: the roller's width
	constexpr float InnerPlateThickness = 0.09f;
	constexpr float OuterPlateThickness = 0.08f;
	constexpr float InnerPlateHeight = 0.74f;   // at the ends, round the pins
	constexpr float InnerPlateWaist = 0.6f;     // at the middle, between the pins
	constexpr float OuterPlateHeight = 0.72f;
	constexpr float OuterPlateWaist = 0.56f;
	constexpr float RollerDiameter = 0.775f;
	constexpr float RollerWidth = InnerWidth;
	constexpr float PinDiameter = 0.37f;
	constexpr float PinLength = InnerWidth + 2.f * (InnerPlateThickness + OuterPlateThickness) + 0.04f;
	// Where each plate's middle sits across the chain, from its centre line.
	constexpr float InnerPlateOffset = 0.5f * InnerWidth + 0.5f * InnerPlateThickness;
	constexpr float OuterPlateOffset = 0.5f * InnerWidth + InnerPlateThickness + 0.5f * OuterPlateThickness;

	/**
	 * A chain plate: the figure-8 ("dogbone") outline, round at each pin and narrower at the waist between them, made
	 * thick. It lies along X with its pins at -Pitch/2 and +Pitch/2, its face across Y. Every face is made both ways
	 * round, so it shows from either side whatever the triangle order.
	 */
	UStaticMesh* MakePlateMesh(const TCHAR* Name, float Height, float Waist, float Thickness, float Length = URidgeChain::Pitch)
	{
		const float Radius = 0.5f * Height;
		const float Half = 0.5f * Length;
		constexpr int32 ArcSteps = 12;
		constexpr int32 WaistSteps = 8;
		// The outline, anticlockwise in X-Z from the front pin's bottom: round the front end, along the top waist,
		// round the back end, along the bottom waist.
		TArray<FVector2f> Outline;
		for (int32 Step = 0; Step <= ArcSteps; ++Step)
		{
			const float Angle = -HALF_PI + PI * Step / ArcSteps;
			Outline.Add(FVector2f(Half + Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle)));
		}
		auto WaistZ = [Radius, Waist, Half](float X) { const float T = X / Half; return 0.5f * Waist + (Radius - 0.5f * Waist) * T * T; };
		for (int32 Step = 1; Step < WaistSteps; ++Step)
		{
			const float X = Half - 2.f * Half * Step / WaistSteps;
			Outline.Add(FVector2f(X, WaistZ(X)));
		}
		for (int32 Step = 0; Step <= ArcSteps; ++Step)
		{
			const float Angle = HALF_PI + PI * Step / ArcSteps;
			Outline.Add(FVector2f(-Half + Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle)));
		}
		for (int32 Step = 1; Step < WaistSteps; ++Step)
		{
			const float X = -Half + 2.f * Half * Step / WaistSteps;
			Outline.Add(FVector2f(X, -WaistZ(X)));
		}

		FMeshDescription Mesh;
		FStaticMeshAttributes Attributes(Mesh);
		Attributes.Register();
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
		UVs.SetNumChannels(1);
		const FPolygonGroupID Group = Mesh.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Plate");

		auto Corner = [&](const FVector3f& Position, const FVector3f& Normal)
		{
			const FVertexID Vertex = Mesh.CreateVertex();
			Positions[Vertex] = Position;
			const FVertexInstanceID Instance = Mesh.CreateVertexInstance(Vertex);
			Normals[Instance] = Normal;
			UVs.Set(Instance, 0, FVector2f(Position.X, Position.Z));
			return Instance;
		};
		auto Triangle = [&](FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C)
		{
			Mesh.CreateTriangle(Group, { A, B, C });
			Mesh.CreateTriangle(Group, { A, C, B });
		};

		// Both faces: a fan from the plate's middle (the outline is seen whole from there).
		const int32 Count = Outline.Num();
		for (const float Side : { -1.f, 1.f })
		{
			const float Y = 0.5f * Thickness * Side;
			const FVector3f Normal(0.f, Side, 0.f);
			const FVertexInstanceID Middle = Corner(FVector3f(0.f, Y, 0.f), Normal);
			TArray<FVertexInstanceID> Ring;
			for (const FVector2f& Point : Outline)
			{
				Ring.Add(Corner(FVector3f(Point.X, Y, Point.Y), Normal));
			}
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Triangle(Middle, Ring[Index], Ring[(Index + 1) % Count]);
			}
		}
		// The edge all the way round.
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2f& A = Outline[Index];
			const FVector2f& B = Outline[(Index + 1) % Count];
			const FVector2f Edge = B - A;
			const FVector3f Normal = FVector3f(Edge.Y, 0.f, -Edge.X).GetSafeNormal();
			const float Y = 0.5f * Thickness;
			const FVertexInstanceID A0 = Corner(FVector3f(A.X, -Y, A.Y), Normal);
			const FVertexInstanceID A1 = Corner(FVector3f(A.X, Y, A.Y), Normal);
			const FVertexInstanceID B0 = Corner(FVector3f(B.X, -Y, B.Y), Normal);
			const FVertexInstanceID B1 = Corner(FVector3f(B.X, Y, B.Y), Normal);
			Triangle(A0, B0, B1);
			Triangle(A0, B1, A1);
		}

		// Kept outside the level, so Play's copy of the level shares it instead of copying it.
		UStaticMesh* Plate = NewObject<UStaticMesh>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UStaticMesh::StaticClass(), Name), RF_Transient);
		Plate->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("Plate")));
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bBuildSimpleCollision = false;
		Params.bFastBuild = true;
		Params.bAllowCpuAccess = true;
		Plate->BuildFromMeshDescriptions({ &Mesh }, Params);
		return Plate;
	}

	/** Sprockets are sized by where the chain's pins sit on them: the pitch circle. */
	float PitchRadius(int32 Teeth)
	{
		return 0.5f * URidgeChain::Pitch / FMath::Sin(PI / FMath::Max(Teeth, 3));
	}
}

/**
 * A sprocket (chainring, cog or jockey wheel) that our chain fits: a valley round each roller on the pitch circle,
 * a pointed tooth between valleys, and a web inside down to InnerRadius. It lies in X-Z with its face across Y and
 * a valley at +X, so turning it by a pin's angle seats that pin in a valley. Shared between bikes by tooth count and size.
 */
UStaticMesh* RidgeMakeSprocketMesh(int32 Teeth, float Thickness, float InnerRadius)
{
	static TMap<FString, TStrongObjectPtr<UStaticMesh>> Made;
	const FString Key = FString::Printf(TEXT("Sprocket%dT_%.0f_%.0f"), Teeth, 100.f * Thickness, 100.f * InnerRadius);
	if (const TStrongObjectPtr<UStaticMesh>* Found = Made.Find(Key))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	using namespace RidgeDrivetrainParts;
	Teeth = FMath::Max(Teeth, 6);
	const float Pitch = PitchRadius(Teeth);
	const float Valley = 0.5f * RollerDiameter + 0.02f;          // a little room round the roller
	const float Tip = Pitch + 0.32f;                              // tooth tips stand above the pitch circle
	const float Step = 2.f * PI / Teeth;
	constexpr int32 ValleySteps = 8;
	constexpr float Seat = 1.0f;                                  // how far round the roller each valley wraps (radians each side)
	// The outline, anticlockwise: each valley's seat round its roller, then the tooth's flanks up to its tip.
	TArray<FVector2f> Outline;
	for (int32 Tooth = 0; Tooth < Teeth; ++Tooth)
	{
		const float At = Step * Tooth;
		const FVector2f Centre(Pitch * FMath::Cos(At), Pitch * FMath::Sin(At));
		for (int32 Sub = 0; Sub <= ValleySteps; ++Sub)
		{
			const float Around = At + PI + Seat - 2.f * Seat * Sub / ValleySteps;
			Outline.Add(Centre + Valley * FVector2f(FMath::Cos(Around), FMath::Sin(Around)));
		}
		const float TipAt = At + 0.5f * Step;
		Outline.Add(FVector2f(Tip * FMath::Cos(TipAt - 0.08f * Step), Tip * FMath::Sin(TipAt - 0.08f * Step)));
		Outline.Add(FVector2f(Tip * FMath::Cos(TipAt + 0.08f * Step), Tip * FMath::Sin(TipAt + 0.08f * Step)));
	}

	FMeshDescription Mesh;
	FStaticMeshAttributes Attributes(Mesh);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	UVs.SetNumChannels(1);
	const FPolygonGroupID Group = Mesh.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Sprocket");
	auto Corner = [&](const FVector3f& Position, const FVector3f& Normal)
	{
		const FVertexID Vertex = Mesh.CreateVertex();
		Positions[Vertex] = Position;
		const FVertexInstanceID Instance = Mesh.CreateVertexInstance(Vertex);
		Normals[Instance] = Normal;
		UVs.Set(Instance, 0, FVector2f(Position.X, Position.Z));
		return Instance;
	};
	auto Triangle = [&](FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C)
	{
		Mesh.CreateTriangle(Group, { A, B, C });
		Mesh.CreateTriangle(Group, { A, C, B });
	};
	auto Wall = [&](const FVector2f& A, const FVector2f& B, const FVector3f& Normal, float Half)
	{
		const FVertexInstanceID A0 = Corner(FVector3f(A.X, -Half, A.Y), Normal);
		const FVertexInstanceID A1 = Corner(FVector3f(A.X, Half, A.Y), Normal);
		const FVertexInstanceID B0 = Corner(FVector3f(B.X, -Half, B.Y), Normal);
		const FVertexInstanceID B1 = Corner(FVector3f(B.X, Half, B.Y), Normal);
		Triangle(A0, B0, B1);
		Triangle(A0, B1, A1);
	};

	// The faces: a band from each outline point straight in to the inner edge at the same angle. The teeth are thinner
	// at their tips, as real ones are chamfered to take the chain.
	const int32 Count = Outline.Num();
	const float Half = 0.5f * Thickness;
	for (const float Side : { -1.f, 1.f })
	{
		const FVector3f Normal(0.f, Side, 0.f);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector2f& A = Outline[Index];
			const FVector2f& B = Outline[(Index + 1) % Count];
			const FVector2f InA = A.GetSafeNormal() * InnerRadius;
			const FVector2f InB = B.GetSafeNormal() * InnerRadius;
			const float Y = Half * Side;
			const FVertexInstanceID OutA = Corner(FVector3f(A.X, Y, A.Y), Normal);
			const FVertexInstanceID OutB = Corner(FVector3f(B.X, Y, B.Y), Normal);
			const FVertexInstanceID InnerA = Corner(FVector3f(InA.X, Y, InA.Y), Normal);
			const FVertexInstanceID InnerB = Corner(FVector3f(InB.X, Y, InB.Y), Normal);
			Triangle(InnerA, OutA, OutB);
			Triangle(InnerA, OutB, InnerB);
		}
	}
	// The toothed edge and the inner edge.
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2f& A = Outline[Index];
		const FVector2f& B = Outline[(Index + 1) % Count];
		const FVector2f Edge = B - A;
		Wall(A, B, FVector3f(Edge.Y, 0.f, -Edge.X).GetSafeNormal(), Half);
		const FVector2f InA = A.GetSafeNormal() * InnerRadius;
		const FVector2f InB = B.GetSafeNormal() * InnerRadius;
		const FVector2f InEdge = InB - InA;
		Wall(InA, InB, FVector3f(-InEdge.Y, 0.f, InEdge.X).GetSafeNormal(), Half);
	}

	UStaticMesh* Sprocket = NewObject<UStaticMesh>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UStaticMesh::StaticClass(), FName(*Key)), RF_Transient);
	Sprocket->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("Sprocket")));
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Params.bAllowCpuAccess = true;
	Sprocket->BuildFromMeshDescriptions({ &Mesh }, Params);
	Made.Add(Key, TStrongObjectPtr<UStaticMesh>(Sprocket));
	return Sprocket;
}

UStaticMesh* RidgeMakeRotorMesh(float Diameter, float TrackWidth, float Thickness, int32 Arms)
{
	static TMap<FString, TStrongObjectPtr<UStaticMesh>> Made;
	const FString Key = FString::Printf(TEXT("Rotor_%.0f_%.0f_%.0f_%d"), 10.f * Diameter, 10.f * TrackWidth, 100.f * Thickness, Arms);
	if (const TStrongObjectPtr<UStaticMesh>* Found = Made.Find(Key))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	// Measured from a 203 mm one-piece DH rotor: a 6-bolt centre (bolts on a 44 mm circle) from 16 to 31 mm out, arms
	// out to a ring at 56-63 mm, a second set of arms between them out to the braking track, and the track itself.
	// Everything is in the X-Z plane, a flat plate Thickness thick across Y.
	TArray<TArray<FVector2f>> Pieces;
	auto Ring = [&Pieces](float Inner, float Outer, int32 Segments)
	{
		for (int32 Segment = 0; Segment < Segments; ++Segment)
		{
			const float A = 2.f * PI * Segment / Segments;
			const float B = 2.f * PI * (Segment + 1) / Segments;
			Pieces.Add({ FVector2f(Inner * FMath::Cos(A), Inner * FMath::Sin(A)), FVector2f(Outer * FMath::Cos(A), Outer * FMath::Sin(A)),
				FVector2f(Outer * FMath::Cos(B), Outer * FMath::Sin(B)), FVector2f(Inner * FMath::Cos(B), Inner * FMath::Sin(B)) });
		}
	};
	auto Arm = [&Pieces](float At, float From, float To, float WidthFrom, float WidthTo, float Sweep)
	{
		// A tapering arm, swept round a little as it goes out (as real rotor arms are).
		const FVector2f InDir(FMath::Cos(At), FMath::Sin(At));
		const FVector2f OutDir(FMath::Cos(At + Sweep), FMath::Sin(At + Sweep));
		const FVector2f InSide(-InDir.Y, InDir.X);
		const FVector2f OutSide(-OutDir.Y, OutDir.X);
		Pieces.Add({ InDir * From - InSide * (0.5f * WidthFrom), OutDir * To - OutSide * (0.5f * WidthTo),
			OutDir * To + OutSide * (0.5f * WidthTo), InDir * From + InSide * (0.5f * WidthFrom) });
	};
	const float Outer = 0.5f * Diameter;
	const float TrackInner = Outer - TrackWidth;
	const float Spider = FMath::Min(5.6f, TrackInner - 1.5f);
	Ring(1.6f, 3.1f, 36);
	Ring(Spider, Spider + 0.7f, 48);
	Ring(TrackInner, Outer, 96);
	Arms = FMath::Max(Arms, 3);
	for (int32 Index = 0; Index < Arms; ++Index)
	{
		const float At = 2.f * PI * Index / Arms;
		Arm(At, 2.9f, Spider + 0.2f, 1.3f, 0.8f, 0.25f);
		Arm(At + PI / Arms, Spider + 0.5f, TrackInner + 0.2f, 0.9f, 0.7f, 0.2f);
	}

	FMeshDescription Mesh;
	FStaticMeshAttributes Attributes(Mesh);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	UVs.SetNumChannels(1);
	const FPolygonGroupID Group = Mesh.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Rotor");
	auto Corner = [&](const FVector3f& Position, const FVector3f& Normal)
	{
		const FVertexID Vertex = Mesh.CreateVertex();
		Positions[Vertex] = Position;
		const FVertexInstanceID Instance = Mesh.CreateVertexInstance(Vertex);
		Normals[Instance] = Normal;
		UVs.Set(Instance, 0, FVector2f(Position.X, Position.Z));
		return Instance;
	};
	auto Triangle = [&](FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C)
	{
		Mesh.CreateTriangle(Group, { A, B, C });
		Mesh.CreateTriangle(Group, { A, C, B });
	};
	const float Half = 0.5f * Thickness;
	for (const TArray<FVector2f>& Piece : Pieces)
	{
		// Each piece is a flat four-sided plate: both faces, and its edges.
		for (const float Side : { -1.f, 1.f })
		{
			const FVector3f Normal(0.f, Side, 0.f);
			FVertexInstanceID Ids[4];
			for (int32 Index = 0; Index < 4; ++Index)
			{
				Ids[Index] = Corner(FVector3f(Piece[Index].X, Half * Side, Piece[Index].Y), Normal);
			}
			Triangle(Ids[0], Ids[1], Ids[2]);
			Triangle(Ids[0], Ids[2], Ids[3]);
		}
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector2f& A = Piece[Index];
			const FVector2f& B = Piece[(Index + 1) % 4];
			const FVector2f Edge = B - A;
			const FVector3f Normal = FVector3f(Edge.Y, 0.f, -Edge.X).GetSafeNormal();
			const FVertexInstanceID A0 = Corner(FVector3f(A.X, -Half, A.Y), Normal);
			const FVertexInstanceID A1 = Corner(FVector3f(A.X, Half, A.Y), Normal);
			const FVertexInstanceID B0 = Corner(FVector3f(B.X, -Half, B.Y), Normal);
			const FVertexInstanceID B1 = Corner(FVector3f(B.X, Half, B.Y), Normal);
			Triangle(A0, B0, B1);
			Triangle(A0, B1, A1);
		}
	}
	UStaticMesh* Rotor = NewObject<UStaticMesh>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UStaticMesh::StaticClass(), FName(*Key)), RF_Transient);
	Rotor->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("Rotor")));
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Params.bAllowCpuAccess = true;
	Rotor->BuildFromMeshDescriptions({ &Mesh }, Params);
	Made.Add(Key, TStrongObjectPtr<UStaticMesh>(Rotor));
	return Rotor;
}

UStaticMesh* RidgeMakeCagePlateMesh(float Length, float Height, float Waist, float Thickness)
{
	return RidgeDrivetrainParts::MakePlateMesh(TEXT("CagePlate"), Height, Waist, Thickness, Length);
}

URidgeBottomBracket::URidgeBottomBracket()
{
	PartType = ERidgePartType::BottomBracket;
	PartName = TEXT("Talus DH83 bottom bracket");
	StartAs(TEXT("Talus DH83 bottom bracket"));
	Maker = TEXT("Talus Components");
	MassGrams = 110.f;
}

URidgePedal::URidgePedal()
{
	PartType = ERidgePartType::Pedal;
	PartName = TEXT("Talus Slab flat pedal");
	StartAs(TEXT("Talus Slab flat pedal"));
	Maker = TEXT("Talus Components");
	MassGrams = 210.f;
}

URidgeCrankset::URidgeCrankset()
{
	PartType = ERidgePartType::Crankset;
	PartName = TEXT("Talus Grit DH crankset");
	StartAs(TEXT("Talus Grit DH crankset"));
	Maker = TEXT("Talus Components");
	MassGrams = 820.f;
}

void URidgeCrankset::SetCrankAngle(float Degrees)
{
	// Pedalling forward sends the top of the chainring forward, like the wheels rolling forward: a negative pitch. The
	// pedals turn back on their own axles by the same amount.
	CrankAngle = Degrees;
	SetRelativeRotation(FRotator(-Degrees, 0.f, 0.f));
	for (USceneComponent* Child : GetAttachChildren())
	{
		if (URidgePedal* Pedal = Cast<URidgePedal>(Child))
		{
			Pedal->SetRelativeRotation(FRotator(Degrees, 0.f, 0.f));
		}
	}
}

void URidgeCrankset::PlacePedals(URidgePedal* Left, URidgePedal* Right)
{
	if (Right)
	{
		Right->bLeft = false;
		Right->SetRelativeLocation(FVector(CrankLength, 0.f, 0.f));
	}
	if (Left)
	{
		Left->bLeft = true;
		Left->SetRelativeLocation(FVector(-CrankLength, 0.f, 0.f));
	}
}

float URidgeCrankset::GetChainringRadius() const
{
	return RidgeDrivetrainParts::PitchRadius(ChainringTeeth);
}

URidgeCassette::URidgeCassette()
{
	PartType = ERidgePartType::Cassette;
	PartName = TEXT("Talus DH7 11-25 cassette");
	StartAs(TEXT("Talus DH7 11-25 cassette"));
	Maker = TEXT("Talus Components");
	MassGrams = 240.f;
}

int32 URidgeCassette::GearIndex() const
{
	return FMath::Clamp(Gear - 1, 0, FMath::Max(CogTeeth.Num() - 1, 0));
}

int32 URidgeCassette::GetCurrentCogTeeth() const
{
	return CogTeeth.IsValidIndex(GearIndex()) ? CogTeeth[GearIndex()] : 11;
}

float URidgeCassette::GetCurrentCogOffset() const
{
	// The cogs are evenly spaced across the stack, smallest outermost.
	const float Alpha = CogTeeth.Num() > 1 ? static_cast<float>(GearIndex()) / (CogTeeth.Num() - 1) : 0.f;
	return FMath::Lerp(SmallCogOffset, BigCogOffset, Alpha);
}

float URidgeCassette::GetCurrentCogRadius() const
{
	return RidgeDrivetrainParts::PitchRadius(GetCurrentCogTeeth());
}

void URidgeCassette::SetSpinAngle(float Degrees)
{
	// Like the wheel: forward rolling is a negative pitch.
	SpinAngle = Degrees;
	SetRelativeRotation(FRotator(-Degrees, 0.f, 0.f));
}

URidgeDerailleur::URidgeDerailleur()
{
	PartType = ERidgePartType::Derailleur;
	PartName = TEXT("Talus Shortcage DH7 derailleur");
	StartAs(TEXT("Talus Shortcage DH7 derailleur"));
	Maker = TEXT("Talus Components");
	MassGrams = 280.f;
}

float URidgeDerailleur::GetPulleyRadius() const
{
	return RidgeDrivetrainParts::PitchRadius(PulleyTeeth);
}

void URidgeDerailleur::SetPivots(USceneComponent* InCage, USceneComponent* InUpperPulley, USceneComponent* InLowerPulley)
{
	Cage = InCage;
	UpperPulley = InUpperPulley;
	LowerPulley = InLowerPulley;
}

void URidgeDerailleur::SetCageAndChain(float CageAngle, float ChainTravel)
{
	if (Cage)
	{
		Cage->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(CageAngle), 0.f, 0.f));
	}
	// The chain turns each jockey wheel a tooth per link: the lower one like the wheels, the upper one the other way.
	const float Turn = ChainTravel / (PulleyTeeth * URidgeChain::Pitch) * 360.f;
	if (LowerPulley)
	{
		LowerPulley->SetRelativeRotation(FRotator(-Turn, 0.f, 0.f));
	}
	if (UpperPulley)
	{
		UpperPulley->SetRelativeRotation(FRotator(Turn, 0.f, 0.f));
	}
}

URidgeChain::URidgeChain()
{
	PartType = ERidgePartType::Chain;
	PartName = TEXT("Talus Link 7 chain");
	StartAs(TEXT("Talus Link 7 chain"));
	Maker = TEXT("Talus Components");
	MassGrams = 280.f;
}

void URidgeChain::SetLinkMeshes(UInstancedStaticMeshComponent* InOuter, UInstancedStaticMeshComponent* InInner, UInstancedStaticMeshComponent* InRollers, UInstancedStaticMeshComponent* InPinParts)
{
	OuterPlates = InOuter;
	InnerPlates = InInner;
	Rollers = InRollers;
	PinParts = InPinParts;
}

void URidgeChain::SetLinkCount(int32 Links)
{
	LinkCount = FMath::Max(0, Links - Links % 2);
	Pins.Reset();
	PathPins.Reset();
	Swing.Reset();
	SwingSpeed.Reset();
	bHasRunHistory = false;
	if (!OuterPlates || !InnerPlates || !Rollers || !PinParts)
	{
		return;
	}
	// The plates' figure-8 shapes are made here, once: the editor's engine shapes have no such part.
	using namespace RidgeDrivetrainParts;
	if (!OuterPlateMesh)
	{
		OuterPlateMesh = MakePlateMesh(TEXT("ChainOuterPlate"), OuterPlateHeight, OuterPlateWaist, OuterPlateThickness);
		InnerPlateMesh = MakePlateMesh(TEXT("ChainInnerPlate"), InnerPlateHeight, InnerPlateWaist, InnerPlateThickness);
	}
	OuterPlates->SetStaticMesh(OuterPlateMesh);
	InnerPlates->SetStaticMesh(InnerPlateMesh);
	for (UInstancedStaticMeshComponent* Part : { OuterPlates.Get(), InnerPlates.Get(), Rollers.Get(), PinParts.Get() })
	{
		Part->ClearInstances();
	}
	// Two plates per link (one each side), half the links outer and half inner; a roller and a pin at every joint.
	TArray<FTransform> Rest;
	Rest.Init(FTransform::Identity, LinkCount);
	OuterPlates->AddInstances(Rest, false);
	InnerPlates->AddInstances(Rest, false);
	Rollers->AddInstances(Rest, false);
	PinParts->AddInstances(Rest, false);
}

void URidgeChain::LayLinks(const TArray<FVector>& InPins)
{
	Pins = InPins;
	if (Pins.Num() != LinkCount || LinkCount < 2 || !OuterPlates || !InnerPlates || !Rollers || !PinParts)
	{
		return;
	}
	// Each link spans two pins; outer and inner links alternate, a plate each side, with a roller and a pin at every joint.
	using namespace RidgeDrivetrainParts;
	const FBox CylinderBounds = Rollers->GetStaticMesh() ? Rollers->GetStaticMesh()->GetBoundingBox() : FBox(FVector(-50.f), FVector(50.f));
	TArray<FTransform> Outer;
	TArray<FTransform> Inner;
	TArray<FTransform> Round;
	TArray<FTransform> Through;
	Outer.Reserve(LinkCount);
	Inner.Reserve(LinkCount);
	Round.Reserve(LinkCount);
	Through.Reserve(LinkCount);
	const FQuat RollerTurn = FRotationMatrix::MakeFromZ(FVector(0.f, 1.f, 0.f)).ToQuat();
	const FVector RollerScale = FVector(RollerDiameter, RollerDiameter, RollerWidth) / CylinderBounds.GetSize();
	const FVector PinScale = FVector(PinDiameter, PinDiameter, PinLength) / CylinderBounds.GetSize();
	for (int32 Link = 0; Link < LinkCount; ++Link)
	{
		const FVector& From = Pins[Link];
		const FVector& To = Pins[(Link + 1) % LinkCount];
		const bool bOuter = Link % 2 == 0;
		const FQuat LinkTurn = FRotationMatrix::MakeFromXY(To - From, FVector(0.f, 1.f, 0.f)).ToQuat();
		const FVector Middle = 0.5f * (From + To);
		const float Offset = bOuter ? OuterPlateOffset : InnerPlateOffset;
		for (const float Side : { -1.f, 1.f })
		{
			(bOuter ? Outer : Inner).Add(FTransform(LinkTurn, Middle + LinkTurn.RotateVector(FVector(0.f, Side * Offset, 0.f))));
		}
		Round.Add(FTransform(RollerTurn, From - RollerTurn.RotateVector(RollerScale * CylinderBounds.GetCenter()), RollerScale));
		Through.Add(FTransform(RollerTurn, From - RollerTurn.RotateVector(PinScale * CylinderBounds.GetCenter()), PinScale));
	}
	OuterPlates->BatchUpdateInstancesTransforms(0, Outer, false, true);
	InnerPlates->BatchUpdateInstancesTransforms(0, Inner, false, true);
	Rollers->BatchUpdateInstancesTransforms(0, Round, false, true);
	PinParts->BatchUpdateInstancesTransforms(0, Through, false, true);
}

void URidgeChain::SetPath(const TArray<FVector>& InPathPins, const TArray<int32>& InRunOf, const TArray<float>& InAlong,
	const FVector InRunStart[4], const FVector InRunEnd[4], const float InRunTension[4])
{
	PathPins = InPathPins;
	RunOf = InRunOf;
	Along = InAlong;
	for (int32 Run = 0; Run < 4; ++Run)
	{
		RunStart[Run] = InRunStart[Run];
		RunEnd[Run] = InRunEnd[Run];
		RunTension[Run] = InRunTension[Run];
	}
	if (Swing.Num() != PathPins.Num())
	{
		Swing.Init(FVector::ZeroVector, PathPins.Num());
		SwingSpeed.Init(FVector::ZeroVector, PathPins.Num());
		bHasRunHistory = false;
	}
	// A pin that has just rolled onto a sprocket, or a run now held straight, lets go of its swing.
	for (int32 Pin = 0; Pin < Swing.Num(); ++Pin)
	{
		if (!RunOf.IsValidIndex(Pin) || RunOf[Pin] < 0 || RunTension[RunOf[Pin]] <= 0.f)
		{
			Swing[Pin] = FVector::ZeroVector;
			SwingSpeed[Pin] = FVector::ZeroVector;
		}
	}
	LaySwung();
}

void URidgeChain::LaySwung()
{
	TArray<FVector> Swung = PathPins;
	for (int32 Pin = 0; Pin < Swung.Num() && Pin < Swing.Num(); ++Pin)
	{
		Swung[Pin] += Swing[Pin];
	}
	LayLinks(Swung);
}

float URidgeChain::GetLargestSwing() const
{
	float Largest = 0.f;
	for (const FVector& Each : Swing)
	{
		Largest = FMath::Max(Largest, Each.Size());
	}
	return Largest;
}

void URidgeChain::Simulate(float DeltaSeconds, const FVector& Felt)
{
	const int32 Count = PathPins.Num();
	if (Count != LinkCount || Count < 3 || RunOf.Num() != Count || Along.Num() != Count || DeltaSeconds <= 0.f)
	{
		return;
	}
	DeltaSeconds = FMath::Min(DeltaSeconds, 0.1f);

	// How hard each run's ends are being shaken (the suspension moving the cog and the pulleys). The chain's own
	// weight lags behind them. Capped at 5 g, so a pose jumping in the editor doesn't fling it.
	FVector EndShake[4][2];
	for (int32 Run = 0; Run < 4; ++Run)
	{
		const FVector StartSpeed = bHasRunHistory ? (RunStart[Run] - LastRunStart[Run]) / DeltaSeconds : FVector::ZeroVector;
		const FVector EndSpeed = bHasRunHistory ? (RunEnd[Run] - LastRunEnd[Run]) / DeltaSeconds : FVector::ZeroVector;
		EndShake[Run][0] = bHasRunHistory ? ((StartSpeed - RunStartSpeed[Run]) / DeltaSeconds).GetClampedToMaxSize(4900.f) : FVector::ZeroVector;
		EndShake[Run][1] = bHasRunHistory ? ((EndSpeed - RunEndSpeed[Run]) / DeltaSeconds).GetClampedToMaxSize(4900.f) : FVector::ZeroVector;
		RunStartSpeed[Run] = StartSpeed;
		RunEndSpeed[Run] = EndSpeed;
		LastRunStart[Run] = RunStart[Run];
		LastRunEnd[Run] = RunEnd[Run];
	}
	bHasRunHistory = true;

	// A run is a string of equal pin masses joined by the links, each pulled towards its neighbours by the tension:
	// a pin's acceleration (cm/s²) = 100 x tension x (neighbours' swing - twice its own) / (pitch x pin mass). Only
	// swinging across the run counts; a chain doesn't stretch along it. Small steps keep it steady.
	const float PinMass = FMath::Max(MassGrams, 1.f) / 1000.f / Count;
	float Stiffest = 0.f;
	for (int32 Run = 0; Run < 4; ++Run)
	{
		Stiffest = FMath::Max(Stiffest, 100.f * RunTension[Run] / (Pitch * PinMass));
	}
	if (Stiffest <= 0.f)
	{
		return;
	}
	const float MaxStep = 0.5f / FMath::Sqrt(Stiffest);
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaSeconds / MaxStep), 1, 400);
	const float Step = DeltaSeconds / Steps;
	FVector RunDirection[4];
	for (int32 Run = 0; Run < 4; ++Run)
	{
		RunDirection[Run] = (RunEnd[Run] - RunStart[Run]).GetSafeNormal();
	}

	TArray<FVector> Push;
	Push.SetNumZeroed(Count);
	for (int32 Sub = 0; Sub < Steps; ++Sub)
	{
		for (int32 Pin = 0; Pin < Count; ++Pin)
		{
			const int32 Run = RunOf[Pin];
			if (Run < 0 || RunTension[Run] <= 0.f)
			{
				Push[Pin] = FVector::ZeroVector;
				continue;
			}
			const FVector& Before = Swing[(Pin + Count - 1) % Count];
			const FVector& After = Swing[(Pin + 1) % Count];
			FVector Accel = 100.f * RunTension[Run] / (Pitch * PinMass) * (Before + After - 2.f * Swing[Pin]);
			Accel += Felt - FMath::Lerp(EndShake[Run][0], EndShake[Run][1], Along[Pin]);
			Accel -= SwingDamping * SwingSpeed[Pin];
			Push[Pin] = Accel - RunDirection[Run] * FVector::DotProduct(Accel, RunDirection[Run]);
		}
		for (int32 Pin = 0; Pin < Count; ++Pin)
		{
			const int32 Run = RunOf[Pin];
			if (Run < 0 || RunTension[Run] <= 0.f)
			{
				continue;
			}
			SwingSpeed[Pin] += Push[Pin] * Step;
			Swing[Pin] += SwingSpeed[Pin] * Step;
			// Hitting the chainstay or the guide stops it dead.
			if (Swing[Pin].Size() > MaxSwing)
			{
				Swing[Pin] = Swing[Pin].GetClampedToMaxSize(MaxSwing);
				SwingSpeed[Pin] = FVector::ZeroVector;
			}
		}
	}
	LaySwung();
}

float URidgeCassette::DriveHub(float DeltaSeconds, float CassetteSpeed, float WheelSpeed)
{
	SetSpinAngle(SpinAngle + CassetteSpeed * DeltaSeconds);
	const float Step = 360.f / FMath::Max(EngagementPoints, 1);
	if (bDriving && CassetteSpeed >= WheelSpeed)
	{
		// Caught: the chain turns the wheel.
		return CassetteSpeed;
	}
	// Freewheeling: the wheel runs on, or the cassette closes the gap to the next pawl place.
	bDriving = false;
	const float Before = HubLead;
	HubLead += (WheelSpeed - CassetteSpeed) * DeltaSeconds;
	if (HubLead > Before)
	{
		Clicks += FMath::FloorToInt(HubLead / Step) - FMath::FloorToInt(Before / Step);
	}
	else
	{
		const float CatchAt = FMath::FloorToFloat(Before / Step + 1e-4f) * Step;
		if (HubLead <= CatchAt)
		{
			HubLead = CatchAt;
			bDriving = true;
			return CassetteSpeed;
		}
	}
	if (HubLead > 720.f)
	{
		HubLead = FMath::Fmod(HubLead, 360.f);
	}
	return WheelSpeed;
}