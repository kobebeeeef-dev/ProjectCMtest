#include "Core/MockGameMode.h"

#include "GameFramework/PlayerController.h"
#include "Player/MockCharacter.h"

AMockGameMode::AMockGameMode()
{
	DefaultPawnClass = AMockCharacter::StaticClass();
	PlayerControllerClass = APlayerController::StaticClass();
}
