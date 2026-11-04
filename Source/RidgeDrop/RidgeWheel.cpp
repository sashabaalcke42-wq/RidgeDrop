#include "RidgeWheel.h"

#include "RidgeBikeAssembly.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace RidgeWheel
{
	// The engine cylinder is 100 cm across and 100 cm tall along Z, centred on its pivot.
	constexpr float CylinderSize = 100.f;

	// Lying on its side: turns the cylinder's Z axis onto the wheel's Y (axle) axis.
	const FRotator AlongAxle(0.f, 0.f, 90.f);

	const FLinearColor TyreColour(0.02f, 0.02f, 0.02f);
	const FLinearColor RimColour(0.12f, 0.12f, 0.13f);
	const FLinearColor MetalColour(0.7f, 0.7f, 0.72f);

	void MakeVisualOnly(UPrimitiveComponent* Part)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
	}
}

ARidgeWheel::ARidgeWheel()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	AxleCenter = CreateDefaultSubobject<USceneComponent>(TEXT("AxleCenter"));
	RootComponent = AxleCenter;

	Axle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Axle"));
	Axle->SetupAttachment(AxleCenter);
	Axle->SetStaticMesh(CylinderMesh.Object);
	Axle->SetRelativeRotation(RidgeWheel::AlongAxle);
	RidgeWheel::MakeVisualOnly(Axle);

	Spin = CreateDefaultSubobject<USceneComponent>(TEXT("Spin"));
	Spin->SetupAttachment(AxleCenter);

	Hub = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hub"));
	Hub->SetupAttachment(Spin);
	Hub->SetStaticMesh(CylinderMesh.Object);
	Hub->SetRelativeRotation(RidgeWheel::AlongAxle);
	RidgeWheel::MakeVisualOnly(Hub);

	// A thin flat disc bolted to the hub, so it turns with the wheel.
	Rotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rotor"));
	Rotor->SetupAttachment(Spin);
	Rotor->SetStaticMesh(CylinderMesh.Object);
	Rotor->SetRelativeRotation(RidgeWheel::AlongAxle);
	RidgeWheel::MakeVisualOnly(Rotor);

	Spokes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Spokes"));
	Spokes->SetupAttachment(Spin);
	Spokes->SetStaticMesh(CylinderMesh.Object);
	RidgeWheel::MakeVisualOnly(Spokes);

	Rim = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Rim"));
	Rim->SetupAttachment(Spin);
	RidgeWheel::MakeVisualOnly(Rim);

	Tyre = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Tyre"));
	Tyre->SetupAttachment(Spin);
	RidgeWheel::MakeVisualOnly(Tyre);

	// A thin see-through disc from hub to rim, shown in place of the spokes when the wheel spins fast. It doesn't need to turn.
	SpokeBlur = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpokeBlur"));
	SpokeBlur->SetupAttachment(AxleCenter);
	SpokeBlur->SetStaticMesh(CylinderMesh.Object);
	SpokeBlur->SetRelativeRotation(RidgeWheel::AlongAxle);
	SpokeBlur->SetCastShadow(false);
	SpokeBlur->SetVisibility(false);
	RidgeWheel::MakeVisualOnly(SpokeBlur);

	// The same for the tyre's tread: a smooth dark band just over the knobs.
	TreadBlur = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TreadBlur"));
	TreadBlur->SetupAttachment(AxleCenter);
	TreadBlur->SetCastShadow(false);
	TreadBlur->SetVisibility(false);
	RidgeWheel::MakeVisualOnly(TreadBlur);
}

void ARidgeWheel::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (WheelSize != AppliedWheelSize)
	{
		ApplyWheelSizePreset();
	}
	if (Position != AppliedPosition)
	{
		ApplyPositionPreset();
	}

	PlaceHubParts();
	BuildSpokes();
	BuildTorus(Rim, RimMajorRadius, RimMinorRadius, TorusMajorSegments, TorusMinorSegments);
	BuildTorus(Tyre, TyreMajorRadius, TyreMinorRadius, TorusMajorSegments, TorusMinorSegments);
	BuildTorus(TreadBlur, TyreMajorRadius, TyreMinorRadius + 0.15f, TorusMajorSegments, TorusMinorSegments);
	ApplyColours();
	SetSpinAngle(SpinAngle);

	// On a bike, the bike fixes its model's wheel parts to this wheel; the editor can remake the wheel after the bike.
	if (ARidgeBikeAssembly* Bike = Cast<ARidgeBikeAssembly>(GetParentActor()))
	{
		Bike->AttachWheelParts(this);
	}
}

void ARidgeWheel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bTestSpin)
	{
		SetSpinAngle(SpinAngle + TestSpinSpeedDegPerSec * DeltaSeconds);
	}
	UpdateSpokeBlur(DeltaSeconds);
}

void ARidgeWheel::SetSpinAngle(float Degrees)
{
	SpinAngle = FMath::Fmod(Degrees, 360.f);
	if (SpinAngle < 0.f)
	{
		SpinAngle += 360.f;
	}
	// A positive pitch would lift the front of the wheel and send the top backwards, so forward rolling is a negative pitch.
	// The angle is kept here rather than read back from the rotation, because a rotator's pitch only runs from -90 to 90.
	Spin->SetRelativeRotation(FRotator(-SpinAngle, 0.f, 0.f));
}

void ARidgeWheel::ApplyWheelSizePreset()
{
	// Rim sizes come from the bead seat diameter (62.2 cm for 29", 58.4 cm for 27.5") and the spokes end at the
	// rim's ERD (600 and 565 mm); the tyre is a 2.5" DH tyre on each (749 mm and 716 mm across).
	if (WheelSize == ERidgeWheelSize::Size275)
	{
		RimRadius = 28.25f;
		RimMajorRadius = 28.7f;
		TyreMajorRadius = 32.6f;
	}
	else
	{
		RimRadius = 30.f;
		RimMajorRadius = 30.6f;
		TyreMajorRadius = 34.25f;
	}
	RimMinorRadius = 1.5f;
	TyreMinorRadius = 3.2f;
	AppliedWheelSize = WheelSize;
}

void ARidgeWheel::ApplyPositionPreset()
{
	// DH hub spacing: 110 mm front, 157 mm rear. The rear hub is wider so its rotor sits further out, and its wheel is
	// dished: the drive-side flange sits closer to the middle to make room for the cassette.
	if (Position == ERidgeWheelPosition::Rear)
	{
		AxleLength = 15.7f;
		HubWidth = 12.5f;
		LeftFlangeOffset = 3.4f;
		RightFlangeOffset = 2.2f;
		RotorDiameter = 20.f;
		RotorOffset = 5.5f;
	}
	else
	{
		AxleLength = 11.f;
		HubWidth = 8.f;
		LeftFlangeOffset = 2.6f;
		RightFlangeOffset = 3.f;
		RotorDiameter = 20.3f;
		RotorOffset = 3.5f;
	}
	AppliedPosition = Position;
}

void ARidgeWheel::PlaceHubParts()
{
	Axle->SetRelativeScale3D(FVector(2.f, 2.f, AxleLength) / RidgeWheel::CylinderSize);
	Hub->SetRelativeScale3D(FVector(2.f * HubRadius, 2.f * HubRadius, HubWidth) / RidgeWheel::CylinderSize);

	// Left is -Y when the bike faces +X; the rotor goes on the left, away from the chain.
	Rotor->SetRelativeLocation(FVector(0.f, -RotorOffset, 0.f));
	Rotor->SetRelativeScale3D(FVector(RotorDiameter, RotorDiameter, RotorThickness) / RidgeWheel::CylinderSize);
}

void ARidgeWheel::SetOwnPartsVisible(bool bVisible, bool bKeepSpokesAndRim)
{
	for (UPrimitiveComponent* Part : { static_cast<UPrimitiveComponent*>(Axle.Get()), static_cast<UPrimitiveComponent*>(Hub.Get()),
		static_cast<UPrimitiveComponent*>(Tyre.Get()), static_cast<UPrimitiveComponent*>(Rotor.Get()) })
	{
		Part->SetVisibility(bVisible);
	}
	bSpokesWanted = bVisible || bKeepSpokesAndRim;
	Spokes->SetVisibility(bSpokesWanted);
	Rim->SetVisibility(bVisible || bKeepSpokesAndRim);
}

void ARidgeWheel::BuildSpokes()
{
	Spokes->ClearInstances();

	// Laced like a real wheel: the rim holes are evenly spaced and alternate between the left and right hub flanges.
	// On each flange the spokes alternate leading and trailing, and each leaves the hub LacingCross hole-spacings
	// round from its rim hole (forwards or backwards), so it crosses that many spokes from its own flange on the way.
	const int32 Count = FMath::Max(SpokeCount, 0);
	const int32 PerFlange = FMath::Max(Count / 2, 1);
	const float HoleStep = 360.f / PerFlange;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const bool bLeft = Index % 2 == 0;
		const int32 OnFlange = Index / 2;
		const float Way = OnFlange % 2 == 0 ? 1.f : -1.f;

		const float RimAngle = FMath::DegreesToRadians(Index * 360.f / Count);
		const float HubAngle = FMath::DegreesToRadians(Index * 360.f / Count + Way * LacingCross * HoleStep);

		// Each spoke runs straight from its flange hole (off to the side of the rim) to its hole in the middle of the rim.
		const FVector HubEnd(FMath::Cos(HubAngle) * HubRadius, bLeft ? -LeftFlangeOffset : RightFlangeOffset, FMath::Sin(HubAngle) * HubRadius);
		const FVector RimEnd(FMath::Cos(RimAngle) * RimRadius, 0.f, FMath::Sin(RimAngle) * RimRadius);
		const FVector Span = RimEnd - HubEnd;

		const FTransform SpokeTransform(
			FRotationMatrix::MakeFromZ(Span).Rotator(),
			(HubEnd + RimEnd) * 0.5f,
			FVector(SpokeThickness, SpokeThickness, Span.Size()) / RidgeWheel::CylinderSize);
		Spokes->AddInstance(SpokeTransform);
	}
}

void ARidgeWheel::BuildTorus(UProceduralMeshComponent* Mesh, float MajorRadius, float MinorRadius, int32 MajorSegments, int32 MinorSegments)
{
	MajorSegments = FMath::Max(MajorSegments, 3);
	MinorSegments = FMath::Max(MinorSegments, 3);

	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;

	// A ring of tube cross-sections around the axle. The first ring is repeated at the end (and the first
	// point of each cross-section too) so the texture coordinates wrap cleanly.
	const int32 RowLength = MinorSegments + 1;
	for (int32 Major = 0; Major <= MajorSegments; ++Major)
	{
		const float U = 2.f * PI * Major / MajorSegments;
		const FVector Out(FMath::Cos(U), 0.f, FMath::Sin(U));
		for (int32 Minor = 0; Minor <= MinorSegments; ++Minor)
		{
			const float V = 2.f * PI * Minor / MinorSegments;
			const FVector Normal = Out * FMath::Cos(V) + FVector::YAxisVector * FMath::Sin(V);
			Vertices.Add(Out * MajorRadius + Normal * MinorRadius);
			Normals.Add(Normal);
			UVs.Add(FVector2D(static_cast<float>(Major) / MajorSegments, static_cast<float>(Minor) / MinorSegments));
		}
	}

	for (int32 Major = 0; Major < MajorSegments; ++Major)
	{
		for (int32 Minor = 0; Minor < MinorSegments; ++Minor)
		{
			const int32 A = Major * RowLength + Minor;
			const int32 B = (Major + 1) * RowLength + Minor;
			const int32 C = B + 1;
			const int32 D = A + 1;

			// Unreal draws a triangle A, B, C from the side where (C - A) x (B - A) points, so order
			// each pair of triangles to face outwards along the surface normal.
			const FVector Facing = (Vertices[C] - Vertices[A]) ^ (Vertices[B] - Vertices[A]);
			if ((Facing | Normals[A]) > 0.f)
			{
				Triangles.Append({ A, B, C, A, C, D });
			}
			else
			{
				Triangles.Append({ A, C, B, A, D, C });
			}
		}
	}

	Mesh->ClearAllMeshSections();
	Mesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
}

void ARidgeWheel::ApplyColours()
{
	// The engine's basic shape material has a "Color" parameter, so a coloured copy of it is enough for a greybox.
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMaterial)
	{
		return;
	}

	auto MakeColour = [this, BaseMaterial](TObjectPtr<UMaterialInstanceDynamic>& Material, const FLinearColor& Colour)
	{
		if (!Material)
		{
			Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		}
		Material->SetVectorParameterValue(TEXT("Color"), Colour);
	};
	MakeColour(TyreMaterial, RidgeWheel::TyreColour);
	MakeColour(RimMaterial, RidgeWheel::RimColour);
	MakeColour(MetalMaterial, RidgeWheel::MetalColour);

	Tyre->SetMaterial(0, TyreMaterial);
	Rim->SetMaterial(0, RimMaterial);
	// DH wheels run black spokes.
	Spokes->SetMaterial(0, RimMaterial);
	Hub->SetMaterial(0, MetalMaterial);
	Axle->SetMaterial(0, MetalMaterial);
	Rotor->SetMaterial(0, MetalMaterial);
}

void ARidgeWheel::UpdateSpokeBlur(float DeltaSeconds)
{
	// How fast the wheel turned since the last frame, whoever turned it (its own test spin or the bike).
	if (DeltaSeconds > 0.f)
	{
		SpinSpeed = FMath::UnwindDegrees(SpinAngle - LastTickSpinAngle) / DeltaSeconds;
	}
	LastTickSpinAngle = SpinAngle;

	if (!SpokeBlurMaterial)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Bike/Materials/M_SpokeBlur.M_SpokeBlur"));
		if (!Base)
		{
			return;   // made by Scripts/make_spoke_blur_material.py; without it the spokes just stay
		}
		SpokeBlurMaterial = UMaterialInstanceDynamic::Create(Base, this);
		SpokeBlur->SetMaterial(0, SpokeBlurMaterial);
		TreadBlurMaterial = UMaterialInstanceDynamic::Create(Base, this);
		TreadBlurMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
		TreadBlur->SetMaterial(0, TreadBlurMaterial);
	}
	// The disc sits in the spokes' middle, from the hub out to where they meet the rim.
	const FBox Bounds = SpokeBlur->GetStaticMesh() ? SpokeBlur->GetStaticMesh()->GetBoundingBox() : FBox(FVector(-50.f), FVector(50.f));
	const FVector Size = Bounds.GetSize();
	SpokeBlur->SetRelativeScale3D(FVector(2.f * RimRadius / Size.X, 2.f * RimRadius / Size.Y, 0.3f / Size.Z));
	SpokeBlur->SetRelativeLocation(-SpokeBlur->GetRelativeRotation().RotateVector(SpokeBlur->GetRelativeScale3D() * Bounds.GetCenter()));

	const float Blur = FMath::Clamp((FMath::Abs(SpinSpeed) - SpokeBlurStartSpeed) / FMath::Max(SpokeBlurFullSpeed - SpokeBlurStartSpeed, 1.f), 0.f, 1.f);
	SpokeBlurMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.3f * Blur);
	SpokeBlur->SetVisibility(bSpokesWanted && Blur > 0.f);
	// The spokes themselves go once the disc has mostly taken over.
	Spokes->SetVisibility(bSpokesWanted && Blur < 0.6f);

	// The knobs are closer together than the spokes, so their band starts at a lower speed, and covers them almost fully.
	const float TreadSpeed = FMath::Clamp((FMath::Abs(SpinSpeed) - 0.5f * SpokeBlurStartSpeed) / FMath::Max(SpokeBlurFullSpeed - 0.5f * SpokeBlurStartSpeed, 1.f), 0.f, 1.f);
	TreadBlurMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.85f * TreadSpeed);
	TreadBlur->SetVisibility(TreadSpeed > 0.f);
}