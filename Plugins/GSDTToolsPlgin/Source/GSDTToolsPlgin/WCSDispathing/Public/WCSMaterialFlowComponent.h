#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WCSMaterialFlowComponent.generated.h"

class UWCSDispatchSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FWCSMoveToConveyorRequestedPin, const FString&, TaskId, int32, FromConveyorCode, int32, ToConveyorCode);

UCLASS(BlueprintType, ClassGroup = (GSDTTools), meta = (BlueprintSpawnableComponent))
class GSDTTOOLSPLGIN_API UWCSMaterialFlowComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWCSMaterialFlowComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching", meta = (ClampMin = "0.01"))
	float PositionUpdateIntervalSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching")
	bool bSmoothMovement = true;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString TaskId;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 CurrentConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 TargetConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	bool bMoveInProgress = false;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSMoveToConveyorRequestedPin OnRequestMoveToConveyor;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void InitializeMaterialFlow(const FString& InTaskId, int32 InitialConveyorCode);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void RequestMoveToConveyor(const FString& InTaskId, int32 FromConveyorCode, int32 ToConveyorCode);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmArrivedConveyor(FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmMaterialArrived(const FString& InTaskId, int32 ConveyorCode, FString& OutError);

private:
	UWCSDispatchSubsystem* ResolveSubsystem() const;
};
