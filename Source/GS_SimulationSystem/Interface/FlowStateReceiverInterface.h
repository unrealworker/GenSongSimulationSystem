// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "UObject/Interface.h"
#include "FlowStateReceiverInterface.generated.h"

// 流程状态接收接口：用于接收 GameMode 或流程系统广播的状态变化。
UINTERFACE(BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API UFlowStateReceiverInterface : public UInterface
{
	GENERATED_BODY()
};

// 实现该接口的对象可以在流程状态变化时执行自定义逻辑。
class GS_SIMULATIONSYSTEM_API IFlowStateReceiverInterface
{
	GENERATED_BODY()

public:
	// 接收流程状态变化通知。
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="FlowStateReceiver|Flow", meta = (ForceAsFunction))
	void ReceiveFlowStateChanged(EGSS_FlowState NewFlowState);
};
