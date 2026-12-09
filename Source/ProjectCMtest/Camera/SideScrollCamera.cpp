#include "Camera/SideScrollCamera.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraZone.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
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
	ActiveZones.Reset();
	CurrentZone = nullptr;
	LockWeight = 0.f;
	if (!Character)
	{
		return;
	}

	const FVector Location = Character->GetActorLocation();
	// Start in the right zone's framing at once.
	UpdateZones(0.f, Location, true);
	TrackedXY = FVector(Location.X, Location.Y, 0.f);
	TrackedZ = Location.Z;
	ViewLaneYaw = Character->GetViewLaneYaw();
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

ACameraZone* ASideScrollCamera::PickZone() const
{
	ACameraZone* Best = nullptr;
	for (const TWeakObjectPtr<ACameraZone>& Zone : ActiveZones)
	{
		// ">=" so that on a tie the zone entered later (further down the list) wins.
		if (Zone.IsValid() && (!Best || Zone->GetPriority() >= Best->GetPriority()))
		{
			Best = Zone.Get();
		}
	}
	return Best;
}

void ASideScrollCamera::UpdateZones(float DeltaSeconds, const FVector& PlayerLocation, bool bSnap)
{
	// Which zones is the player in? Keep the entry order: drop the ones left, append the ones just entered.
	ActiveZones.RemoveAll([&PlayerLocation](const TWeakObjectPtr<ACameraZone>& Zone)
	{
		return !Zone.IsValid() || !Zone->ContainsPoint(PlayerLocation);
	});
	for (TActorIterator<ACameraZone> It(GetWorld()); It; ++It)
	{
		if (It->ContainsPoint(PlayerLocation) && !ActiveZones.Contains(*It))
		{
			ActiveZones.Add(*It);
		}
	}

	// A different zone (or none) takes over: blend from wherever the camera is now.
	ACameraZone* Best = PickZone();
	ACameraZone* Previous = CurrentZone.Get();
	if (Best != Previous)
	{
		// Into a zone: its BlendTime. Out of all zones: the BlendTime of the zone just left.
		BlendDuration = Best ? Best->GetBlendTime() : (Previous ? Previous->GetBlendTime() : 0.f);
		BlendFromParams = CurrentParams;
		BlendFromLockWeight = LockWeight;
		BlendFromFixedPoint = FixedPoint;
		BlendElapsed = 0.f;
		CurrentZone = Best;
	}

	const FSideCameraParams& ToParams = Best ? Best->GetParams() : BaseParams;
	const float ToLockWeight = Best && Best->IsPositionLocked() ? 1.f : 0.f;
	const FVector ToFixedPoint = ToLockWeight > 0.f ? Best->GetFixedViewPoint() : BlendFromFixedPoint;
	if (BlendFromLockWeight <= 0.f)
	{
		// Was not looking at a fixed point, so there is no old point to move from.
		BlendFromFixedPoint = ToFixedPoint;
	}

	BlendElapsed += DeltaSeconds;
	float Alpha = 1.f;
	if (!bSnap && BlendDuration > 0.f && BlendElapsed < BlendDuration)
	{
		Alpha = FMath::InterpEaseInOut(0.f, 1.f, BlendElapsed / BlendDuration, 2.f);
	}

	CurrentParams = FSideCameraParams::Lerp(BlendFromParams, ToParams, Alpha);
	LockWeight = FMath::Lerp(BlendFromLockWeight, ToLockWeight, Alpha);
	FixedPoint = FMath::Lerp(BlendFromFixedPoint, ToFixedPoint, Alpha);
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

	UpdateZones(DeltaSeconds, Location, false);

	// The lane the view is built from; during a corner turn this swings round with the character.
	ViewLaneYaw = Character->GetViewLaneYaw();

	// Horizontal: follow the position with a little lag. This keeps running inside a locked zone, so leaving it blends back smoothly.
	// Along the lane only the lag shows; across it the character stays on the lane plane, except for the short walk to a corner's pivot.
	TrackedXY = FMath::VInterpTo(TrackedXY, FVector(Location.X, Location.Y, 0.f), DeltaSeconds, FollowSpeedX);

	// Look-ahead: toward the facing side, crossing over in LookAheadSwitchTime after a turn.
	const float LookAheadGoal = Character->GetFacingDirection() * CurrentParams.LookAhead;
	const float LookAheadSpeed = 2.f * FMath::Max(CurrentParams.LookAhead, BaseParams.LookAhead) / LookAheadSwitchTime;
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
	DrawDebug();
}

void ASideScrollCamera::DrawDebug() const
{
	if (!bShowDebug || !GEngine)
	{
		return;
	}

	const ACameraZone* Zone = CurrentZone.Get();
	FString InZones;
	for (const TWeakObjectPtr<ACameraZone>& Active : ActiveZones)
	{
		if (Active.IsValid())
		{
			InZones += InZones.IsEmpty() ? Active->GetActorNameOrLabel() : TEXT(", ") + Active->GetActorNameOrLabel();
		}
	}

	const FString Text = FString::Printf(
		TEXT("[SideScrollCamera]\nLane yaw: %.1f\nZone: %s (priority %d)\nIn zones: %s\nBlend: %.2f / %.2f s  lock %.2f\nDistance %.0f  height %.0f  pitch %.1f  yaw %.1f  FOV %.1f  look-ahead %.0f  look offset %.0f"),
		ViewLaneYaw,
		Zone ? *Zone->GetActorNameOrLabel() : TEXT("none (base)"),
		Zone ? Zone->GetPriority() : 0,
		InZones.IsEmpty() ? TEXT("-") : *InZones,
		FMath::Min(BlendElapsed, BlendDuration), BlendDuration, LockWeight,
		CurrentParams.Distance, CurrentParams.HeightOffset, CurrentParams.Pitch, CurrentParams.YawOffset, CurrentParams.FOV,
		LookAheadX, LookOffset);

	// A fixed key with zero duration replaces the same message every frame.
	GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), 0.f, FColor::Cyan, Text);
}

void ASideScrollCamera::ApplyView()
{
	// The view looks at the lane from its camera side: yaw = lane yaw - 90, so the lane's right shows as screen right.
	// On the start lane (right = +X) that is yaw -90, looking toward -Y.
	const FRotator ViewRotation(CurrentParams.Pitch, ViewLaneYaw - 90.f + CurrentParams.YawOffset, 0.f);
	const FVector ViewRight = FRotator(0.f, ViewLaneYaw, 0.f).Vector();
	const FVector FollowFocus = TrackedXY + ViewRight * LookAheadX + FVector(0.f, 0.f, TrackedZ + CurrentParams.HeightOffset + LookOffset);
	// A locked zone looks at its fixed point instead (blended in and out with the zone).
	const FVector Focus = FMath::Lerp(FollowFocus, FixedPoint, LockWeight);

	SetActorLocationAndRotation(Focus - ViewRotation.Vector() * CurrentParams.Distance, ViewRotation);
	Camera->SetFieldOfView(CurrentParams.FOV);
}
