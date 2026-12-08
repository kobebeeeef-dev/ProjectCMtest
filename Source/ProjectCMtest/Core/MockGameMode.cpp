#include "Core/MockGameMode.h"

#include "Camera/SideScrollCamera.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/MockCharacter.h"

AMockGameMode::AMockGameMode()
{
	DefaultPawnClass = AMockCharacter::StaticClass();
	PlayerControllerClass = APlayerController::StaticClass();
	CameraClass = ASideScrollCamera::StaticClass();
}

void AMockGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);

	APlayerController* PC = Cast<APlayerController>(NewPlayer);
	AMockCharacter* Character = PC ? Cast<AMockCharacter>(PC->GetPawn()) : nullptr;
	if (!Character || !CameraClass)
	{
		return;
	}

	if (!SpawnedCamera)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnedCamera = GetWorld()->SpawnActor<ASideScrollCamera>(CameraClass, Character->GetActorTransform(), Params);
	}
	if (!SpawnedCamera)
	{
		return;
	}

	SpawnedCamera->SetTarget(Character);

	// Keep the view on the side camera: without this, possessing a pawn would switch the view back to the pawn.
	PC->bAutoManageActiveCameraTarget = false;
	PC->SetViewTargetWithBlend(SpawnedCamera, 0.f);
}
