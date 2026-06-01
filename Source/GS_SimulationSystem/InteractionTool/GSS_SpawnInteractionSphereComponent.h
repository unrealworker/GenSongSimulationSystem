// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GSS_InteractionSphereComponent.h"
#include "GSS_SpawnInteractionSphereComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FGSS_SpawnInteractionPressed, UGSS_SpawnInteractionSphereComponent*, SpawnSphere, FVector, StartWorldLocation, FVector, AxisWorldDirection, FTransform, SuggestedSpawnTransform);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_EightParams(FGSS_SpawnInteractionPreviewEvent, UGSS_SpawnInteractionSphereComponent*, SpawnSphere, AActor*, PreviewActor, FVector, StartWorldLocation, FVector, CurrentWorldLocation, FVector, AxisWorldDirection, float, SignedAxisDistance, float, AxisLength, FTransform, SuggestedSpawnTransform);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FGSS_SpawnInteractionCanceled, UGSS_SpawnInteractionSphereComponent*, SpawnSphere, FVector, StartWorldLocation, FVector, ReleaseWorldLocation, FVector, AxisWorldDirection, float, SignedAxisDistance);

UCLASS(ClassGroup=(GS), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UGSS_SpawnInteractionSphereComponent : public UGSS_InteractionSphereComponent
{
	GENERATED_BODY()

public:
	UGSS_SpawnInteractionSphereComponent();

	virtual void BeginPlay() override;
	virtual void StartDrag() override;
	virtual void EndDrag() override;
	virtual void SetInteractionVisible(bool bInVisible) override;

	UFUNCTION(BlueprintCallable, Category = "GS|Spawn Interaction Sphere")
	AActor* SpawnAndBindActor();

	UFUNCTION(BlueprintCallable, Category = "GS|Spawn Interaction Sphere")
	void SetBoundActor(AActor* InBoundActor);

	UFUNCTION(BlueprintCallable, Category = "GS|Spawn Interaction Sphere")
	void ClearBoundActor();

	UFUNCTION(BlueprintPure, Category = "GS|Spawn Interaction Sphere")
	AActor* GetBoundActor() const { return BoundActor.Get(); }

	UFUNCTION(BlueprintCallable, Category = "GS|Spawn Interaction Sphere")
	void RefreshSpawnSphereVisibility();

	UFUNCTION(BlueprintPure, Category = "GS|Spawn Interaction Sphere")
	bool IsSpawnPreviewActive() const { return bIsSpawnPreviewActive; }

	UPROPERTY(BlueprintAssignable, Category = "GS|Spawn Interaction Sphere")
	FGSS_SpawnInteractionPressed OnSpawnPressed;

	UPROPERTY(BlueprintAssignable, Category = "GS|Spawn Interaction Sphere")
	FGSS_SpawnInteractionPreviewEvent OnSpawnPreviewStarted;

	UPROPERTY(BlueprintAssignable, Category = "GS|Spawn Interaction Sphere")
	FGSS_SpawnInteractionPreviewEvent OnSpawnPreviewUpdated;

	UPROPERTY(BlueprintAssignable, Category = "GS|Spawn Interaction Sphere")
	FGSS_SpawnInteractionPreviewEvent OnSpawnCompleted;

	UPROPERTY(BlueprintAssignable, Category = "GS|Spawn Interaction Sphere")
	FGSS_SpawnInteractionCanceled OnSpawnCanceled;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	TSubclassOf<AActor> ActorClassToSpawn;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	bool bSpawnActorWhenDragStarts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	bool bKeepSphereAtStartLocationWhileDragging;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MinDragDistanceToSpawn;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	bool bHideWhenBoundActorVisible;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	bool bAttachSpawnedActorToOwner;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	bool bUseSphereTransformForSpawn;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	FTransform RelativeSpawnTransform;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Spawn Interaction Sphere")
	UMaterialInterface* PressedOverrideMaterial;

private:
	virtual void UpdateDrag() override;

	bool ShouldHideForBoundActor() const;
	void ApplyActualVisibility();
	void ApplyPressedVisualState(bool bPressed);
	void BroadcastPreviewEvent(FGSS_SpawnInteractionPreviewEvent& EventToBroadcast, const FVector& CurrentWorldLocation, float SignedAxisDistance);
	FTransform GetSuggestedSpawnTransform(float SignedAxisDistance) const;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> BoundActor;

	bool bRequestedInteractionVisible;
	bool bIsSpawnPreviewActive;
	FVector SpawnStartWorldLocation;
	FVector LastDragWorldLocation;
	FVector SpawnAxisWorldDirection;
	float LastSignedAxisDistance;
};
