// Fill out your copyright notice in the Description page of Project Settings.

#include "GSS_InteractionToolManagerComponent.h"

#include "GSS_InteractionSphereComponent.h"
#include "GSS_InteractionWorldSubsystem.h"
#include "GSS_SpawnInteractionSphereComponent.h"
#include "GameFramework/Actor.h"

UGSS_InteractionToolManagerComponent::UGSS_InteractionToolManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UGSS_InteractionSphereComponent* UGSS_InteractionToolManagerComponent::CreateInteractionSphere(
	FName ToolId,
	FName ToolGroup,
	EGSS_InteractionDragMoveType DragMoveType,
	USceneComponent* AttachParent,
	FVector RelativeLocation)
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return nullptr;
	}

	USceneComponent* FinalAttachParent = AttachParent != nullptr ? AttachParent : Owner->GetRootComponent();
	if (FinalAttachParent == nullptr)
	{
		return nullptr;
	}

	UGSS_InteractionSphereComponent* InteractionSphere = NewObject<UGSS_InteractionSphereComponent>(Owner);
	if (!IsValid(InteractionSphere))
	{
		return nullptr;
	}

	InteractionSphere->ToolId = ToolId;
	InteractionSphere->ToolGroup = ToolGroup;
	InteractionSphere->DragMoveType = DragMoveType;
	InteractionSphere->SetupAttachment(FinalAttachParent);
	Owner->AddInstanceComponent(InteractionSphere);
	InteractionSphere->RegisterComponent();
	InteractionSphere->SetRelativeLocation(RelativeLocation);
	InteractionSphere->RefreshIconMaterial();
	return InteractionSphere;
}

UGSS_SpawnInteractionSphereComponent* UGSS_InteractionToolManagerComponent::CreateSpawnInteractionSphere(
	FName ToolId,
	FName ToolGroup,
	EGSS_InteractionDragMoveType DragMoveType,
	USceneComponent* AttachParent,
	FVector RelativeLocation)
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return nullptr;
	}

	USceneComponent* FinalAttachParent = AttachParent != nullptr ? AttachParent : Owner->GetRootComponent();
	if (FinalAttachParent == nullptr)
	{
		return nullptr;
	}

	UGSS_SpawnInteractionSphereComponent* InteractionSphere = NewObject<UGSS_SpawnInteractionSphereComponent>(Owner);
	if (!IsValid(InteractionSphere))
	{
		return nullptr;
	}

	InteractionSphere->ToolId = ToolId;
	InteractionSphere->ToolGroup = ToolGroup;
	InteractionSphere->DragMoveType = DragMoveType;
	InteractionSphere->SetupAttachment(FinalAttachParent);
	Owner->AddInstanceComponent(InteractionSphere);
	InteractionSphere->RegisterComponent();
	InteractionSphere->SetRelativeLocation(RelativeLocation);
	InteractionSphere->RefreshIconMaterial();
	return InteractionSphere;
}

void UGSS_InteractionToolManagerComponent::SetAllInteractionSpheresVisible(bool bVisible)
{
	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		InteractionSubsystem->SetActorInteractionSpheresVisible(GetOwner(), bVisible);
	}
}

void UGSS_InteractionToolManagerComponent::SetInteractionGroupVisible(FName ToolGroup, bool bVisible)
{
	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		InteractionSubsystem->SetActorInteractionGroupVisible(GetOwner(), ToolGroup, bVisible);
	}
}

void UGSS_InteractionToolManagerComponent::SetAsSelectedInteractionActor()
{
	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		InteractionSubsystem->SetSelectedInteractionActor(GetOwner());
	}
}

void UGSS_InteractionToolManagerComponent::ClearSelectedInteractionActor()
{
	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		if (InteractionSubsystem->GetSelectedInteractionActor() == GetOwner())
		{
			InteractionSubsystem->SetSelectedInteractionActor(nullptr);
		}
	}
}

TArray<UGSS_InteractionSphereComponent*> UGSS_InteractionToolManagerComponent::GetOwnerInteractionSpheres() const
{
	if (UGSS_InteractionWorldSubsystem* InteractionSubsystem = GetCachedInteractionSubsystem())
	{
		return InteractionSubsystem->GetActorInteractionSpheres(GetOwner());
	}

	return TArray<UGSS_InteractionSphereComponent*>();
}

UGSS_InteractionWorldSubsystem* UGSS_InteractionToolManagerComponent::GetCachedInteractionSubsystem() const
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
