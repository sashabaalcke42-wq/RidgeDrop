#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeWheel.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/** Wheel size. Picking one sets the rim, tyre and spoke sizes to match. */
UENUM(BlueprintType)
enum class ERidgeWheelSize : uint8
{
	Size29 UMETA(DisplayName = "29\""),
	Size275 UMETA(DisplayName = "27.5\"")
};

/** Front or rear wheel. Picking one sets the hub width, axle length and brake rotor to match. */
UENUM(BlueprintType)
enum class ERidgeWheelPosition : uint8
{
	Front,
	Rear
};

/**
 * Greybox 29" or 27.5" downhill wheel, front or rear, built entirely from engine shapes and generated meshes (Bike steps B1-B2).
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

	/** 29" or 27.5". Changing it resets the rim, tyre and spoke sizes below to that size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	ERidgeWheelSize WheelSize = ERidgeWheelSize::Size29;

	/** Front or rear. Changing it resets the hub, axle and rotor settings below for that end of the bike. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	ERidgeWheelPosition Position = ERidgeWheelPosition::Front;

	/** Axle length: the gap between the frame's dropouts. 11 cm front, 15.7 cm rear on a DH bike. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel|Hub", meta = (ClampMin = "1"))
	float AxleLength = 11.f;

	/** Width of the hub body that the spokes and rotor bolt to (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel|Hub", meta = (ClampMin = "1"))
	float HubWidth = 8.f;

	/** Brake rotor diameter (cm). 20.3 cm is a common DH size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel|Brake", meta = (ClampMin = "1"))
	float RotorDiameter = 20.3f;

	/** Brake rotor thickness (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel|Brake", meta = (ClampMin = "0.05"))
	float RotorThickness = 0.2f;

	/** How far the rotor sits out from the middle of the wheel, on the left (non-drive) side (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel|Brake", meta = (ClampMin = "0"))
	float RotorOffset = 3.5f;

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

	/** Tyre ring: distance from the axle to the middle of the tyre, and the tyre's radius (cm). 34.25 + 3.2 gives a 74.9 cm wheel (29 x 2.5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1"))
	float TyreMajorRadius = 34.25f;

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
	UStaticMeshComponent* GetRotor() const { return Rotor; }

	/** Shows or hides the wheel's own greybox parts, e.g. when other meshes are fixed to its Spin pivot instead. */
	void SetOwnPartsVisible(bool bVisible);

	/** Sets the rim, tyre and spoke sizes for WheelSize. Runs on its own when WheelSize changes. */
	void ApplyWheelSizePreset();

	/** Sets the hub, axle and rotor for Position. Runs on its own when Position changes. */
	void ApplyPositionPreset();

private:
	void PlaceHubParts();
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

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<UStaticMeshComponent> Rotor;

	/** The presets last applied, so a preset only overwrites the sizes when WheelSize or Position actually changes. */
	UPROPERTY()
	ERidgeWheelSize AppliedWheelSize = ERidgeWheelSize::Size29;

	UPROPERTY()
	ERidgeWheelPosition AppliedPosition = ERidgeWheelPosition::Front;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TyreMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RimMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MetalMaterial;

	float SpinAngle = 0.f;
};
