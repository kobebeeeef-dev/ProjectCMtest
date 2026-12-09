#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Camera/SideCameraParams.h"
#include "SideScrollCamera.generated.h"

class UCameraComponent;
class AMockCharacter;
class ACameraZone;

/**
 * Side-scrolling camera, a separate actor (no spring arm, so walls and background never push it).
 * Every tick it computes a focus point from the target character and places the camera
 * Distance back from it, looking at the character's lane from the camera side (yaw = lane yaw - 90, so -Y on the
 * start lane) plus the pitch and yaw offset. During a corner turn it swings round with the character's view lane yaw.
 * The game mode spawns it and makes it the view target.
 */
UCLASS()
class PROJECTCMTEST_API ASideScrollCamera : public AActor
{
	GENERATED_BODY()

public:
	ASideScrollCamera();

	virtual void Tick(float DeltaSeconds) override;

	/** Starts following Character and jumps straight to its framing (no interpolation on the first frame). */
	UFUNCTION(BlueprintCallable, Category="Camera")
	void SetTarget(AMockCharacter* Character);

	/** Framing outside camera zones. Also read by ACameraFrameGuide to draw the start view in the editor. */
	const FSideCameraParams& GetBaseParams() const { return BaseParams; }
	float GetScreenEdgeMargin() const { return ScreenEdgeMargin; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Camera")
	TObjectPtr<UCameraComponent> Camera;

	/** Framing used outside camera zones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Camera")
	FSideCameraParams BaseParams;

	/** Horizontal follow speed (FInterpTo). Higher follows more tightly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Camera", meta=(ClampMin="0.0"))
	float FollowSpeedX = 6.f;

	/** Vertical follow speed (FInterpTo), used only while the character is on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Camera", meta=(ClampMin="0.0"))
	float FollowSpeedZ = 4.f;

	/** Seconds for the look-ahead to move to the other side after a turn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Camera", meta=(ClampMin="0.01", Units="s"))
	float LookAheadSwitchTime = 0.5f;

	/** In the air the followed Z stays put, unless the character gets within this fraction of the screen height from the top or bottom edge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Camera", meta=(ClampMin="0.0", ClampMax="0.49"))
	float ScreenEdgeMargin = 0.25f;

	/** Look up/down: the key must be held this long before the camera moves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Look", meta=(ClampMin="0.0", Units="s"))
	float LookCameraDelay = 0.25f;

	/** Look up: the focus point rises this much. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Look", meta=(Units="cm"))
	float LookUpOffset = 250.f;

	/** Look down: the focus point moves this much (negative = down). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Look", meta=(Units="cm"))
	float LookDownOffset = -300.f;

	/** Seconds for the look offset to blend in, and to blend back out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Look", meta=(ClampMin="0.01", Units="s"))
	float LookBlendTime = 0.3f;

	/** Show the camera zone in use, the blend progress and the framing at the top left of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Debug")
	bool bShowDebug = true;

private:
	void DrawDebug() const;

	void UpdateLookOffset(float DeltaSeconds);

	/** Updates which camera zones contain PlayerLocation, picks one, and blends CurrentParams toward it. bSnap skips the blend. */
	void UpdateZones(float DeltaSeconds, const FVector& PlayerLocation, bool bSnap);

	/** Highest priority among the zones the player is in; on a tie, the one entered last. Null if none. */
	ACameraZone* PickZone() const;

	void ApplyView();

	/** Half the visible height (cm) at the focus distance, from the FOV and the viewport aspect ratio. */
	float GetHalfViewHeight(const FSideCameraParams& Params) const;

	TWeakObjectPtr<AMockCharacter> Target;

	/** Framing in use: BaseParams, a zone's params, or a blend between them. */
	FSideCameraParams CurrentParams;

	/** Zones the player is inside, in the order they were entered. */
	TArray<TWeakObjectPtr<ACameraZone>> ActiveZones;

	/** Zone whose framing is in use (or being blended to). Null = base framing. */
	TWeakObjectPtr<ACameraZone> CurrentZone;

	/** Zone blend: values at the start, time so far and length. */
	FSideCameraParams BlendFromParams;
	float BlendFromLockWeight = 0.f;
	FVector BlendFromFixedPoint = FVector::ZeroVector;
	float BlendElapsed = 0.f;
	float BlendDuration = 0.f;

	/** 0 = follow the player, 1 = look at FixedPoint (a locked zone). Blended like the params. */
	float LockWeight = 0.f;
	FVector FixedPoint = FVector::ZeroVector;

	/** Followed horizontal position (X, Y; Z unused) and Z, before look-ahead, height offset and look offset. */
	FVector TrackedXY = FVector::ZeroVector;
	float TrackedZ = 0.f;

	/** Lane yaw the view is built from (the character's view lane yaw; it swings round during a corner turn). */
	float ViewLaneYaw = 0.f;

	/** Current look-ahead along the lane's screen right (moves between -LookAhead and +LookAhead). */
	float LookAheadX = 0.f;

	/** Look offset: current value, and the ease from BlendFrom to BlendTo. */
	float LookOffset = 0.f;
	float LookBlendFrom = 0.f;
	float LookBlendTo = 0.f;
	float LookBlendElapsed = 0.f;
};
