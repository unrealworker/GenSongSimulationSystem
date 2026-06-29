#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WCSStackerTaskComponent.generated.h"

class UWCSDispatchSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSOutboundTaskRequestedPin, const FString&, TaskId, int32, PreferredEntryConveyorCode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSPutToEntryRequestedPin, const FString&, TaskId, int32, EntryConveyorCode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSPickupFromExitRequestedPin, const FString&, TaskId, int32, ExitConveyorCode);

UCLASS(BlueprintType, ClassGroup = (GSDTTools), meta = (BlueprintSpawnableComponent))
class GSDTTOOLSPLGIN_API UWCSStackerTaskComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWCSStackerTaskComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching")
	FString DeviceId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching")
	TArray<int32> BoundEntryCodes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching")
	TArray<int32> BoundExitCodes;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	bool bBusy = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString CurrentTaskId;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSOutboundTaskRequestedPin OnRequestOutboundTask;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSPutToEntryRequestedPin OnRequestPutToEntry;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSPickupFromExitRequestedPin OnRequestPickupFromExit;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void RequestOutboundTask(const FString& TaskId, int32 PreferredEntryConveyorCode);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void RequestPutToEntry(const FString& TaskId, int32 EntryConveyorCode);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void RequestPickupFromExit(const FString& TaskId, int32 ExitConveyorCode);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmPutToEntry(const FString& TaskId, int32 EntryConveyorCode, AActor* MaterialActor, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmPickupFromExit(const FString& TaskId, int32 ExitConveyorCode, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool SupportsEntry(int32 EntryConveyorCode) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool SupportsExit(int32 ExitConveyorCode) const;

	void MarkIdleIfTaskMatches(const FString& TaskId);

private:
	UWCSDispatchSubsystem* ResolveSubsystem() const;
};
