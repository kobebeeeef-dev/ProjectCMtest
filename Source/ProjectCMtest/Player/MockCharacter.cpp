#include "Player/MockCharacter.h"

#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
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
