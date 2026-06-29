#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WCSDispatchTypes.h"
#include "WCSDispatchSubsystem.generated.h"

class UWCSMaterialFlowComponent;
class UWCSStackerTaskComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWCSTaskCreatedPin, const FString&, TaskId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSTaskStateChangedPin, const FString&, TaskId, EWCSTaskState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSConveyorTaskPin, int32, ConveyorCode, const FString&, TaskId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSTaskBlockedPin, const FString&, TaskId, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWCSDiagnosticPin, const FString&, DiagnosticText);

UCLASS(BlueprintType)
class GSDTTOOLSPLGIN_API UWCSDispatchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSTaskCreatedPin OnTaskCreated;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSTaskStateChangedPin OnTaskStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSConveyorTaskPin OnConveyorOccupied;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSConveyorTaskPin OnConveyorReleased;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSTaskBlockedPin OnTaskBlocked;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSDiagnosticPin OnDispatchDiagnosticUpdated;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool UploadConveyorTopology(const TArray<FWCSConveyorTopologyNode>& Nodes, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool UploadConveyorTopologyFromJson(const FString& JsonString, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool UploadConveyorTopologyFromFile(const FString& FilePath, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool SubmitOutboundTask(int32 TargetExitCode, int32 Priority, FString& OutTaskId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool SubmitInboundTask(int32 EntryCode, int32 TargetExitCode, int32 Priority, FString& OutTaskId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool CancelTask(const FString& TaskId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmPutToEntry(const FString& TaskId, int32 EntryConveyorCode, AActor* MaterialActor, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmMaterialArrived(const FString& TaskId, int32 ConveyorCode, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmPickupFromExit(const FString& TaskId, int32 ExitConveyorCode, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void RegisterStackerComponent(UWCSStackerTaskComponent* Component);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void UnregisterStackerComponent(UWCSStackerTaskComponent* Component);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void RegisterMaterialComponent(UWCSMaterialFlowComponent* Component);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void UnregisterMaterialComponent(UWCSMaterialFlowComponent* Component);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool GetTaskState(const FString& TaskId, FWCSTaskRuntime& OutTask, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool GetConveyorState(int32 ConveyorCode, FWCSConveyorRuntimeState& OutState, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	TArray<FWCSMaterialRuntime> GetAllActiveMaterials() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	TArray<FWCSTaskRuntime> GetPendingTasks() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	TArray<FWCSTaskRuntime> GetBlockedTasks() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	FString GetDispatchDiagnostics() const;

private:
	FString GenerateTaskId();
	void SetTaskState(FWCSTaskRuntime& Task, EWCSTaskState NewState);
	bool ValidateTopology(FString& OutError) const;
	bool BuildPath(int32 StartCode, int32 TargetCode, TArray<int32>& OutPath, FString& OutError) const;
	bool ChooseBestExit(int32 EntryCode, int32 RequestedExitCode, int32& OutExitCode, TArray<int32>& OutPath, FString& OutError) const;
	int32 ScoreExitPath(int32 ExitCode, const TArray<int32>& Path) const;
	bool IsConveyorAvailableForTask(int32 ConveyorCode, const FString& TaskId) const;
	void OccupyConveyor(int32 ConveyorCode, const FString& TaskId);
	void ReleaseConveyor(int32 ConveyorCode, const FString& TaskId);
	void ClearReservation(int32 ConveyorCode, const FString& TaskId);
	void MarkTaskBlocked(const FString& TaskId, const FString& Reason);
	void TryDispatchPendingTasks();
	void TryDispatchActiveMaterials();
	void TryRequestExitPickup(FWCSMaterialRuntime& Material);
	UWCSStackerTaskComponent* FindAvailableStackerForEntry(int32 EntryCode) const;
	UWCSStackerTaskComponent* FindAvailableStackerForExit(int32 ExitCode) const;
	UWCSMaterialFlowComponent* FindMaterialComponent(const FString& TaskId) const;
	void CompactRegisteredComponents();
	void BroadcastDiagnostic(const FString& Message);

	TMap<int32, FWCSConveyorTopologyNode> TopologyByCode;
	TMap<int32, TArray<int32>> PreviousCodesByCode;
	TArray<int32> EntryCodes;
	TArray<int32> ExitCodes;
	TMap<int32, FWCSConveyorRuntimeState> ConveyorStates;
	TMap<FString, FWCSTaskRuntime> TasksById;
	TMap<FString, FWCSMaterialRuntime> MaterialsByTaskId;
	TArray<FString> PendingTaskIds;
	TArray<TWeakObjectPtr<UWCSStackerTaskComponent>> StackerComponents;
	TMap<FString, TWeakObjectPtr<UWCSMaterialFlowComponent>> MaterialComponentsByTaskId;
	FString LastDiagnostic;
	int32 TaskSequence = 0;
};
