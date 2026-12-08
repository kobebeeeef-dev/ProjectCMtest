#include "Camera/SideScrollCamera.h"

#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/MockCharacter.h"

ASideScrollCamera::ASideScrollCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the character has moved this frame.
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	SetRootComponent(Camera);
	Camera->ProjectionMode = ECameraProjectionMode::Perspective;
	Camera->bConstrainAspectRatio = false;
}

void ASideScrollCamera::SetTarget(AMockCharacter* Character)
{
	Target = Character;
	CurrentParams = BaseParams;
	if (!Character)
	{
		return;
	}

	const FVector Location = Character->GetActorLocation();
	TrackedX = Location.X;
	TrackedZ = Location.Z;
	LookAheadX = Character->GetFacingDirection() * CurrentParams.LookAhead;
	LookOffset = LookBlendFrom = LookBlendTo = 0.f;
	LookBlendElapsed = LookBlendTime;
	ApplyView();
}

float ASideScrollCamera::GetHalfViewHeight(const FSideCameraParams& Params) const
{
	float Aspect = 16.f / 9.f;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Size;
		GEngine->GameViewport->GetViewportSize(Size);
		if (Size.X > 0.f && Size.Y > 0.f)
		{
			Aspect = Size.X / Size.Y;
		}
	}
	const float HalfHorizontal = FMath::DegreesToRadians(Params.FOV * 0.5f);
	return Params.Distance * FMath::Tan(HalfHorizontal) / Aspect;
}

void ASideScrollCamera::UpdateLookOffset(float DeltaSeconds)
{
	const AMockCharacter* Character = Target.Get();

	// The camera moves only after the look key has been held for LookCameraDelay.
	float Wanted = 0.f;
	if (Character && Character->GetLookDirection() != 0.f && Character->GetLookHeldTime() >= LookCameraDelay)
	{
		Wanted = Character->GetLookDirection() > 0.f ? LookUpOffset : LookDownOffset;
	}

	// A new goal restarts the ease from where the offset is now.
	if (Wanted != LookBlendTo)
	{
		LookBlendFrom = LookOffset;
		LookBlendTo = Wanted;
		LookBlendElapsed = 0.f;
	}

	LookBlendElapsed = FMath::Min(LookBlendElapsed + DeltaSeconds, LookBlendTime);
	const float Alpha = FMath::InterpEaseInOut(0.f, 1.f, LookBlendElapsed / LookBlendTime, 2.f);
	LookOffset = FMath::Lerp(LookBlendFrom, LookBlendTo, Alpha);
}

void ASideScrollCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AMockCharacter* Character = Target.Get();
	if (!Character)
	{
		return;
	}

	const FVector Location = Character->GetActorLocation();

	// Horizontal: follow X with a little lag.
	TrackedX = FMath::FInterpTo(TrackedX, Location.X, DeltaSeconds, FollowSpeedX);

	// Look-ahead: toward the facing side, crossing over in LookAheadSwitchTime after a turn.
	const float LookAheadGoal = Character->GetFacingDirection() * CurrentParams.LookAhead;
	const float LookAheadSpeed = 2.f * CurrentParams.LookAhead / LookAheadSwitchTime;
	LookAheadX = FMath::FInterpConstantTo(LookAheadX, LookAheadGoal, DeltaSeconds, LookAheadSpeed);

	// Vertical: follow Z only on the ground, so jumps do not shake the view.
	if (Character->GetCharacterMovement()->IsMovingOnGround())
	{
		TrackedZ = FMath::FInterpTo(TrackedZ, Location.Z, DeltaSeconds, FollowSpeedZ);
	}

	// Exception, in the air too: keep the character out of the top and bottom ScreenEdgeMargin of the screen.
	// The character's height on screen is its Z relative to the focus point; the margin line sits at
	// (1 - 2 * margin) of the half view height from the center (half way to the edge for a 25% margin).
	const float Limit = GetHalfViewHeight(CurrentParams) * (1.f - 2.f * ScreenEdgeMargin);
	const float FromFocus = Location.Z - (TrackedZ + CurrentParams.HeightOffset);
	if (FromFocus > Limit)
	{
		TrackedZ += FromFocus - Limit;
	}
	else if (FromFocus < -Limit)
	{
		TrackedZ += FromFocus + Limit;
	}

	UpdateLookOffset(DeltaSeconds);
	ApplyView();
}

void ASideScrollCamera::ApplyView()
{
	// Base view direction is -Y (yaw -90), so +X shows as screen right.
	const FRotator ViewRotation(CurrentParams.Pitch, -90.f + CurrentParams.YawOffset, 0.f);
	const FVector Focus(TrackedX + LookAheadX, 0.f, TrackedZ + CurrentParams.HeightOffset + LookOffset);

	SetActorLocationAndRotation(Focus - ViewRotation.Vector() * CurrentParams.Distance, ViewRotation);
	Camera->SetFieldOfView(CurrentParams.FOV);
}
