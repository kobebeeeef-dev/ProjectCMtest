#include "Camera/CameraFrameGuide.h"

#include "Camera/SideScrollCamera.h"
#include "DebugRenderSceneProxy.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FColor PlayPlaneColor(255, 220, 0);
	const FColor MarginColor(255, 120, 0);
	const FColor ExtraPlaneColor(160, 160, 160);

	/** Draws the lines in every view where the component is shown (editor viewports included). */
	class FCameraFrameSceneProxy final : public FDebugRenderSceneProxy
	{
	public:
		explicit FCameraFrameSceneProxy(const UPrimitiveComponent* InComponent)
			: FDebugRenderSceneProxy(InComponent)
		{
			DrawType = WireMesh;
		}

		virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
		{
			FPrimitiveViewRelevance Result;
			Result.bDrawRelevance = IsShown(View);
			Result.bDynamicRelevance = true;
			Result.bShadowRelevance = false;
			Result.bEditorPrimitiveRelevance = UseEditorCompositing(View);
			return Result;
		}
	};
}

// ---- UCameraFrameLinesComponent ----

UCameraFrameLinesComponent::UCameraFrameLinesComponent()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	CastShadow = false;
	bHiddenInGame = true;
	bIsEditorOnly = false;
}

void UCameraFrameLinesComponent::SetLines(TArray<FLine>&& InLines, float InThickness)
{
	Lines = MoveTemp(InLines);
	Thickness = InThickness;
	UpdateBounds();
	MarkRenderStateDirty();
}

FDebugRenderSceneProxy* UCameraFrameLinesComponent::CreateDebugSceneProxy()
{
	FCameraFrameSceneProxy* Proxy = new FCameraFrameSceneProxy(this);
	for (const FLine& Line : Lines)
	{
		Proxy->Lines.Emplace(Line.Start, Line.End, Line.Color, Thickness);
	}
	return Proxy;
}

FBoxSphereBounds UCameraFrameLinesComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	// The lines are already in world space.
	FBox Box(ForceInit);
	for (const FLine& Line : Lines)
	{
		Box += Line.Start;
		Box += Line.End;
	}
	if (!Box.IsValid)
	{
		Box = FBox(LocalToWorld.GetLocation() - FVector(1.f), LocalToWorld.GetLocation() + FVector(1.f));
	}
	return FBoxSphereBounds(Box);
}

// ---- ACameraFrameGuide ----

ACameraFrameGuide::ACameraFrameGuide()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Lines = CreateDefaultSubobject<UCameraFrameLinesComponent>(TEXT("Lines"));
	Lines->SetupAttachment(Root);

	static ConstructorHelpers::FClassFinder<ASideScrollCamera> CameraBP(TEXT("/Game/ProjectCMtest/Blueprints/BP_SideScrollCamera"));
	if (CameraBP.Succeeded())
	{
		CameraClass = CameraBP.Class;
	}
	else
	{
		CameraClass = ASideScrollCamera::StaticClass();
	}

	SetCanBeDamaged(false);
}

APlayerStart* ACameraFrameGuide::FindPlayerStart() const
{
	if (PlayerStart)
	{
		return PlayerStart;
	}
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ACameraFrameGuide::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Refresh();
}

void ACameraFrameGuide::BeginPlay()
{
	Super::BeginPlay();
	Lines->SetHiddenInGame(!bShowInGame);
	Refresh();
}

void ACameraFrameGuide::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Follow the Player Start when it is moved or rotated in the editor.
	const APlayerStart* Start = FindPlayerStart();
	if (Start && (!bBuilt || !Start->GetActorTransform().Equals(BuiltForTransform, 0.1)))
	{
		Refresh();
	}
}

void ACameraFrameGuide::Refresh()
{
	const APlayerStart* Start = FindPlayerStart();
	const ASideScrollCamera* CameraCDO = CameraClass ? CameraClass->GetDefaultObject<ASideScrollCamera>() : nullptr;
	if (!Start || !CameraCDO)
	{
		Lines->SetLines({}, LineThickness);
		bBuilt = false;
		return;
	}

	const FSideCameraParams& Params = CameraCDO->GetBaseParams();

	// Same placement as ASideScrollCamera on the first frame: no lag, look-ahead on the facing side, no camera zone.
	const FVector StartLocation = Start->GetActorLocation();
	const float Facing = Start->GetActorForwardVector().X < 0.f ? -1.f : 1.f;
	const FVector Focus(StartLocation.X + Facing * Params.LookAhead, 0.f, StartLocation.Z + Params.HeightOffset);
	const FRotator ViewRotation(Params.Pitch, -90.f + Params.YawOffset, 0.f);
	const FVector CameraLocation = Focus - ViewRotation.Vector() * Params.Distance;

	const FRotationMatrix ViewAxes(ViewRotation);
	const FVector Forward = ViewAxes.GetUnitAxis(EAxis::X);
	const FVector Right = ViewAxes.GetUnitAxis(EAxis::Y);
	const FVector Up = ViewAxes.GetUnitAxis(EAxis::Z);
	const float TanHalfH = FMath::Tan(FMath::DegreesToRadians(Params.FOV * 0.5f));
	const float TanHalfV = TanHalfH / AspectRatio;

	// Where a view ray through screen point (SX, SY) in [-1, 1] meets the plane Y = PlaneY.
	auto OnPlane = [&](float SX, float SY, float PlaneY, FVector& Out) -> bool
	{
		const FVector Dir = Forward + Right * (SX * TanHalfH) + Up * (SY * TanHalfV);
		if (FMath::Abs(Dir.Y) < KINDA_SMALL_NUMBER)
		{
			return false;
		}
		const float T = (PlaneY - CameraLocation.Y) / Dir.Y;
		if (T <= 0.f)
		{
			return false;
		}
		Out = CameraLocation + Dir * T;
		return true;
	};

	TArray<UCameraFrameLinesComponent::FLine> NewLines;
	auto AddFrame = [&](float PlaneY, const FColor& Color)
	{
		FVector TL, TR, BR, BL;
		if (OnPlane(-1.f, 1.f, PlaneY, TL) && OnPlane(1.f, 1.f, PlaneY, TR) && OnPlane(1.f, -1.f, PlaneY, BR) && OnPlane(-1.f, -1.f, PlaneY, BL))
		{
			NewLines.Add({TL, TR, Color});
			NewLines.Add({TR, BR, Color});
			NewLines.Add({BR, BL, Color});
			NewLines.Add({BL, TL, Color});
		}
	};

	// The play plane.
	AddFrame(0.f, PlayPlaneColor);

	// Top and bottom screen-edge margin lines on the play plane.
	if (bShowScreenEdgeMargin)
	{
		const float MarginY = 1.f - 2.f * CameraCDO->GetScreenEdgeMargin();
		for (const float SY : {MarginY, -MarginY})
		{
			FVector L, R;
			if (OnPlane(-1.f, SY, 0.f, L) && OnPlane(1.f, SY, 0.f, R))
			{
				NewLines.Add({L, R, MarginColor});
			}
		}
	}

	// Focus point.
	const float Cross = 40.f;
	NewLines.Add({Focus - FVector(Cross, 0.f, 0.f), Focus + FVector(Cross, 0.f, 0.f), PlayPlaneColor});
	NewLines.Add({Focus - FVector(0.f, 0.f, Cross), Focus + FVector(0.f, 0.f, Cross), PlayPlaneColor});

	for (const float PlaneY : ExtraPlaneY)
	{
		AddFrame(PlaneY, ExtraPlaneColor);
	}

	Lines->SetLines(MoveTemp(NewLines), LineThickness);
	BuiltForTransform = Start->GetActorTransform();
	bBuilt = true;
}
