#include "RidgeDrivetrainParts.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace RidgeDrivetrainParts
{
	// Chain parts (cm): outer and inner plates (length, width across the bike, height) and the rollers.
	const FVector OuterPlateSize(1.95f, 0.74f, 0.82f);
	const FVector InnerPlateSize(1.85f, 0.56f, 0.74f);
	constexpr float RollerDiameter = 0.78f;
	constexpr float RollerWidth = 0.6f;

	/** Sprockets are sized by where the chain's pins sit on them: the pitch circle. */
	float PitchRadius(int32 Teeth)
	{
		return 0.5f * URidgeChain::Pitch / FMath::Sin(PI / FMath::Max(Teeth, 3));
	}
}

URidgeBottomBracket::URidgeBottomBracket()
{
	PartType = ERidgePartType::BottomBracket;
	PartName = TEXT("Talus DH83 bottom bracket");
	Maker = TEXT("Talus Components");
	MassGrams = 110.f;
}

URidgePedal::URidgePedal()
{
	PartType = ERidgePartType::Pedal;
	PartName = TEXT("Talus Slab flat pedal");
	Maker = TEXT("Talus Components");
	MassGrams = 210.f;
}

URidgeCrankset::URidgeCrankset()
{
	PartType = ERidgePartType::Crankset;
	PartName = TEXT("Talus Grit DH crankset");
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
	Maker = TEXT("Talus Components");
	MassGrams = 280.f;
}

void URidgeChain::SetLinkMeshes(UInstancedStaticMeshComponent* InOuter, UInstancedStaticMeshComponent* InInner, UInstancedStaticMeshComponent* InRollers)
{
	OuterPlates = InOuter;
	InnerPlates = InInner;
	Rollers = InRollers;
}

void URidgeChain::SetLinkCount(int32 Links)
{
	LinkCount = FMath::Max(0, Links - Links % 2);
	Pins.Reset();
	if (!OuterPlates || !InnerPlates || !Rollers)
	{
		return;
	}
	for (UInstancedStaticMeshComponent* Part : { OuterPlates.Get(), InnerPlates.Get(), Rollers.Get() })
	{
		Part->ClearInstances();
	}
	TArray<FTransform> Rest;
	Rest.Init(FTransform::Identity, LinkCount / 2);
	OuterPlates->AddInstances(Rest, false);
	InnerPlates->AddInstances(Rest, false);
	Rest.Init(FTransform::Identity, LinkCount);
	Rollers->AddInstances(Rest, false);
}

void URidgeChain::LayLinks(const TArray<FVector>& InPins)
{
	Pins = InPins;
	if (Pins.Num() != LinkCount || LinkCount < 2 || !OuterPlates || !InnerPlates || !Rollers)
	{
		return;
	}
	// Each link spans two pins; outer and inner links alternate, with a roller on every pin.
	using namespace RidgeDrivetrainParts;
	const FBox CubeBounds = OuterPlates->GetStaticMesh() ? OuterPlates->GetStaticMesh()->GetBoundingBox() : FBox(FVector(-50.f), FVector(50.f));
	const FBox CylinderBounds = Rollers->GetStaticMesh() ? Rollers->GetStaticMesh()->GetBoundingBox() : FBox(FVector(-50.f), FVector(50.f));
	TArray<FTransform> Outer;
	TArray<FTransform> Inner;
	TArray<FTransform> Round;
	Outer.Reserve(LinkCount / 2);
	Inner.Reserve(LinkCount / 2);
	Round.Reserve(LinkCount);
	const FQuat RollerTurn = FRotationMatrix::MakeFromZ(FVector(0.f, 1.f, 0.f)).ToQuat();
	const FVector RollerScale = FVector(RollerDiameter, RollerDiameter, RollerWidth) / CylinderBounds.GetSize();
	for (int32 Link = 0; Link < LinkCount; ++Link)
	{
		const FVector& From = Pins[Link];
		const FVector& To = Pins[(Link + 1) % LinkCount];
		const bool bOuter = Link % 2 == 0;
		const FQuat Along = FRotationMatrix::MakeFromXY(To - From, FVector(0.f, 1.f, 0.f)).ToQuat();
		const FVector Scale = (bOuter ? OuterPlateSize : InnerPlateSize) / CubeBounds.GetSize();
		(bOuter ? Outer : Inner).Add(FTransform(Along, 0.5f * (From + To) - Along.RotateVector(Scale * CubeBounds.GetCenter()), Scale));
		Round.Add(FTransform(RollerTurn, From - RollerTurn.RotateVector(RollerScale * CylinderBounds.GetCenter()), RollerScale));
	}
	OuterPlates->BatchUpdateInstancesTransforms(0, Outer, false, true);
	InnerPlates->BatchUpdateInstancesTransforms(0, Inner, false, true);
	Rollers->BatchUpdateInstancesTransforms(0, Round, false, true);
}
