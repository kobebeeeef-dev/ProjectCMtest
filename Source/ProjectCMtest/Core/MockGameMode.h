#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MockGameMode.generated.h"

/**
 * Game mode for the mock. The Blueprint child (BP_MockGameMode) sets DefaultPawnClass to BP_MockCharacter.
 * From step 8 it also spawns the side-scroll camera at start and makes it the view target.
 */
UCLASS()
class PROJECTCMTEST_API AMockGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMockGameMode();
};
