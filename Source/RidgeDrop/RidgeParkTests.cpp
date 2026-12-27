#include "RidgeBike.h"
#include "RidgeScatter.h"
#include "RidgeBikeLift.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "EngineUtils.h"
#include "Editor.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

// Ride tests for the bike park (L_BikePark). For each trail an autopilot rides the C++ bike from the start to the
// end, steering at a point a few metres ahead on the trail's centre line and holding a speed the bike can carry
// round the next turns. A trail passes if the bike gets to the end without leaving the trail, landing upside down
// or getting stuck. The centre lines come from SourceArt/Park/waypoints.csv, which Scripts/Park/park_design.py writes.
// Run: UnrealEditor-Cmd.exe RidgeDrop.uproject -ExecCmds="Automation RunTests RidgeDrop.Park; Quit" -nullrhi -unattended

namespace RidgeParkTest
{
	struct FWaypoint
	{
		FVector Location;
		float Speed; // cm/s the autopilot aims for here
	};

	/** Reads one trail from waypoints.csv: a "#key,name" line, then "x,y,z,speed" lines (cm, cm/s). */
	bool LoadTrail(const FString& Key, TArray<FWaypoint>& Out, FString& OutName)
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectDir() / TEXT("SourceArt/Park/waypoints.csv"))))
		{
			return false;
		}
		bool bIn = false;
		for (const FString& Line : Lines)
		{
			if (Line.StartsWith(TEXT("#")))
			{
				FString K, N;
				Line.Mid(1).Split(TEXT(","), &K, &N);
				bIn = (K == Key);
				if (bIn)
				{
					OutName = N;
				}
				continue;
			}
			if (!bIn)
			{
				continue;
			}
			TArray<FString> F;
			Line.ParseIntoArray(F, TEXT(","));
			if (F.Num() == 4)
			{
				Out.Add({FVector(FCString::Atod(*F[0]), FCString::Atod(*F[1]), FCString::Atod(*F[2])), float(FCString::Atod(*F[3]))});
			}
		}
		return Out.Num() > 4;
	}

	ARidgeBike* FindBike()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		return World ? Cast<ARidgeBike>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	}

	/** Everything the autopilot remembers between frames. */
	struct FRide
	{
		TArray<FWaypoint> Points;
		FString Name;
		int32 Index = 0;
		double StartTime = 0.0;
		double LastProgressTime = 0.0;
		int32 LastProgressIndex = 0;
		double OffTrailSince = -1.0;
		double TimeLimit = 0.0;
		float MaxOffset = 0.f;
		bool bStarted = false;
		/** The last few seconds of the ride, written out when it fails. */
		TArray<FString> Trace;
		double LastTraceTime = -1.0;
	};
}

using namespace RidgeParkTest;

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FRidgeParkRideTest, "RidgeDrop.Park.Ride",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FRidgeParkRideTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	// Stage B trails first; the XC and tech trails join them in stage C.
	for (const TCHAR* Key : {TEXT("jump_green"), TEXT("jump_blue"), TEXT("jump_black"), TEXT("flow"), TEXT("dh"),
			 TEXT("xc"), TEXT("tech"), TEXT("road")})
	{
		OutBeautifiedNames.Add(Key);
		OutTestCommands.Add(Key);
	}
}

bool FRidgeParkRideTest::RunTest(const FString& Key)
{
	TSharedRef<FRide> Ride = MakeShared<FRide>();
	if (!LoadTrail(Key, Ride->Points, Ride->Name))
	{
		AddError(FString::Printf(TEXT("No waypoints for %s in SourceArt/Park/waypoints.csv"), *Key));
		return false;
	}
	float Length = 0.f;
	for (int32 i = 1; i < Ride->Points.Num(); ++i)
	{
		Length += FVector::Dist(Ride->Points[i].Location, Ride->Points[i - 1].Location);
	}
	// Generous: an average of 2 m/s plus a minute.
	Ride->TimeLimit = Length / 200.0 + 60.0;

	AutomationOpenMap(TEXT("/Game/Maps/Park/L_BikePark"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Ride]()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
		if (!PC)
		{
			AddError(TEXT("Play did not start"));
			return true;
		}
		const FVector A = Ride->Points[1].Location;
		const FVector B = Ride->Points[3].Location;
		const FRotator Facing(0.f, (B - A).Rotation().Yaw, 0.f);
		ARidgeBike* Bike = Cast<ARidgeBike>(PC->GetPawn());
		if (!Bike)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Bike = World->SpawnActor<ARidgeBike>(A + FVector(0, 0, 80), Facing, Params);
			PC->Possess(Bike);
		}
		Bike->SetActorLocationAndRotation(A + FVector(0, 0, 80), Facing, false, nullptr, ETeleportType::ResetPhysics);
		Ride->Index = 1;
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Ride, Key]()
	{
		ARidgeBike* Bike = FindBike();
		if (!Bike)
		{
			AddError(TEXT("Lost the bike"));
			return true;
		}
		const double Now = Bike->GetWorld()->GetTimeSeconds();
		if (!Ride->bStarted)
		{
			Ride->bStarted = true;
			Ride->StartTime = Ride->LastProgressTime = Now;
		}
		const TArray<FWaypoint>& Pts = Ride->Points;
		const FVector Loc = Bike->GetActorLocation();

		// Where on the trail are we: the nearest point a little ahead of the last one.
		int32 Best = Ride->Index;
		float BestD = TNumericLimits<float>::Max();
		for (int32 i = Ride->Index; i < FMath::Min(Ride->Index + 15, Pts.Num()); ++i)
		{
			const float D = FVector::Dist2D(Loc, Pts[i].Location);
			if (D < BestD)
			{
				BestD = D;
				Best = i;
			}
		}
		Ride->Index = Best;
		Ride->MaxOffset = FMath::Max(Ride->MaxOffset, BestD);
		const float Speed = Bike->GetForwardSpeed();
		// Every 0.25 s while moving (a stopped bike would fill the trace with the same line).
		if (Now - Ride->LastTraceTime >= 0.25 && (Speed > 20.f || Ride->Trace.Num() == 0))
		{
			Ride->LastTraceTime = Now;
			Ride->Trace.Add(FString::Printf(TEXT("t=%.2f at %d m, %.1f m off, %.1f m/s, up %.2f, (%.1f, %.1f), %.2f m above the line"),
				Now - Ride->StartTime, Best * 2, BestD / 100.f, Speed / 100.f, Bike->GetFrame()->GetUpVector().Z, Loc.X / 100.f,
				-Loc.Y / 100.f, (Loc.Z - Pts[Best].Location.Z) / 100.f));
			if (Ride->Trace.Num() > 30)
			{
				Ride->Trace.RemoveAt(0);
			}
		}
		auto Fail = [this, Ride, Bike](const FString& Why)
		{
			AddError(Why);
			for (const FString& Line : Ride->Trace)
			{
				AddInfo(TEXT("  ") + Line);
			}
			// What the bike is touching: every solid thing within 1.2 m of it (not the ground and trail pieces).
			TArray<FOverlapResult> Hits;
			FCollisionQueryParams Query;
			Query.AddIgnoredActor(Bike);
			Bike->GetWorld()->OverlapMultiByChannel(Hits, Bike->GetActorLocation(), FQuat::Identity, ECC_WorldStatic,
				FCollisionShape::MakeSphere(120.f), Query);
			// And what is under and in front of each wheel.
			for (const float Ahead : {-60.f, 0.f, 60.f, 100.f})
			{
				const FVector P = Bike->GetActorLocation() + Bike->GetActorForwardVector() * Ahead;
				FHitResult Down;
				if (Bike->GetWorld()->LineTraceSingleByChannel(Down, P + FVector(0, 0, 150), P - FVector(0, 0, 300),
						ECC_Visibility, Query))
				{
					AddInfo(FString::Printf(TEXT("  %+.0f cm ahead: ground %s at z %.2f m (bike %.2f m)"), Ahead,
						Down.GetActor() ? *Down.GetActor()->GetActorNameOrLabel() : TEXT("?"), Down.ImpactPoint.Z / 100.f,
						Bike->GetActorLocation().Z / 100.f));
				}
				FHitResult Fwd;
				if (Bike->GetWorld()->LineTraceSingleByChannel(Fwd, P + FVector(0, 0, 20), P + FVector(0, 0, 20)
						+ Bike->GetActorForwardVector() * 80.f, ECC_Visibility, Query))
				{
					AddInfo(FString::Printf(TEXT("  %+.0f cm ahead, 20 cm up: blocked by %s %.0f cm on"), Ahead,
						Fwd.GetActor() ? *Fwd.GetActor()->GetActorNameOrLabel() : TEXT("?"), Fwd.Distance));
				}
			}
			for (const FOverlapResult& Hit : Hits)
			{
				const AActor* Owner = Hit.GetActor();
				const FString Label = Owner ? Owner->GetActorNameOrLabel() : TEXT("?");
				if (!Label.Contains(TEXT("Ground")) && !Label.Contains(TEXT("Trail")))
				{
					AddInfo(FString::Printf(TEXT("  touching %s (%s) at %s"), *Label,
						Owner ? *Owner->GetFolderPath().ToString() : TEXT(""),
						Owner ? *(Owner->GetActorLocation() / 100.f).ToString() : TEXT("")));
				}
			}
		};

		if (Best >= Pts.Num() - 3)
		{
			Bike->SetRideInput(0.f, 1.f, 0.f);
			AddInfo(FString::Printf(TEXT("%s: reached the end in %.0f s, furthest %.1f m off the centre line"),
				*Ride->Name, Now - Ride->StartTime, Ride->MaxOffset / 100.f));
			return true;
		}
		const float Up = Bike->GetFrame()->GetUpVector().Z;
		if (Up < 0.2f)
		{
			Fail(FString::Printf(TEXT("%s: the bike went over at about %d m"), *Ride->Name, Best * 2));
			return true;
		}
		if (BestD > 600.f)
		{
			if (Ride->OffTrailSince < 0)
			{
				Ride->OffTrailSince = Now;
			}
			else if (Now - Ride->OffTrailSince > 2.0)
			{
				Fail(FString::Printf(TEXT("%s: left the trail at about %d m (%.1f m off)"), *Ride->Name, Best * 2, BestD / 100.f));
				return true;
			}
		}
		else
		{
			Ride->OffTrailSince = -1.0;
		}
		if (Best > Ride->LastProgressIndex)
		{
			Ride->LastProgressIndex = Best;
			Ride->LastProgressTime = Now;
		}
		else if (Now - Ride->LastProgressTime > 15.0)
		{
			Fail(FString::Printf(TEXT("%s: got stuck at about %d m"), *Ride->Name, Best * 2));
			return true;
		}
		if (Now - Ride->StartTime > Ride->TimeLimit)
		{
			Fail(FString::Printf(TEXT("%s: ran out of time at about %d m"), *Ride->Name, Best * 2));
			return true;
		}

		// Steer at a point 2 to 5 waypoints (4-10 m) ahead, further when faster.
		const int32 Look = FMath::Clamp(int32(Speed / 250.f) + 2, 2, 5);
		const FVector Target = Pts[FMath::Min(Best + Look, Pts.Num() - 1)].Location;
		const float WantYaw = (Target - Loc).Rotation().Yaw;
		const float Err = FRotator::NormalizeAxis(WantYaw - Bike->GetActorRotation().Yaw);
		// Steer on where the bike will point in 0.15 s (heading plus turn rate), so it doesn't weave at speed.
		const float YawRate = Bike->GetFrame()->GetPhysicsAngularVelocityInDegrees().Z;
		const float Steer = FMath::Clamp((Err - 0.15f * YawRate) / 20.f, -1.f, 1.f);
		// Ride no faster than lets us brake down to the speed of every corner in the next 60 m, like a rider
		// looking down the trail: braking at 3 m/s², minus what gravity adds on the way down (energy: the
		// height dropped before the corner turns into speed). Corners are taken at 90% of their limit.
		float WantSpeed = Pts[Best].Speed * 0.9f;
		float Ahead = 0.f;
		for (int32 i = Best + 1; i < FMath::Min(Best + 30, Pts.Num()); ++i)
		{
			Ahead += FVector::Dist(Pts[i - 1].Location, Pts[i].Location);
			const float Drop = Pts[Best].Location.Z - Pts[i].Location.Z;
			const float V2 = FMath::Square(Pts[i].Speed * 0.9f) + 2.f * 300.f * Ahead - 2.f * 980.f * Drop;
			WantSpeed = FMath::Min(WantSpeed, FMath::Sqrt(FMath::Max(V2, 0.f)));
		}
		WantSpeed = FMath::Max(WantSpeed, 250.f);
		// Knocked off the line: slow down to get back on, as a rider would.
		if (BestD > 200.f)
		{
			WantSpeed = FMath::Min(WantSpeed, 450.f);
		}
		const float Throttle = Speed < WantSpeed - 50.f ? 1.f : 0.f;
		const float Brake = Speed > WantSpeed + 30.f ? FMath::Clamp((Speed - WantSpeed) / 150.f, 0.3f, 1.f) : 0.f;
		Bike->SetRideInput(Throttle, Brake, Steer);
		return false;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// Every point on every trail has something solid to ride on within 30 cm of the trail surface: the trail itself,
// the ground or a bridge deck. Catches holes, such as a deck you can see but would fall through.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeParkSolidTest, "RidgeDrop.Park.TrailsAreSolid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRidgeParkSolidTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Maps/Park/L_BikePark"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		if (!World)
		{
			AddError(TEXT("Play did not start"));
			return true;
		}
		int32 Checked = 0;
		for (const TCHAR* Key : {TEXT("jump_green"), TEXT("jump_blue"), TEXT("jump_black"), TEXT("flow"), TEXT("dh"),
				 TEXT("xc"), TEXT("tech"), TEXT("road")})
		{
			TArray<FWaypoint> Points;
			FString Name;
			LoadTrail(Key, Points, Name);
			int32 Holes = 0;
			for (int32 i = 0; i < Points.Num(); ++i)
			{
				const FVector P = Points[i].Location;
				FCollisionQueryParams Query;
				if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0))
				{
					Query.AddIgnoredActor(Pawn);
				}
				FHitResult Hit;
				const bool bHit = World->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 100), P - FVector(0, 0, 500),
					ECC_WorldStatic, Query);
				++Checked;
				if (!bHit || Hit.ImpactPoint.Z < P.Z - 30.f)
				{
					if (Holes++ < 5)
					{
						AddError(FString::Printf(TEXT("%s: nothing solid at %d m (first hit %s, %.2f m below the trail)"), *Name,
							i * 2, bHit && Hit.GetActor() ? *Hit.GetActor()->GetActorNameOrLabel() : TEXT("none"),
							bHit ? (P.Z - Hit.ImpactPoint.Z) / 100.f : 5.f));
					}
				}
			}
		}
		TestTrue(TEXT("Checked the trail points"), Checked > 1000);
		if (HasAnyErrors())
		{
			// Say how the trail pieces are set up for collision, to tell a hole in the mesh from a missing collision.
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				const FString Label = It->GetActorNameOrLabel();
				if (!Label.Contains(TEXT("Trail_xc_06")) && !Label.Contains(TEXT("Ground_04_06")))
				{
					continue;
				}
				for (UActorComponent* C : It->GetComponents())
				{
					if (UStaticMeshComponent* M = Cast<UStaticMeshComponent>(C))
					{
						UBodySetup* BS = M->GetBodySetup();
						AddInfo(FString::Printf(TEXT("%s: enabled %d, profile %s, body setup %s, flag %d, trimeshes %d, mesh %s"),
							*Label, int32(M->GetCollisionEnabled()), *M->GetCollisionProfileName().ToString(),
							BS ? TEXT("yes") : TEXT("no"), BS ? int32(BS->CollisionTraceFlag) : -1,
							BS ? BS->TriMeshGeometries.Num() : -1, M->GetStaticMesh() ? *M->GetStaticMesh()->GetName() : TEXT("none")));
					}
				}
			}
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// The Sky Gum Lift: the player starts at the top of Red Gum Drop; riding into the bottom station's loading bay gets
// the bike carried up the cable, and it is set down at the top station upright, on the ground, with physics back on.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeParkLiftTest, "RidgeDrop.Park.LiftCarriesTheBike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRidgeParkLiftTest::RunTest(const FString& Parameters)
{
	struct FLiftRun
	{
		TWeakObjectPtr<ARidgeBikeLift> Lift;
		double StartTime = 0.0;
		bool bSawCarrying = false;
		float MaxHeightOverStart = 0.f;
		double DownTime = -1.0;
	};
	TSharedRef<FLiftRun> Run = MakeShared<FLiftRun>();

	AutomationOpenMap(TEXT("/Game/Maps/Park/L_BikePark"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run]()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		ARidgeBike* Bike = FindBike();
		if (!World || !Bike)
		{
			AddError(TEXT("Play did not start with the bike"));
			return true;
		}
		// The player starts at the summit, by the top of Red Gum Drop.
		TArray<FWaypoint> Dh;
		FString Name;
		LoadTrail(TEXT("dh"), Dh, Name);
		if (Dh.Num() > 0)
		{
			const float FromTop = FVector::Dist2D(Bike->GetActorLocation(), Dh[0].Location);
			TestTrue(FString::Printf(TEXT("Starts at the top of Red Gum Drop (%.1f m from it)"), FromTop / 100.f), FromTop < 1000.f);
		}
		for (TActorIterator<ARidgeBikeLift> It(World); It; ++It)
		{
			Run->Lift = *It;
		}
		ARidgeBikeLift* Lift = Run->Lift.Get();
		if (!Lift || Lift->Path.Num() < 2)
		{
			AddError(TEXT("No bike lift with a path in the park"));
			return true;
		}
		// Ride it fast so the test is quick: 30 m/s instead of 5.
		Lift->Speed = 3000.f;
		Bike->SetActorLocationAndRotation(Lift->Path[0] + FVector(-150.f, 0.f, 30.f), FRotator::ZeroRotator, false, nullptr,
			ETeleportType::ResetPhysics);
		Bike->SetActorLocation(Lift->Path[0] + FVector(0.f, 0.f, 30.f), false, nullptr, ETeleportType::ResetPhysics);
		Run->StartTime = World->GetTimeSeconds();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run]()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		ARidgeBike* Bike = FindBike();
		ARidgeBikeLift* Lift = Run->Lift.Get();
		if (!World || !Bike || !Lift)
		{
			return true;
		}
		if (Lift->IsCarrying())
		{
			Run->bSawCarrying = true;
			TestTrue(TEXT("The carried bike has physics off"), Bike->IsCarried() && !Bike->GetFrame()->IsSimulatingPhysics());
			Run->MaxHeightOverStart = FMath::Max(Run->MaxHeightOverStart, float(Bike->GetActorLocation().Z - Lift->Path[0].Z));
			return false;
		}
		const double T = World->GetTimeSeconds() - Run->StartTime;
		if (!Run->bSawCarrying && T < 3.0)
		{
			return false; // waiting for the lift to pick the bike up
		}
		if (Run->bSawCarrying)
		{
			if (Run->DownTime < 0.0)
			{
				Run->DownTime = T;
			}
			return T - Run->DownTime >= 2.0; // let the bike settle at the top
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run]()
	{
		ARidgeBike* Bike = FindBike();
		ARidgeBikeLift* Lift = Run->Lift.Get();
		if (!Bike || !Lift)
		{
			AddError(TEXT("Lost the bike or the lift"));
			return true;
		}
		TestTrue(TEXT("Riding into the loading bay put the bike on the lift"), Run->bSawCarrying);
		TestTrue(FString::Printf(TEXT("Carried up the mountain (%.0f m up)"), Run->MaxHeightOverStart / 100.f),
			Run->MaxHeightOverStart > 8000.f);
		const float FromTop = FVector::Dist(Bike->GetActorLocation(), Lift->Path.Last());
		TestTrue(FString::Printf(TEXT("Set down at the top station (%.1f m from it)"), FromTop / 100.f), FromTop < 300.f);
		TestTrue(TEXT("Physics is back on"), !Bike->IsCarried() && Bike->GetFrame()->IsSimulatingPhysics());
		TestTrue(FString::Printf(TEXT("Upright (up %.2f)"), Bike->GetFrame()->GetUpVector().Z), Bike->GetFrame()->GetUpVector().Z > 0.9f);
		TestTrue(FString::Printf(TEXT("Standing on its wheels (%.1f m/s)"), Bike->GetFrame()->GetPhysicsLinearVelocity().Size() / 100.f),
			Bike->GetFrontWheel().bGrounded || Bike->GetRearWheel().bGrounded);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// Every plant keeps off the riding lines: trees, mallee and stumps stay at least 2.5 m from every trail's
// centre line, shrubs and branches 1.5 m, and grass, ferns and flowers 0.6 m (trail edges are 0.55 m or more out).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeParkPlantsTest, "RidgeDrop.Park.NothingGrowsOnTheTrails",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRidgeParkPlantsTest::RunTest(const FString& Parameters)
{
	TArray<FVector> Line;
	for (const TCHAR* Key : {TEXT("jump_green"), TEXT("jump_blue"), TEXT("jump_black"), TEXT("flow"), TEXT("dh"),
			 TEXT("xc"), TEXT("tech"), TEXT("road")})
	{
		TArray<FWaypoint> Points;
		FString Name;
		LoadTrail(Key, Points, Name);
		for (const FWaypoint& P : Points)
		{
			Line.Add(P.Location);
		}
	}
	TestTrue(TEXT("Read the trail centre lines"), Line.Num() > 1000);

	AutomationOpenMap(TEXT("/Game/Maps/Park/L_BikePark"));
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		AddError(TEXT("No editor world"));
		return false;
	}
	// Spatial hash of the centre lines in 5 m cells, so each plant only checks nearby points.
	TMultiMap<FIntPoint, FVector> Cells;
	for (const FVector& P : Line)
	{
		Cells.Add(FIntPoint(FMath::FloorToInt(P.X / 500.f), FMath::FloorToInt(P.Y / 500.f)), P);
	}
	int32 Scatters = 0, Plants = 0;
	for (TActorIterator<ARidgeScatter> It(World); It; ++It)
	{
		ARidgeScatter* Scatter = *It;
		const UStaticMesh* Mesh = Scatter->GetInstances()->GetStaticMesh();
		const FString MeshName = Mesh ? Mesh->GetName() : FString();
		float Clear = 60.f;
		if (MeshName.Contains(TEXT("Gum")) || MeshName.Contains(TEXT("Mallee")) || MeshName.Contains(TEXT("Stump")))
		{
			Clear = 250.f;
		}
		else if (MeshName.Contains(TEXT("Wattle")) || MeshName.Contains(TEXT("Branch")))
		{
			Clear = 150.f;
		}
		else if (MeshName.Contains(TEXT("Litter")))
		{
			continue; // flat leaves and bark strips are fine underfoot
		}
		++Scatters;
		float Closest = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Scatter->GetPlantCount(); ++i)
		{
			const FVector Pl = Scatter->GetPlantLocation(i);
			const FIntPoint C(FMath::FloorToInt(Pl.X / 500.f), FMath::FloorToInt(Pl.Y / 500.f));
			for (int32 dx = -1; dx <= 1; ++dx)
			{
				for (int32 dy = -1; dy <= 1; ++dy)
				{
					TArray<FVector> Near;
					Cells.MultiFind(C + FIntPoint(dx, dy), Near);
					for (const FVector& P : Near)
					{
						Closest = FMath::Min(Closest, float(FVector::Dist2D(P, Pl)));
					}
				}
			}
			++Plants;
		}
		AddInfo(FString::Printf(TEXT("%s: %d plants, closest %.1f m from a trail centre line"), *MeshName, Scatter->GetPlantCount(),
			Closest > 1e6f ? 999.f : Closest / 100.f));
		TestTrue(FString::Printf(TEXT("%s keeps %.1f m off the riding lines"), *MeshName, Clear / 100.f), Closest >= Clear);
	}
	TestTrue(TEXT("The park has its plants"), Scatters >= 8 && Plants > 10000);
	return true;
}

#endif
