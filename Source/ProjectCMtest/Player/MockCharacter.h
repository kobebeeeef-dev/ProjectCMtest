#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MockCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/** Movement state, used by animation and the debug display. */
UENUM(BlueprintType)
enum class EMoveState : uint8
{
	Grounded,
	Rising,
	Falling,
	WallSlide,
	Dash
};

/**
 * 2.5D side-scrolling character for the mock.
 * Moves only on the plane of the current "lane": a straight section of the route whose screen right is
 * GetLaneRight(). The game starts on the lane with right = +X through the origin (the X-Z plane, Y = 0);
 * the camera sits on the Up x Right side (+Y for that lane) and looks back at it. +Z is up.
 * At an ARouteCorner, W + Space on the ground turns onto the other lane (90 degrees).
 * All logic lives here; tuning values are exposed to the Blueprint child (BP_MockCharacter).
 */
UCLASS()
class PROJECTCMTEST_API AMockCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AMockCharacter();

	virtual void Tick(float DeltaSeconds) override;

	/** +1 = facing screen right (GetLaneRight), -1 = facing screen left. */
	UFUNCTION(BlueprintPure, Category="Mock")
	float GetFacingDirection() const { return FacingDirection; }

	/** World direction of screen right on the current lane (horizontal, unit length). */
	UFUNCTION(BlueprintPure, Category="Mock|Lane")
	FVector GetLaneRight() const { return LaneRight; }

	/** Yaw of GetLaneRight (0 = +X). */
	UFUNCTION(BlueprintPure, Category="Mock|Lane")
	float GetLaneYaw() const { return LaneYaw; }

	/** Lane yaw for the camera: during a corner turn it eases from the old lane to the new one, else GetLaneYaw. */
	UFUNCTION(BlueprintPure, Category="Mock|Lane")
	float GetViewLaneYaw() const;

	/** True while turning at a corner (input is ignored). */
	UFUNCTION(BlueprintPure, Category="Mock|Lane")
	bool IsTurningCorner() const { return bTurningCorner; }

	/** Forgets held movement, look and jump input. Called when a UI (e.g. a dialog) takes the input, since key releases then never reach the character. */
	void ClearHeldInput();

	/** Horizontal input after the deadzone, along the lane (+1 = screen right): -1, 0 or +1. */
	UFUNCTION(BlueprintPure, Category="Mock")
	float GetMoveDirection() const { return MoveDirection; }

	UFUNCTION(BlueprintPure, Category="Mock")
	EMoveState GetMoveState() const { return MoveState; }

	/** True for DropThroughTime after S + Space on a one-way platform. One-way platforms do not block while this is true. */
	UFUNCTION(BlueprintPure, Category="Mock")
	bool IsDroppingThrough() const { return DropThroughTimer > 0.f; }

	/** Look up/down: +1 = up (W), -1 = down (S), 0 = none. Only on the ground, with no horizontal input and no dash. For the head turn in the animation blueprint and the camera. */
	UFUNCTION(BlueprintPure, Category="Mock")
	float GetLookDirection() const { return LookDirection; }

	/** Seconds the current look direction has been held (0 when not looking). The camera moves after LookCameraDelay. */
	UFUNCTION(BlueprintPure, Category="Mock")
	float GetLookHeldTime() const { return LookHeldTime; }

	/** Head pitch for the animation blueprint: LookDirection * LookHeadPitch degrees. */
	UFUNCTION(BlueprintPure, Category="Mock")
	float GetLookHeadPitchAngle() const { return LookDirection * LookHeadPitch; }

protected:
	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// ---- Input ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	/** 1D axis: A/D, Left/Right, left stick X, D-pad left/right. +1 = screen right = +X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> MoveAction;

	/** Digital: Space, gamepad bottom face button. Uses both press and release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> JumpAction;

	/** Digital, on press: Left Shift, gamepad right shoulder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> DashAction;

	/** 1D axis: W/S, Up/Down, left stick Y, D-pad up/down. +1 = up, -1 = down. Down + jump on a one-way platform drops through it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> LookAction;

	/** Digital, on press: E, gamepad left face button. Uses the nearest IMockInteractable in range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> InteractAction;

	// ---- Tuning ----

	/** Stick input above this absolute value counts as full left/right (-1 / +1). Below it counts as 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Movement", meta=(ClampMin="0.0", ClampMax="0.95"))
	float InputDeadzone = 0.2f;

	/** Seconds for the model to turn 180 degrees. The turn passes through the camera side (+Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Movement", meta=(ClampMin="0.01", Units="s"))
	float TurnDuration = 0.1f;

	/** Gravity scale while rising or on the ground. 2.0 = 1960 cm/s^2. Jump speeds are derived from it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Gravity", meta=(ClampMin="0.1"))
	float BaseGravityScale = 2.0f;

	/** Extra gravity multiplier while falling (Velocity.Z < 0). 1.5 makes the gravity scale 3.0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Gravity", meta=(ClampMin="1.0"))
	float FallGravityMultiplier = 1.5f;

	/** Fall speed cap. Velocity.Z is kept at or above -MaxFallSpeed every tick. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Gravity", meta=(ClampMin="100.0", Units="cm/s"))
	float MaxFallSpeed = 1500.f;

	/** Height of a full jump (button held). The launch speed is computed from this and the gravity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Jump", meta=(ClampMin="1.0", Units="cm"))
	float JumpHeight = 200.f;

	/** Releasing jump while rising multiplies Velocity.Z by this, once per jump. 0.5 gives about 1/4 of the height on a quick tap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Jump", meta=(ClampMin="0.0", ClampMax="1.0"))
	float JumpCutMultiplier = 0.5f;

	/** After walking off a ledge (not jumping), a normal jump is still allowed for this long. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Jump", meta=(ClampMin="0.0", Units="s"))
	float CoyoteTime = 0.10f;

	/** A jump press is kept this long and fires as soon as a jump becomes possible (e.g. on landing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Jump", meta=(ClampMin="0.0", Units="s"))
	float JumpBufferTime = 0.12f;

	/** Height of the double jump (button held). Same as JumpHeight by default. It overrides Velocity.Z, so it also stops a fall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Jump", meta=(ClampMin="1.0", Units="cm"))
	float DoubleJumpHeight = 200.f;

	/** Jumps allowed in the air before landing. Restored on landing (and by a wall jump from step 5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Jump", meta=(ClampMin="0"))
	int32 MaxAirJumps = 1;

	/** Wall check reach beyond the capsule radius, to the left and right, while in the air. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Wall", meta=(ClampMin="0.0", Units="cm"))
	float WallCheckDistance = 8.f;

	/** Fall speed cap while wall sliding. The 1.5x fall gravity does not apply during a slide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Wall", meta=(ClampMin="0.0", Units="cm/s"))
	float WallSlideMaxFallSpeed = 250.f;

	/** Wall jump sets the velocity to (wall normal X * this, 0, WallJumpVelocityZ). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Wall", meta=(ClampMin="0.0", Units="cm/s"))
	float WallJumpVelocityX = 600.f;

	/** Upward speed of the wall jump. 800 gives about 160 cm under the base gravity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Wall", meta=(ClampMin="0.0", Units="cm/s"))
	float WallJumpVelocityZ = 800.f;

	/** After a wall jump, horizontal input is ignored this long; the character keeps moving away from the wall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Wall", meta=(ClampMin="0.0", Units="s"))
	float WallJumpInputLockTime = 0.15f;

	/** A wall jump is still allowed this long after a wall slide ends. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Wall", meta=(ClampMin="0.0", Units="s"))
	float WallCoyoteTime = 0.08f;

	/** Distance covered by one dash. The dash speed is DashDistance / DashDuration (350 / 0.2 = 1750 cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Dash", meta=(ClampMin="1.0", Units="cm"))
	float DashDistance = 350.f;

	/** Length of one dash. No gravity and no horizontal input during it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Dash", meta=(ClampMin="0.01", Units="s"))
	float DashDuration = 0.2f;

	/** Wait after a dash ends before the next one can start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Dash", meta=(ClampMin="0.0", Units="s"))
	float DashCooldown = 0.4f;

	/** A dash press during the cooldown (or a dash) is kept this long. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Dash", meta=(ClampMin="0.0", Units="s"))
	float DashBufferTime = 0.1f;

	/** Dashes allowed in the air before landing. A dash started on the ground does not use one. Restored on landing and wall slide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Dash", meta=(ClampMin="0"))
	int32 MaxAirDashes = 1;

	/** Up/down input above this absolute value counts as pressed (look up/down, drop through). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Look", meta=(ClampMin="0.0", ClampMax="0.95"))
	float LookInputThreshold = 0.5f;

	/** How far the head turns up or down while looking (used by the animation blueprint). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Look", meta=(ClampMin="0.0", ClampMax="90.0", Units="deg"))
	float LookHeadPitch = 25.f;

	/** After S + Space on a one-way platform, one-way platforms are ignored this long. Leaving it this way gives no coyote time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|OneWay", meta=(ClampMin="0.0", Units="s"))
	float DropThroughTime = 0.25f;

	/** Length of a corner turn (W + Space at an ARouteCorner): the character walks to the pivot and turns 90 degrees, and the camera swings round. Input is ignored meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Corner", meta=(ClampMin="0.05", Units="s"))
	float CornerTurnTime = 0.6f;

	/** Draw the movement state and timers at the top left of the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Debug")
	bool bShowDebug = true;

private:
	void OnMove(const FInputActionValue& Value);
	void OnMoveReleased(const FInputActionValue& Value);
	void OnJumpPressed(const FInputActionValue& Value);
	void OnJumpReleased(const FInputActionValue& Value);
	void OnDashPressed(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookReleased(const FInputActionValue& Value);
	void OnInteractPressed(const FInputActionValue& Value);

	/** On the ground on a one-way platform: start falling through it. Returns true if a drop started. */
	bool TryDropThrough();

	/** On the ground inside an ARouteCorner that joins the current lane: start the turn onto its other lane. Returns true if one started. */
	bool TryTurnAtCorner();
	void UpdateCornerTurn(float DeltaSeconds);

	/** Makes the lane with screen-right yaw Yaw, through PlanePoint, the current one (plane constraint included). */
	void SetLane(float Yaw, const FVector& PlanePoint);

	/** Starts a dash if possible. Returns true if one started. */
	bool TryDash();
	void UpdateDashBuffer();
	void UpdateDash(float DeltaSeconds);
	void EndDash();

	/** Sweeps the (slightly shrunk) capsule Distance along the lane (Direction +1 = screen right). True on a blocking hit. */
	bool SweepCapsuleAlongLane(float Direction, float Distance, FHitResult& OutHit) const;

	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	void UpdateWallCheck();
	void UpdateWallSlide();
	void UpdateFacing(float DeltaSeconds);
	void UpdateTimers(float DeltaSeconds);
	void UpdateJumpBuffer();
	void UpdateGravity();
	void UpdateJumpCut();
	void UpdateMoveState();
	void DrawDebug() const;

	/** Tries a jump, following the jump priority order. Returns true if one happened. */
	bool TryJump();

	/** Launches straight up with the speed that reaches Height under the base gravity. */
	void LaunchJump(float Height);

	/** Common start of every jump: launch, allow one jump cut, start height tracking. */
	void StartJumpLaunch(const FVector& LaunchVelocity, bool bXYOverride);

	/** Sweeps the capsule toward Direction (+1 = screen right, -1 = left). True if it hits a wall that allows wall jumps. */
	bool SweepForWall(float Direction, FHitResult& OutHit) const;

	/** Base gravity in cm/s^2 (positive), from the world gravity and BaseGravityScale. */
	float GetBaseGravity() const;

	EMoveState MoveState = EMoveState::Grounded;

	bool bJumpHeld = false;

	/** True from a jump until it is cut once or starts to fall. */
	bool bCanCutJump = false;

	/** True from LaunchJump until the movement component has applied the launch. */
	bool bJumpLaunchPending = false;

	/** Seconds left of coyote time (0 = none). */
	float CoyoteTimer = 0.f;

	/** Seconds left of the buffered jump press (0 = none). */
	float JumpBufferTimer = 0.f;

	/** Air jumps left before landing. */
	int32 AirJumpsRemaining = 0;

	/** Side of the wall found this tick: +1 = screen right, -1 = screen left, 0 = none (or on the ground). */
	float WallSide = 0.f;

	bool bWallSliding = false;

	/** Side of the last wall slid on, used by the wall coyote time. */
	float LastWallSide = 0.f;

	/** Seconds left in which a wall jump is still allowed after a slide ended. */
	float WallCoyoteTimer = 0.f;

	/** Seconds left of the post-wall-jump input lock, and the direction to keep moving. */
	float WallJumpLockTimer = 0.f;
	float WallJumpDirection = 0.f;

	bool bDashing = false;
	float DashTimer = 0.f;
	float DashDirection = 0.f;
	float DashCooldownTimer = 0.f;
	float DashBufferTimer = 0.f;
	int32 AirDashesRemaining = 0;

	/** A jump pressed during a dash, kept until the dash ends. */
	bool bJumpQueuedAfterDash = false;

	/** Debug: Z at takeoff and the highest Z reached since, for the "last jump height" readout. */
	float JumpStartZ = 0.f;
	float JumpPeakZ = 0.f;
	bool bTrackingJump = false;
	float LastJumpHeight = 0.f;

	/** Seconds left of the drop through a one-way platform (0 = not dropping). */
	float DropThroughTimer = 0.f;

	/** Raw value of IA_Look (+1 = up, -1 = down). */
	float LookInputRaw = 0.f;

	/** See GetLookDirection and GetLookHeldTime. */
	float LookDirection = 0.f;
	float LookHeldTime = 0.f;

	void UpdateLook(float DeltaSeconds);

	/** Raw value of IA_Move. */
	float MoveInputRaw = 0.f;

	/** MoveInputRaw after the deadzone, along the lane: -1, 0 or +1. */
	float MoveDirection = 0.f;

	float FacingDirection = 1.f;

	/** Model yaw relative to the lane (0 = facing screen right). Kept in [0, 180] so the turn always passes through +90 (facing the camera). */
	float CurrentYaw = 0.f;

	/** Current lane: screen-right direction and its yaw. */
	FVector LaneRight = FVector::ForwardVector;
	float LaneYaw = 0.f;

	/** Corner turn in progress: time so far, lane yaws, the walk to the pivot, and the model yaw (world) from and to. */
	bool bTurningCorner = false;
	float CornerTurnElapsed = 0.f;
	float TurnFromLaneYaw = 0.f;
	float TurnToLaneYaw = 0.f;
	FVector TurnFromLocation = FVector::ZeroVector;
	FVector TurnToLocation = FVector::ZeroVector;
	float TurnFromModelYaw = 0.f;
	float TurnModelYawDelta = 0.f;
	float TurnToFacing = 1.f;

	/** 0..1 eased progress of the corner turn. */
	float GetCornerTurnAlpha() const;
};
