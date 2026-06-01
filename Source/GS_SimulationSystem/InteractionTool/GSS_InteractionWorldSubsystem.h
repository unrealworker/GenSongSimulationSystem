// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GSS_InteractionWorldSubsystem.generated.h"

class UGSS_InteractionSphereComponent;

UCLASS()
class GS_SIMULATIONSYSTEM_API UGSS_InteractionWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool IsTickable() const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void SetSelectedInteractionActor(AActor* InSelectedActor);

	UFUNCTION(BlueprintPure, Category = "GS|Interaction Tool")
	AActor* GetSelectedInteractionActor() const { return SelectedActor.Get(); }

	UFUNCTION(BlueprintPure, Category = "GS|Interaction Tool")
	AActor* GetHoveredInteractionActor() const { return HoveredActor.Get(); }

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void SetWorldVisibilityControlEnabled(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void RegisterInteractionSphere(UGSS_InteractionSphereComponent* InteractionSphere);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void UnregisterInteractionSphere(UGSS_InteractionSphereComponent* InteractionSphere);

	void NotifyInteractionSphereVisibilityControlChanged(UGSS_InteractionSphereComponent* InteractionSphere, bool bOldUseWorldVisibilityControl);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void SetActorInteractionSpheresVisible(AActor* Actor, bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Tool")
	void SetActorInteractionGroupVisible(AActor* Actor, FName ToolGroup, bool bVisible);

	UFUNCTION(BlueprintPure, Category = "GS|Interaction Tool")
	TArray<UGSS_InteractionSphereComponent*> GetActorInteractionSpheres(AActor* Actor) const;

	UGSS_InteractionSphereComponent* FindSnapTarget(UGSS_InteractionSphereComponent* SourceSphere, const FVector& DesiredWorldLocation, float SnapDistance) const;

private:
	void RefreshVisibleActors();
	void SetActorVisibleInternal(AActor* Actor, bool bVisible);
	void RequestVisibleActorsRefresh();
	AActor* TraceHoveredActor() const;
	void CompactInvalidItems();

	TMap<TWeakObjectPtr<AActor>, TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>>> SpheresByActor;
	TArray<TWeakObjectPtr<UGSS_InteractionSphereComponent>> RegisteredSpheres;
	TWeakObjectPtr<AActor> SelectedActor;
	TWeakObjectPtr<AActor> HoveredActor;
	TWeakObjectPtr<AActor> LastAppliedSelectedActor;
	TWeakObjectPtr<AActor> LastAppliedHoveredActor;
	bool bWorldVisibilityControlEnabled = true;
	bool bNeedsVisibilityRefresh = true;
	int32 VisibilityControlledSphereCount = 0;
};
