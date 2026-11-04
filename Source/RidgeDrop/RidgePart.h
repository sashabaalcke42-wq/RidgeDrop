#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "RidgePart.generated.h"

/** What kind of part a bike part is: what it does and where it bolts on. */
UENUM(BlueprintType)
enum class ERidgePartType : uint8
{
	BottomBracket,
	Crankset,
	Pedal,
	Cassette,
	Derailleur,
	Chain,
	Shock,
	Fork,
	Wheel,
	Handlebar,
	BrakeLever,
	BrakeCaliper,
	Rotor,
	BrakeHose
};

/**
 * One part of the bike (modular parts step 1). Every part is its own component: it sits on the mount it bolts to, it
 * carries its own settings and its own moving pivots, and the part on that mount can later be swapped for another one
 * (an upgrade, or a worn part replaced). Every name and maker is fictional.
 *
 * The part's own transform is where it bolts on. Its visible meshes hang off it (or off its moving pivots), so moving
 * or swapping the part takes its meshes with it.
 */
UCLASS(Abstract, ClassGroup = (Ridge))
class RIDGEDROP_API URidgePart : public USceneComponent
{
	GENERATED_BODY()

public:
	/** The product's name, as a shop would list it (fictional). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FString PartName;

	/** Who makes it (a fictional brand). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	FString Maker;

	/** Weight in grams. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part", meta = (ClampMin = "0"))
	float MassGrams = 0.f;

	/** How worn the part is: 0 = new, 1 = worn out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part", meta = (ClampMin = "0", ClampMax = "1"))
	float Wear = 0.f;

	UFUNCTION(BlueprintPure, Category = "Part")
	ERidgePartType GetPartType() const { return PartType; }

protected:
	ERidgePartType PartType = ERidgePartType::Crankset;
};
