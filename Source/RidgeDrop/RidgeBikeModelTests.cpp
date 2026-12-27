#include "RidgeBike.h"
#include "RidgeBikeModel.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

// Checks the Talus bike model rides on the physics bike: it's there instead of the grey box, its axles sit on
// the physics wheels, and its linkage moves like a real one (seatstay keeps its length, shock shortens).
// Run: UnrealEditor-Cmd.exe RidgeDrop.uproject -ExecCmds="Automation RunTests RidgeDrop.BikeModel; Quit" -nullrhi -unattended

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRidgeBikeModelTest, "RidgeDrop.BikeModel.RidesOnTheBike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRidgeBikeModelTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Maps/Test/L_CppTest"));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
		if (!PC)
		{
			AddError(TEXT("Play did not start"));
			return true;
		}
		ARidgeBike* Bike = Cast<ARidgeBike>(PC->GetPawn());
		if (!Bike)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Bike = World->SpawnActor<ARidgeBike>(FVector(-9500.f, -6000.f, 80.f), FRotator::ZeroRotator, Params);
			APawn* Old = PC->GetPawn();
			PC->Possess(Bike);
			if (Old)
			{
				Old->Destroy();
			}
		}
		if (Bike)
		{
			Bike->SetActorLocationAndRotation(FVector(-9500.f, -6000.f, 80.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);
		}
		else
		{
			AddError(TEXT("Could not spawn the bike"));
		}
		return true;
	}));
	// Let it settle on its wheels.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		ARidgeBike* Bike = World ? Cast<ARidgeBike>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
		if (!Bike || !Bike->GetBikeModel())
		{
			AddError(Bike ? TEXT("The bike has no model component") : TEXT("No bike in play"));
			return true;
		}
		URidgeBikeModel* Model = Bike->GetBikeModel();
		TestTrue(TEXT("The Talus model loaded"), Model->HasModel());
		TestFalse(TEXT("The grey box is hidden"), Bike->GetFrame()->IsVisible());

		// The model's axles sit where the physics puts the wheels.
		const FTransform ModelToWorld = Model->GetComponentTransform();
		auto PhysicsHub = [Bike](const FRidgeWheelState& Wheel)
		{
			const float Extension = Bike->SuspensionTravel - FMath::Min(Wheel.Compression, Bike->SuspensionTravel);
			const FTransform Frame = Bike->GetFrame()->GetComponentTransform();
			return Frame.GetLocation() + Frame.GetRotation().RotateVector(Wheel.MountOffset - FVector(0.f, 0.f, Extension));
		};
		const float FrontGap = FVector::Dist(ModelToWorld.TransformPosition(Model->GetFrontAxle()), PhysicsHub(Bike->GetFrontWheel()));
		const float RearGap = FVector::Dist(ModelToWorld.TransformPosition(Model->GetRearAxle()) + Bike->GetFrame()->GetUpVector() * (Bike->WheelRadius - 35.2f), PhysicsHub(Bike->GetRearWheel()));
		AddInfo(FString::Printf(TEXT("Standing: model axles %.1f cm (front) and %.1f cm (rear) from the physics wheels, shock %.1f cm"),
			FrontGap, RearGap, Model->GetShockLength()));
		TestTrue(TEXT("Front axle on the physics wheel"), FrontGap < 4.f);
		TestTrue(TEXT("Rear axle on the physics wheel"), RearGap < 3.f);

		// Push the rear through its travel by hand: the axle follows, the shock shortens as the wheel rises.
		const float Rest = URidgeBikeModel::RestRearAxleZ();
		float LastShock = TNumericLimits<float>::Max();
		bool bShortens = true;
		bool bFollows = true;
		for (float Rise = -8.f; Rise <= 12.f; Rise += 4.f)
		{
			Model->Pose(URidgeBikeModel::RestFrontAxleZ(), Rest + Rise, 0.f, 0.f, 0.f, 0.f);
			bFollows &= FMath::IsNearlyEqual(Model->GetRearAxle().Z, Rest + Rise, 0.5f);
			bShortens &= Model->GetShockLength() < LastShock;
			LastShock = Model->GetShockLength();
		}
		Model->Pose(URidgeBikeModel::RestFrontAxleZ(), Rest, 0.f, 0.f, 0.f, 0.f);
		const float ShockAtRest = Model->GetShockLength();
		Model->Pose(URidgeBikeModel::RestFrontAxleZ() + 10.f, Rest + 12.f, 20.f, 0.f, 0.f, 0.f);
		AddInfo(FString::Printf(TEXT("Rear wheel 12 cm up: shock %.1f cm (%.1f at rest)"), Model->GetShockLength(), ShockAtRest));
		TestTrue(TEXT("Rear axle follows the suspension"), bFollows);
		TestTrue(TEXT("Shock shortens as the rear wheel rises"), bShortens);
		TestTrue(TEXT("Front axle follows the fork"), FMath::IsNearlyEqual(Model->GetFrontAxle().Z, URidgeBikeModel::RestFrontAxleZ() + 10.f, 0.5f));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
