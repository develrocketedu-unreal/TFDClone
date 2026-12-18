#include "TFDCloneGameMode.h"
#include "Player/TFDPlayerState.h"

ATFDCloneGameMode::ATFDCloneGameMode()
{
	PlayerStateClass = ATFDPlayerState::StaticClass();
}