// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "UObject/Interface.h"
#include "FlowStateReceiverInterface.generated.h"

UINTERFACE(BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API UFlowStateReceiverInterface : public UInterface
{
	GENERATED_BODY()
};

class GS_SIMULATIONSYSTEM_API IFlowStateReceiverInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="FlowStateReceiver|Flow", meta = (ForceAsFunction))
	void ReceiveFlowStateChanged(EGSS_FlowState NewFlowState);
};
