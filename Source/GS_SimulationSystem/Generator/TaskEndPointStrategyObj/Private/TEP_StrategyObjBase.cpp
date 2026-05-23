// Fill out your copyright notice in the Description page of Project Settings.


#include "../Public/TEP_StrategyObjBase.h"

#include "../../TaskEndPointBase.h"

int32 UTEP_StrategyObjBase::GetTaskEndPoint_Implementation(const TArray<ATaskEndPointBase*>& TaskEndPoints)
{
	return 0;
}

bool UTEP_StrategyObjBase::TryParseTaskEndPoint(const ATaskEndPointBase* TaskEndPoint, int32& OutEndPoint) const
{
	if (!IsValid(TaskEndPoint))
	{
		return false;
	}

	return LexTryParseString(OutEndPoint, *TaskEndPoint->GetEndPoint());
}
