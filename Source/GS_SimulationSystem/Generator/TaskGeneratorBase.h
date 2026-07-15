// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PackageGeneratorBase.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "TaskGeneratorBase.generated.h"

class ATaskEndPointBase;
class UTEP_StrategyObjBase;
class UPackageTaskBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTaskGeneratorTaskGenerated, UPackageTaskBase*, GeneratedTask);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTaskGeneratorTaskConfirmed, UPackageTaskBase*, ConfirmedTask);

//任务终点策略
UENUM(BlueprintType)
enum class EGSS_TaskEndPointStrategy : uint8
{
	Order = 0 UMETA(DisplayName="顺序"),
	Random = 1 UMETA(DisplayName="随机")
};

UCLASS()
class GS_SIMULATIONSYSTEM_API ATaskGeneratorBase : public AActor
{
	GENERATED_BODY()

public:
	ATaskGeneratorBase();

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void Start();

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void Stop();

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void Pause();

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void Resume();

	UFUNCTION(BlueprintPure, Category="TaskGenerator")
	TArray<APackageGeneratorBase*> GetPackageGenerators() const;

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void SetTaskEndPointStrategy(EGSS_TaskEndPointStrategy NewTaskEndPointStrategy);

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	int32 GetTaskEndPoint();

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	bool ConfirmGenerateTask(int32 TaskID);

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void ClearAllTasks();

	UFUNCTION(BlueprintPure, Category="TaskGenerator")
	UPackageTaskBase* FindTaskByID(int32 TaskID) const;

	//期望每个任务运输的数量
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 TransportPackageNumber = 1;

	// 开启后，任务进入等待池并广播 OnTaskGenerated 后，会自动调用 ConfirmGenerateTask 真正创建任务。
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator", meta=(DisplayName="自动确认生成任务", ToolTip="开启后，任务生成并进入等待池后会自动调用 ConfirmGenerateTask。成功后任务会加入物料生成器任务池，并触发 OnTaskConfirmed。"))
	bool bAutoConfirmGeneratedTask = true;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	EGSS_TaskEndPointStrategy TaskEndPointStrategy = EGSS_TaskEndPointStrategy::Order;

	UPROPERTY(BlueprintReadOnly, Category="TaskGenerator")
	TArray<TObjectPtr<APackageGeneratorBase>> PackageGenerators;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="TaskGenerator")
	TMap<int32, TObjectPtr<UPackageTaskBase>> WaitingTaskPool;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="TaskGenerator")
	TMap<int32, TObjectPtr<UPackageTaskBase>> AllTaskPool;

	// 任务已生成并进入等待任务池，此时还没有真正加入物料生成器任务池，需要后续调用 ConfirmGenerateTask 确认。
	UPROPERTY(BlueprintAssignable, Category="TaskGenerator", meta=(DisplayName="任务已生成（等待确认）", ToolTip="任务对象已创建并放入任务生成器的等待任务池，此时还没有真正加入物料生成器任务池。需要后续调用 ConfirmGenerateTask 确认任务。"))
	FOnTaskGeneratorTaskGenerated OnTaskGenerated;

	// 任务已确认并成功加入物料生成器任务池，代表任务真正创建完成。
	UPROPERTY(BlueprintAssignable, Category="TaskGenerator", meta=(DisplayName="任务已确认（真正创建）", ToolTip="ConfirmGenerateTask 调用成功后触发。此时任务已经成功加入物料生成器任务池，代表任务真正创建完成。"))
	FOnTaskGeneratorTaskConfirmed OnTaskConfirmed;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 刷新场景中所有货物生成器缓存。
	void RefreshPackageGenerators();
	// 获取当前场景中所有任务终点 Actor。
	TArray<AActor*> GetTaskEndPoints() const;
	bool ShouldUseAsPackageGenerator(const APackageGeneratorBase* PackageGenerator) const;
	bool ShouldUseAsTaskEndPoint(const AActor* TaskEndPointActor) const;
	bool IsTaskGenerateIntervalReady(const APackageGeneratorBase* PackageGenerator) const;
	float GetTaskGenerateIntervalSeconds(const APackageGeneratorBase* PackageGenerator) const;
	float GetCurrentTimeFactor() const;
	void UpdateTaskGenerateElapsedSeconds();
	bool DoesTaskTypeNeedEndPoint(EGSS_PackageTaskType InPackageTaskType) const;
	int32 ResolveTaskEndPointForTaskType(EGSS_PackageTaskType InPackageTaskType);
	int32 ResolveTaskEndPointForTaskType(EGSS_PackageTaskType InPackageTaskType, AActor*& OutTaskEndPointActor);
	FVector ResolveStartPointWorldLocation(APackageGeneratorBase* PackageGenerator) const;
	FVector ResolveEndPointWorldLocation(EGSS_PackageTaskType InPackageTaskType, AActor* TaskEndPointActor) const;
	UFUNCTION()
	void HandleFlowStateChanged(EGSS_FlowState NewFlowState);
	// 确保当前任务终点策略对象已创建，并与枚举配置一致。
	void EnsureTaskEndPointStrategyObj();
	// 定时创建任务的回调入口。
	void HandleGenerateTimerTick();
	// 判断指定货物生成器当前是否允许创建新任务。
	bool CanCreateTaskForGenerator(const APackageGeneratorBase* PackageGenerator) const;

	int32 GetWaitingTaskCountForGenerator(const APackageGeneratorBase* PackageGenerator) const;
	int32 GetWaitingTransportPackageNumberForGenerator(const APackageGeneratorBase* PackageGenerator) const;
	UPackageTaskBase* BuildWaitingTask(
		APackageGeneratorBase* PackageGenerator,
		int32 EndPoint,
		int32 CurrentTransportPackageNumber,
		const FVector& StartPointWorldLocation,
		const FVector& EndPointWorldLocation);
	void BroadcastTaskGenerated(UPackageTaskBase* GeneratedTask);
	void BroadcastTaskConfirmed(UPackageTaskBase* ConfirmedTask);
	int32 GenerateTaskID();

	FTimerHandle GenerateTimerHandle;

	UPROPERTY()
	TObjectPtr<UTEP_StrategyObjBase> TaskEndPointStrategyObj;

	UPROPERTY()
	EGSS_TaskEndPointStrategy CachedTaskEndPointStrategy = EGSS_TaskEndPointStrategy::Order;

	UPROPERTY()
	int32 NextTaskID = 1;

	int32 TaskEndPoint = 0;

	UPROPERTY()
	TMap<int32, TObjectPtr<APackageGeneratorBase>> WaitingTaskPackageGenerators;

	TMap<TWeakObjectPtr<APackageGeneratorBase>, float> LastTaskGenerateTimeSeconds;
	float TaskGenerateElapsedSeconds = 0.0f;
	float LastTaskGenerateRealTimeSeconds = 0.0f;
};
