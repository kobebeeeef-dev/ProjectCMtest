#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MockCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * 2.5D side-scrolling character for the mock.
 * Moves only on the X-Z plane (Y = 0). +Z is up. The camera sits at +Y looking toward -Y,
 * so +X shows as screen right. The stage runs toward +X (screen right).
 * All logic lives here; tuning values are exposed to the Blueprint child (BP_MockCharacter).
 */
UCLASS()
class PROJECTCMTEST_API AMockCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AMockCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	/** +1 = facing +X (screen right, the direction of travel), -1 = facing -X (screen left). */
	UFUNCTION(BlueprintPure, Category="Mock")
	float GetFacingDirection() const { return FacingDirection; }

	/** Horizontal input after the deadzone, in world X: -1, 0 or +1. */
	UFUNCTION(BlueprintPure, Category="Mock")
	float GetMoveDirection() const { return MoveDirection; }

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

	// ---- Tuning ----

	/** Stick input above this absolute value counts as full left/right (-1 / +1). Below it counts as 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Movement", meta=(ClampMin="0.0", ClampMax="0.95"))
	float InputDeadzone = 0.2f;

	/** Seconds for the model to turn 180 degrees. The turn passes through the camera side (+Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning|Movement", meta=(ClampMin="0.01", Units="s"))
	float TurnDuration = 0.1f;

private:
	void OnMove(const FInputActionValue& Value);
	void OnMoveReleased(const FInputActionValue& Value);

	void UpdateFacing(float DeltaSeconds);

	/** Raw value of IA_Move. */
	float MoveInputRaw = 0.f;

	/** MoveInputRaw after the deadzone, in world X: -1, 0 or +1. */
	float MoveDirection = 0.f;

	float FacingDirection = 1.f;

	/** Model yaw. Kept in [0, 180] so the turn always passes through +90 (facing the camera). */
	float CurrentYaw = 0.f;
};
