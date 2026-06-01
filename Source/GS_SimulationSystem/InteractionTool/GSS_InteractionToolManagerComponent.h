// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GSS_InteractionTypes.h"
#include "Components/ActorComponent.h"
#include "GSS_InteractionToolManagerComponent.generated.h"

class UGSS_InteractionSphereComponent;
class UGSS_InteractionWorldSubsystem;
class UGSS_SpawnInteractionSphereComponent;
class USceneComponent;

UCLASS(ClassGroup=(GS), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UGSS_InteractionToolManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGSS_InteractionToolManagerComponent();

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	UGSS_InteractionSphereComponent* CreateInteractionSphere(
		FName ToolId,
		FName ToolGroup,
		EGSS_InteractionDragMoveType DragMoveType,
		USceneComponent* AttachParent,
		FVector RelativeLocation);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	UGSS_SpawnInteractionSphereComponent* CreateSpawnInteractionSphere(
		FName ToolId,
		FName ToolGroup,
		EGSS_InteractionDragMoveType DragMoveType,
		USceneComponent* AttachParent,
		FVector RelativeLocation);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void SetAllInteractionSpheresVisible(bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void SetInteractionGroupVisible(FName ToolGroup, bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void SetAsSelectedInteractionActor();

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void ClearSelectedInteractionActor();

	UFUNCTION(BlueprintPure, Category = "GS|Interaction Tool")
	TArray<UGSS_InteractionSphereComponent*> GetOwnerInteractionSpheres() const;

private:
	UGSS_InteractionWorldSubsystem* GetCachedInteractionSubsystem() const;

	UPROPERTY(Transient)
	mutable TWeakObjectPtr<UGSS_InteractionWorldSubsystem> CachedInteractionSubsystem;
};
