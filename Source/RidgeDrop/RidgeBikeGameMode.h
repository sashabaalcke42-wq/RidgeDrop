#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RidgeBikeGameMode.generated.h"

/** Puts the player straight onto the C++ bike. Used as the game mode override on the C++ test map. */
UCLASS()
class RIDGEDROP_API ARidgeBikeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARidgeBikeGameMode();
};
