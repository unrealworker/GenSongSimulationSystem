// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GS_ModePawnBase.h"
#include "GS_RuntimeModePawn.generated.h"

class APlayerController;

UENUM(BlueprintType)
enum class EGS_RuntimeModePawnMoveMode : uint8
{
	AdaptiveSpeed UMETA(DisplayName = "Adaptive Speed"),
	GrabScreen UMETA(DisplayName = "Grab Screen")
};

USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGS_RuntimeModePawnConfig : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float MinSpringArmLength = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float MaxSpringArmLength = 15000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float CurrentSpringArmLength = 5500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float MinMoveSpeed = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float MaxMoveSpeed = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	TArray<FVector> MovementRangePoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float CurrentPitch = -45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float CurrentYaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	FVector CurrentWorldLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float MinPitch = -89.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	float MaxPitch = 89.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	bool bEnableSpringArmLag = true;
};

UCLASS(Blueprintable)
class GS_SIMULATIONSYSTEM_API AGS_RuntimeModePawn : public AGS_ModePawnBase
{
	GENERATED_BODY()

public:
	AGS_RuntimeModePawn();

	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "GS|Runtime Pawn")
	bool ResetPawn(FName Name);

	UFUNCTION(BlueprintCallable, Category = "GS|Runtime Pawn")
	void ApplyConfig(const FGS_RuntimeModePawnConfig& InConfig);

	UFUNCTION(BlueprintCallable, Category = "GS|Runtime Pawn")
	void SetView(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength);

	UFUNCTION(BlueprintCallable, Category = "GS|Runtime Pawn")
	void SetMoveMode(EGS_RuntimeModePawnMoveMode InMoveMode);

	UFUNCTION(BlueprintPure, Category = "GS|Runtime Pawn")
	FGS_RuntimeModePawnConfig GetCurrentConfig() const;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn")
	TObjectPtr<UDataTable> ConfigDataTable;

protected:
	virtual void BeginPlay() override;
	virtual FVector ClampFlyToLocation(const FVector& InLocation) const override;
	virtual float ClampFlyToPitch(float InPitch) const override;
	virtual float ClampFlyToSpringArmLength(float InSpringArmLength) const override;
	virtual FVector GetViewLocation() const override;
	virtual float GetViewPitch() const override;
	virtual float GetViewYaw() const override;
	virtual float GetViewSpringArmLength() const override;
	virtual void ApplyViewState(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength) override;
	virtual bool ApplyCameraViewForSeamlessSwitch(const FVector& CameraWorldLocation, const FRotator& CameraWorldRotation, float SourceSpringArmLength) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn|Input")
	bool bEnableMouseControl;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn|Input")
	EGS_RuntimeModePawnMoveMode MoveMode;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn|Input", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float RotationSensitivity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn|Input", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float PanSensitivity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn|Input", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float ZoomSensitivity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Runtime Pawn|Camera")
	FGS_RuntimeModePawnConfig RuntimeConfig;

private:
	void UpdateMouseControl(float DeltaTime);
	void UpdateSpringArmLengthInterpolation(float DeltaTime);
	void UpdateAdaptiveSpeedPan(APlayerController* PlayerController, const FVector2D& MouseDelta);
	void UpdateGrabScreenPan(APlayerController* PlayerController, bool bRightMouseDown, const FVector2D& CurrentMousePosition, const FVector2D& MouseDelta);
	bool TryGetMouseGrabPoint(APlayerController* PlayerController, const FVector2D& MousePosition, FVector& OutWorldLocation) const;
	bool TryProjectScreenPointToGrabPlane(const FVector2D& ScreenPosition, FVector& OutWorldLocation) const;
	void ClampRuntimeConfig();
	float GetAdaptiveMoveSpeed(APlayerController* PlayerController) const;
	float GetAdaptiveZoomSpeed(APlayerController* PlayerController) const;
	float GetCameraFocusDistance(APlayerController* PlayerController) const;
	FVector ClampLocationToMovementRange(const FVector& InLocation) const;
	bool TryGetPlayerController(APlayerController*& OutPlayerController) const;
	void ApplyRuntimeConfigToComponents();
	void ResetSpringArmLagState();

	float TargetSpringArmLength;
	FVector2D LastMousePosition;
	bool bHasLastMousePosition;
	bool bWasRightMouseDown;
	bool bIsRightMouseDragActive;
	FVector2D RightMouseDownPosition;
	bool bIsGrabPanning;
	FVector2D GrabMousePosition;
	FVector GrabCameraLocation;
	FVector GrabCameraForward;
	FVector GrabCameraRight;
	FVector GrabCameraUp;
	FVector GrabPlaneOrigin;
	FVector GrabPlaneNormal;
	FVector GrabStartWorldPoint;
	FVector GrabPreviousWorldPoint;
	FVector2D GrabViewportSize;
	float GrabHalfHorizontalFOVRadians;
};
