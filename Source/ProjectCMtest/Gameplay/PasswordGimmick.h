#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gameplay/MockInteractable.h"
#include "PasswordGimmick.generated.h"

class APlayerController;
class SPasswordDialog;
class UBillboardComponent;

/**
 * Password lock. Stand near InteractTarget (e.g. a sphere in the level) and press the interact button (E, gamepad left face button):
 * a dialog asks "Password?". Entering Password moves every actor in Doors by DoorMoveOffset over DoorMoveTime. Works once.
 * The distance to InteractTarget is measured on the lane plane (depth ignored), so a target set back in the scenery still works.
 * While the dialog is open the game gets no input and the mouse cursor shows.
 */
UCLASS()
class PROJECTCMTEST_API APasswordGimmick : public AActor, public IMockInteractable
{
	GENERATED_BODY()

public:
	APasswordGimmick();

	virtual void Tick(float DeltaSeconds) override;

	// IMockInteractable
	virtual bool CanInteract(const AMockCharacter* Character) const override;
	virtual FVector GetInteractLocation() const override;
	virtual void Interact(AMockCharacter* Character) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Icon;
#endif

	/** The thing to stand near and use. */
	UPROPERTY(EditInstanceOnly, Category="Gimmick")
	TObjectPtr<AActor> InteractTarget;

	/** How close the character must be to InteractTarget, on the lane plane (depth ignored). */
	UPROPERTY(EditAnywhere, Category="Gimmick", meta=(ClampMin="0.0", Units="cm"))
	float InteractRadius = 150.f;

	/** Text shown above InteractTarget while it can be used. Empty = none. */
	UPROPERTY(EditAnywhere, Category="Gimmick")
	FString HintText = TEXT("E: Interact");

	/** Line at the top of the dialog. */
	UPROPERTY(EditAnywhere, Category="Gimmick|Password")
	FText Prompt = FText::FromString(TEXT("Password?"));

	/** The right answer. Case-sensitive; spaces before and after the entry are ignored. */
	UPROPERTY(EditAnywhere, Category="Gimmick|Password")
	FString Password = TEXT("ABC");

	/** Actors moved when the password is right. Their mobility is made Movable at the start if it is not. */
	UPROPERTY(EditInstanceOnly, Category="Gimmick|Door")
	TArray<TObjectPtr<AActor>> Doors;

	/** World offset for the doors. (300, 0, 0) = 3 m to the right on the start lane. */
	UPROPERTY(EditAnywhere, Category="Gimmick|Door", meta=(Units="cm"))
	FVector DoorMoveOffset = FVector(300.f, 0.f, 0.f);

	/** Seconds the door move takes (ease in-out). 0 = at once. */
	UPROPERTY(EditAnywhere, Category="Gimmick|Door", meta=(ClampMin="0.0", Units="s"))
	float DoorMoveTime = 1.0f;

private:
	void OpenDialog(AMockCharacter* Character);
	void CloseDialog();
	bool OnPasswordSubmitted(const FString& Text);
	void OnPasswordCanceled();
	bool IsInRange(const AMockCharacter* Character) const;

	TSharedPtr<SPasswordDialog> Dialog;
	TWeakObjectPtr<APlayerController> DialogController;

	bool bSolved = false;
	bool bDoorsMoving = false;
	float DoorMoveElapsed = 0.f;
	TArray<FVector> DoorStartLocations;
};
