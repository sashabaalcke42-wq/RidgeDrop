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
	BrakeHose,
	Frame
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

	// --- Swapping (modular parts M1). Every upgradeable part comes in several products (RidgePartCatalogue.cpp). ---

	/**
	 * Which product is fitted, from the ones this kind of part comes in. Choosing another swaps it: its name, maker,
	 * weight and specs (sizes, rates, teeth...) become that product's, and the bike rebuilds round it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part", meta = (GetOptions = "GetModelOptions"))
	FName Model;

	/** On the bike. Untick to take the part off: it and everything fitted to it disappear and stop working. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Part")
	bool bFitted = true;

	/** The products this kind of part comes in (the Model dropdown). */
	UFUNCTION()
	TArray<FName> GetModelOptions() const;

	/** Every product name for a kind of part. */
	static TArray<FName> ModelsFor(ERidgePartType Type);

	/** Swaps to another product at once (false if there is no such product for this kind of part). */
	bool SetModel(FName NewModel);

	/** Brings the part's settings in line with Model if it has been changed (e.g. in the Details panel). True if it changed. */
	bool ApplyModel();

	/** True if this part and every part it hangs from are on the bike. */
	bool IsOnBike() const;

protected:
	/** Sets Model to the product the part starts as, as already applied. */
	void StartAs(const TCHAR* InModel);

	ERidgePartType PartType = ERidgePartType::Crankset;

	/** The product whose specs the settings hold now. */
	UPROPERTY()
	FName AppliedModel;
};
