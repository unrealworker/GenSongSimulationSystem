// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AGVTaskDataInterface.generated.h"

// AGV 任务数据接口：为 AGV 任务提供起点和终点的世界坐标。
UINTERFACE(BlueprintType)
class GS_SIMULATIONSYSTEM_API UAGVTaskDataInterface : public UInterface
{
	GENERATED_BODY()
};

// 实现该接口的对象可以向任务生成器提供 AGV 任务所需的位置数据。
class GS_SIMULATIONSYSTEM_API IAGVTaskDataInterface
{
	GENERATED_BODY()

public:
	// 获取 AGV 任务起点的世界坐标。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="AGVTaskData")
	FVector GetStartPointWorldLocation() const;
	virtual FVector GetStartPointWorldLocation_Implementation() const {return FVector::ZeroVector;};

	// 获取 AGV 任务终点的世界坐标。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="AGVTaskData")
	FVector GetEndPointWorldLocation() const;
	virtual FVector GetEndPointWorldLocation_Implementation() const {return FVector::ZeroVector;};
};
