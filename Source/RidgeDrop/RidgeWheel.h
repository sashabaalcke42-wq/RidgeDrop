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

	/** Radius of the circle of spoke holes on each hub flange (cm): half the flange's PCD, 58 mm on a DH hub. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0.5"))
	float HubRadius = 2.9f;

	/** Where the spokes end in the rim (cm): half the rim's ERD, 600 mm for 29" and 565 mm for 27.5". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1"))
	float RimRadius = 30.f;

	/**
	 * How many other spokes from the same flange each spoke crosses: 0 = radial, 3 = the usual "3-cross" of a DH
	 * wheel. Each flange's spokes alternate leading and trailing, and leave the hub this many hole-spacings round.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0", ClampMax = "4"))
	int32 LacingCross = 3;

	/** Spoke diameter (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0.05"))
	float SpokeThickness = 0.2f;

	/**
	 * How far each hub flange sits from the middle of the rim (cm), left (brake side) and right (drive side). The
	 * spokes alternate between them round the rim. A rear wheel is "dished": its drive-side flange sits closer in.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0"))
	float LeftFlangeOffset = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0"))
	float RightFlangeOffset = 3.f;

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

	/** The see-through disc that stands in for the spokes when the wheel spins fast, and how fast it spins (degrees a second). */
	UStaticMeshComponent* GetSpokeBlur() const { return SpokeBlur; }
	/** The smooth dark band over the tyre that hides the tread knobs jumping between frames when the wheel spins fast. */
	UProceduralMeshComponent* GetTreadBlur() const { return TreadBlur; }
	float GetSpinSpeed() const { return SpinSpeed; }

	/**
	 * Thin spokes can't be drawn steadily when they sweep a long way between frames (they break up and seem to
	 * vanish in places), so between these speeds (degrees a second) they fade into a blurred disc, as a camera sees them.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "0"))
	float SpokeBlurStartSpeed = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1"))
	float SpokeBlurFullSpeed = 600.f;
	UProceduralMeshComponent* GetTyre() const { return Tyre; }
	UStaticMeshComponent* GetRotor() const { return Rotor; }

	/**
	 * Shows or hides the wheel's own greybox parts, e.g. when other meshes are fixed to its Spin pivot instead.
	 * bKeepSpokesAndRim leaves the laced spokes and the rim showing.
	 */
	void SetOwnPartsVisible(bool bVisible, bool bKeepSpokesAndRim = false);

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
	TObjectPtr<UStaticMeshComponent> SpokeBlur;

	UPROPERTY(VisibleAnywhere, Category = "Wheel|Parts")
	TObjectPtr<UProceduralMeshComponent> TreadBlur;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TreadBlurMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SpokeBlurMaterial;

	void UpdateSpokeBlur(float DeltaSeconds);
	float SpinSpeed = 0.f;
	float LastTickSpinAngle = 0.f;
	bool bSpokesWanted = true;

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
