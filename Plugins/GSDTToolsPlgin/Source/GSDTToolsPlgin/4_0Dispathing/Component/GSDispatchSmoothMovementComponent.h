#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GSDispatchSmoothMovementComponent.generated.h"

UCLASS(BlueprintType, ClassGroup = (GSDTTools), meta = (BlueprintSpawnableComponent))
class GSDTTOOLSPLGIN_API UGSDispatchSmoothMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGSDispatchSmoothMovementComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement")
	bool bEnableSmoothing = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement", meta = (ClampMin = "0.0"))
	float DefaultSmoothingDuration = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement", meta = (ClampMin = "0.0"))
	float MinSmoothingDuration = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement", meta = (ClampMin = "0.0"))
	float MaxSmoothingDuration = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement", meta = (ClampMin = "0.0"))
	float DurationScale = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement", meta = (ClampMin = "0.0"))
	float TeleportDistanceThreshold = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement", meta = (ClampMin = "0.01"))
	float SimulationRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement")
	bool bUseSimulationRateToLimitDuration = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement")
	bool bSmoothRotation = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement")
	bool bUseEaseInOut = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching|Smooth Movement")
	bool bApplyTargetScale = false;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Smooth Movement")
	void SetSmoothTargetTransform(const FTransform& TargetTransform, bool bTeleport = false);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Smooth Movement")
	void SetSmoothTargetTransformWithRate(const FTransform& TargetTransform, float InSimulationRate, bool bTeleport = false);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Smooth Movement")
	void TeleportToTransform(const FTransform& TargetTransform);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Smooth Movement")
	void ResetSmoothing();

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Smooth Movement")
	void SetSimulationRate(float InSimulationRate);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|Dispatching|Smooth Movement")
	bool IsSmoothingActive() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|Dispatching|Smooth Movement")
	FTransform GetCurrentTargetTransform() const;

private:
	float ComputeMoveDuration(double NowSeconds) const;
	FTransform BuildTransformForOwner(const FTransform& InTransform) const;
	void ApplyTransformToOwner(const FTransform& InTransform, ETeleportType TeleportType) const;

	FTransform StartTransform;
	FTransform TargetTransform;
	double MoveStartTimeSeconds = 0.0;
	double LastTargetReceiveTimeSeconds = 0.0;
	float ActiveMoveDuration = 0.0f;
	bool bHasReceivedTarget = false;
	bool bIsMoving = false;
};
