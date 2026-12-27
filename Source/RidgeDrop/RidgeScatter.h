#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeScatter.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

/**
 * Many copies of one plant or prop (gum trees, grass tussocks, ferns...) drawn as instances of one mesh, so
 * tens of thousands cost about as much as a few hundred separate actors. The bike park's build script
 * (Scripts/Park/make_bike_park.py) fills one of these per kind of plant from vegetation.json.
 */
UCLASS()
class RIDGEDROP_API ARidgeScatter : public AActor
{
	GENERATED_BODY()

public:
	ARidgeScatter();

	/**
	 * Picks the mesh and how it is drawn. CullDistance in cm: past it the plants fade out (0 = always drawn).
	 * bCollide: riders hit it (trees and stumps use the mesh's own simple collision, usually just the trunk).
	 */
	UFUNCTION(BlueprintCallable, Category = "Scatter")
	void SetupScatter(UStaticMesh* Mesh, float CullDistance, bool bCollide, bool bCastShadow);

	/** Adds plants at these world transforms. Returns how many the scatter holds now. */
	UFUNCTION(BlueprintCallable, Category = "Scatter")
	int32 AddPlants(const TArray<FTransform>& Transforms);

	UFUNCTION(BlueprintCallable, Category = "Scatter")
	int32 GetPlantCount() const;

	/** World location of plant Index. */
	UFUNCTION(BlueprintCallable, Category = "Scatter")
	FVector GetPlantLocation(int32 Index) const;

	UHierarchicalInstancedStaticMeshComponent* GetInstances() const { return Instances; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Scatter")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Instances;
};
