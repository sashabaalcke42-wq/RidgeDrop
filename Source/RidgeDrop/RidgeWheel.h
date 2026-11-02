#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeWheel.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/**
 * Greybox 29" downhill wheel, built entirely from engine shapes and generated meshes (Bike step B1).
 * The wheel stands in the XZ plane with its axle along Y, so it rolls along X like the bike.
 * Everything that turns hangs off the Spin pivot; the Axle stays still.
 * Purely visual for now: every part has collision switched off.
 */
UCLASS()
class RIDGEDROP_API ARidgeWheel : public AActor
{
	GENERATED_BODY()

public:
	ARidgeWheel();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Number of spokes, spread evenly around the wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "3", ClampMax = "72"))
	int32 SpokeCount = 32;

	/** Where the spokes start, measured from the axle (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0.5"))
	float HubRadius = 3.f;

	/** Where the spokes end, inside the rim (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1"))
	float RimRadius = 29.5f;

	/** Spoke diameter (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0.05"))
	float SpokeThickness = 0.2f;

	/** How far the spokes are pushed sideways at the hub, alternating left and right like the two hub flanges (cm). 0 = all in one plane. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0"))
	float SpokeFlangeOffset = 2.5f;

	/** Rim ring: distance from the axle to the middle of the rim tube, and the tube's radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1"))
	float RimMajorRadius = 30.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0.1"))
	float RimMinorRadius = 1.5f;

	/** Tyre ring: distance from the axle to the middle of the tyre, and the tyre's radius (cm). 34.3 + 3.2 gives a 75 cm wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1"))
	float TyreMajorRadius = 34.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0.1"))
	float TyreMinorRadius = 3.2f;

	/** How smooth the rim and tyre rings are: segments around the wheel, and around the tube. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "8", ClampMax = "256"))
	int32 TorusMajorSegments = 64;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "4", ClampMax = "64"))
	int32 TorusMinorSegments = 16;

	/** Spin the wheel on its own so it can be looked at. Switched off once the bike drives the wheel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bTestSpin = true;

	/** Test spin speed. Positive rolls the wheel forward (+X): the top of the tyre moves forward. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	float TestSpinSpeedDegPerSec = 360.f;

	/** Turns the wheel to an angle in degrees. Positive is forward rolling. */
	UFUNCTION(BlueprintCallable, Category = "Wheel")
	void SetSpinAngle(float Degrees);

	/** Current wheel angle in degrees, 0 to 360. */
	UFUNCTION(BlueprintPure, Category = "Wheel")
	float GetSpinAngle() const { return SpinAngle; }

	USceneComponent* GetAxleCenter() const { return AxleCenter; }
	UStaticMeshComponent* GetAxle() const { return Axle; }
	USceneComponent* GetSpin() const { return Spin; }
	UInstancedStaticMeshComponent* GetSpokes() const { return Spokes; }
	UProceduralMeshComponent* GetRim() const { return Rim; }
	UProceduralMeshComponent* GetTyre() const { return Tyre; }

private:
	void BuildSpokes();
	void ApplyColours();
	static void BuildTorus(UProceduralMeshComponent* Mesh, float MajorRadius, float MinorRadius, int32 MajorSegments, int32 MinorSegments);

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<USceneComponent> AxleCenter;

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<UStaticMeshComponent> Axle;

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<USceneComponent> Spin;

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<UStaticMeshComponent> Hub;

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<UInstancedStaticMeshComponent> Spokes;

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<UProceduralMeshComponent> Rim;

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<UProceduralMeshComponent> Tyre;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TyreMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RimMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MetalMaterial;

	float SpinAngle = 0.f;
};
