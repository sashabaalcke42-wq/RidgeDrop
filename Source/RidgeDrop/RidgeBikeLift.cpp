#include "RidgeBikeLift.h"

#include "RidgeBike.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ARidgeBikeLift::ARidgeBikeLift()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	LoadingBay = CreateDefaultSubobject<UBoxComponent>(TEXT("LoadingBay"));
	LoadingBay->SetupAttachment(RootComponent);
	LoadingBay->SetBoxExtent(FVector(200.f, 200.f, 150.f));
	LoadingBay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LoadingBay->SetHiddenInGame(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// The carrier: a hanger bar from the cable down to a cradle the bike sits in. Built as one thin box scaled long;
	// placed every frame in world space.
	Carrier = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Carrier"));
	Carrier->SetupAttachment(RootComponent);
	Carrier->SetUsingAbsoluteLocation(true);
	Carrier->SetUsingAbsoluteRotation(true);
	Carrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Carrier->SetVisibility(false);

	EmptyCarriers = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("EmptyCarriers"));
	EmptyCarriers->SetupAttachment(RootComponent);
	EmptyCarriers->SetUsingAbsoluteLocation(true);
	EmptyCarriers->SetUsingAbsoluteRotation(true);
	EmptyCarriers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Cube.Succeeded())
	{
		Carrier->SetStaticMesh(Cube.Object);
		EmptyCarriers->SetStaticMesh(Cube.Object);
	}
}

void ARidgeBikeLift::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	PlaceLoadingBay();
	UpdateEmptyCarriers();
}

void ARidgeBikeLift::BeginPlay()
{
	Super::BeginPlay();
	PlaceLoadingBay();
	UpdateEmptyCarriers();
}

void ARidgeBikeLift::PlaceLoadingBay()
{
	if (Path.Num() >= 2)
	{
		FVector Dir;
		GetPointAt(0.f, &Dir);
		LoadingBay->SetWorldLocationAndRotation(Path[0], FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	}
}

float ARidgeBikeLift::GetPathLength() const
{
	float Length = 0.f;
	for (int32 i = 1; i < Path.Num(); ++i)
	{
		Length += FVector::Dist(Path[i - 1], Path[i]);
	}
	return Length;
}

FVector ARidgeBikeLift::GetPointAt(float Distance, FVector* OutDirection) const
{
	if (Path.Num() == 0)
	{
		return GetActorLocation();
	}
	if (Path.Num() == 1)
	{
		return Path[0];
	}
	float Left = FMath::Max(Distance, 0.f);
	for (int32 i = 1; i < Path.Num(); ++i)
	{
		const float Seg = FVector::Dist(Path[i - 1], Path[i]);
		if (Left <= Seg || i == Path.Num() - 1)
		{
			if (OutDirection)
			{
				*OutDirection = (Path[i] - Path[i - 1]).GetSafeNormal();
			}
			return FMath::Lerp(Path[i - 1], Path[i], Seg > 0.f ? FMath::Min(Left / Seg, 1.f) : 1.f);
		}
		Left -= Seg;
	}
	return Path.Last();
}

bool ARidgeBikeLift::StartCarrying(ARidgeBike* Bike)
{
	if (!Bike || IsCarrying() || Path.Num() < 2)
	{
		return false;
	}
	Carried = Bike;
	CarriedDistance = 0.f;
	Bike->SetCarried(true);
	Carrier->SetVisibility(true);
	return true;
}

void ARidgeBikeLift::SetDown()
{
	ARidgeBike* Bike = Carried.Get();
	Carried.Reset();
	Carrier->SetVisibility(false);
	if (!Bike)
	{
		return;
	}
	// Set the bike down just above the top station's ground, upright and still, facing the trail.
	Bike->SetActorLocationAndRotation(Path.Last() + FVector(0.f, 0.f, 30.f), FRotator(0.f, DropYaw, 0.f), false,
		nullptr, ETeleportType::ResetPhysics);
	Bike->SetCarried(false);
}

void ARidgeBikeLift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Path.Num() < 2)
	{
		return;
	}
	LoopDistance += Speed * DeltaSeconds;
	UpdateEmptyCarriers();

	if (ARidgeBike* Bike = Carried.Get())
	{
		CarriedDistance += Speed * DeltaSeconds;
		if (CarriedDistance >= GetPathLength())
		{
			SetDown();
			bWaitForBayToClear = false;
			return;
		}
		FVector Dir;
		const FVector P = GetPointAt(CarriedDistance, &Dir);
		const float Yaw = Dir.Rotation().Yaw;
		Bike->SetActorLocationAndRotation(P, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		// Hanger from the cable down to the bike's top tube.
		Carrier->SetWorldLocationAndRotation(P + FVector(0.f, 0.f, HangHeight * 0.5f + 30.f), FRotator(0.f, Yaw, 0.f));
		Carrier->SetWorldScale3D(FVector(0.08f, 0.08f, (HangHeight - 30.f) / 100.f));
		return;
	}
	if (Carried.IsStale())
	{
		Carried.Reset();
		Carrier->SetVisibility(false);
	}

	// Rolling into the loading bay gets the player on.
	ARidgeBike* Player = Cast<ARidgeBike>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player)
	{
		return;
	}
	const FVector Local = LoadingBay->GetComponentTransform().InverseTransformPosition(Player->GetActorLocation());
	const FVector Extent = LoadingBay->GetUnscaledBoxExtent();
	const bool bInBay = FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
	if (!bInBay)
	{
		bWaitForBayToClear = false;
	}
	else if (!bWaitForBayToClear)
	{
		bWaitForBayToClear = true;
		StartCarrying(Player);
	}
}

void ARidgeBikeLift::UpdateEmptyCarriers()
{
	if (!EmptyCarriers || Path.Num() < 2 || NumCarriers <= 0)
	{
		return;
	}
	// The cable is a loop: up along the path, then back down 3 m to the side. Each carrier is a hanger and a cradle
	// drawn as one long thin box, hanging under the cable.
	const float Length = GetPathLength();
	if (Length <= 0.f)
	{
		return;
	}
	const float Loop = 2.f * Length;
	TArray<FTransform> Transforms;
	Transforms.Reserve(NumCarriers);
	for (int32 i = 0; i < NumCarriers; ++i)
	{
		const float D = FMath::Fmod(LoopDistance + Loop * i / NumCarriers, Loop);
		const bool bUp = D < Length;
		FVector Dir;
		FVector P = GetPointAt(bUp ? D : Loop - D, &Dir);
		if (!bUp)
		{
			Dir = -Dir;
			P += FVector::CrossProduct(FVector::UpVector, -Dir).GetSafeNormal() * 300.f;
		}
		Transforms.Add(FTransform(FRotator(0.f, Dir.Rotation().Yaw, 0.f), P + FVector(0.f, 0.f, HangHeight * 0.5f + 30.f),
			FVector(0.08f, 0.08f, (HangHeight - 30.f) / 100.f)));
	}
	if (EmptyCarriers->GetInstanceCount() != Transforms.Num())
	{
		EmptyCarriers->ClearInstances();
		EmptyCarriers->AddInstances(Transforms, false, true);
	}
	else
	{
		EmptyCarriers->BatchUpdateInstancesTransforms(0, Transforms, true, true);
	}
}
