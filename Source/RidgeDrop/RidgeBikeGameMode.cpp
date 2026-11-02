#include "RidgeBikeGameMode.h"

#include "RidgeBike.h"

ARidgeBikeGameMode::ARidgeBikeGameMode()
{
	DefaultPawnClass = ARidgeBike::StaticClass();
}
