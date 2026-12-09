#pragma once

#include "CoreMinimal.h"
#include "SideCameraParams.generated.h"

/** Framing of the side-scrolling camera. The base settings use these defaults; camera zones (step 9) override them. */
USTRUCT(BlueprintType)
struct PROJECTCMTEST_API FSideCameraParams
{
	GENERATED_BODY()

	/** Distance from the focus point to the camera, along the view direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="100.0", Units="cm"))
	float Distance = 1200.f;

	/** Focus point height above the followed Z (the character's capsule center). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(Units="cm"))
	float HeightOffset = 100.f;

	/** View pitch. Negative looks slightly down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="-89.0", ClampMax="89.0", Units="deg"))
	float Pitch = -5.f;

	/** Added to the base yaw (-90, looking toward -Y). Keep 0 where jumps are required. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="-30.0", ClampMax="30.0", Units="deg"))
	float YawOffset = 0.f;

	/** Horizontal field of view. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="5.0", ClampMax="170.0", Units="deg"))
	float FOV = 50.f;

	/** The focus point is shifted this far toward the side the character faces, so more of the way ahead is visible. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="0.0", Units="cm"))
	float LookAhead = 150.f;

	/** Field by field blend: Alpha 0 = A, 1 = B. */
	static FSideCameraParams Lerp(const FSideCameraParams& A, const FSideCameraParams& B, float Alpha)
	{
		FSideCameraParams Out;
		Out.Distance = FMath::Lerp(A.Distance, B.Distance, Alpha);
		Out.HeightOffset = FMath::Lerp(A.HeightOffset, B.HeightOffset, Alpha);
		Out.Pitch = FMath::Lerp(A.Pitch, B.Pitch, Alpha);
		Out.YawOffset = FMath::Lerp(A.YawOffset, B.YawOffset, Alpha);
		Out.FOV = FMath::Lerp(A.FOV, B.FOV, Alpha);
		Out.LookAhead = FMath::Lerp(A.LookAhead, B.LookAhead, Alpha);
		return Out;
	}
};
