#include "Player/MockCharacter.h"

#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"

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

void AMockCharacter::OnJumpPressed(const FInputActionValue& Value)
{
	bJumpHeld = true;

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
}

void AMockCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	const UCharacterMovementComponent* Move = GetCharacterMovement();

	// Coyote time starts only when walking off a ledge, not when the fall comes from a jump.
	if (PrevMovementMode == MOVE_Walking && Move->MovementMode == MOVE_Falling && !bJumpLaunchPending)
	{
		CoyoteTimer = CoyoteTime;
	}
	else if (Move->MovementMode == MOVE_Walking)
	{
		// Landed.
		CoyoteTimer = 0.f;
		AirJumpsRemaining = MaxAirJumps;
	}
}

void AMockCharacter::OnJumpReleased(const FInputActionValue& Value)
{
	// The cut itself happens in UpdateJumpCut, after the launch has been applied to the velocity.
	bJumpHeld = false;
}

bool AMockCharacter::TryJump()
{
	// Jump priority (spec), checked top to bottom. Wall jump (step 5) goes between 1 and 3.
	// A launch already waiting to be applied counts as having jumped this frame.
	if (bJumpLaunchPending)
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

float AMockCharacter::GetBaseGravity() const
{
	return FMath::Abs(GetWorld()->GetGravityZ()) * BaseGravityScale;
}

void AMockCharacter::LaunchJump(float Height)
{
	// v = sqrt(2 * g * h): the jump reaches Height whatever the gravity is set to.
	const float LaunchSpeed = FMath::Sqrt(2.f * GetBaseGravity() * Height);
	bJumpLaunchPending = true;
	LaunchCharacter(FVector(0.f, 0.f, LaunchSpeed), false, true);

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

	// Stronger gravity on the way down (wall slide is excluded from step 5).
	const bool bFalling = Move->IsFalling() && Move->Velocity.Z < 0.f;
	Move->GravityScale = bFalling ? BaseGravityScale * FallGravityMultiplier : BaseGravityScale;

	// Fall speed cap.
	if (Move->Velocity.Z < -MaxFallSpeed)
	{
		Move->Velocity.Z = -MaxFallSpeed;
	}
}

void AMockCharacter::UpdateMoveState()
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move->IsMovingOnGround() && Move->PendingLaunchVelocity.IsZero())
	{
		MoveState = EMoveState::Grounded;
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
		TEXT("[MockCharacter]\nState: %s\nVelocity: X %.0f  Z %.0f cm/s\nGravityScale: %.2f\nLast jump height: %.0f cm\nCoyote: %.2f s\nJump buffer: %.2f s\nAir jumps: %d / %d"),
		*StaticEnum<EMoveState>()->GetNameStringByValue(static_cast<int64>(MoveState)),
		Velocity.X, Velocity.Z,
		GetCharacterMovement()->GravityScale,
		LastJumpHeight,
		CoyoteTimer,
		JumpBufferTimer,
		AirJumpsRemaining, MaxAirJumps);

	// A fixed key with zero duration replaces the same message every frame.
	GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.f, FColor::Green, Text);
}

void AMockCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The stick tilt does not change the speed: past the deadzone it counts as full input.
	// IA_Move +1 = screen right = world +X (the camera looks from +Y toward -Y).
	MoveDirection = FMath::Abs(MoveInputRaw) > InputDeadzone ? FMath::Sign(MoveInputRaw) : 0.f;

	if (MoveDirection != 0.f)
	{
		// The move direction switches at once; only the model's turn is interpolated.
		AddMovementInput(FVector::ForwardVector, MoveDirection);
		FacingDirection = MoveDirection;
	}

	UpdateFacing(DeltaSeconds);
	UpdateTimers(DeltaSeconds);
	UpdateJumpCut();
	UpdateJumpBuffer();
	UpdateGravity();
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
