#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeBikeLift.generated.h"

class ARidgeBike;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * A bike lift (the park's "Sky Gum Lift"). Ride into the loading bay at the bottom station and the lift picks the
 * bike up, carries it hanging under the cable along Path and sets it down at the top, facing DropYaw.
 *
 * Path is where the bike's centre goes, in world space (cm): the first point is in the loading bay, the last at
 * the top station. The towers, cable and stations are plain meshes that Scripts/Park/make_bike_park.py places;
 * this actor moves the carriers along the cable and carries the bike.
 */
UCLASS()
class RIDGEDROP_API ARidgeBikeLift : public AActor
{
	GENERATED_BODY()

public:
	ARidgeBikeLift();

	virtual void Tick(float DeltaSeconds) override;

	/** Where the bike's centre travels, bottom to top, in world space (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift")
	TArray<FVector> Path;

	/** How fast the lift carries the bike, in cm/s (500 = 5 m/s, like a real chairlift). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift")
	float Speed = 500.f;

	/** Which way the bike faces when the lift sets it down at the top, in degrees (Unreal yaw). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift")
	float DropYaw = 0.f;

	/** How far the cable runs above the carried bike's centre, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift")
	float HangHeight = 280.f;

	/** Empty carriers going round the loop, for looks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lift")
	int32 NumCarriers = 24;

	/** Starts carrying this bike from the bottom. Returns false if the lift is busy or has no path. */
	UFUNCTION(BlueprintCallable, Category = "Lift")
	bool StartCarrying(ARidgeBike* Bike);

	UFUNCTION(BlueprintPure, Category = "Lift")
	bool IsCarrying() const { return Carried.IsValid(); }

	/** Length of the path, in cm. */
	UFUNCTION(BlueprintPure, Category = "Lift")
	float GetPathLength() const;

	/** The point Distance cm along the path, and the way the path heads there. */
	FVector GetPointAt(float Distance, FVector* OutDirection = nullptr) const;

	/** Puts the loading bay box round the first path point (after Path changes in the editor or a script). */
	UFUNCTION(BlueprintCallable, Category = "Lift")
	void PlaceLoadingBay();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	/** Riding into this box at the bottom station gets you on the lift. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift")
	TObjectPtr<UBoxComponent> LoadingBay;

	/** The hook and frame the carried bike hangs from. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift")
	TObjectPtr<UStaticMeshComponent> Carrier;

	/** The empty carriers going up and coming back down. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lift")
	TObjectPtr<UInstancedStaticMeshComponent> EmptyCarriers;

private:
	void UpdateEmptyCarriers();
	void SetDown();

	TWeakObjectPtr<ARidgeBike> Carried;
	float CarriedDistance = 0.f;
	/** Distance the cable loop has turned, cm, for the empty carriers. */
	float LoopDistance = 0.f;
	/** The bike must leave the loading bay before the lift takes it again. */
	bool bWaitForBayToClear = false;
};
