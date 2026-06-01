// Fill out your copyright notice in the Description page of Project Settings.

#include "GSS_InteractionWorldSubsystem.h"

#include "GSS_InteractionSphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"

bool UGSS_InteractionWorldSubsystem::IsTickable() const
{
	return bWorldVisibilityControlEnabled && VisibilityControlledSphereCount > 0;
}

void UGSS_InteractionWorldSubsystem::Tick(float DeltaTime)
{
	if (!bWorldVisibilityControlEnabled)
	{
		return;
	}

	AActor* NewHoveredActor = TraceHoveredActor();
	if (HoveredActor.Get() != NewHoveredActor)
	{
		HoveredActor = NewHoveredActor;
		RequestVisibleActorsRefresh();
	}

	if (bNeedsVisibilityRefresh)
	{
		RefreshVisibleActors();
	}
}

TStatId UGSS_InteractionWorldSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGSS_InteractionWorldSubsystem, STATGROUP_Tickables);
}

void UGSS_InteractionWorldSubsystem::SetSelectedInteractionActor(AActor* InSelectedActor)
{
	if (SelectedActor.Get() == InSelectedActor)
	{
		return;
	}

	SelectedActor = InSelectedActor;
	RequestVisibleActorsRefresh();
}

void UGSS_InteractionWorldSubsystem::SetWorldVisibilityControlEnabled(bool bEnabled)
{
	if (bWorldVisibilityControlEnabled == bEnabled)
	{
		return;
	}

	bWorldVisibilityControlEnabled = bEnabled;
	RequestVisibleActorsRefresh();
}

void UGSS_InteractionWorldSubsystem::RegisterInteractionSphere(UGSS_InteractionSphereComponent* InteractionSphere)
{
	if (!IsValid(InteractionSphere))
	{
		return;
	}

	RegisteredSpheres.AddUnique(InteractionSphere);

	AActor* Owner = InteractionSphere->GetOwner();
	if (IsValid(Owner))
	{
		TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>>& OwnerSpheres = SpheresByActor.FindOrAdd(Owner);
		OwnerSpheres.AddUnique(InteractionSphere);
	}

	if (InteractionSphere->bUseWorldVisibilityControl)
	{
		++VisibilityControlledSphereCount;
		InteractionSphere->SetInteractionVisible(false);
	}

	RequestVisibleActorsRefresh();
}

void UGSS_InteractionWorldSubsystem::UnregisterInteractionSphere(UGSS_InteractionSphereComponent* InteractionSphere)
{
	if (!InteractionSphere)
	{
		return;
	}

	RegisteredSpheres.Remove(InteractionSphere);

	AActor* Owner = InteractionSphere->GetOwner();
	if (IsValid(Owner))
	{
		if (TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>>* OwnerSpheres = SpheresByActor.Find(Owner))
		{
			OwnerSpheres->Remove(InteractionSphere);
			if (OwnerSpheres->IsEmpty())
			{
				SpheresByActor.Remove(Owner);
			}
		}
	}

	if (InteractionSphere->bUseWorldVisibilityControl)
	{
		VisibilityControlledSphereCount = FMath::Max(VisibilityControlledSphereCount - 1, 0);
	}

	RequestVisibleActorsRefresh();
}

void UGSS_InteractionWorldSubsystem::NotifyInteractionSphereVisibilityControlChanged(UGSS_InteractionSphereComponent* InteractionSphere, bool bOldUseWorldVisibilityControl)
{
	if (!IsValid(InteractionSphere) || bOldUseWorldVisibilityControl == InteractionSphere->bUseWorldVisibilityControl)
	{
		return;
	}

	if (bOldUseWorldVisibilityControl)
	{
		VisibilityControlledSphereCount = FMath::Max(VisibilityControlledSphereCount - 1, 0);
	}
	else
	{
		++VisibilityControlledSphereCount;
	}

	RequestVisibleActorsRefresh();
}

void UGSS_InteractionWorldSubsystem::SetActorInteractionSpheresVisible(AActor* Actor, bool bVisible)
{
	SetActorVisibleInternal(Actor, bVisible);
}

void UGSS_InteractionWorldSubsystem::SetActorInteractionGroupVisible(AActor* Actor, FName ToolGroup, bool bVisible)
{
	if (!IsValid(Actor))
	{
		return;
	}

	TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>>* ActorSpheres = SpheresByActor.Find(Actor);
	if (!ActorSpheres)
	{
		return;
	}

	for (int32 Index = ActorSpheres->Num() - 1; Index >= 0; --Index)
	{
		UGSS_InteractionSphereComponent* InteractionSphere = (*ActorSpheres)[Index].Get();
		if (!IsValid(InteractionSphere))
		{
			ActorSpheres->RemoveAtSwap(Index);
			continue;
		}

		if (InteractionSphere->ToolGroup == ToolGroup)
		{
			InteractionSphere->SetInteractionVisible(bVisible);
		}
	}
}

TArray<UGSS_InteractionSphereComponent*> UGSS_InteractionWorldSubsystem::GetActorInteractionSpheres(AActor* Actor) const
{
	TArray<UGSS_InteractionSphereComponent*> Result;
	if (!IsValid(Actor))
	{
		return Result;
	}

	const TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>>* ActorSpheres = SpheresByActor.Find(Actor);
	if (!ActorSpheres)
	{
		return Result;
	}

	for (const TWeakObjectPtr<UGSS_InteractionSphereComponent>& SpherePtr : *ActorSpheres)
	{
		if (UGSS_InteractionSphereComponent* InteractionSphere = SpherePtr.Get())
		{
			Result.Add(InteractionSphere);
		}
	}

	return Result;
}

UGSS_InteractionSphereComponent* UGSS_InteractionWorldSubsystem::FindSnapTarget(UGSS_InteractionSphereComponent* SourceSphere, const FVector& DesiredWorldLocation, float SnapDistance) const
{
	if (!IsValid(SourceSphere) || SnapDistance <= 0.0f)
	{
		return nullptr;
	}

	UGSS_InteractionSphereComponent* BestTarget = nullptr;
	float BestDistanceSquared = FMath::Square(SnapDistance);

	for (const TWeakObjectPtr<UGSS_InteractionSphereComponent>& SpherePtr : RegisteredSpheres)
	{
		UGSS_InteractionSphereComponent* Candidate = SpherePtr.Get();
		if (!IsValid(Candidate) || Candidate == SourceSphere || !Candidate->IsVisible())
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(Candidate->GetComponentLocation(), DesiredWorldLocation);
		if (DistanceSquared <= BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			BestTarget = Candidate;
		}
	}

	return BestTarget;
}

void UGSS_InteractionWorldSubsystem::RefreshVisibleActors()
{
	CompactInvalidItems();

	if (!bWorldVisibilityControlEnabled)
	{
		bNeedsVisibilityRefresh = false;
		return;
	}

	AActor* OldSelected = LastAppliedSelectedActor.Get();
	AActor* OldHovered = LastAppliedHoveredActor.Get();
	AActor* NewSelected = SelectedActor.Get();
	AActor* NewHovered = HoveredActor.Get();

	if (OldSelected != NewSelected && OldSelected != NewHovered)
	{
		SetActorVisibleInternal(OldSelected, false);
	}

	if (OldHovered != NewHovered && OldHovered != NewSelected)
	{
		SetActorVisibleInternal(OldHovered, false);
	}

	SetActorVisibleInternal(NewSelected, true);
	if (NewHovered != NewSelected)
	{
		SetActorVisibleInternal(NewHovered, true);
	}

	LastAppliedSelectedActor = NewSelected;
	LastAppliedHoveredActor = NewHovered;
	bNeedsVisibilityRefresh = false;
}

void UGSS_InteractionWorldSubsystem::SetActorVisibleInternal(AActor* Actor, bool bVisible)
{
	if (!IsValid(Actor))
	{
		return;
	}

	TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>>* ActorSpheres = SpheresByActor.Find(Actor);
	if (!ActorSpheres)
	{
		return;
	}

	for (int32 Index = ActorSpheres->Num() - 1; Index >= 0; --Index)
	{
		UGSS_InteractionSphereComponent* InteractionSphere = (*ActorSpheres)[Index].Get();
		if (!IsValid(InteractionSphere))
		{
			ActorSpheres->RemoveAtSwap(Index);
			continue;
		}

		if (InteractionSphere->bUseWorldVisibilityControl)
		{
			InteractionSphere->SetInteractionVisible(bVisible);
		}
	}
}

void UGSS_InteractionWorldSubsystem::RequestVisibleActorsRefresh()
{
	bNeedsVisibilityRefresh = true;
}

AActor* UGSS_InteractionWorldSubsystem::TraceHoveredActor() const
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}

	APlayerController* PlayerController = World->GetFirstPlayerController();
	if (!IsValid(PlayerController))
	{
		return nullptr;
	}

	FVector RayOrigin = FVector::ZeroVector;
	FVector RayDirection = FVector::ForwardVector;
	if (!PlayerController->DeprojectMousePositionToWorld(RayOrigin, RayDirection))
	{
		return nullptr;
	}

	FHitResult HitResult;
	const FVector TraceEnd = RayOrigin + RayDirection.GetSafeNormal() * 1000000.0f;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GSSInteractionHoveredActorTrace), true);

	return World->LineTraceSingleByChannel(HitResult, RayOrigin, TraceEnd, ECC_Visibility, QueryParams)
		? HitResult.GetActor()
		: nullptr;
}

void UGSS_InteractionWorldSubsystem::CompactInvalidItems()
{
	RegisteredSpheres.RemoveAll([](const TWeakObjectPtr<UGSS_InteractionSphereComponent>& SpherePtr)
	{
		return !SpherePtr.IsValid();
	});

	for (auto It = SpheresByActor.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
			continue;
		}

		TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>>& ActorSpheres = It.Value();
		ActorSpheres.RemoveAll([](const TWeakObjectPtr<UGSS_InteractionSphereComponent>& SpherePtr)
		{
			return !SpherePtr.IsValid();
		});

		if (ActorSpheres.IsEmpty())
		{
			It.RemoveCurrent();
		}
	}
}
