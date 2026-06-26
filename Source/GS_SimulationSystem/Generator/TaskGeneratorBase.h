// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PackageGeneratorBase.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "TaskGeneratorBase.generated.h"

class ATaskEndPointBase;
class UTEP_StrategyObjBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTaskGeneratorTaskGenerated, const FPackageTransportTask&, GeneratedTask, bool, bGenerateAGVTask);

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

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 TransportPackageNumber = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	EGSS_TaskEndPointStrategy TaskEndPointStrategy = EGSS_TaskEndPointStrategy::Order;

	UPROPERTY(BlueprintReadOnly, Category="TaskGenerator")
	TArray<TObjectPtr<APackageGeneratorBase>> PackageGenerators;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="TaskGenerator")
	TMap<int32, FPackageTransportTask> WaitingTaskPool;

	UPROPERTY(BlueprintAssignable, Category="TaskGenerator")
	FOnTaskGeneratorTaskGenerated OnTaskGenerated;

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
	FPackageTransportTask BuildWaitingTask(const APackageGeneratorBase* PackageGenerator, int32 EndPoint, int32 CurrentTransportPackageNumber);
	void BroadcastTaskGenerated(const FPackageTransportTask& GeneratedTask, bool bGenerateAGVTask);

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
