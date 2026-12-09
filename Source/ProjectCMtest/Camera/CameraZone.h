#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/SideCameraParams.h"
#include "CameraZone.generated.h"

class UBoxComponent;
class UBillboardComponent;

/**
 * A box-shaped area that changes the side camera's framing while the player is inside.
 * The camera checks every tick which zones contain the player's capsule center.
 * Of those, the highest Priority wins; on a tie, the zone entered last wins.
 * The camera blends to the new framing over the new zone's BlendTime (ease in-out), and back to its base framing over the left zone's BlendTime.
 * In the editor the box is cyan, or orange when bLockPosition is on; the note icon marks FixedViewPoint.
 */
UCLASS()
class PROJECTCMTEST_API ACameraZone : public AActor
{
	GENERATED_BODY()

public:
	ACameraZone();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** True if WorldLocation is inside the box (rotation and scale included). */
	bool ContainsPoint(const FVector& WorldLocation) const;

	const FSideCameraParams& GetParams() const { return Params; }
	int32 GetPriority() const { return Priority; }
	float GetBlendTime() const { return BlendTime; }
	bool IsPositionLocked() const { return bLockPosition; }

	/** World location of the fixed focus point (used when bLockPosition is on). */
	FVector GetFixedViewPoint() const;

protected:
	/** The zone's area. Make sure it crosses the play plane (Y = 0). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="CameraZone")
	TObjectPtr<UBoxComponent> Box;

	/** Focus point used while bLockPosition is on. Move it in the editor. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="CameraZone")
	TObjectPtr<USceneComponent> FixedViewPoint;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> FixedViewPointIcon;
#endif

	/** Framing inside this zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CameraZone")
	FSideCameraParams Params;

	/** When zones overlap, the higher one is used. On a tie, the one entered last. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CameraZone")
	int32 Priority = 0;

	/** Seconds to blend into this zone's framing (and back out when leaving it for no zone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CameraZone", meta=(ClampMin="0.0", Units="s"))
	float BlendTime = 1.0f;

	/** Stop following: the camera looks at FixedViewPoint (with this zone's distance, pitch and yaw). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="CameraZone")
	bool bLockPosition = false;
};
