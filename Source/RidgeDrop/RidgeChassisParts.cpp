#include "RidgeChassisParts.h"

URidgeFork::URidgeFork()
{
	PartType = ERidgePartType::Fork;
	PartName = TEXT("Talus Summit DH fork 203");
	StartAs(TEXT("Talus Summit DH fork 203"));
	Maker = TEXT("Talus Components");
	MassGrams = 2800.f;
}

URidgeShock::URidgeShock()
{
	PartType = ERidgePartType::Shock;
	PartName = TEXT("Talus Piston DH shock 250x75");
	StartAs(TEXT("Talus Piston DH shock 250x75"));
	Maker = TEXT("Talus Components");
	MassGrams = 1050.f;
}

URidgeHandlebar::URidgeHandlebar()
{
	PartType = ERidgePartType::Handlebar;
	PartName = TEXT("Talus Wide 800 bar and stem");
	StartAs(TEXT("Talus Wide 800 bar and stem"));
	Maker = TEXT("Talus Components");
	MassGrams = 450.f;
}

URidgeBrakeLever::URidgeBrakeLever()
{
	PartType = ERidgePartType::BrakeLever;
	PartName = TEXT("Talus Grip4 DH brake lever");
	StartAs(TEXT("Talus Grip4 DH brake lever"));
	Maker = TEXT("Talus Components");
	MassGrams = 120.f;
}

void URidgeBrakeLever::SetBlade(USceneComponent* InBlade, const FVector& InPullAxis)
{
	Blade = InBlade;
	PullAxis = InPullAxis.GetSafeNormal(KINDA_SMALL_NUMBER, FVector::UpVector);
	SetPull(Pull);
}

void URidgeBrakeLever::SetPull(float Amount)
{
	Pull = FMath::Clamp(Amount, 0.f, 1.f);
	if (Blade)
	{
		Blade->SetRelativeRotation(FQuat(PullAxis, FMath::DegreesToRadians(MaxPull * Pull)));
	}
}

float URidgeBrakeLever::GetClampForce() const
{
	const float PastBite = (Pull - BitePoint) / FMath::Max(1.f - BitePoint, 0.05f);
	return PastBite > 0.f ? PastBite * FullPullForce * MechanicalAdvantage : 0.f;
}

URidgeWheelPart::URidgeWheelPart()
{
	PartType = ERidgePartType::Wheel;
	PartName = TEXT("Talus Gravity DH wheel 29");
	StartAs(TEXT("Talus Gravity DH wheel 29"));
	Maker = TEXT("Talus Components");
	MassGrams = 2100.f;
}

URidgeRotor::URidgeRotor()
{
	PartType = ERidgePartType::Rotor;
	PartName = TEXT("Talus Gravity 203 rotor");
	StartAs(TEXT("Talus Gravity 203 rotor"));
	Maker = TEXT("Talus Components");
	MassGrams = 205.f;
}
