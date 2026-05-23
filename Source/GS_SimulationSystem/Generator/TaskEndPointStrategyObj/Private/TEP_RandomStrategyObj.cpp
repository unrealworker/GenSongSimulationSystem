// Fill out your copyright notice in the Description page of Project Settings.


#include "../Public/TEP_RandomStrategyObj.h"

#include "../../TaskEndPointBase.h"

int32 UTEP_RandomStrategyObj::GetTaskEndPoint_Implementation(const TArray<ATaskEndPointBase*>& TaskEndPoints)
{
	if (TaskEndPoints.IsEmpty())
	{
		return 0;
	}

	const int32 StartIndex = FMath::RandRange(0, TaskEndPoints.Num() - 1);
	for (int32 AttemptCount = 0; AttemptCount < TaskEndPoints.Num(); ++AttemptCount)
	{
		const int32 CurrentIndex = (StartIndex + AttemptCount) % TaskEndPoints.Num();

		int32 EndPoint = 0;
		if (TryParseTaskEndPoint(TaskEndPoints[CurrentIndex], EndPoint))
		{
			return EndPoint;
		}
	}

	return 0;
}
