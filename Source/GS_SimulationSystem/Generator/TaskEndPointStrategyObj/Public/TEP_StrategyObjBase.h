// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TEP_StrategyObjBase.generated.h"

class ATaskEndPointBase;

UCLASS(Abstract, BlueprintType)
class GS_SIMULATIONSYSTEM_API UTEP_StrategyObjBase : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="TaskEndPointStrategy")
	int32 GetTaskEndPoint(const TArray<ATaskEndPointBase*>& TaskEndPoints);
	virtual int32 GetTaskEndPoint_Implementation(const TArray<ATaskEndPointBase*>& TaskEndPoints);

protected:
	bool TryParseTaskEndPoint(const ATaskEndPointBase* TaskEndPoint, int32& OutEndPoint) const;
};
