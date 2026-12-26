#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// FastNoiseLite (MIT, github.com/Auburn/FastNoiseLite) makes smooth random patterns: hills, rock and dirt variation.
// It is one header file. THIRD_PARTY_INCLUDES_START/END stop Unreal's strict warnings from flagging its code.
THIRD_PARTY_INCLUDES_START
#include "ThirdParty/FastNoiseLite/FastNoiseLite.h"
THIRD_PARTY_INCLUDES_END

// These check that the noise library compiles in our module and behaves the way terrain code will rely on.
// Run from a terminal: UnrealEditor-Cmd.exe RidgeDrop.uproject -ExecCmds="Automation RunTests RidgeDrop.Noise; Quit" -nullrhi -unattended

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeNoiseStaysInRangeTest, "RidgeDrop.Noise.StaysInRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRidgeNoiseStaysInRangeTest::RunTest(const FString& Parameters)
{
	FastNoiseLite Noise(1337);
	Noise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
	Noise.SetFractalType(FastNoiseLite::FractalType_FBm);
	Noise.SetFrequency(0.01f);

	float Lowest = 1.f;
	float Highest = -1.f;
	for (int32 X = 0; X < 64; ++X)
	{
		for (int32 Y = 0; Y < 64; ++Y)
		{
			const float Value = Noise.GetNoise(X * 7.f, Y * 7.f);
			Lowest = FMath::Min(Lowest, Value);
			Highest = FMath::Max(Highest, Value);
		}
	}

	TestTrue(TEXT("Noise never goes below -1"), Lowest >= -1.f);
	TestTrue(TEXT("Noise never goes above 1"), Highest <= 1.f);
	// Flat noise would make a flat map: the values must actually vary.
	TestTrue(TEXT("Noise varies across the area"), Highest - Lowest > 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeNoiseSameSeedSameHillsTest, "RidgeDrop.Noise.SameSeedSameHills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRidgeNoiseSameSeedSameHillsTest::RunTest(const FString& Parameters)
{
	// The same seed must give the same terrain every time, or the map would change between sessions.
	FastNoiseLite A(42);
	FastNoiseLite B(42);
	FastNoiseLite Other(43);

	bool bAllSame = true;
	bool bAnyDifferent = false;
	for (int32 I = 0; I < 100; ++I)
	{
		const float X = I * 13.7f;
		const float Y = I * -4.2f;
		bAllSame &= FMath::IsNearlyEqual(A.GetNoise(X, Y), B.GetNoise(X, Y));
		bAnyDifferent |= !FMath::IsNearlyEqual(A.GetNoise(X, Y), Other.GetNoise(X, Y));
	}

	TestTrue(TEXT("Same seed gives the same values"), bAllSame);
	TestTrue(TEXT("A different seed gives different values"), bAnyDifferent);
	return true;
}

#endif
