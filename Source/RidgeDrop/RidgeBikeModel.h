#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "RidgeBikeModel.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * The Talus enduro bike model (made in Blender, our own fictional bike) hung on the riding bike.
 *
 * Every moving group is its own mesh with its origin on its pivot (see the Blender export's talus_pivots.json),
 * and this component moves them like the real bike:
 * - the bars, fork and front wheel turn about the steering axis; the fork lowers slide up the 64 degree axis;
 * - the rear wheel swings on the chainstay about the main pivot, and the seatstay, rocker and shock follow the
 *   four-bar linkage (the rocker is solved so the seatstay keeps its length);
 * - the wheels spin, and the cranks turn while pedalling with the pedals kept level.
 *
 * Units: centimetres, with the bottom bracket (BB) at this component's origin, +X forward, +Z up.
 */
UCLASS(ClassGroup = (Ridge), meta = (BlueprintSpawnableComponent))
class RIDGEDROP_API URidgeBikeModel : public USceneComponent
{
	GENERATED_BODY()

public:
	URidgeBikeModel();

	/** True when every mesh of the model was found, so the greybox can hide. */
	bool HasModel() const { return bHasModel; }

	/**
	 * Moves the parts. Hub heights are in this component's space (cm above the BB, at the model's axle x).
	 * Spin angles are in radians, steer in degrees (positive = right), crank angle in radians.
	 */
	void Pose(float FrontHubZ, float RearHubZ, float SteerDegrees, float FrontSpin, float RearSpin, float CrankAngle);

	/** Where the axles are now, in this component's space. */
	FVector GetFrontAxle() const;
	FVector GetRearAxle() const;

	/** Distance between the shock eyes, in cm (the linkage moves it). */
	float GetShockLength() const;

	/** Rear axle height above the BB with the model as drawn in Blender, in cm. */
	static float RestRearAxleZ();
	/** Front axle height above the BB with the model as drawn in Blender, in cm. */
	static float RestFrontAxleZ();
	/** Front and rear axle x, in cm from the BB. */
	static float FrontAxleX();
	static float RearAxleX();

	USceneComponent* GetSteer() const { return Steer; }
	USceneComponent* GetChainstay() const { return Chainstay; }
	USceneComponent* GetRocker() const { return Rocker; }

private:
	UStaticMeshComponent* MakePart(const TCHAR* Name, UStaticMesh* Mesh, USceneComponent* Parent, const FVector& Location);
	USceneComponent* MakeJoint(const TCHAR* Name, USceneComponent* Parent, const FVector& Location);

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<UStaticMeshComponent> FrameMesh;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> Steer;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> ForkLowers;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<UStaticMeshComponent> FrontWheel;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> Chainstay;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<UStaticMeshComponent> RearWheel;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> Seatstay;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> Rocker;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> ShockBody;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> ShockShaft;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<USceneComponent> Crank;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<UStaticMeshComponent> PedalL;

	UPROPERTY(VisibleAnywhere, Category = "Bike Model")
	TObjectPtr<UStaticMeshComponent> PedalR;

	bool bHasModel = false;
	/** Where the rocker meets the seatstay now (the linkage solve starts from it). */
	FVector RockerStayNow;
	FVector ShockUpperNow;
};
