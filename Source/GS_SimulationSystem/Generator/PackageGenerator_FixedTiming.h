// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PackageGeneratorBase.h"
#include "PackageGenerator_FixedTiming.generated.h"

UCLASS()
class GS_SIMULATIONSYSTEM_API APackageGenerator_FixedTiming : public APackageGeneratorBase
{
	GENERATED_BODY()

public:
	// 定时型生成器：货物总量无限，并统计减少的货物总数。
	// 初始化该生成器的倒计时时长。
	UFUNCTION(BlueprintCallable, Category="PackageGenerator")
	void InitGenerator(
		float DurationSeconds = 60.0f,
		int32 InPalletType = 1,
		int32 InTaskGenerateFrequencyPerHour = 720,
		EGSS_PackageTaskType InPackageTaskType = EGSS_PackageTaskType::AGV);

	// 返回结束前累计减少的货物总数。
	UFUNCTION(BlueprintPure, Category="PackageGenerator")
	int32 GetRemovedPackageCount() const;

	// 该类型视为无限货物，因此此函数默认不处理增加逻辑。
	virtual void AddPackage_Implementation(int32 Count) override;
	// 在倒计时进行期间累计减少的货物数量。
	virtual void RemovePackage_Implementation(int32 Count) override;
	// 每帧推进倒计时完成检测。
	virtual void Tick(float DeltaTime) override;

protected:
	// 公共初始化完成后重置该生成器的结束状态。
	virtual void HandleGeneratorInitialized() override;
	virtual void HandleGeneratorReset() override;
	// Actor 销毁前清理所有运行中的定时器。
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 倒计时结束后开启循环结束事件定时器。
	void UpdateFinishedEventTimer();
	// 在生成器已结束期间循环广播结束事件。
	void BroadcastFinishedCount();

	FTimerHandle FinishedEventTimerHandle;

	UPROPERTY()
	float CountdownDurationSeconds = 60.0f;

	UPROPERTY()
	int32 RemovedPackageCount = 0;

	UPROPERTY()
	bool bHasFinished = false;

	UPROPERTY()
	float InitialCountdownDurationSeconds = 60.0f;
};
