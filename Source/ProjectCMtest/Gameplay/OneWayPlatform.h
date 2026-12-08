#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OneWayPlatform.generated.h"

class UStaticMeshComponent;

/**
 * A floor that can be jumped through from below and stood on from above.
 * Every tick it decides, for each player character, whether to block it:
 * it blocks only while the character's feet are above its top surface (within OneWayTolerance)
 * and the character is not dropping through (S + Space on the platform). Otherwise the character ignores it.
 * Flat platforms only: the top is taken from the mesh bounds, so do not tilt it.
 * Has the NoWallJump tag, so its sides are never used for wall slide or wall jump.
 */
UCLASS()
class PROJECTCMTEST_API AOneWayPlatform : public AActor
{
	GENERATED_BODY()

public:
	AOneWayPlatform();

	virtual void Tick(float DeltaSeconds) override;

	/** World Z of the top surface. */
	UFUNCTION(BlueprintPure, Category="OneWayPlatform")
	float GetTopZ() const;

protected:
	/** The visible and colliding mesh (the root). A 100 cm cube; scale the actor to size it, e.g. (4, 2, 0.2) for 400 x 200 x 20 cm. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="OneWayPlatform")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Feet this far below the top still count as "above", so standing on it (and small overlaps) keeps it solid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|OneWay", meta=(ClampMin="0.0", Units="cm"))
	float OneWayTolerance = 5.f;
};
