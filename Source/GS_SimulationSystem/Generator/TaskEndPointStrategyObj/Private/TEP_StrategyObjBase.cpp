// Fill out your copyright notice in the Description page of Project Settings.


#include "../Public/TEP_StrategyObjBase.h"

#include "GameFramework/Actor.h"
#include "../../../Interface/TaskEndPointProviderInterface.h"

int32 UTEP_StrategyObjBase::GetTaskEndPoint_Implementation(const TArray<AActor*>& TaskEndPoints)
{
	return 0;
}

bool UTEP_StrategyObjBase::TryParseTaskEndPoint(const AActor* TaskEndPoint, int32& OutEndPoint) const
{
	if (!IsValid(TaskEndPoint) || !TaskEndPoint->GetClass()->ImplementsInterface(UTaskEndPointProviderInterface::StaticClass()))
	{
		return false;
	}

	const ITaskEndPointProviderInterface* TaskEndPointProvider = Cast<ITaskEndPointProviderInterface>(TaskEndPoint);
	return TaskEndPointProvider && LexTryParseString(OutEndPoint, *TaskEndPointProvider->GetTaskEndPointValue());
}
