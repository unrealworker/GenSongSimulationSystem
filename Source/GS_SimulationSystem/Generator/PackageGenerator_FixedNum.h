// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PackageGeneratorBase.h"
#include "PackageGenerator_FixedNum.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPackageOverflow);

UCLASS()
class GS_SIMULATIONSYSTEM_API APackageGenerator_FixedNum : public APackageGeneratorBase
{
	GENERATED_BODY()

public:
	// 定量型生成器：支持有限容量和按周期补货。
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void InitGenerator(
		int32 MaxPakNumber = 200,
		int32 NowPakNumber = 200,
		float TimeInterval = 0.0f,
		int32 IncreaseCount = 0,
		int32 InPalletType = 1,
		int32 InTaskGenerateFrequencyPerHour = 720,
		EGSS_PackageTaskType InPackageTaskType = EGSS_PackageTaskType::AGV);

	// 增加货物数量，最多不超过最大容量。
	virtual void AddPackage_Implementation(int32 Count) override;
	// 减少货物数量，最少减到 0。
	virtual void RemovePackage_Implementation(int32 Count) override;

	UPROPERTY(BlueprintAssignable, Category="PackageGenerator")
	FOnPackageOverflow OnPackageOverflow;

protected:
	// Actor 开始运行时重新检查各类定时器状态。
	virtual void BeginPlay() override;
	// 公共初始化完成后启动该生成器的专属时间逻辑。
	virtual void HandleGeneratorInitialized() override;
	// 货物数量变化后刷新相关定时器。
	virtual void HandlePackageCountChanged() override;
	virtual void HandlePackageTaskExecuted(UPackageTaskBase* ExecutedTask) override;
	// 时间缩放系数变化后重新计算补货定时器。
	virtual void HandleTimeDilationScaleChanged() override;
	// Actor 销毁前清理所有运行中的定时器。
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void RefreshGeneratorTimers();
	virtual void HandleGeneratorReset() override;
	void ClearGeneratorTimers();

private:
	// 根据是否为空货状态，开启或关闭完成事件定时器。
	void UpdateCompletionTimer();
	// 根据当前状态，开启或关闭周期补货定时器。
	void UpdateIncreaseTimer();
	// 根据当前状态，开启或关闭满货溢出事件定时器。
	void UpdateOverflowTimer();
	// 补货定时器触发时执行一次补货。
	void HandleIncreaseTimerTick();
	// 当货物数量持续为 0 时，循环广播公共完成事件。
	void BroadcastCompletionIfEmpty();
	// 当货物数量持续大于等于最大值时，循环广播溢出事件。
	void BroadcastOverflowIfFull();

	FTimerHandle CompletionEventTimerHandle;
	FTimerHandle IncreaseTimerHandle;
	FTimerHandle OverflowEventTimerHandle;

	UPROPERTY()
	float IncreaseIntervalSeconds = 1.0f;

	UPROPERTY()
	int32 IncreasePackageCount = 0;

	UPROPERTY()
	int32 RemovedPackageCount = 0;

	UPROPERTY()
	float InitialIncreaseIntervalSeconds = 1.0f;

	UPROPERTY()
	int32 InitialIncreasePackageCount = 0;
};
