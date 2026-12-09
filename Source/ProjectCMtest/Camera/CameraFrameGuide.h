#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "Debug/DebugDrawComponent.h"
#include "GameFramework/Actor.h"
#include "CameraFrameGuide.generated.h"

class APlayerStart;
class ASideScrollCamera;

/** Draws a fixed set of world-space lines (editor and, optionally, game). */
UCLASS(ClassGroup=(Debug))
class PROJECTCMTEST_API UCameraFrameLinesComponent : public UDebugDrawComponent
{
	GENERATED_BODY()

public:
	struct FLine
	{
		FVector Start;
		FVector End;
		FColor Color;
	};

	UCameraFrameLinesComponent();

	/** Replaces the lines (world space) and redraws. */
	void SetLines(TArray<FLine>&& InLines, float InThickness);

protected:
	virtual FDebugRenderSceneProxy* CreateDebugSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	TArray<FLine> Lines;
	float Thickness = 4.f;
};

/**
 * Editor guide: shows what the side camera sees at the moment play starts.
 * It takes the Player Start's position and facing, puts the camera where ASideScrollCamera would
 * (base framing: distance, height offset, pitch, yaw offset, FOV, look-ahead), and draws:
 *  - the frame where the view meets the play plane (Y = 0), in yellow
 *  - the top/bottom ScreenEdgeMargin lines (the camera follows Z in the air past these), in orange
 *  - the focus point, as a small cross
 *  - optional extra frames at other depths (foreground +Y, background -Y), in grey
 * Camera zones are not taken into account. It follows the Player Start when you move it.
 */
UCLASS()
class PROJECTCMTEST_API ACameraFrameGuide : public AActor
{
	GENERATED_BODY()

public:
	ACameraFrameGuide();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	/** Recomputes the frame now. */
	UFUNCTION(CallInEditor, Category="CameraFrameGuide")
	void Refresh();

protected:
	UPROPERTY(VisibleAnywhere, Category="CameraFrameGuide")
	TObjectPtr<UCameraFrameLinesComponent> Lines;

	/** The Player Start to frame. Empty = the first Player Start in the level. */
	UPROPERTY(EditInstanceOnly, Category="CameraFrameGuide")
	TObjectPtr<APlayerStart> PlayerStart;

	/** Camera whose base framing is used. Defaults to BP_SideScrollCamera. */
	UPROPERTY(EditAnywhere, Category="CameraFrameGuide")
	TSubclassOf<ASideScrollCamera> CameraClass;

	/** Screen width / height assumed for the frame. 16:9 by default; the real PIE window may differ. */
	UPROPERTY(EditAnywhere, Category="CameraFrameGuide", meta=(ClampMin="0.1"))
	float AspectRatio = 16.f / 9.f;

	/** Also draw the frame at these depths (world Y). + = foreground (camera side), - = background. */
	UPROPERTY(EditAnywhere, Category="CameraFrameGuide")
	TArray<float> ExtraPlaneY;

	UPROPERTY(EditAnywhere, Category="CameraFrameGuide")
	bool bShowScreenEdgeMargin = true;

	/** Keep the guide visible during play too. */
	UPROPERTY(EditAnywhere, Category="CameraFrameGuide")
	bool bShowInGame = false;

	UPROPERTY(EditAnywhere, Category="CameraFrameGuide", meta=(ClampMin="0.0", Units="cm"))
	float LineThickness = 4.f;

private:
	APlayerStart* FindPlayerStart() const;

	/** Player Start transform the lines were built for, to rebuild when it moves. */
	FTransform BuiltForTransform;
	bool bBuilt = false;
};
