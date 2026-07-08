// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "TEP_StrategyObjBase.h"
#include "TEP_RandomStrategyObj.generated.h"

UCLASS(BlueprintType)
class GS_SIMULATIONSYSTEM_API UTEP_RandomStrategyObj : public UTEP_StrategyObjBase
{
	GENERATED_BODY()

public:
	virtual int32 GetTaskEndPoint_Implementation(const TArray<AActor*>& TaskEndPoints) override;
	virtual int32 GetTaskEndPointWithActor_Implementation(const TArray<AActor*>& TaskEndPoints, AActor*& OutTaskEndPointActor) override;
};
