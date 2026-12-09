#include "Gameplay/PasswordGimmick.h"

#include "Components/BillboardComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/PasswordDialog.h"
#include "Kismet/GameplayStatics.h"
#include "Player/MockCharacter.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogPasswordGimmick, Log, All);

APasswordGimmick::APasswordGimmick()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

#if WITH_EDITORONLY_DATA
	Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon"));
	if (Icon)
	{
		static ConstructorHelpers::FObjectFinderOptional<UTexture2D> NoteTexture(TEXT("/Engine/EditorResources/S_Note"));
		Icon->Sprite = NoteTexture.Get();
		Icon->SetupAttachment(GetRootComponent());
		Icon->bIsScreenSizeScaled = true;
	}
#endif
}

void APasswordGimmick::BeginPlay()
{
	Super::BeginPlay();

	// Doors must be movable to be moved at runtime.
	for (AActor* Door : Doors)
	{
		USceneComponent* Root = Door ? Door->GetRootComponent() : nullptr;
		if (Root && Root->Mobility != EComponentMobility::Movable)
		{
			UE_LOG(LogPasswordGimmick, Warning, TEXT("%s: door %s was not Movable; set its mobility to Movable in the level."), *GetActorNameOrLabel(), *Door->GetActorNameOrLabel());
			Root->SetMobility(EComponentMobility::Movable);
		}
	}
}

void APasswordGimmick::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseDialog();
	Super::EndPlay(EndPlayReason);
}

FVector APasswordGimmick::GetInteractLocation() const
{
	return InteractTarget ? InteractTarget->GetActorLocation() : GetActorLocation();
}

bool APasswordGimmick::IsInRange(const AMockCharacter* Character) const
{
	if (!Character || !InteractTarget)
	{
		return false;
	}

	// Measure on the lane plane: drop the depth (the plane normal points to the camera side).
	FVector Delta = InteractTarget->GetActorLocation() - Character->GetActorLocation();
	const FVector Normal = FVector::CrossProduct(FVector::UpVector, Character->GetLaneRight());
	Delta -= Normal * FVector::DotProduct(Delta, Normal);
	return Delta.SizeSquared() <= FMath::Square(InteractRadius);
}

bool APasswordGimmick::CanInteract(const AMockCharacter* Character) const
{
	return !bSolved && !Dialog.IsValid() && IsInRange(Character);
}

void APasswordGimmick::Interact(AMockCharacter* Character)
{
	if (CanInteract(Character))
	{
		OpenDialog(Character);
	}
}

void APasswordGimmick::OpenDialog(AMockCharacter* Character)
{
	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	// The dialog takes the input, so key releases would never reach the character.
	Character->ClearHeldInput();

	Dialog = SNew(SPasswordDialog)
		.Prompt(Prompt)
		.OnSubmitted_UObject(this, &APasswordGimmick::OnPasswordSubmitted)
		.OnCanceled_UObject(this, &APasswordGimmick::OnPasswordCanceled);
	GEngine->GameViewport->AddViewportWidgetContent(Dialog.ToSharedRef(), 100);

	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);
	PC->SetShowMouseCursor(true);
	DialogController = PC;

	// Focus the field on the next tick, so the "E" that opened the dialog is not typed into it.
	TWeakPtr<SPasswordDialog> WeakDialog = Dialog;
	GetWorldTimerManager().SetTimerForNextTick([WeakDialog]()
	{
		if (const TSharedPtr<SPasswordDialog> Pinned = WeakDialog.Pin())
		{
			Pinned->ResetAndFocus();
		}
	});
}

void APasswordGimmick::CloseDialog()
{
	if (!Dialog.IsValid())
	{
		return;
	}

	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Dialog.ToSharedRef());
	}
	Dialog.Reset();

	if (APlayerController* PC = DialogController.Get())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
	DialogController.Reset();
}

bool APasswordGimmick::OnPasswordSubmitted(const FString& Text)
{
	if (Text.TrimStartAndEnd() != Password)
	{
		return false;
	}

	CloseDialog();
	bSolved = true;

	DoorStartLocations.Reset();
	for (const AActor* Door : Doors)
	{
		DoorStartLocations.Add(Door ? Door->GetActorLocation() : FVector::ZeroVector);
	}
	DoorMoveElapsed = 0.f;
	bDoorsMoving = true;
	return true;
}

void APasswordGimmick::OnPasswordCanceled()
{
	CloseDialog();
}

void APasswordGimmick::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDoorsMoving)
	{
		DoorMoveElapsed += DeltaSeconds;
		const float Linear = DoorMoveTime > 0.f ? FMath::Clamp(DoorMoveElapsed / DoorMoveTime, 0.f, 1.f) : 1.f;
		const float Alpha = FMath::InterpEaseInOut(0.f, 1.f, Linear, 2.f);
		for (int32 i = 0; i < Doors.Num(); ++i)
		{
			if (Doors[i] && DoorStartLocations.IsValidIndex(i))
			{
				Doors[i]->SetActorLocation(DoorStartLocations[i] + DoorMoveOffset * Alpha);
			}
		}
		bDoorsMoving = Linear < 1.f;
	}

	// Hint above the target while it can be used.
	if (!HintText.IsEmpty() && InteractTarget)
	{
		const AMockCharacter* Character = Cast<AMockCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
		if (CanInteract(Character))
		{
			DrawDebugString(GetWorld(), InteractTarget->GetActorLocation() + FVector(0.f, 0.f, 60.f), HintText, nullptr, FColor::White, 0.f, true, 1.4f);
		}
	}
}
