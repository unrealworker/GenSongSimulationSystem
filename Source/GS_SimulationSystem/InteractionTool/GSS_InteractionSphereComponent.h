// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GSS_InteractionTypes.h"
#include "Components/StaticMeshComponent.h"
#include "GSS_InteractionSphereComponent.generated.h"

class APlayerController;
class UGSS_InteractionWorldSubsystem;
class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSS_InteractionSpherePositionChanged, UGSS_InteractionSphereComponent*, InteractionSphere, FVector, NewWorldLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSS_InteractionSphereDragEvent, UGSS_InteractionSphereComponent*, InteractionSphere, FVector, WorldLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSS_InteractionSphereHoverEvent, UGSS_InteractionSphereComponent*, InteractionSphere);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSS_InteractionSphereSnapEvent, UGSS_InteractionSphereComponent*, InteractionSphere, UGSS_InteractionSphereComponent*, SnapTarget);

UCLASS(ClassGroup=(GS), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UGSS_InteractionSphereComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UGSS_InteractionSphereComponent();

	virtual void OnRegister() override;
	virtual void OnUnregister() override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Sphere")
	void SetDragMoveType(EGSS_InteractionDragMoveType InDragMoveType);

	UFUNCTION(BlueprintPure, Category = "GS|Interaction Sphere")
	EGSS_InteractionDragMoveType GetDragMoveType() const { return DragMoveType; }

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Sphere")
	virtual void SetInteractionVisible(bool bInVisible);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Sphere")
	virtual void StartDrag();

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Sphere")
	virtual void EndDrag();

	UFUNCTION(BlueprintPure, Category = "GS|Interaction Sphere")
	bool IsDragging() const { return bIsDragging; }

	UFUNCTION(BlueprintPure, Category = "GS|Interaction Sphere")
	UGSS_InteractionSphereComponent* GetCurrentSnapTarget() const { return CurrentSnapTarget.Get(); }

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Sphere")
	void SetUseWorldVisibilityControl(bool bInUseWorldVisibilityControl);

	UFUNCTION(BlueprintCallable, Category = "GS|Interaction Sphere")
	void RefreshIconMaterial();

	UPROPERTY(BlueprintAssignable, Category = "GS|Interaction Sphere")
	FGSS_InteractionSpherePositionChanged OnInteractionPositionChanged;

	UPROPERTY(BlueprintAssignable, Category = "GS|Interaction Sphere")
	FGSS_InteractionSphereDragEvent OnInteractionDragStarted;

	UPROPERTY(BlueprintAssignable, Category = "GS|Interaction Sphere")
	FGSS_InteractionSphereDragEvent OnInteractionDragEnded;

	UPROPERTY(BlueprintAssignable, Category = "GS|Interaction Sphere")
	FGSS_InteractionSphereHoverEvent OnInteractionHoverBegin;

	UPROPERTY(BlueprintAssignable, Category = "GS|Interaction Sphere")
	FGSS_InteractionSphereHoverEvent OnInteractionHoverEnd;

	UPROPERTY(BlueprintAssignable, Category = "GS|Interaction Sphere")
	FGSS_InteractionSphereSnapEvent OnInteractionSnapped;

	UPROPERTY(BlueprintAssignable, Category = "GS|Interaction Sphere")
	FGSS_InteractionSphereSnapEvent OnInteractionUnsnapped;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	FName ToolId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	FName ToolGroup;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	EGSS_InteractionDragMoveType DragMoveType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	bool bUseOwnerLocalAxis;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float ScreenSize;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	bool bKeepScreenSize;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	bool bAutoEnablePlayerMouseEvents;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	bool bUseWorldVisibilityControl;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	bool bUseCustomDepthOnHover;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	int32 HoverCustomDepthStencilValue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	TMap<EGSS_InteractionDragMoveType, UMaterialInterface*> DragIconMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere")
	UMaterialInterface* HoverOverrideMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere|Free Drag")
	TEnumAsByte<ECollisionChannel> FreeDragTraceChannel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere|Free Drag", meta = (ClampMin = "100.0", UIMin = "100.0"))
	float FreeDragTraceDistance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere|Free Drag")
	TArray<AActor*> ExtraFreeDragIgnoredActors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere|Snap")
	bool bEnableSnapToInteractionSphere;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere|Snap", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SnapDistance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Interaction Sphere|Snap", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float UnsnapDistance;

protected:
	UFUNCTION()
	void HandleClicked(UPrimitiveComponent* TouchedComponent, FKey ButtonPressed);

	UFUNCTION()
	void HandleBeginCursorOver(UPrimitiveComponent* TouchedComponent);

	UFUNCTION()
	void HandleEndCursorOver(UPrimitiveComponent* TouchedComponent);

protected:
	bool TryGetPlayerController(APlayerController*& OutPlayerController) const;
	bool TryGetMouseRay(FVector& OutRayOrigin, FVector& OutRayDirection) const;
	bool TryGetAxisDragLocation(FVector& OutWorldLocation) const;
	bool TryGetFreeDragLocation(FVector& OutWorldLocation) const;
	virtual void UpdateDrag();
	virtual FVector ApplySnapToWorldLocation(const FVector& DesiredWorldLocation);
	void UpdateScreenFixedScale();
	void ApplyHoverState(bool bInHovered);
	void AddIgnoredChildComponents(const USceneComponent* SceneComponent, FCollisionQueryParams& QueryParams) const;
	FVector GetDragAxis() const;
	float GetClosestScalarOnAxis(const FVector& RayOrigin, const FVector& RayDirection, const FVector& AxisOrigin, const FVector& AxisDirection) const;
	UGSS_InteractionWorldSubsystem* GetCachedInteractionSubsystem();

	UPROPERTY(Transient)
	UMaterialInterface* CachedNormalMaterial;

	UPROPERTY(Transient)
	TWeakObjectPtr<UGSS_InteractionWorldSubsystem> CachedInteractionSubsystem;

	bool bIsDragging;
	bool bIsHovered;
	bool bIsInteractionVisible;
	FVector DragStartWorldLocation;
	float DragStartAxisScalar;
	TWeakObjectPtr<UGSS_InteractionSphereComponent> CurrentSnapTarget;
};
