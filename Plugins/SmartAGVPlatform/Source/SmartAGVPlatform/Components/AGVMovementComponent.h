// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AGVMovementComponent.generated.h"


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class SMARTAGVPLATFORM_API UAGVMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAGVMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetTargetWithTime(const FVector& NewLocation, const FRotator& NewRotation, float TimeToTarget);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool HasReachedTarget() const { return !bIsMoving; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float LocationTolerance = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float RotationTolerance = 1.0f;

protected:
	virtual void BeginPlay() override;

private:
	FVector StartLocation;
	FRotator StartRotation;
	FVector TargetLocation;
	FRotator TargetRotation;

	float RemainingTime = 0.0f;
	float TotalTime = 0.0f;
	bool bIsMoving = false;

	void CalculateMovementParameters();
	float TranslationSpeed = 0.0f;
	float RotationSpeed = 0.0f;
};
