#include "Gameplay/RouteCorner.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"

ARouteCorner::ARouteCorner()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	// 400 x 400 x 300 cm: the size of a corner of a 400 cm wide floor.
	Box->InitBoxExtent(FVector(200.f, 200.f, 150.f));
	// The character tests its position itself, so the box needs no collision.
	Box->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Box->SetGenerateOverlapEvents(false);
	Box->ShapeColor = FColor(180, 0, 255);
	Box->SetLineThickness(4.f);

#if WITH_EDITORONLY_DATA
	InLaneArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("InLaneArrow"));
	if (InLaneArrow)
	{
		InLaneArrow->SetupAttachment(Box);
		InLaneArrow->ArrowColor = FColor(255, 220, 0);
		InLaneArrow->ArrowSize = 2.f;
	}
	OutLaneArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("OutLaneArrow"));
	if (OutLaneArrow)
	{
		OutLaneArrow->SetupAttachment(Box);
		OutLaneArrow->ArrowColor = FColor(0, 220, 80);
		OutLaneArrow->ArrowSize = 2.f;
	}
#endif
}

void ARouteCorner::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

#if WITH_EDITORONLY_DATA
	if (OutLaneArrow)
	{
		OutLaneArrow->SetRelativeRotation(FRotator(0.f, TurnAngle, 0.f));
	}
#endif
}

bool ARouteCorner::ContainsPoint(const FVector& WorldLocation) const
{
	const FVector Local = Box->GetComponentTransform().InverseTransformPosition(WorldLocation);
	const FVector Extent = Box->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}
