// Fill out your copyright notice in the Description page of Project Settings.

#include "DuplicateRuntimeSubObjectsComponent.h"

#include "GameFramework/Actor.h"

UDuplicateRuntimeSubObjectsComponent::UDuplicateRuntimeSubObjectsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDuplicateRuntimeSubObjectsComponent::AddRuntimeSubObjectToDuplicate(AActor* Actor)
{
	if (IsValid(Actor) && Actor != GetOwner())
	{
		RuntimeSubObjectsToDuplicate.AddUnique(Actor);
	}
}

void UDuplicateRuntimeSubObjectsComponent::RemoveRuntimeSubObjectToDuplicate(AActor* Actor)
{
	RuntimeSubObjectsToDuplicate.Remove(Actor);
}

void UDuplicateRuntimeSubObjectsComponent::ClearRuntimeSubObjectsToDuplicate()
{
	RuntimeSubObjectsToDuplicate.Reset();
}
