#include "RidgeBike.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

// These play the test map in the editor (PIE), drive the bike with scripted inputs and check what it did.
// Run from a terminal: UnrealEditor-Cmd.exe RidgeDrop.uproject -ExecCmds="Automation RunTests RidgeDrop.Bike; Quit" -nullrhi -unattended

namespace RidgeBikeTest
{
	ARidgeBike* FindBike()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		return World ? Cast<ARidgeBike>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	}

	/**
	 * Opens the C++ test map, starts play, and puts the player on a fresh C++ bike on open flat ground
	 * far from the ramps. Spawning the bike here means the tests work whatever the game mode spawns.
	 */
	void StartOnFlatGround(FAutomationTestBase* Test)
	{
		AutomationOpenMap(TEXT("/Game/Maps/Test/L_CppTest"));
		ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Test]()
		{
			UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
			APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
			if (!PC)
			{
				Test->AddError(TEXT("Play did not start"));
				return true;
			}
			if (!Cast<ARidgeBike>(PC->GetPawn()))
			{
				APawn* OldPawn = PC->GetPawn();
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				ARidgeBike* Bike = World->SpawnActor<ARidgeBike>(FVector(-9500.f, -6000.f, 80.f), FRotator::ZeroRotator, Params);
				PC->Possess(Bike);
				if (OldPawn)
				{
					OldPawn->Destroy();
				}
			}
			if (ARidgeBike* Bike = FindBike())
			{
				Bike->SetActorLocationAndRotation(FVector(-9500.f, -6000.f, 80.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);
			}
			else
			{
				Test->AddError(TEXT("Could not put the player on the C++ bike"));
			}
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	}

	void Do(TFunction<void(ARidgeBike&)> Step)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Step]()
		{
			if (ARidgeBike* Bike = FindBike())
			{
				Step(*Bike);
			}
			return true;
		}));
	}

	void Finish()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	}
}

using namespace RidgeBikeTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikeSettlesTest, "RidgeDrop.Bike.SettlesOnItsWheels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikeSettlesTest::RunTest(const FString& Parameters)
{
	StartOnFlatGround(this);
	Do([this](ARidgeBike& Bike)
	{
		AddInfo(FString::Printf(TEXT("Standing still: lean %.1f deg, fork sag %.1f cm, shock sag %.1f cm"),
			Bike.GetLeanAngle(), Bike.GetFrontWheel().Compression, Bike.GetRearWheel().Compression));
		// Inertia must be the hand-set rider-on-a-bike values, not the thin box's (kg·cm²).
		const FVector Inertia = Bike.GetFrame()->GetInertiaTensor();
		AddInfo(FString::Printf(TEXT("Inertia (kg m^2): roll %.1f, pitch %.1f, yaw %.1f"), Inertia.X / 1e4f, Inertia.Y / 1e4f, Inertia.Z / 1e4f));
		TestTrue(TEXT("Roll inertia is a real bike's"), FMath::IsNearlyEqual(Inertia.X, Bike.RollInertia * 1e4f, 1e3f));
		TestTrue(TEXT("Pitch inertia is a real bike's"), FMath::IsNearlyEqual(Inertia.Y, Bike.PitchInertia * 1e4f, 1e3f));
		TestTrue(TEXT("Both wheels touch the ground"), Bike.GetFrontWheel().bGrounded && Bike.GetRearWheel().bGrounded);
		TestTrue(TEXT("Bike stands upright"), FMath::Abs(Bike.GetLeanAngle()) < 5.f);
		// About 30% sag on 20 cm of travel.
		TestTrue(TEXT("Fork sags a sensible amount"), FMath::IsWithin(Bike.GetFrontWheel().Compression, 4.f, 9.f));
		TestTrue(TEXT("Shock sags a sensible amount"), FMath::IsWithin(Bike.GetRearWheel().Compression, 4.f, 9.f));
	});
	Finish();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikePedalsTest, "RidgeDrop.Bike.PedalsCoastsAndBrakes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikePedalsTest::RunTest(const FString& Parameters)
{
	TSharedRef<float> CoastStartSpeed = MakeShared<float>(0.f);
	TSharedRef<FVector> BrakeStart = MakeShared<FVector>();

	StartOnFlatGround(this);
	Do([](ARidgeBike& Bike) { Bike.SetRideInput(1.f, 0.f, 0.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	Do([this](ARidgeBike& Bike)
	{
		AddInfo(FString::Printf(TEXT("After 4 s pedalling: %.1f km/h"), Bike.GetForwardSpeed() * 0.036f));
		TestTrue(TEXT("Pedalling from a standstill picks up speed"), Bike.GetForwardSpeed() > 400.f);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(16.0f));
	Do([this, CoastStartSpeed](ARidgeBike& Bike)
	{
		// A 400 W rider on a trail bike tops out around 32 km/h on the flat, but creeps up to it slowly.
		const float KmH = Bike.GetForwardSpeed() * 0.036f;
		AddInfo(FString::Printf(TEXT("After 20 s pedalling (top speed): %.1f km/h, lean %.1f deg"), KmH, Bike.GetLeanAngle()));
		TestTrue(TEXT("Speed after 20 s on the flat is realistic (24-38 km/h)"), KmH > 24.f && KmH < 38.f);
		TestTrue(TEXT("Bike stays upright riding straight"), FMath::Abs(Bike.GetLeanAngle()) < 10.f);
		*CoastStartSpeed = Bike.GetForwardSpeed();
		Bike.SetRideInput(0.f, 0.f, 0.f);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	Do([this, CoastStartSpeed, BrakeStart](ARidgeBike& Bike)
	{
		// Air drag plus tyre drag slows a coasting bike gently, roughly 0.3-0.5 m/s every second.
		const float Lost = 1.f - Bike.GetForwardSpeed() / *CoastStartSpeed;
		AddInfo(FString::Printf(TEXT("Coasting 3 s: %.1f -> %.1f km/h (lost %.0f%%)"),
			*CoastStartSpeed * 0.036f, Bike.GetForwardSpeed() * 0.036f, Lost * 100.f));
		TestTrue(TEXT("Coasting slows the bike gently (3-35% in 3 s)"), Lost > 0.03f && Lost < 0.35f);
		*BrakeStart = Bike.GetActorLocation();
		Bike.SetRideInput(0.f, 1.f, 0.f);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	Do([this, BrakeStart](ARidgeBike& Bike)
	{
		// A panic stop on dry dirt peaks around 0.7-0.8 g, so from ~22 km/h that is 2-3 m.
		const float Distance = FVector::Dist2D(*BrakeStart, Bike.GetActorLocation()) / 100.f;
		AddInfo(FString::Printf(TEXT("Full brakes: stopped in %.1f m, now %.1f km/h"), Distance, Bike.GetForwardSpeed() * 0.036f));
		TestTrue(TEXT("Brakes stop the bike"), FMath::Abs(Bike.GetForwardSpeed()) < 50.f);
		TestTrue(TEXT("Stopping distance is realistic (1.8-12 m)"), Distance > 1.8f && Distance < 12.f);
		TestTrue(TEXT("Bike did not flip over the bars"), Bike.GetFrame()->GetUpVector().Z > 0.7f);
	});
	Finish();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikeTurnsTest, "RidgeDrop.Bike.TurnsWithoutFalling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikeTurnsTest::RunTest(const FString& Parameters)
{
	TSharedRef<float> StartYaw = MakeShared<float>(0.f);
	TSharedRef<float> MaxLean = MakeShared<float>(0.f);

	StartOnFlatGround(this);
	Do([](ARidgeBike& Bike) { Bike.SetRideInput(1.f, 0.f, 0.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	Do([StartYaw](ARidgeBike& Bike)
	{
		*StartYaw = Bike.GetActorRotation().Yaw;
		Bike.SetRideInput(0.6f, 0.f, 1.f);
	});
	// Sample lean for 2.5 s while turning right.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([MaxLean, Start = 0.0]() mutable
	{
		if (Start == 0.0)
		{
			Start = FPlatformTime::Seconds();
		}
		if (ARidgeBike* Bike = FindBike())
		{
			*MaxLean = FMath::Max(*MaxLean, FMath::Abs(Bike->GetLeanAngle()));
		}
		return FPlatformTime::Seconds() - Start > 2.5;
	}));
	Do([this, StartYaw, MaxLean](ARidgeBike& Bike)
	{
		const float YawChange = FRotator::NormalizeAxis(Bike.GetActorRotation().Yaw - *StartYaw);
		AddInfo(FString::Printf(TEXT("Turning right: yaw changed %.0f deg, biggest lean %.0f deg, now %.1f km/h"),
			YawChange, *MaxLean, Bike.GetForwardSpeed() * 0.036f));
		TestTrue(TEXT("Steering right turns the bike right"), YawChange > 30.f);
		TestTrue(TEXT("Bike leans into the turn, not over"), *MaxLean > 3.f && *MaxLean < 55.f);
		TestTrue(TEXT("Both wheels still on the ground"), Bike.GetFrontWheel().bGrounded && Bike.GetRearWheel().bGrounded);
	});
	Finish();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikeSmoothTest, "RidgeDrop.Bike.RidesSmoothly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikeSmoothTest::RunTest(const FString& Parameters)
{
	// After a swerve, riding straight on flat ground, the frame should settle: no shaking, no leaning on its own.
	struct FWobble
	{
		double Start = 0.0;
		int32 Samples = 0;
		float RollRateSq = 0.f;
		float PitchRateSq = 0.f;
		float MaxLean = 0.f;
		float LastRollRate = 0.f;
		float LastPitchRate = 0.f;
	};
	TSharedRef<FWobble> Wobble = MakeShared<FWobble>();

	// A laptop GPU may only manage 25 fps in the editor, so test there: physics that is only stable at 60 fps shakes for real players.
	StartOnFlatGround(this);
	Do([](ARidgeBike& Bike) { GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 25")); Bike.SetRideInput(1.f, 0.f, 0.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	// Swerve left, then right, then straighten up; the shaking is measured once riding straight again.
	Do([](ARidgeBike& Bike) { Bike.SetRideInput(1.f, 0.f, -1.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	Do([](ARidgeBike& Bike) { Bike.SetRideInput(1.f, 0.f, 1.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	Do([](ARidgeBike& Bike) { Bike.SetRideInput(1.f, 0.f, 0.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Wobble]()
	{
		if (Wobble->Start == 0.0)
		{
			Wobble->Start = FPlatformTime::Seconds();
		}
		if (ARidgeBike* Bike = FindBike())
		{
			const FVector AngularVelocity = Bike->GetFrame()->GetPhysicsAngularVelocityInDegrees();
			const float RollRate = FVector::DotProduct(AngularVelocity, Bike->GetFrame()->GetForwardVector());
			const float PitchRate = FVector::DotProduct(AngularVelocity, Bike->GetFrame()->GetRightVector());
			// Shaking is the rotation speed jumping around from one frame to the next. A slow nose-up while
			// pedalling hard is real weight transfer and is fine, so only frame-to-frame changes count.
			if (Wobble->Samples > 0)
			{
				Wobble->RollRateSq += FMath::Square(RollRate - Wobble->LastRollRate);
				Wobble->PitchRateSq += FMath::Square(PitchRate - Wobble->LastPitchRate);
			}
			Wobble->LastRollRate = RollRate;
			Wobble->LastPitchRate = PitchRate;
			Wobble->MaxLean = FMath::Max(Wobble->MaxLean, FMath::Abs(Bike->GetLeanAngle()));
			++Wobble->Samples;
		}
		return FPlatformTime::Seconds() - Wobble->Start > 3.0;
	}));
	Do([this, Wobble](ARidgeBike& Bike)
	{
		const float RollRms = FMath::Sqrt(Wobble->RollRateSq / FMath::Max(Wobble->Samples - 1, 1));
		const float PitchRms = FMath::Sqrt(Wobble->PitchRateSq / FMath::Max(Wobble->Samples - 1, 1));
		AddInfo(FString::Printf(TEXT("Straight after a swerve at 25 fps: side shake %.2f deg/s per frame, front-back shake %.2f deg/s per frame, biggest lean %.2f deg (%d samples)"),
			RollRms, PitchRms, Wobble->MaxLean, Wobble->Samples));
		TestTrue(TEXT("No side-to-side shaking"), RollRms < 1.f);
		TestTrue(TEXT("No front-to-back shaking"), PitchRms < 1.f);
		TestTrue(TEXT("Bike doesn't lean by itself"), Wobble->MaxLean < 1.f);
		GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 0"));
	});
	Finish();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikeLandingTest, "RidgeDrop.Bike.LandsWithoutBouncing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikeLandingTest::RunTest(const FString& Parameters)
{
	// Drop the bike 50 cm onto flat ground at 25 fps and watch the frame height. Good suspension squashes,
	// comes back up once and stays there; bad suspension bounces several times.
	struct FDrop
	{
		double Start = 0.0;
		TArray<float> Heights;
		TArray<double> Times;
	};
	TSharedRef<FDrop> Drop = MakeShared<FDrop>();

	StartOnFlatGround(this);
	Do([](ARidgeBike& Bike)
	{
		GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 25"));
		Bike.SetActorLocation(Bike.GetActorLocation() + FVector(0.f, 0.f, 50.f), false, nullptr, ETeleportType::ResetPhysics);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Drop]()
	{
		const double Now = FPlatformTime::Seconds();
		if (Drop->Start == 0.0)
		{
			Drop->Start = Now;
		}
		if (ARidgeBike* Bike = FindBike())
		{
			Drop->Heights.Add(Bike->GetActorLocation().Z);
			Drop->Times.Add(Now - Drop->Start);
		}
		return Now - Drop->Start > 3.0;
	}));
	Do([this, Drop](ARidgeBike& Bike)
	{
		GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 0"));
		const TArray<float>& H = Drop->Heights;
		if (!TestTrue(TEXT("Enough samples"), H.Num() > 30))
		{
			return;
		}

		// Resting height = average over the last half second.
		float Rest = 0.f;
		int32 RestCount = 0;
		for (int32 i = 0; i < H.Num(); ++i)
		{
			if (Drop->Times[i] > 2.5)
			{
				Rest += H[i];
				++RestCount;
			}
		}
		Rest /= FMath::Max(RestCount, 1);

		// Find the deepest squash, then look for bounces after it: each time the frame rises above rest
		// by more than 1 cm and comes back down counts as one rebound.
		int32 Lowest = 0;
		for (int32 i = 1; i < H.Num(); ++i)
		{
			if (H[i] < H[Lowest])
			{
				Lowest = i;
			}
		}
		int32 Rebounds = 0;
		float BiggestRebound = 0.f;
		bool bAbove = false;
		double SettledAt = Drop->Times[Lowest];
		for (int32 i = Lowest; i < H.Num(); ++i)
		{
			const float Offset = H[i] - Rest;
			BiggestRebound = FMath::Max(BiggestRebound, Offset);
			if (!bAbove && Offset > 1.f)
			{
				bAbove = true;
				++Rebounds;
			}
			else if (bAbove && Offset < 0.f)
			{
				bAbove = false;
			}
			if (FMath::Abs(Offset) > 0.5f)
			{
				SettledAt = Drop->Times[i];
			}
		}
		const float SettleTime = SettledAt - Drop->Times[Lowest];
		AddInfo(FString::Printf(TEXT("50 cm drop at 25 fps: squashed %.1f cm below rest, %d rebound(s), biggest %.1f cm, settled %.2f s after the squash"),
			Rest - H[Lowest], Rebounds, BiggestRebound, SettleTime));
		// DH suspension: no rebound above rest bigger than half a centimetre.
		TestTrue(TEXT("Practically no bounce (under 0.5 cm)"), BiggestRebound < 0.5f);
		TestTrue(TEXT("Settles within 0.8 s of the squash"), SettleTime < 0.8f);
	});
	Finish();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikeCarveTest, "RidgeDrop.Bike.CarvesSmoothly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikeCarveTest::RunTest(const FString& Parameters)
{
	// At 25 fps: hold full right steering for 2 s, then let go for 1.5 s. A smooth carve has a steady turn
	// rate, a lean that matches the turn, and straightens up without swinging the other way.
	struct FCarve
	{
		double Start = 0.0;
		TArray<double> Times;
		TArray<float> YawRates;
		TArray<float> Leans;
		TArray<float> ExpectedLeans;
	};
	TSharedRef<FCarve> Carve = MakeShared<FCarve>();

	StartOnFlatGround(this);
	Do([](ARidgeBike& Bike) { GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 25")); Bike.SetRideInput(1.f, 0.f, 0.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	Do([](ARidgeBike& Bike) { Bike.SetRideInput(0.5f, 0.f, 1.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Carve]()
	{
		const double Now = FPlatformTime::Seconds();
		if (Carve->Start == 0.0)
		{
			Carve->Start = Now;
		}
		const double T = Now - Carve->Start;
		if (ARidgeBike* Bike = FindBike())
		{
			if (T > 2.0)
			{
				Bike->SetRideInput(0.5f, 0.f, 0.f);
			}
			const float YawRate = FMath::RadiansToDegrees(Bike->GetFrame()->GetPhysicsAngularVelocityInRadians().Z);
			const float Speed = Bike->GetForwardSpeed();
			Carve->Times.Add(T);
			Carve->YawRates.Add(YawRate);
			Carve->Leans.Add(Bike->GetLeanAngle());
			Carve->ExpectedLeans.Add(FMath::RadiansToDegrees(FMath::Atan(FMath::DegreesToRadians(YawRate) * Speed / 980.f)));
		}
		return T > 3.5;
	}));
	Do([this, Carve](ARidgeBike& Bike)
	{
		GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 0"));
		float PeakYawRate = 0.f;
		float JitterSq = 0.f;
		int32 JitterCount = 0;
		float WorstLeanError = 0.f;
		float WorstReverse = 0.f;
		double StraightAt = 2.0;
		for (int32 i = 0; i < Carve->Times.Num(); ++i)
		{
			const double T = Carve->Times[i];
			if (T > 0.8 && T < 2.0)
			{
				// Holding the turn: steady turn rate, lean matching the turn.
				PeakYawRate = FMath::Max(PeakYawRate, Carve->YawRates[i]);
				if (i > 0)
				{
					JitterSq += FMath::Square(Carve->YawRates[i] - Carve->YawRates[i - 1]);
					++JitterCount;
				}
				WorstLeanError = FMath::Max(WorstLeanError, FMath::Abs(Carve->Leans[i] - Carve->ExpectedLeans[i]));
			}
			if (T > 2.0)
			{
				// Let go: must not swing the other way.
				WorstReverse = FMath::Max(WorstReverse, -Carve->YawRates[i]);
				if (FMath::Abs(Carve->YawRates[i]) > 3.f)
				{
					StraightAt = T;
				}
			}
		}
		const float Jitter = FMath::Sqrt(JitterSq / FMath::Max(JitterCount, 1));
		AddInfo(FString::Printf(TEXT("Carve at 25 fps: turn rate %.0f deg/s (jitter %.2f per frame), worst lean mismatch %.1f deg, swing back %.1f deg/s, straight %.2f s after letting go"),
			PeakYawRate, Jitter, WorstLeanError, WorstReverse, StraightAt - 2.0));
		TestTrue(TEXT("Full steering really turns (over 20 deg/s)"), PeakYawRate > 20.f);
		TestTrue(TEXT("Turn rate is steady while holding the turn"), Jitter < 2.f);
		TestTrue(TEXT("Lean matches the turn (within 6 deg)"), WorstLeanError < 6.f);
		TestTrue(TEXT("Letting go doesn't swing it the other way"), WorstReverse < 0.1f * PeakYawRate);
		TestTrue(TEXT("Straightens up within 1 s of letting go"), StraightAt - 2.0 < 1.0);
	});
	Finish();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikeHopTest, "RidgeDrop.Bike.BunnyHops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikeHopTest::RunTest(const FString& Parameters)
{
	// At 25 fps: roll along, hold Space for a full crouch, let go, and watch the hop and the landing.
	struct FHop
	{
		double Start = 0.0;
		float RideHeight = 0.f;
		float SpeedBefore = 0.f;
		float HighestRise = 0.f;
		bool bBothWheelsLeft = false;
		bool bFrontLeftFirst = false;
		bool bSawFront = false;
		double LandedAt = -1.0;
		float WorstLeanAfter = 0.f;
		float LowestUpZ = 1.f;
	};
	TSharedRef<FHop> Hop = MakeShared<FHop>();

	StartOnFlatGround(this);
	Do([](ARidgeBike& Bike) { GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 25")); Bike.SetRideInput(1.f, 0.f, 0.f); });
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	Do([Hop](ARidgeBike& Bike)
	{
		Bike.SetRideInput(0.f, 0.f, 0.f);
		Hop->RideHeight = Bike.GetActorLocation().Z;
		Hop->SpeedBefore = Bike.GetForwardSpeed();
		Bike.SetHopHeld(true);
	});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	Do([](ARidgeBike& Bike) { Bike.SetHopHeld(false); });
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Hop]()
	{
		const double Now = FPlatformTime::Seconds();
		if (Hop->Start == 0.0)
		{
			Hop->Start = Now;
		}
		const double T = Now - Hop->Start;
		if (ARidgeBike* Bike = FindBike())
		{
			const bool bFront = Bike->GetFrontWheel().bGrounded;
			const bool bRear = Bike->GetRearWheel().bGrounded;
			if (!Hop->bSawFront && !bFront)
			{
				// The first wheel to leave should be the front one.
				Hop->bSawFront = true;
				Hop->bFrontLeftFirst = true;
			}
			if (!Hop->bSawFront && !bRear && bFront)
			{
				Hop->bSawFront = true;
				Hop->bFrontLeftFirst = false;
			}
			if (!bFront && !bRear)
			{
				Hop->bBothWheelsLeft = true;
			}
			Hop->HighestRise = FMath::Max(Hop->HighestRise, static_cast<float>(Bike->GetActorLocation().Z - Hop->RideHeight));
			if (Hop->bBothWheelsLeft && Hop->LandedAt < 0.0 && bFront && bRear)
			{
				Hop->LandedAt = T;
			}
			if (Hop->LandedAt >= 0.0)
			{
				Hop->WorstLeanAfter = FMath::Max(Hop->WorstLeanAfter, FMath::Abs(Bike->GetLeanAngle()));
				Hop->LowestUpZ = FMath::Min(Hop->LowestUpZ, static_cast<float>(Bike->GetFrame()->GetUpVector().Z));
			}
		}
		return T > 2.5;
	}));
	Do([this, Hop](ARidgeBike& Bike)
	{
		GEngine->Exec(Bike.GetWorld(), TEXT("t.MaxFPS 0"));
		const float SpeedKept = Bike.GetForwardSpeed() / FMath::Max(Hop->SpeedBefore, 1.f);
		AddInfo(FString::Printf(TEXT("Bunny hop at %.0f km/h: rose %.0f cm, front left first: %s, landed %.2f s after takeoff, worst lean after landing %.1f deg, kept %.0f%% of speed"),
			Hop->SpeedBefore * 0.036f, Hop->HighestRise, Hop->bFrontLeftFirst ? TEXT("yes") : TEXT("no"),
			Hop->LandedAt, Hop->WorstLeanAfter, SpeedKept * 100.f));
		TestTrue(TEXT("Both wheels leave the ground"), Hop->bBothWheelsLeft);
		TestTrue(TEXT("A full-crouch hop rises a realistic 25-55 cm"), Hop->HighestRise > 25.f && Hop->HighestRise < 55.f);
		TestTrue(TEXT("Front wheel lifts first"), Hop->bFrontLeftFirst);
		TestTrue(TEXT("Lands back on both wheels"), Hop->LandedAt > 0.0);
		TestTrue(TEXT("Lands upright"), Hop->WorstLeanAfter < 10.f && Hop->LowestUpZ > 0.9f);
		TestTrue(TEXT("Keeps most of its speed"), SpeedKept > 0.75f);
	});
	Finish();
	return true;
}

#endif
