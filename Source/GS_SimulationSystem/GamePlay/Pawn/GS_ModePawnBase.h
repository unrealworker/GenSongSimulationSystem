// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GS_ModePawnBase.generated.h"

class AActor;
class UCameraComponent;
class USphereComponent;
class USpringArmComponent;

UENUM(BlueprintType)
enum class EGSFocusYawDirection : uint8
{
	X UMETA(DisplayName = "X"),
	Y UMETA(DisplayName = "Y"),
	NegativeX UMETA(DisplayName = "-X"),
	NegativeY UMETA(DisplayName = "-Y")
};

UCLASS(Abstract, Blueprintable)
class GS_SIMULATIONSYSTEM_API AGS_ModePawnBase : public APawn
{
	GENERATED_BODY()

public:
	AGS_ModePawnBase();

	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "GS|Mode Pawn|Camera")
	virtual void FlyTo(const FVector& TargetWorldLocation, float TargetPitch, float TargetYaw, float TargetSpringArmLength, float InterpSpeed = 5.0f);

	UFUNCTION(BlueprintCallable, Category = "GS|Mode Pawn|Camera", meta = (AutoCreateRefTerm = "Actors", AdvancedDisplay = "bUseCustomYaw, CustomYaw"))
	virtual bool FocusActors(const TArray<AActor*>& Actors, float ScreenRatio = 0.5f, float InterpSpeed = 10.0f, bool bForceTopDownView = false, bool bUseCustomYaw = false, EGSFocusYawDirection CustomYaw = EGSFocusYawDirection::X);

	UFUNCTION(BlueprintCallable, Category = "GS|Mode Pawn|Camera")
	bool SyncCameraViewFromModePawn(AGS_ModePawnBase* SourcePawn);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Mode Pawn|Components")
	TObjectPtr<USphereComponent> SphereCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Mode Pawn|Components")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Mode Pawn|Components")
	TObjectPtr<UCameraComponent> Camera;

	virtual FVector ClampFlyToLocation(const FVector& InLocation) const;
	virtual float ClampFlyToPitch(float InPitch) const;
	virtual float ClampFlyToSpringArmLength(float InSpringArmLength) const;
	virtual FVector GetViewLocation() const;
	virtual float GetViewPitch() const;
	virtual float GetViewYaw() const;
	virtual float GetViewSpringArmLength() const;
	virtual void ApplyViewState(const FVector& WorldLocation, float Pitch, float Yaw, float SpringArmLength);
	virtual bool ApplyCameraViewForSeamlessSwitch(const FVector& CameraWorldLocation, const FRotator& CameraWorldRotation, float SourceSpringArmLength);
	static float GetActorYawByFocusDirection(const AActor* Actor, EGSFocusYawDirection FocusYawDirection);
	/** 获取 Actor 及其附着层级中可见实体组件的合并世界包围盒。 */
	static bool GetVisibleEntityBoundsForFocus(const AActor* Actor, FBox& OutBounds);
	void StopFlyTo();
	bool IsFlyToActive() const;
	FVector CalculatePawnLocationForCameraView(const FVector& CameraWorldLocation, const FRotator& ViewRotation, float SpringArmLength) const;
	void ResetSpringArmLagStateForCurrentView();
	void DisableSpringArmLagForSeamlessSwitch();
	bool IsSpringArmLagDisabledForSeamlessSwitch() const;

private:
	void UpdateFlyTo(float DeltaTime);
	void RestoreSpringArmLagAfterSeamlessSwitch();

	bool bIsFlyToActive;
	FVector FlyToTargetLocation;
	float FlyToTargetPitch;
	float FlyToTargetYaw;
	float FlyToTargetSpringArmLength;
	float FlyToInterpSpeed;
	bool bShouldRestoreSpringArmLagAfterSeamlessSwitch;
	bool bSavedSpringArmCameraLag;
	bool bSavedSpringArmCameraRotationLag;
	int32 SeamlessSwitchLagDisableTicksRemaining;
};
