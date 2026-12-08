#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MockGameMode.generated.h"

class ASideScrollCamera;

/**
 * Game mode for the mock. The Blueprint child (BP_MockGameMode) sets DefaultPawnClass to BP_MockCharacter
 * and CameraClass to BP_SideScrollCamera.
 * Each time a player (re)starts, it makes sure there is a side-scroll camera following the pawn and makes it the view target.
 */
UCLASS()
class PROJECTCMTEST_API AMockGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMockGameMode();

	virtual void RestartPlayer(AController* NewPlayer) override;

protected:
	/** Camera spawned for the player. Set to BP_SideScrollCamera in BP_MockGameMode to tune it there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera")
	TSubclassOf<ASideScrollCamera> CameraClass;

private:
	UPROPERTY(Transient)
	TObjectPtr<ASideScrollCamera> SpawnedCamera;
};
