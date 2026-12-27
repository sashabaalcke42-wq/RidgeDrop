#include "RidgeScatter.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"

ARidgeScatter::ARidgeScatter()
{
	PrimaryActorTick.bCanEverTick = false;
	Instances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Instances"));
	RootComponent = Instances;
	Instances->SetMobility(EComponentMobility::Static);
	Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Instances->SetCanEverAffectNavigation(false);
}

void ARidgeScatter::SetupScatter(UStaticMesh* Mesh, float CullDistance, bool bCollide, bool bCastShadow)
{
	Instances->SetStaticMesh(Mesh);
	Instances->SetCullDistances(CullDistance > 0.f ? FMath::RoundToInt(CullDistance * 0.8f) : 0, FMath::RoundToInt(CullDistance));
	Instances->SetCastShadow(bCastShadow);
	if (bCollide)
	{
		Instances->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Instances->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else
	{
		Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

int32 ARidgeScatter::AddPlants(const TArray<FTransform>& Transforms)
{
	Instances->AddInstances(Transforms, false, true);
	return Instances->GetInstanceCount();
}

int32 ARidgeScatter::GetPlantCount() const
{
	return Instances->GetInstanceCount();
}

FVector ARidgeScatter::GetPlantLocation(int32 Index) const
{
	FTransform T;
	Instances->GetInstanceTransform(Index, T, true);
	return T.GetLocation();
}
