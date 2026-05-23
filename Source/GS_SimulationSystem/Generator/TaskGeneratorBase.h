// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TaskGeneratorBase.generated.h"

class APackageGeneratorBase;
class ATaskEndPointBase;
class UTEP_StrategyObjBase;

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

	UFUNCTION(BlueprintPure, Category="TaskGenerator")
	TArray<APackageGeneratorBase*> GetPackageGenerators() const;

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void SetTaskEndPointStrategy(EGSS_TaskEndPointStrategy NewTaskEndPointStrategy);

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	int32 GetTaskEndPoint();

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	float GenerateIntervalSeconds = 5.0f;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 TransportPackageNumber = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 TaskEndPoint = 0;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	EGSS_TaskEndPointStrategy TaskEndPointStrategy = EGSS_TaskEndPointStrategy::Order;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 MaxTaskCountPerPackageGenerator = 30;

	UPROPERTY(BlueprintReadOnly, Category="TaskGenerator")
	TArray<TObjectPtr<APackageGeneratorBase>> PackageGenerators;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 刷新场景中所有货物生成器缓存。
	void RefreshPackageGenerators();
	// 获取当前场景中所有任务终点 Actor。
	TArray<ATaskEndPointBase*> GetTaskEndPoints() const;
	// 确保当前任务终点策略对象已创建，并与枚举配置一致。
	void EnsureTaskEndPointStrategyObj();
	// 定时创建任务的回调入口。
	void HandleGenerateTimerTick();
	// 判断指定货物生成器当前是否允许创建新任务。
	bool CanCreateTaskForGenerator(const APackageGeneratorBase* PackageGenerator) const;

	FTimerHandle GenerateTimerHandle;

	UPROPERTY()
	TObjectPtr<UTEP_StrategyObjBase> TaskEndPointStrategyObj;

	EGSS_TaskEndPointStrategy CachedTaskEndPointStrategy = EGSS_TaskEndPointStrategy::Order;
};
