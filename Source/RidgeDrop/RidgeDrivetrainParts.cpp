#include "RidgeDrivetrainParts.h"

namespace RidgeDrivetrainParts
{
	// A bike chain's pins are half an inch apart.
	constexpr float ChainPitch = 1.27f;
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
	return 0.5f * RidgeDrivetrainParts::ChainPitch / FMath::Sin(PI / FMath::Max(ChainringTeeth, 3));
}
