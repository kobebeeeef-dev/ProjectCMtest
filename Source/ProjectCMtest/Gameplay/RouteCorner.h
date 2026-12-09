#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RouteCorner.generated.h"

class UArrowComponent;
class UBoxComponent;

/**
 * A corner where two straight sections ("lanes") of the route meet at 90 degrees.
 * Inside the box, on the ground, W + Space turns the character onto the other lane and the
 * side camera swings round with it (see AMockCharacter::TryTurnAtCorner).
 *
 * How to place it:
 *  - Actor location = the point where the two lanes' center lines cross (the pivot). Only X and Y matter.
 *  - Actor yaw = screen right of the "in" lane, the lane whose RIGHT end is this corner.
 *    (Yaw 0 = right is +X, the start lane of the mock.)
 *  - The "out" lane's screen right is yaw + TurnAngle. This corner is at its LEFT end.
 *  - Yellow arrow = in lane's right, green arrow = out lane's right.
 * Going in -> out the character ends up facing right on the new lane; going out -> in, facing left.
 */
UCLASS()
class PROJECTCMTEST_API ARouteCorner : public AActor
{
	GENERATED_BODY()

public:
	ARouteCorner();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** True if WorldLocation is inside the box (rotation and scale included). */
	bool ContainsPoint(const FVector& WorldLocation) const;

	/** Screen-right yaw of the lane that ends here (its right end). */
	float GetInLaneYaw() const { return GetActorRotation().Yaw; }

	/** Screen-right yaw of the lane that starts here (its left end). */
	float GetOutLaneYaw() const { return GetActorRotation().Yaw + TurnAngle; }

	/** Where the two lanes cross. The character is moved here (X and Y) during the turn. */
	FVector GetPivot() const { return GetActorLocation(); }

protected:
	/** Area in which W + Space turns. Keep it around the corner of the floor. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="RouteCorner")
	TObjectPtr<UBoxComponent> Box;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> InLaneArrow;

	UPROPERTY()
	TObjectPtr<UArrowComponent> OutLaneArrow;
#endif

	/** Out lane's right = in lane's right rotated by this (degrees). -90 = the route bends away from the camera, to the right as seen from above. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RouteCorner", meta=(ClampMin="-90.0", ClampMax="90.0", Units="deg"))
	float TurnAngle = -90.f;
};
