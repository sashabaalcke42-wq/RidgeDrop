#include "RidgeChassisParts.h"

URidgeFork::URidgeFork()
{
	PartType = ERidgePartType::Fork;
	PartName = TEXT("Talus Summit DH fork 203");
	Maker = TEXT("Talus Components");
	MassGrams = 2800.f;
}

URidgeShock::URidgeShock()
{
	PartType = ERidgePartType::Shock;
	PartName = TEXT("Talus Piston DH shock 250x75");
	Maker = TEXT("Talus Components");
	MassGrams = 1050.f;
}

URidgeHandlebar::URidgeHandlebar()
{
	PartType = ERidgePartType::Handlebar;
	PartName = TEXT("Talus Wide 800 bar and stem");
	Maker = TEXT("Talus Components");
	MassGrams = 450.f;
}

URidgeWheelPart::URidgeWheelPart()
{
	PartType = ERidgePartType::Wheel;
	PartName = TEXT("Talus Gravity DH wheel");
	Maker = TEXT("Talus Components");
	MassGrams = 2300.f;
}
