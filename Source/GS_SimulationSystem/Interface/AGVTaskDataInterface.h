// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AGVTaskDataInterface.generated.h"

UINTERFACE(BlueprintType)
class GS_SIMULATIONSYSTEM_API UAGVTaskDataInterface : public UInterface
{
	GENERATED_BODY()
};

class GS_SIMULATIONSYSTEM_API IAGVTaskDataInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="AGVTaskData")
	FVector GetStartPointWorldLocation() const;
	virtual FVector GetStartPointWorldLocation_Implementation() const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="AGVTaskData")
	FVector GetEndPointWorldLocation() const;
	virtual FVector GetEndPointWorldLocation_Implementation() const;
};
