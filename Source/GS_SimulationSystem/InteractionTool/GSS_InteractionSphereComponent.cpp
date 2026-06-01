// Fill out your copyright notice in the Description page of Project Settings.

#include "GSS_InteractionSphereComponent.h"

#include "GSS_InteractionWorldSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

UGSS_InteractionSphereComponent::UGSS_InteractionSphereComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	ToolId = NAME_None;
	ToolGroup = NAME_None;
	DragMoveType = EGSS_InteractionDragMoveType::Free;
	bUseOwnerLocalAxis = true;
	ScreenSize = 36.0f;
	bKeepScreenSize = true;
	bAutoEnablePlayerMouseEvents = true;
	bUseWorldVisibilityControl = true;
	bUseCustomDepthOnHover = true;
	HoverCustomDepthStencilValue = 1;
	HoverOverrideMaterial = nullptr;
	FreeDragTraceChannel = ECC_Visibility;
	FreeDragTraceDistance = 100000.0f;
	bEnableSnapToInteractionSphere = true;
	SnapDistance = 30.0f;
	UnsnapDistance = 60.0f;

	bIsDragging = false;
	bIsHovered = false;
	bIsInteractionVisible = true;
	DragStartWorldLocation = FVector::ZeroVector;
	DragStartAxisScalar = 0.0f;
	CachedNormalMaterial = nullptr;
	CachedInteractionSubsystem = nullptr;
	CurrentSnapTarget = nullptr;

	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMeshFinder.Succeeded())
	{
		SetStaticMesh(SphereMeshFinder.Object);
	}
}

void UGSS_InteractionSphereComponent::OnRegister()
{
	Super::OnRegister();

	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		InteractionSubsystem->RegisterInteractionSphere(this);
	}
}

void UGSS_InteractionSphereComponent::OnUnregister()
{
	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		InteractionSubsystem->UnregisterInteractionSphere(this);
	}

	Super::OnUnregister();
}

void UGSS_InteractionSphereComponent::BeginPlay()
{
	Super::BeginPlay();

	CachedNormalMaterial = GetMaterial(0);
	RefreshIconMaterial();

	OnClicked.AddUniqueDynamic(this, &UGSS_InteractionSphereComponent::HandleClicked);
	OnBeginCursorOver.AddUniqueDynamic(this, &UGSS_InteractionSphereComponent::HandleBeginCursorOver);
	OnEndCursorOver.AddUniqueDynamic(this, &UGSS_InteractionSphereComponent::HandleEndCursorOver);

	if (bAutoEnablePlayerMouseEvents)
	{
		APlayerController* PlayerController = nullptr;
		if (TryGetPlayerController(PlayerController))
		{
			PlayerController->bEnableClickEvents = true;
			PlayerController->bEnableMouseOverEvents = true;
		}
	}
}

void UGSS_InteractionSphereComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bIsDragging)
	{
		UpdateDrag();
	}

	if (bKeepScreenSize)
	{
		UpdateScreenFixedScale();
	}
}

void UGSS_InteractionSphereComponent::SetDragMoveType(EGSS_InteractionDragMoveType InDragMoveType)
{
	DragMoveType = InDragMoveType;
	RefreshIconMaterial();
}

void UGSS_InteractionSphereComponent::SetInteractionVisible(bool bInVisible)
{
	bIsInteractionVisible = bInVisible;
	SetVisibility(bInVisible, true);
	SetHiddenInGame(!bInVisible, true);
	SetCollisionEnabled(bInVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);

	if (!bInVisible)
	{
		EndDrag();
		ApplyHoverState(false);
	}

	SetComponentTickEnabled(bInVisible);
}

void UGSS_InteractionSphereComponent::StartDrag()
{
	if (!bIsInteractionVisible || bIsDragging)
	{
		return;
	}

	bIsDragging = true;
	SetComponentTickEnabled(true);
	DragStartWorldLocation = GetComponentLocation();
	DragStartAxisScalar = 0.0f;

	if (DragMoveType != EGSS_InteractionDragMoveType::Free)
	{
		FVector RayOrigin = FVector::ZeroVector;
		FVector RayDirection = FVector::ForwardVector;
		if (TryGetMouseRay(RayOrigin, RayDirection))
		{
			DragStartAxisScalar = GetClosestScalarOnAxis(RayOrigin, RayDirection, DragStartWorldLocation, GetDragAxis());
		}
	}

	OnInteractionDragStarted.Broadcast(this, GetComponentLocation());
}

void UGSS_InteractionSphereComponent::EndDrag()
{
	if (!bIsDragging)
	{
		return;
	}

	bIsDragging = false;
	CurrentSnapTarget = nullptr;
	OnInteractionDragEnded.Broadcast(this, GetComponentLocation());
	SetComponentTickEnabled(bIsInteractionVisible);
}

void UGSS_InteractionSphereComponent::SetUseWorldVisibilityControl(bool bInUseWorldVisibilityControl)
{
	if (bUseWorldVisibilityControl == bInUseWorldVisibilityControl)
	{
		return;
	}

	const bool bOldUseWorldVisibilityControl = bUseWorldVisibilityControl;
	bUseWorldVisibilityControl = bInUseWorldVisibilityControl;

	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		InteractionSubsystem->NotifyInteractionSphereVisibilityControlChanged(this, bOldUseWorldVisibilityControl);
	}
}

void UGSS_InteractionSphereComponent::RefreshIconMaterial()
{
	UMaterialInterface* const* IconMaterial = DragIconMaterials.Find(DragMoveType);
	if (IconMaterial != nullptr && *IconMaterial != nullptr)
	{
		CachedNormalMaterial = *IconMaterial;
		if (!bIsHovered || HoverOverrideMaterial == nullptr)
		{
			SetMaterial(0, *IconMaterial);
		}
	}
}

void UGSS_InteractionSphereComponent::HandleClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed)
{
	if (ButtonPressed == EKeys::LeftMouseButton)
	{
		StartDrag();
	}
}

void UGSS_InteractionSphereComponent::HandleBeginCursorOver(UPrimitiveComponent* TouchedComponent)
{
	ApplyHoverState(true);
	OnInteractionHoverBegin.Broadcast(this);
}

void UGSS_InteractionSphereComponent::HandleEndCursorOver(UPrimitiveComponent* TouchedComponent)
{
	ApplyHoverState(false);
	OnInteractionHoverEnd.Broadcast(this);
}

bool UGSS_InteractionSphereComponent::TryGetPlayerController(APlayerController*& OutPlayerController) const
{
	OutPlayerController = nullptr;

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return false;
	}

	OutPlayerController = World->GetFirstPlayerController();
	return IsValid(OutPlayerController);
}

bool UGSS_InteractionSphereComponent::TryGetMouseRay(FVector& OutRayOrigin, FVector& OutRayDirection) const
{
	APlayerController* PlayerController = nullptr;
	if (!TryGetPlayerController(PlayerController))
	{
		return false;
	}

	return PlayerController->DeprojectMousePositionToWorld(OutRayOrigin, OutRayDirection);
}

bool UGSS_InteractionSphereComponent::TryGetAxisDragLocation(FVector& OutWorldLocation) const
{
	FVector RayOrigin = FVector::ZeroVector;
	FVector RayDirection = FVector::ForwardVector;
	if (!TryGetMouseRay(RayOrigin, RayDirection))
	{
		return false;
	}

	const FVector AxisDirection = GetDragAxis();
	const float CurrentAxisScalar = GetClosestScalarOnAxis(RayOrigin, RayDirection, DragStartWorldLocation, AxisDirection);
	OutWorldLocation = DragStartWorldLocation + AxisDirection * (CurrentAxisScalar - DragStartAxisScalar);
	return true;
}

bool UGSS_InteractionSphereComponent::TryGetFreeDragLocation(FVector& OutWorldLocation) const
{
	FVector RayOrigin = FVector::ZeroVector;
	FVector RayDirection = FVector::ForwardVector;
	if (!TryGetMouseRay(RayOrigin, RayDirection))
	{
		return false;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GSSInteractionSphereFreeDrag), true);
	QueryParams.AddIgnoredComponent(this);
	AddIgnoredChildComponents(this, QueryParams);

	for (AActor* IgnoredActor : ExtraFreeDragIgnoredActors)
	{
		if (IsValid(IgnoredActor))
		{
			QueryParams.AddIgnoredActor(IgnoredActor);
		}
	}

	FHitResult HitResult;
	const FVector TraceEnd = RayOrigin + RayDirection.GetSafeNormal() * FreeDragTraceDistance;
	if (GetWorld()->LineTraceSingleByChannel(HitResult, RayOrigin, TraceEnd, FreeDragTraceChannel, QueryParams))
	{
		OutWorldLocation = HitResult.ImpactPoint;
		return true;
	}

	return false;
}

void UGSS_InteractionSphereComponent::UpdateDrag()
{
	APlayerController* PlayerController = nullptr;
	if (!TryGetPlayerController(PlayerController) || !PlayerController->IsInputKeyDown(EKeys::LeftMouseButton))
	{
		EndDrag();
		return;
	}

	FVector NewWorldLocation = FVector::ZeroVector;
	const bool bHasNewLocation = DragMoveType == EGSS_InteractionDragMoveType::Free
		? TryGetFreeDragLocation(NewWorldLocation)
		: TryGetAxisDragLocation(NewWorldLocation);

	if (!bHasNewLocation)
	{
		return;
	}

	if (!NewWorldLocation.Equals(GetComponentLocation(), KINDA_SMALL_NUMBER))
	{
		NewWorldLocation = ApplySnapToWorldLocation(NewWorldLocation);
		SetWorldLocation(NewWorldLocation);
		OnInteractionPositionChanged.Broadcast(this, NewWorldLocation);
	}
}

FVector UGSS_InteractionSphereComponent::ApplySnapToWorldLocation(const FVector& DesiredWorldLocation)
{
	if (!bEnableSnapToInteractionSphere)
	{
		return DesiredWorldLocation;
	}

	UGSS_InteractionSphereComponent* ExistingTarget = CurrentSnapTarget.Get();
	if (IsValid(ExistingTarget))
	{
		const float BreakDistance = FMath::Max(UnsnapDistance, SnapDistance);
		if (FVector::Distance(ExistingTarget->GetComponentLocation(), DesiredWorldLocation) <= BreakDistance)
		{
			return ExistingTarget->GetComponentLocation();
		}

		OnInteractionUnsnapped.Broadcast(this, ExistingTarget);
		CurrentSnapTarget = nullptr;
	}

	if (SnapDistance <= 0.0f)
	{
		return DesiredWorldLocation;
	}

	UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem();
	if (!IsValid(InteractionSubsystem))
	{
		return DesiredWorldLocation;
	}

	UGSS_InteractionSphereComponent* SnapTarget = InteractionSubsystem->FindSnapTarget(this, DesiredWorldLocation, SnapDistance);
	if (!IsValid(SnapTarget))
	{
		return DesiredWorldLocation;
	}

	CurrentSnapTarget = SnapTarget;
	OnInteractionSnapped.Broadcast(this, SnapTarget);
	return SnapTarget->GetComponentLocation();
}

void UGSS_InteractionSphereComponent::UpdateScreenFixedScale()
{
	APlayerController* PlayerController = nullptr;
	if (!TryGetPlayerController(PlayerController) || !PlayerController->PlayerCameraManager)
	{
		return;
	}

	FVector2D ViewportSize = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewportSize);
	}

	if (ViewportSize.Y <= 0.0f)
	{
		return;
	}

	const FVector CameraLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
	const float Distance = FVector::Distance(CameraLocation, GetComponentLocation());
	const float FOVRadians = FMath::DegreesToRadians(PlayerController->PlayerCameraManager->GetFOVAngle());
	const float WorldHeightAtDistance = 2.0f * Distance * FMath::Tan(FOVRadians * 0.5f);
	const float DesiredWorldSize = WorldHeightAtDistance * (ScreenSize / ViewportSize.Y);

	if (DesiredWorldSize > KINDA_SMALL_NUMBER)
	{
		SetWorldScale3D(FVector(DesiredWorldSize / 100.0f));
	}
}

void UGSS_InteractionSphereComponent::ApplyHoverState(bool bInHovered)
{
	if (bIsHovered == bInHovered)
	{
		return;
	}

	bIsHovered = bInHovered;

	if (bUseCustomDepthOnHover)
	{
		SetRenderCustomDepth(bIsHovered);
		SetCustomDepthStencilValue(HoverCustomDepthStencilValue);
	}

	if (HoverOverrideMaterial != nullptr)
	{
		SetMaterial(0, bIsHovered ? HoverOverrideMaterial : CachedNormalMaterial);
	}
}

void UGSS_InteractionSphereComponent::AddIgnoredChildComponents(const USceneComponent* SceneComponent, FCollisionQueryParams& QueryParams) const
{
	if (SceneComponent == nullptr)
	{
		return;
	}

	const TArray<USceneComponent*>& ChildComponents = SceneComponent->GetAttachChildren();
	for (USceneComponent* ChildComponent : ChildComponents)
	{
		if (UPrimitiveComponent* PrimitiveComponent = Cast<UPrimitiveComponent>(ChildComponent))
		{
			QueryParams.AddIgnoredComponent(PrimitiveComponent);
		}

		AddIgnoredChildComponents(ChildComponent, QueryParams);
	}
}

FVector UGSS_InteractionSphereComponent::GetDragAxis() const
{
	const AActor* Owner = GetOwner();
	const FTransform AxisTransform = (bUseOwnerLocalAxis && IsValid(Owner))
		? Owner->GetActorTransform()
		: FTransform::Identity;

	switch (DragMoveType)
	{
	case EGSS_InteractionDragMoveType::XAxis:
		return AxisTransform.TransformVectorNoScale(FVector::XAxisVector).GetSafeNormal();
	case EGSS_InteractionDragMoveType::YAxis:
		return AxisTransform.TransformVectorNoScale(FVector::YAxisVector).GetSafeNormal();
	case EGSS_InteractionDragMoveType::ZAxis:
		return AxisTransform.TransformVectorNoScale(FVector::ZAxisVector).GetSafeNormal();
	default:
		return FVector::ForwardVector;
	}
}

float UGSS_InteractionSphereComponent::GetClosestScalarOnAxis(const FVector& RayOrigin, const FVector& RayDirection, const FVector& AxisOrigin, const FVector& AxisDirection) const
{
	const FVector SafeRayDirection = RayDirection.GetSafeNormal();
	const FVector SafeAxisDirection = AxisDirection.GetSafeNormal();
	const FVector RayToAxis = RayOrigin - AxisOrigin;

	const float RayDotAxis = FVector::DotProduct(SafeRayDirection, SafeAxisDirection);
	const float RayDotOffset = FVector::DotProduct(SafeRayDirection, RayToAxis);
	const float AxisDotOffset = FVector::DotProduct(SafeAxisDirection, RayToAxis);
	const float Denominator = 1.0f - RayDotAxis * RayDotAxis;

	if (FMath::Abs(Denominator) <= KINDA_SMALL_NUMBER)
	{
		return AxisDotOffset;
	}

	float RayScalar = (RayDotAxis * AxisDotOffset - RayDotOffset) / Denominator;
	RayScalar = FMath::Max(RayScalar, 0.0f);
	return RayDotAxis * RayScalar + AxisDotOffset;
}

UGSS_InteractionWorldSubsystem* UGSS_InteractionSphereComponent::GetCachedInteractionSubsystem()
{
	if (CachedInteractionSubsystem.IsValid())
	{
		return CachedInteractionSubsystem.Get();
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}

	UGSS_InteractionWorldSubsystem* InteractionSubsystem = World->GetSubsystem<UGSS_InteractionWorldSubsystem>();
	CachedInteractionSubsystem = InteractionSubsystem;
	return InteractionSubsystem;
}
