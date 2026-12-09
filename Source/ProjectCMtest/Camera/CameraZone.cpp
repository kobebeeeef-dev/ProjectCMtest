#include "Camera/CameraZone.h"

#include "Components/BillboardComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FColor FollowZoneColor(0, 200, 255);
	const FColor LockedZoneColor(255, 140, 0);
}

ACameraZone::ACameraZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	// 1200 x 1000 x 800 cm by default.
	Box->InitBoxExtent(FVector(600.f, 500.f, 400.f));
	// The camera tests the player's position itself, so the box needs no collision.
	Box->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Box->SetGenerateOverlapEvents(false);
	Box->ShapeColor = FollowZoneColor;
	Box->SetLineThickness(4.f);

	FixedViewPoint = CreateDefaultSubobject<USceneComponent>(TEXT("FixedViewPoint"));
	FixedViewPoint->SetupAttachment(Box);
	FixedViewPoint->SetRelativeLocation(FVector(0.f, 0.f, 100.f));

#if WITH_EDITORONLY_DATA
	FixedViewPointIcon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("FixedViewPointIcon"));
	if (FixedViewPointIcon)
	{
		static ConstructorHelpers::FObjectFinderOptional<UTexture2D> NoteTexture(TEXT("/Engine/EditorResources/S_Note"));
		FixedViewPointIcon->Sprite = NoteTexture.Get();
		FixedViewPointIcon->SetupAttachment(FixedViewPoint);
		FixedViewPointIcon->bIsScreenSizeScaled = true;
	}
#endif
}

void ACameraZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Orange box for a locked zone, cyan for a following one. The fixed point icon shows only when it is used.
	Box->ShapeColor = bLockPosition ? LockedZoneColor : FollowZoneColor;
	Box->MarkRenderStateDirty();
#if WITH_EDITORONLY_DATA
	if (FixedViewPointIcon)
	{
		FixedViewPointIcon->SetVisibility(bLockPosition);
	}
#endif
}

bool ACameraZone::ContainsPoint(const FVector& WorldLocation) const
{
	const FVector Local = Box->GetComponentTransform().InverseTransformPosition(WorldLocation);
	const FVector Extent = Box->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FVector ACameraZone::GetFixedViewPoint() const
{
	return FixedViewPoint->GetComponentLocation();
}
