#include "Gameplay/OneWayPlatform.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Player/MockCharacter.h"
#include "UObject/ConstructorHelpers.h"

AOneWayPlatform::AOneWayPlatform()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	// Intended size: 400 cm wide (X), 200 cm deep (Y, so it crosses the play plane at Y = 0), 20 cm thick.
	// The mesh is the root, so a placement tool may replace this scale with its own; then set the actor scale to (4, 2, 0.2).
	Mesh->SetRelativeScale3D(FVector(4.f, 2.f, 0.2f));
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	// Never a wall for wall slide or wall jump.
	Tags.Add(TEXT("NoWallJump"));
}

float AOneWayPlatform::GetTopZ() const
{
	const FBoxSphereBounds& Bounds = Mesh->Bounds;
	return Bounds.Origin.Z + Bounds.BoxExtent.Z;
}

void AOneWayPlatform::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float TopZ = GetTopZ();

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		if (!Character)
		{
			continue;
		}

		UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		const float FeetZ = Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight();

		const AMockCharacter* MockCharacter = Cast<AMockCharacter>(Character);
		const bool bDropping = MockCharacter && MockCharacter->IsDroppingThrough();

		// Solid only for feet above the top (within the tolerance) and not dropping through.
		const bool bBlock = FeetZ >= TopZ - OneWayTolerance && !bDropping;
		Capsule->IgnoreActorWhenMoving(this, !bBlock);
	}
}
