// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TaskEndPointProviderInterface.generated.h"

UINTERFACE()
class GS_SIMULATIONSYSTEM_API UTaskEndPointProviderInterface : public UInterface
{
	GENERATED_BODY()
};

class GS_SIMULATIONSYSTEM_API ITaskEndPointProviderInterface
{
	GENERATED_BODY()

public:
	virtual FString GetTaskEndPointValue() const = 0;
	virtual bool IsTaskEndPointEnabled() const { return true; }
};
