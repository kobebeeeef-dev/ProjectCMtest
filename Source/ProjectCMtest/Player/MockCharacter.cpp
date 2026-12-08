#include "Player/MockCharacter.h"

#include "Camera/CameraTypes.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Gameplay/OneWayPlatform.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"

namespace
{
	/** Actors with this tag are never treated as walls for wall slide and wall jump. */
	const FName NoWallJumpTag(TEXT("NoWallJump"));
}

AMockCharacter::AMockCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Same capsule and mesh offset as the template's BP_ThirdPersonCharacter.
	GetCapsuleComponent()->InitCapsuleSize(35.f, 90.f);

	// Mannequin mesh faces +Y by default; rotate so it faces the actor's forward (+X).
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -89.f), FRotator(0.f, -90.f, 0.f));

	// Facing is driven from C++ (yaw 0 or 180 only).
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;

	// Lock to the X-Z plane at Y = 0.
	Move->SetPlaneConstraintNormal(FVector(0.f, 1.f, 0.f));
	Move->bConstrainToPlane = true;
	Move->bSnapToPlaneAtStart = true;

	// Horizontal movement: top speed 550 cm/s, about 0.1 s to reach it, about 0.07 s to stop.
	Move->MaxWalkSpeed = 550.f;
	Move->MaxAcceleration = 5000.f;
	Move->BrakingDecelerationWalking = 8000.f;
	Move->GroundFriction = 8.f;
	// Keep ground friction from adding to the braking, so the stop time stays about 0.07 s.
	Move->bUseSeparateBrakingFriction = true;
	Move->BrakingFriction = 0.f;

	// Air control.
	Move->AirControl = 0.8f;
	Move->BrakingDecelerationFalling = 1500.f;
}

void AMockCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Start facing follows the spawn rotation (the PlayerStart's yaw): yaw 0 = facing +X (screen right, the direction of travel), yaw 180 = facing -X (screen left).
	FacingDirection = GetActorForwardVector().X < 0.f ? -1.f : 1.f;
	CurrentYaw = FacingDirection > 0.f ? 0.f : 180.f;
	SetActorRotation(FRotator(0.f, CurrentYaw, 0.f));

	GetCharacterMovement()->GravityScale = BaseGravityScale;
	AirJumpsRemaining = MaxAirJumps;
	AirDashesRemaining = MaxAirDashes;
}

void AMockCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}
}

void AMockCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
		{
			Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMockCharacter::OnMove);
			Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &AMockCharacter::OnMoveReleased);
			Input->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AMockCharacter::OnMoveReleased);
		}
		if (JumpAction)
		{
			Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AMockCharacter::OnJumpPressed);
			Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &AMockCharacter::OnJumpReleased);
			Input->BindAction(JumpAction, ETriggerEvent::Canceled, this, &AMockCharacter::OnJumpReleased);
		}
		if (DashAction)
		{
			Input->BindAction(DashAction, ETriggerEvent::Triggered, this, &AMockCharacter::OnDashPressed);
		}
		if (LookAction)
		{
			Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMockCharacter::OnLook);
			Input->BindAction(LookAction, ETriggerEvent::Completed, this, &AMockCharacter::OnLookReleased);
			Input->BindAction(LookAction, ETriggerEvent::Canceled, this, &AMockCharacter::OnLookReleased);
		}
	}
}

void AMockCharacter::OnMove(const FInputActionValue& Value)
{
	MoveInputRaw = Value.Get<float>();
}

void AMockCharacter::OnMoveReleased(const FInputActionValue& Value)
{
	MoveInputRaw = 0.f;
}

void AMockCharacter::OnLook(const FInputActionValue& Value)
{
	LookInputRaw = Value.Get<float>();
}

void AMockCharacter::OnLookReleased(const FInputActionValue& Value)
{
	LookInputRaw = 0.f;
}

bool AMockCharacter::TryDropThrough()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bDashing || !Move->IsMovingOnGround())
	{
		return false;
	}

	AOneWayPlatform* Platform = Cast<AOneWayPlatform>(Move->CurrentFloor.HitResult.GetActor());
	if (!Platform)
	{
		return false;
	}

	// Set the timer before the mode change, so OnMovementModeChanged starts no coyote time.
	DropThroughTimer = DropThroughTime;
	// Ignore the platform from this very frame (the platform's own tick may already have run).
	GetCapsuleComponent()->IgnoreActorWhenMoving(Platform, true);
	Move->SetMovementMode(MOVE_Falling);
	return true;
}

void AMockCharacter::OnJumpPressed(const FInputActionValue& Value)
{
	bJumpHeld = true;

	// A jump pressed during a dash is not dropped: it fires the moment the dash ends.
	if (bDashing)
	{
		bJumpQueuedAfterDash = true;
		return;
	}

	// S + Space (down + jump) on a one-way platform drops through it instead of jumping.
	if (LookInputRaw < -LookInputThreshold && TryDropThrough())
	{
		JumpBufferTimer = 0.f;
		return;
	}

	// Raise the buffer and try at once. If nothing is possible now, UpdateJumpBuffer keeps trying until it runs out.
	JumpBufferTimer = JumpBufferTime;
	UpdateJumpBuffer();
}

void AMockCharacter::UpdateJumpBuffer()
{
	if (JumpBufferTimer > 0.f && TryJump())
	{
		JumpBufferTimer = 0.f;
	}
}

void AMockCharacter::UpdateTimers(float DeltaSeconds)
{
	CoyoteTimer = FMath::Max(0.f, CoyoteTimer - DeltaSeconds);
	JumpBufferTimer = FMath::Max(0.f, JumpBufferTimer - DeltaSeconds);
	WallCoyoteTimer = FMath::Max(0.f, WallCoyoteTimer - DeltaSeconds);
	WallJumpLockTimer = FMath::Max(0.f, WallJumpLockTimer - DeltaSeconds);
	DashBufferTimer = FMath::Max(0.f, DashBufferTimer - DeltaSeconds);
	DropThroughTimer = FMath::Max(0.f, DropThroughTimer - DeltaSeconds);
	if (!bDashing)
	{
		DashCooldownTimer = FMath::Max(0.f, DashCooldownTimer - DeltaSeconds);
	}
}

bool AMockCharacter::SweepCapsuleX(float Direction, float Distance, FHitResult& OutHit) const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	// A slightly smaller capsule, so a wall we are already touching is hit by the sweep rather than overlapped at the start.
	const float Shrink = 1.f;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius - Shrink, HalfHeight - 5.f);

	const FVector Start = GetActorLocation();
	const FVector End = Start + FVector(Direction * (Distance + Shrink), 0.f, 0.f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MockCapsuleSweepX), false, this);
	FCollisionResponseParams ResponseParams;
	Capsule->InitSweepCollisionParams(Params, ResponseParams);

	return GetWorld()->SweepSingleByChannel(OutHit, Start, End, FQuat::Identity, Capsule->GetCollisionObjectType(), Shape, Params, ResponseParams)
		&& !OutHit.bStartPenetrating;
}

bool AMockCharacter::SweepForWall(float Direction, FHitResult& OutHit) const
{
	if (!SweepCapsuleX(Direction, WallCheckDistance, OutHit))
	{
		return false;
	}

	// A wall: nearly vertical (|normal Z| < 0.3) and facing back at us.
	const FVector Normal = OutHit.ImpactNormal;
	if (FMath::Abs(Normal.Z) >= 0.3f || Normal.X * Direction >= 0.f)
	{
		return false;
	}

	const AActor* HitActor = OutHit.GetActor();
	return !(HitActor && HitActor->ActorHasTag(NoWallJumpTag));
}

void AMockCharacter::UpdateWallCheck()
{
	WallSide = 0.f;

	// Walls are only looked for in the air.
	if (!GetCharacterMovement()->IsFalling())
	{
		return;
	}

	FHitResult HitPlus;
	FHitResult HitMinus;
	const bool bWallPlus = SweepForWall(1.f, HitPlus);
	const bool bWallMinus = SweepForWall(-1.f, HitMinus);

	if (bWallPlus && bWallMinus)
	{
		// Walls on both sides: take the one being pushed toward, else the one being faced.
		const float Preferred = MoveDirection != 0.f ? MoveDirection : FacingDirection;
		WallSide = Preferred > 0.f ? 1.f : -1.f;
	}
	else if (bWallPlus)
	{
		WallSide = 1.f;
	}
	else if (bWallMinus)
	{
		WallSide = -1.f;
	}

	if (bShowDebug)
	{
		const FVector Center = GetActorLocation();
		const float Reach = GetCapsuleComponent()->GetScaledCapsuleRadius() + WallCheckDistance;
		DrawDebugLine(GetWorld(), Center, Center + FVector(Reach, 0.f, 0.f), bWallPlus ? FColor::Green : FColor::Red, false, -1.f, 0, 2.f);
		DrawDebugLine(GetWorld(), Center, Center - FVector(Reach, 0.f, 0.f), bWallMinus ? FColor::Green : FColor::Red, false, -1.f, 0, 2.f);
	}
}

void AMockCharacter::UpdateWallSlide()
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();

	// Slide: in the air, not rising, against a wall, pushing toward it (and not in the wall jump input lock).
	const bool bSlideNow = Move->IsFalling()
		&& Move->Velocity.Z <= 0.f
		&& WallSide != 0.f
		&& MoveDirection == WallSide
		&& WallJumpLockTimer <= 0.f;

	if (bSlideNow)
	{
		// A wall slide restores the air dashes.
		AirDashesRemaining = MaxAirDashes;
		LastWallSide = WallSide;
		// The model faces the wall while sliding.
		FacingDirection = WallSide;
	}
	else if (bWallSliding)
	{
		// The slide just ended (not by a wall jump, which clears bWallSliding itself): a wall jump is still allowed briefly.
		WallCoyoteTimer = WallCoyoteTime;
	}

	bWallSliding = bSlideNow;
}

void AMockCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	const UCharacterMovementComponent* Move = GetCharacterMovement();

	// Coyote time starts only when walking off a ledge, not when the fall comes from a jump or a drop through a one-way platform.
	if (PrevMovementMode == MOVE_Walking && Move->MovementMode == MOVE_Falling && !bJumpLaunchPending && DropThroughTimer <= 0.f)
	{
		CoyoteTimer = CoyoteTime;
	}
	else if (Move->MovementMode == MOVE_Walking)
	{
		// Landed.
		CoyoteTimer = 0.f;
		AirJumpsRemaining = MaxAirJumps;
		AirDashesRemaining = MaxAirDashes;
		WallCoyoteTimer = 0.f;
		bWallSliding = false;
	}
}

void AMockCharacter::OnJumpReleased(const FInputActionValue& Value)
{
	// The cut itself happens in UpdateJumpCut, after the launch has been applied to the velocity.
	bJumpHeld = false;
}

bool AMockCharacter::TryJump()
{
	// Jump priority (spec), checked top to bottom.
	// A launch already waiting to be applied counts as having jumped this frame. No jump during a dash.
	if (bJumpLaunchPending || bDashing)
	{
		return false;
	}

	// 1. On the ground, or in coyote time -> normal jump.
	if (GetCharacterMovement()->IsMovingOnGround() || CoyoteTimer > 0.f)
	{
		CoyoteTimer = 0.f;
		LaunchJump(JumpHeight);
		return true;
	}

	// 2. A wall is detected (input direction does not matter), or the wall coyote time is running -> wall jump.
	if (WallSide != 0.f || WallCoyoteTimer > 0.f)
	{
		const float AwayFromWall = WallSide != 0.f ? -WallSide : -LastWallSide;
		StartJumpLaunch(FVector(AwayFromWall * WallJumpVelocityX, 0.f, WallJumpVelocityZ), true);

		bWallSliding = false;
		WallCoyoteTimer = 0.f;
		WallJumpLockTimer = WallJumpInputLockTime;
		WallJumpDirection = AwayFromWall;
		// The model faces away from the wall.
		FacingDirection = AwayFromWall;
		// A wall jump restores the air jumps; the same wall may be climbed again and again.
		AirJumpsRemaining = MaxAirJumps;
		return true;
	}

	// 3. Air jumps left -> double jump at once (does not wait for landing). Also usable after walking off a ledge.
	if (AirJumpsRemaining > 0)
	{
		--AirJumpsRemaining;
		LaunchJump(DoubleJumpHeight);
		return true;
	}

	// None possible -> keep the buffer and wait.
	return false;
}

void AMockCharacter::OnDashPressed(const FInputActionValue& Value)
{
	// Raise the dash buffer and try at once; during the cooldown the buffer keeps trying.
	DashBufferTimer = DashBufferTime;
	UpdateDashBuffer();
}

void AMockCharacter::UpdateDashBuffer()
{
	if (DashBufferTimer > 0.f && TryDash())
	{
		DashBufferTimer = 0.f;
	}
}

bool AMockCharacter::TryDash()
{
	if (bDashing || DashCooldownTimer > 0.f || bJumpLaunchPending)
	{
		return false;
	}

	UCharacterMovementComponent* Move = GetCharacterMovement();

	// A dash started on the ground does not use an air dash.
	if (!Move->IsMovingOnGround())
	{
		if (AirDashesRemaining <= 0)
		{
			return false;
		}
		--AirDashesRemaining;
	}

	// Dash the way the model faces; from a wall slide, away from the wall.
	const float Direction = bWallSliding ? -WallSide : FacingDirection;

	bDashing = true;
	DashTimer = DashDuration;
	DashDirection = Direction;
	FacingDirection = Direction;

	// A dash cancels the wall and jump states. Leaving a ledge during the dash gives no coyote time.
	bWallSliding = false;
	WallCoyoteTimer = 0.f;
	WallJumpLockTimer = 0.f;
	CoyoteTimer = 0.f;
	bCanCutJump = false;
	bTrackingJump = false;

	// Flying mode: no gravity and no floor logic; the velocity is overwritten every tick in UpdateDash.
	Move->SetMovementMode(MOVE_Flying);
	Move->Velocity = FVector(Direction * DashDistance / DashDuration, 0.f, 0.f);
	return true;
}

void AMockCharacter::UpdateDash(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float DashSpeed = DashDistance / FMath::Max(DashDuration, KINDA_SMALL_NUMBER);

	if (DashTimer <= 0.f)
	{
		EndDash();
		return;
	}

	// Hitting a wall ends the dash on the spot.
	FHitResult Hit;
	if (SweepCapsuleX(DashDirection, DashSpeed * DeltaSeconds, Hit) && FMath::Abs(Hit.ImpactNormal.Z) < 0.3f)
	{
		EndDash();
		return;
	}

	// On the last frame move only the time that is left, so the dash covers exactly DashDistance.
	const float Fraction = DeltaSeconds > 0.f ? FMath::Min(1.f, DashTimer / DeltaSeconds) : 1.f;
	Move->Velocity = FVector(DashDirection * DashSpeed * Fraction, 0.f, 0.f);

	// The animation blueprint (ABP_Unarmed) plays Walk/Run only while there is input acceleration,
	// so feed input along the dash. The speed stays the dash speed: the movement component does not
	// accelerate past a speed it is already above. Skipped on the short last frame to keep the distance exact.
	if (Fraction >= 1.f)
	{
		AddMovementInput(FVector::ForwardVector, DashDirection);
	}
	FacingDirection = DashDirection;
	DashTimer -= DeltaSeconds;
}

void AMockCharacter::EndDash()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();

	bDashing = false;
	DashTimer = 0.f;
	DashCooldownTimer = DashCooldown;

	// Slow down to the walking top speed. No vertical speed is carried out of the dash.
	const float ExitSpeed = FMath::Min(DashDistance / FMath::Max(DashDuration, KINDA_SMALL_NUMBER), Move->MaxWalkSpeed);
	Move->Velocity = FVector(DashDirection * ExitSpeed, 0.f, 0.f);

	// Back on the ground if there is floor under us, else falling (no coyote time either way).
	FFindFloorResult Floor;
	Move->FindFloor(GetActorLocation(), Floor, false);
	Move->SetMovementMode(Floor.IsWalkableFloor() ? MOVE_Walking : MOVE_Falling);

	// A jump pressed during the dash fires now, by the normal jump priority.
	if (bJumpQueuedAfterDash)
	{
		bJumpQueuedAfterDash = false;
		JumpBufferTimer = JumpBufferTime;
		UpdateJumpBuffer();
	}
}

float AMockCharacter::GetBaseGravity() const
{
	return FMath::Abs(GetWorld()->GetGravityZ()) * BaseGravityScale;
}

void AMockCharacter::LaunchJump(float Height)
{
	// v = sqrt(2 * g * h): the jump reaches Height whatever the gravity is set to.
	const float LaunchSpeed = FMath::Sqrt(2.f * GetBaseGravity() * Height);
	StartJumpLaunch(FVector(0.f, 0.f, LaunchSpeed), false);
}

void AMockCharacter::StartJumpLaunch(const FVector& LaunchVelocity, bool bXYOverride)
{
	bJumpLaunchPending = true;
	LaunchCharacter(LaunchVelocity, bXYOverride, true);

	// The variable jump applies to every jump (normal, double, wall), once each.
	bCanCutJump = true;

	bTrackingJump = true;
	JumpStartZ = GetActorLocation().Z;
	JumpPeakZ = JumpStartZ;
}

void AMockCharacter::UpdateJumpCut()
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();

	// LaunchCharacter takes effect on the movement component's next update. Wait until it has.
	if (!Move->PendingLaunchVelocity.IsZero())
	{
		return;
	}
	bJumpLaunchPending = false;

	if (bCanCutJump)
	{
		if (Move->Velocity.Z <= 0.f)
		{
			bCanCutJump = false;
		}
		else if (!bJumpHeld)
		{
			GetCharacterMovement()->Velocity.Z *= JumpCutMultiplier;
			bCanCutJump = false;
		}
	}

	if (bTrackingJump)
	{
		JumpPeakZ = FMath::Max(JumpPeakZ, GetActorLocation().Z);
		if (Move->Velocity.Z <= 0.f)
		{
			LastJumpHeight = JumpPeakZ - JumpStartZ;
			bTrackingJump = false;
		}
	}
}

void AMockCharacter::UpdateGravity()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();

	// Stronger gravity on the way down, except during a wall slide.
	const bool bFalling = Move->IsFalling() && Move->Velocity.Z < 0.f && !bWallSliding;
	Move->GravityScale = bFalling ? BaseGravityScale * FallGravityMultiplier : BaseGravityScale;

	// Fall speed cap (much lower while wall sliding).
	const float FallCap = bWallSliding ? WallSlideMaxFallSpeed : MaxFallSpeed;
	if (Move->Velocity.Z < -FallCap)
	{
		Move->Velocity.Z = -FallCap;
	}
}

void AMockCharacter::UpdateMoveState()
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bDashing)
	{
		MoveState = EMoveState::Dash;
	}
	else if (Move->IsMovingOnGround() && Move->PendingLaunchVelocity.IsZero())
	{
		MoveState = EMoveState::Grounded;
	}
	else if (bWallSliding)
	{
		MoveState = EMoveState::WallSlide;
	}
	else
	{
		MoveState = Move->Velocity.Z > 0.f || Move->PendingLaunchVelocity.Z > 0.f ? EMoveState::Rising : EMoveState::Falling;
	}
}

void AMockCharacter::DrawDebug() const
{
	if (!bShowDebug || !GEngine)
	{
		return;
	}

	const FVector Velocity = GetCharacterMovement()->Velocity;
	const FString Text = FString::Printf(
		TEXT("[MockCharacter]\nState: %s\nVelocity: X %.0f  Z %.0f cm/s\nGravityScale: %.2f\nLast jump height: %.0f cm\nCoyote: %.2f s\nJump buffer: %.2f s\nAir jumps: %d / %d\nWall: %s  wall coyote: %.2f s  input lock: %.2f s\nAir dashes: %d / %d  dash cooldown: %.2f s  dash buffer: %.2f s\nLook: %.2f  drop through: %.2f s"),
		*StaticEnum<EMoveState>()->GetNameStringByValue(static_cast<int64>(MoveState)),
		Velocity.X, Velocity.Z,
		GetCharacterMovement()->GravityScale,
		LastJumpHeight,
		CoyoteTimer,
		JumpBufferTimer,
		AirJumpsRemaining, MaxAirJumps,
		WallSide > 0.f ? TEXT("+X") : (WallSide < 0.f ? TEXT("-X") : TEXT("none")),
		WallCoyoteTimer,
		WallJumpLockTimer,
		AirDashesRemaining, MaxAirDashes,
		DashCooldownTimer,
		DashBufferTimer,
		LookInputRaw,
		DropThroughTimer);

	// A fixed key with zero duration replaces the same message every frame.
	GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.f, FColor::Green, Text);
}

void AMockCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The stick tilt does not change the speed: past the deadzone it counts as full input.
	// IA_Move +1 = screen right = world +X (the camera looks from +Y toward -Y).
	MoveDirection = FMath::Abs(MoveInputRaw) > InputDeadzone ? FMath::Sign(MoveInputRaw) : 0.f;

	UpdateTimers(DeltaSeconds);

	if (bDashing)
	{
		// During a dash horizontal input is ignored and the velocity is driven by the dash. It may end here.
		UpdateDash(DeltaSeconds);
	}
	else
	{
		UpdateWallCheck();

		if (WallJumpLockTimer > 0.f)
		{
			// Right after a wall jump the input is ignored: keep pushing away from the wall so the jump keeps its push.
			AddMovementInput(FVector::ForwardVector, WallJumpDirection);
			FacingDirection = WallJumpDirection;
		}
		else if (MoveDirection != 0.f)
		{
			// The move direction switches at once; only the model's turn is interpolated.
			AddMovementInput(FVector::ForwardVector, MoveDirection);
			FacingDirection = MoveDirection;
		}

		UpdateWallSlide();
		UpdateDashBuffer();
		if (bDashing)
		{
			// A buffered dash started in this tick: count this frame too, so every dash covers the same distance.
			UpdateDash(DeltaSeconds);
		}
	}

	UpdateFacing(DeltaSeconds);

	if (!bDashing)
	{
		UpdateJumpCut();
		UpdateJumpBuffer();
		UpdateGravity();
	}

	UpdateMoveState();
	DrawDebug();
}

void AMockCharacter::UpdateFacing(float DeltaSeconds)
{
	// +X = 0, -X = 180. Staying inside [0, 180] means every turn passes +90 (facing the camera at +Y).
	const float TargetYaw = FacingDirection > 0.f ? 0.f : 180.f;
	const float TurnSpeed = 180.f / FMath::Max(TurnDuration, KINDA_SMALL_NUMBER);
	CurrentYaw = FMath::FInterpConstantTo(CurrentYaw, TargetYaw, DeltaSeconds, TurnSpeed);
	SetActorRotation(FRotator(0.f, CurrentYaw, 0.f));
}

void AMockCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	// TEMPORARY side view for steps 1-7. Replaced by ASideScrollCamera in step 8 (the game mode will set it as the view target).
	// Same framing as the spec's base settings: distance 1200, height +100, pitch -5, FOV 50. No follow lag or look-ahead.
	// The camera sits at +Y and looks toward -Y (yaw -90), so +X shows as screen right.
	const FRotator ViewRotation(-5.f, -90.f, 0.f);
	const FVector Focus = GetActorLocation() + FVector(0.f, 0.f, 100.f);
	OutResult.Location = Focus - ViewRotation.Vector() * 1200.f;
	OutResult.Rotation = ViewRotation;
	OutResult.FOV = 50.f;
}
