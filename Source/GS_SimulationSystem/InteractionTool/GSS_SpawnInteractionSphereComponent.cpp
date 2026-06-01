// Fill out your copyright notice in the Description page of Project Settings.

#include "GSS_SpawnInteractionSphereComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

UGSS_SpawnInteractionSphereComponent::UGSS_SpawnInteractionSphereComponent()
{
	ActorClassToSpawn = nullptr;
	bSpawnActorWhenDragStarts = true;
	bKeepSphereAtStartLocationWhileDragging = true;
	MinDragDistanceToSpawn = 10.0f;
	bHideWhenBoundActorVisible = true;
	bAttachSpawnedActorToOwner = false;
	bUseSphereTransformForSpawn = true;
	RelativeSpawnTransform = FTransform::Identity;
	PressedOverrideMaterial = nullptr;

	bRequestedInteractionVisible = true;
	bIsSpawnPreviewActive = false;
	SpawnStartWorldLocation = FVector::ZeroVector;
	LastDragWorldLocation = FVector::ZeroVector;
	SpawnAxisWorldDirection = FVector::ForwardVector;
	LastSignedAxisDistance = 0.0f;
}

void UGSS_SpawnInteractionSphereComponent::BeginPlay()
{
	Super::BeginPlay();
	RefreshSpawnSphereVisibility();
}

void UGSS_SpawnInteractionSphereComponent::StartDrag()
{
	Super::StartDrag();
	if (!bIsDragging)
	{
		return;
	}

	bIsSpawnPreviewActive = false;
	SpawnStartWorldLocation = DragStartWorldLocation;
	LastDragWorldLocation = DragStartWorldLocation;
	SpawnAxisWorldDirection = GetDragAxis();
	LastSignedAxisDistance = 0.0f;

	ApplyPressedVisualState(true);
	OnSpawnPressed.Broadcast(this, SpawnStartWorldLocation, SpawnAxisWorldDirection, GetSuggestedSpawnTransform(0.0f));
}

void UGSS_SpawnInteractionSphereComponent::EndDrag()
{
	if (!bIsDragging)
	{
		return;
	}

	const bool bWasPreviewActive = bIsSpawnPreviewActive;
	const FVector ReleaseWorldLocation = LastDragWorldLocation;
	const float ReleaseSignedAxisDistance = LastSignedAxisDistance;

	Super::EndDrag();
	ApplyPressedVisualState(false);

	if (bWasPreviewActive)
	{
		BroadcastPreviewEvent(OnSpawnCompleted, ReleaseWorldLocation, ReleaseSignedAxisDistance);
	}
	else
	{
		OnSpawnCanceled.Broadcast(this, SpawnStartWorldLocation, ReleaseWorldLocation, SpawnAxisWorldDirection, ReleaseSignedAxisDistance);
	}

	bIsSpawnPreviewActive = false;
	RefreshSpawnSphereVisibility();
}

void UGSS_SpawnInteractionSphereComponent::SetInteractionVisible(bool bInVisible)
{
	bRequestedInteractionVisible = bInVisible;
	ApplyActualVisibility();
}

AActor* UGSS_SpawnInteractionSphereComponent::SpawnAndBindActor()
{
	if (ShouldHideForBoundActor())
	{
		ApplyActualVisibility();
		return BoundActor.Get();
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}

	AActor* Owner = GetOwner();
	UClass* SpawnClass = ActorClassToSpawn != nullptr ? *ActorClassToSpawn : nullptr;
	if (SpawnClass == nullptr)
	{
		return nullptr;
	}

	const FTransform SpawnTransform = GetSuggestedSpawnTransform(LastSignedAxisDistance);

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (IsValid(Owner))
	{
		SpawnParameters.OverrideLevel = Owner->GetLevel();
	}

	AActor* SpawnedActor = World->SpawnActor<AActor>(SpawnClass, SpawnTransform, SpawnParameters);
	if (!IsValid(SpawnedActor))
	{
		return nullptr;
	}

	if (bAttachSpawnedActorToOwner && IsValid(Owner))
	{
		SpawnedActor->AttachToActor(Owner, FAttachmentTransformRules::KeepWorldTransform);
	}

	SetBoundActor(SpawnedActor);
	return SpawnedActor;
}

void UGSS_SpawnInteractionSphereComponent::SetBoundActor(AActor* InBoundActor)
{
	BoundActor = InBoundActor;
	RefreshSpawnSphereVisibility();
}

void UGSS_SpawnInteractionSphereComponent::ClearBoundActor()
{
	BoundActor.Reset();
	RefreshSpawnSphereVisibility();
}

void UGSS_SpawnInteractionSphereComponent::RefreshSpawnSphereVisibility()
{
	ApplyActualVisibility();
}

void UGSS_SpawnInteractionSphereComponent::UpdateDrag()
{
	APlayerController* PlayerController = nullptr;
	if (!TryGetPlayerController(PlayerController) || !PlayerController->IsInputKeyDown(EKeys::LeftMouseButton))
	{
		EndDrag();
		return;
	}

	FVector CurrentWorldLocation = FVector::ZeroVector;
	const bool bHasNewLocation = DragMoveType == EGSS_InteractionDragMoveType::Free
		? TryGetFreeDragLocation(CurrentWorldLocation)
		: TryGetAxisDragLocation(CurrentWorldLocation);

	if (!bHasNewLocation)
	{
		return;
	}

	CurrentWorldLocation = ApplySnapToWorldLocation(CurrentWorldLocation);
	LastDragWorldLocation = CurrentWorldLocation;
	LastSignedAxisDistance = FVector::DotProduct(CurrentWorldLocation - SpawnStartWorldLocation, SpawnAxisWorldDirection);

	if (!bKeepSphereAtStartLocationWhileDragging)
	{
		SetWorldLocation(CurrentWorldLocation);
		OnInteractionPositionChanged.Broadcast(this, CurrentWorldLocation);
	}

	const float AxisLength = FMath::Abs(LastSignedAxisDistance);
	if (!bIsSpawnPreviewActive && AxisLength >= MinDragDistanceToSpawn)
	{
		bIsSpawnPreviewActive = true;
		if (bSpawnActorWhenDragStarts && !IsValid(BoundActor.Get()))
		{
			SpawnAndBindActor();
		}
		BroadcastPreviewEvent(OnSpawnPreviewStarted, CurrentWorldLocation, LastSignedAxisDistance);
		RefreshSpawnSphereVisibility();
		return;
	}

	if (bIsSpawnPreviewActive)
	{
		BroadcastPreviewEvent(OnSpawnPreviewUpdated, CurrentWorldLocation, LastSignedAxisDistance);
	}
}

bool UGSS_SpawnInteractionSphereComponent::ShouldHideForBoundActor() const
{
	const AActor* Actor = BoundActor.Get();
	if (!bHideWhenBoundActorVisible || !IsValid(Actor))
	{
		return false;
	}

	return !Actor->IsHidden();
}

void UGSS_SpawnInteractionSphereComponent::ApplyActualVisibility()
{
	if (!bRequestedInteractionVisible)
	{
		Super::SetInteractionVisible(false);
		return;
	}

	const bool bShouldHideForBoundActor = ShouldHideForBoundActor();
	if (bShouldHideForBoundActor && bIsDragging)
	{
		SetVisibility(false, true);
		SetHiddenInGame(true, true);
		SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ApplyHoverState(false);
		return;
	}

	Super::SetInteractionVisible(!bShouldHideForBoundActor);
}

void UGSS_SpawnInteractionSphereComponent::ApplyPressedVisualState(bool bPressed)
{
	if (bPressed && PressedOverrideMaterial != nullptr)
	{
		SetMaterial(0, PressedOverrideMaterial);
		return;
	}

	SetMaterial(0, bIsHovered && HoverOverrideMaterial != nullptr ? HoverOverrideMaterial : CachedNormalMaterial);
}

void UGSS_SpawnInteractionSphereComponent::BroadcastPreviewEvent(FGSS_SpawnInteractionPreviewEvent& EventToBroadcast, const FVector& CurrentWorldLocation, float SignedAxisDistance)
{
	EventToBroadcast.Broadcast(
		this,
		BoundActor.Get(),
		SpawnStartWorldLocation,
		CurrentWorldLocation,
		SpawnAxisWorldDirection,
		SignedAxisDistance,
		FMath::Abs(SignedAxisDistance),
		GetSuggestedSpawnTransform(SignedAxisDistance));
}

FTransform UGSS_SpawnInteractionSphereComponent::GetSuggestedSpawnTransform(float SignedAxisDistance) const
{
	if (!bUseSphereTransformForSpawn)
	{
		const AActor* Owner = GetOwner();
		return RelativeSpawnTransform * (IsValid(Owner) ? Owner->GetActorTransform() : FTransform::Identity);
	}

	FTransform SuggestedTransform = GetComponentTransform();
	SuggestedTransform.SetLocation(SpawnStartWorldLocation + SpawnAxisWorldDirection * (SignedAxisDistance * 0.5f));
	return SuggestedTransform;
}
