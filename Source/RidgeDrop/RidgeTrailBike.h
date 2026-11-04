#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RidgeFrame.h"
#include "RidgeTrailBike.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

/**
 * The trail/enduro bike built round our own frame (frame step N1). For now it shows the frame (front triangle,
 * chainstays, seatstays and rocker, each on its own pivot), the 185 x 52.5 mm air shock, a stand-in 160 mm fork and
 * both tyres, so the frame's geometry and suspension can be seen and checked. The parts (drivetrain, brakes, cockpit)
 * come in later steps. Every mesh is generated in code: nothing from the reference photos is in the game.
 *
 * The actor's origin is the bottom bracket. The bike faces +X, +Y is its right (drive side), +Z up.
 * Pivots (each moving piece hangs off one):
 *   Chainstays  turn about the frame's main pivot
 *   Seatstays   ride on the chainstays' Horst pivot and carry the rear axle
 *   Rocker      turns about its pivot on the seat tube
 *   ShockBody / ShockShaft  the shock's two halves, each aimed at the other's eye, sliding together as it compresses
 */
UCLASS()
class RIDGEDROP_API ARidgeTrailBike : public AActor
{
	GENERATED_BODY()

public:
	ARidgeTrailBike();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** How far the rear suspension is pushed in: 0 = fully extended, 1 = all of the frame's rear travel used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "0", ClampMax = "1"))
	float RearCompression = 0.f;

	/** In Play, work the rear suspension slowly through its whole travel so every pivot can be seen moving. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose")
	bool bTestMotion = true;

	/** Seconds for one full compress-and-extend in test motion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pose", meta = (ClampMin = "1", ClampMax = "20"))
	float TestMotionPeriod = 4.f;

	/** Paint colour of the frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look")
	FLinearColor FrameColour = FLinearColor(0.035f, 0.11f, 0.075f);

	/** Moves the linkage and shock to RearCompression. */
	UFUNCTION(BlueprintCallable, Category = "Pose")
	void UpdatePose();

	/** Builds every mesh again from the frame's settings. */
	void Rebuild();

	URidgeFrame* GetFrame() const { return Frame; }
	USceneComponent* GetChainstays() const { return Chainstays; }
	USceneComponent* GetSeatstays() const { return Seatstays; }
	USceneComponent* GetRocker() const { return Rocker; }
	USceneComponent* GetShockBody() const { return ShockBody; }
	USceneComponent* GetShockShaft() const { return ShockShaft; }
	UProceduralMeshComponent* GetFrontTriangleMesh() const { return FrontTriangleMesh; }
	UProceduralMeshComponent* GetChainstayMesh() const { return ChainstayMesh; }
	UProceduralMeshComponent* GetSeatstayMesh() const { return SeatstayMesh; }
	UProceduralMeshComponent* GetRockerMesh() const { return RockerMesh; }
	UProceduralMeshComponent* GetShockBodyMesh() const { return ShockBodyMesh; }
	UProceduralMeshComponent* GetShockShaftMesh() const { return ShockShaftMesh; }
	UProceduralMeshComponent* GetForkMesh() const { return ForkMesh; }

	/** The linkage as it is posed now. */
	const URidgeFrame::FLinkage& GetLinkage() const { return Linkage; }

	/** World positions of the rear and front axles, and of each pivot as each piece that shares it sees it. */
	FVector GetRearAxleLocation() const;
	FVector GetFrontAxleLocation() const;
	/** The Horst pivot as the chainstays carry it, and as the seatstays carry it. They must always meet. */
	FVector GetHorstOnChainstays() const;
	FVector GetHorstOnSeatstays() const;
	/** The rocker's rear eye as the rocker carries it, and as the seatstays carry it. */
	FVector GetRockerEyeOnRocker() const;
	FVector GetRockerEyeOnSeatstays() const;
	/** Shock length eye to eye now (cm). */
	float GetShockLength() const;

	/** A routing port's world position and facing as the bike is posed now (false if there is no such port). */
	bool GetPortWorld(FName PortName, FVector& OutLocation, FVector& OutFacing) const;

private:
	void MakePaints();
	void BuildMeshes();
	USceneComponent* BodyComponent(ERidgeFrameBody Body) const;
	/** Where a body's own space starts in frame space (its pivot at rest). */
	FVector BodyOrigin(ERidgeFrameBody Body) const;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> BottomBracket;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Parts") TObjectPtr<URidgeFrame> Frame;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> Chainstays;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> Seatstays;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> Rocker;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> ShockBody;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Pivots") TObjectPtr<USceneComponent> ShockShaft;

	UPROPERTY(VisibleAnywhere, Category = "Bike|Meshes") TObjectPtr<UProceduralMeshComponent> FrontTriangleMesh;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Meshes") TObjectPtr<UProceduralMeshComponent> ChainstayMesh;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Meshes") TObjectPtr<UProceduralMeshComponent> SeatstayMesh;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Meshes") TObjectPtr<UProceduralMeshComponent> RockerMesh;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Meshes") TObjectPtr<UProceduralMeshComponent> ShockBodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Meshes") TObjectPtr<UProceduralMeshComponent> ShockShaftMesh;
	UPROPERTY(VisibleAnywhere, Category = "Bike|Meshes") TObjectPtr<UProceduralMeshComponent> ForkMesh;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PaintMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DarkMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MetalMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TyreMaterial;

	URidgeFrame::FLinkage Linkage;
	float TestMotionTime = 0.f;
};
