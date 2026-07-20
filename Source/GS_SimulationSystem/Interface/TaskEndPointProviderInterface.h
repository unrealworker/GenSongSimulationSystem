// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TaskEndPointProviderInterface.generated.h"

// 任务终点提供接口：用于标识和控制可作为任务终点的对象。
UINTERFACE()
class GS_SIMULATIONSYSTEM_API UTaskEndPointProviderInterface : public UInterface
{
	GENERATED_BODY()
};

// 实现该接口的对象可以向任务生成策略提供终点编号和启用状态。
class GS_SIMULATIONSYSTEM_API ITaskEndPointProviderInterface
{
	GENERATED_BODY()

public:
	// 获取当前对象对应的任务终点编号。
	virtual FString GetTaskEndPointValue() const = 0;

	// 返回当前对象是否允许作为任务终点使用。
	virtual bool IsTaskEndPointEnabled() const { return true; }
};
