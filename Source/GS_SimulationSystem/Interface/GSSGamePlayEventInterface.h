// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GSSGamePlayEventInterface.generated.h"

// 游戏玩法事件接口：用于接收仿真和监控流程的开始、停止、暂停、恢复事件。
UINTERFACE(BlueprintType)
class GS_SIMULATIONSYSTEM_API UGSSGamePlayEventInterface : public UInterface
{
	GENERATED_BODY()
};

// 实现该接口的对象可以独立响应仿真流程和监控流程事件。
class GS_SIMULATIONSYSTEM_API IGSSGamePlayEventInterface
{
	GENERATED_BODY()

public:
	// 开始仿真时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "GSS|Simulation", meta = (ForceAsFunction))
	void StartSimulation();

	// 停止仿真时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "GSS|Simulation", meta = (ForceAsFunction))
	void StopSimulation();

	// 暂停仿真时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "GSS|Simulation", meta = (ForceAsFunction))
	void PauseSimulation();

	// 恢复仿真时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "GSS|Simulation", meta = (ForceAsFunction))
	void ResumeSimulation();

	// 开始监控时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "GSS|Monitor", meta = (ForceAsFunction))
	void StartMonitor();

	// 停止监控时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "GSS|Monitor", meta = (ForceAsFunction))
	void StopMonitor();
};
