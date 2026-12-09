#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MockInteractable.generated.h"

class AMockCharacter;

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UMockInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Something the player can use with the interact button (E, gamepad left face button).
 * When the button is pressed, AMockCharacter picks the nearest actor with this interface whose CanInteract is true.
 */
class PROJECTCMTEST_API IMockInteractable
{
	GENERATED_BODY()

public:
	/** True if Character is close enough and the thing can be used now. */
	virtual bool CanInteract(const AMockCharacter* Character) const = 0;

	/** Where the thing is, to pick the nearest one when several can be used. */
	virtual FVector GetInteractLocation() const = 0;

	virtual void Interact(AMockCharacter* Character) = 0;
};
