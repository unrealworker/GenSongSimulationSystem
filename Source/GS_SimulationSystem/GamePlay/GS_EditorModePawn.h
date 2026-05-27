// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GS_EditorModePawn.generated.h"

class UCameraComponent;
class USphereComponent;
class USpringArmComponent;

UCLASS(Blueprintable)
class GS_SIMULATIONSYSTEM_API AGS_EditorModePawn : public APawn
{
	GENERATED_BODY()

public:
	AGS_EditorModePawn();

	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Movement")
	void MoveForwardBackward(float AxisValue);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Movement")
	void MoveRightLeft(float AxisValue);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Movement")
	void MoveUpDown(float AxisValue);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Movement")
	void SetMoveSpeed(float NewMoveSpeed);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Camera")
	void SetLocationAndView(const FVector& Location, float Pitch, float Yaw);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Rotation")
	void RotateYaw(float AxisValue);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Rotation")
	void RotatePitch(float AxisValue);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Camera", meta = (AutoCreateRefTerm = "Actors"))
	void FocusActorsInView(const TArray<AActor*>& Actors, float PaddingScale = 2.0f, bool bForceTopDownView = false);

	UFUNCTION(BlueprintCallable, Category = "GS|Editor Mode Pawn|Camera", meta = (AutoCreateRefTerm = "Actors"))
	void FocusActorsInViewSmooth(const TArray<AActor*>& Actors, float PaddingScale = 2.0f, float InterpSpeed = 8.0f, bool bForceTopDownView = false);
	

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Editor Mode Pawn|Components")
	TObjectPtr<USphereComponent> SphereCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Editor Mode Pawn|Components")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GS|Editor Mode Pawn|Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Editor Mode Pawn|Movement", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MoveSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Editor Mode Pawn|Movement", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MinMoveSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Editor Mode Pawn|Movement", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MaxMoveSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Editor Mode Pawn|Rotation", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float RotationSpeed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Editor Mode Pawn|Rotation", meta = (ClampMin = "-89.0", ClampMax = "89.0", UIMin = "-89.0", UIMax = "89.0"))
	float MinPitchAngle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Editor Mode Pawn|Rotation", meta = (ClampMin = "-89.0", ClampMax = "89.0", UIMin = "-89.0", UIMax = "89.0"))
	float MaxPitchAngle;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GS|Editor Mode Pawn|Movement")
	bool bIsCanMove;

private:
	bool TryCalculateFocusTarget(const TArray<AActor*>& Actors, float PaddingScale, bool bForceTopDownView, FVector& OutTargetPawnLocation, FRotator& OutTargetSpringArmRotation) const;
	void UpdateFocusInterpolation(float DeltaTime);

	FVector MovementInput;
	float CurrentForwardSpeed;
	float CurrentRightSpeed; 
	float CurrentUpSpeed;
	bool bIsFocusInterpolating;
	FVector FocusTargetPawnLocation;
	FRotator FocusTargetSpringArmRotation;
	float FocusInterpolationSpeed;
};
