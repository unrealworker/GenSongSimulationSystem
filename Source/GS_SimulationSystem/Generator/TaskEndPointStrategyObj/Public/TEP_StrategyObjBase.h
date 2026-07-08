// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TEP_StrategyObjBase.generated.h"

class AActor;

UCLASS(Abstract, BlueprintType)
class GS_SIMULATIONSYSTEM_API UTEP_StrategyObjBase : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="TaskEndPointStrategy")
	int32 GetTaskEndPoint(const TArray<AActor*>& TaskEndPoints);
	virtual int32 GetTaskEndPoint_Implementation(const TArray<AActor*>& TaskEndPoints);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="TaskEndPointStrategy")
	int32 GetTaskEndPointWithActor(const TArray<AActor*>& TaskEndPoints, AActor*& OutTaskEndPointActor);
	virtual int32 GetTaskEndPointWithActor_Implementation(const TArray<AActor*>& TaskEndPoints, AActor*& OutTaskEndPointActor);

protected:
	bool TryParseTaskEndPoint(const AActor* TaskEndPoint, int32& OutEndPoint) const;
};
