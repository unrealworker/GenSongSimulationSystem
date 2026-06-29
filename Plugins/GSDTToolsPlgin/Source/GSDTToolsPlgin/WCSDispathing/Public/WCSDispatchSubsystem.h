#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TimerManager.h"
#include "WCSDispatchTypes.h"
#include "WCSDispatchSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWCSTaskCreatedPin, const FString&, TaskId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSTaskStateChangedPin, const FString&, TaskId, EWCSTaskState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSConveyorTaskPin, int32, ConveyorCode, const FString&, TaskId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSTaskBlockedPin, const FString&, TaskId, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWCSDiagnosticPin, const FString&, DiagnosticText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FWCSMaterialMoveRequestedPin, const FString&, TaskId, int32, FromConveyorCode, int32, ToConveyorCode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWCSMaterialArrivedExitPin, const FString&, TaskId, int32, ExitConveyorCode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWCSMaterialPositionsUpdatedPin, const TArray<FWCSMaterialPositionUpdate>&, MaterialPositions);

UCLASS(BlueprintType)
class GSDTTOOLSPLGIN_API UWCSDispatchSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching", meta = (ClampMin = "0.05"))
	float DispatchUpdateIntervalSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching", meta = (ClampMin = "0.01", UIMin = "0.1", UIMax = "10.0"))
	float DispatchSpeedMultiplier = 1.0f;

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

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSMaterialMoveRequestedPin OnMaterialMoveRequested;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSMaterialArrivedExitPin OnMaterialArrivedExit;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|WCS Dispatching")
	FWCSMaterialPositionsUpdatedPin OnMaterialPositionsUpdated;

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
	void PauseAllTasks();

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void ResumeAllTasks();

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ClearTask(const FString& TaskId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void ClearAllTasks();

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmPutToEntry(const FString& TaskId, int32 EntryConveyorCode, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmMaterialArrived(const FString& TaskId, int32 ConveyorCode, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	bool ConfirmPickupFromExit(const FString& TaskId, int32 ExitConveyorCode, FString& OutError);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool GetTaskState(const FString& TaskId, FWCSTaskRuntime& OutTask, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool GetConveyorState(int32 ConveyorCode, FWCSConveyorRuntimeState& OutState, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool IsConveyorOccupied(int32 ConveyorCode, FString& OutTaskId, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	TArray<FWCSMaterialRuntime> GetAllActiveMaterials() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool GetMaterialState(const FString& TaskId, FWCSMaterialRuntime& OutMaterial, FString& OutError) const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	TArray<FWCSTaskRuntime> GetPendingTasks() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	TArray<FWCSTaskRuntime> GetBlockedTasks() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	FString GetDispatchDiagnostics() const;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|WCS Dispatching")
	void SetDispatchSpeedMultiplier(float InMultiplier);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	float GetEffectiveDispatchIntervalSeconds() const;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|WCS Dispatching")
	bool IsDispatchPaused() const;

	virtual void Deinitialize() override;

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
	void TryDispatchActiveMaterials();
	void TryRequestExitPickup(FWCSMaterialRuntime& Material);
	void StartDispatchTimer();
	void StopDispatchTimer();
	void TickDispatch();
	void BroadcastMaterialPositions();
	bool HasActiveMaterials() const;
	void BroadcastDiagnostic(const FString& Message);
	void RemoveTaskRuntime(const FString& TaskId);

	TMap<int32, FWCSConveyorTopologyNode> TopologyByCode;
	TMap<int32, TArray<int32>> PreviousCodesByCode;
	TArray<int32> EntryCodes;
	TArray<int32> ExitCodes;
	TMap<int32, FWCSConveyorRuntimeState> ConveyorStates;
	TMap<FString, FWCSTaskRuntime> TasksById;
	TMap<FString, FWCSMaterialRuntime> MaterialsByTaskId;
	TArray<FString> PendingTaskIds;
	FString LastDiagnostic;
	FTimerHandle DispatchTimerHandle;
	int32 TaskSequence = 0;
	bool bDispatchPaused = false;
};
