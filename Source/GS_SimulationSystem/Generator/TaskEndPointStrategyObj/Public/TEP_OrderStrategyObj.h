// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "TEP_StrategyObjBase.h"
#include "TEP_OrderStrategyObj.generated.h"

UCLASS(BlueprintType)
class GS_SIMULATIONSYSTEM_API UTEP_OrderStrategyObj : public UTEP_StrategyObjBase
{
	GENERATED_BODY()

public:
	virtual int32 GetTaskEndPoint_Implementation(const TArray<AActor*>& TaskEndPoints) override;
	virtual int32 GetTaskEndPointWithActor_Implementation(const TArray<AActor*>& TaskEndPoints, AActor*& OutTaskEndPointActor) override;

private:
	int32 NextTaskEndPointIndex = 0;
};
