// Fill out your copyright notice in the Description page of Project Settings.


#include "../Public/TEP_OrderStrategyObj.h"

#include "../../TaskEndPointBase.h"

int32 UTEP_OrderStrategyObj::GetTaskEndPoint_Implementation(const TArray<ATaskEndPointBase*>& TaskEndPoints)
{
	if (TaskEndPoints.IsEmpty())
	{
		NextTaskEndPointIndex = 0;
		return 0;
	}

	NextTaskEndPointIndex %= TaskEndPoints.Num();
	for (int32 AttemptCount = 0; AttemptCount < TaskEndPoints.Num(); ++AttemptCount)
	{
		const int32 CurrentIndex = NextTaskEndPointIndex;
		NextTaskEndPointIndex = (NextTaskEndPointIndex + 1) % TaskEndPoints.Num();

		int32 EndPoint = 0;
		if (TryParseTaskEndPoint(TaskEndPoints[CurrentIndex], EndPoint))
		{
			return EndPoint;
		}
	}

	return 0;
}
