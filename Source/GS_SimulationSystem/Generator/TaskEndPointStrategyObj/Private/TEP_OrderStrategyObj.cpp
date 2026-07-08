// Fill out your copyright notice in the Description page of Project Settings.


#include "../Public/TEP_OrderStrategyObj.h"

int32 UTEP_OrderStrategyObj::GetTaskEndPoint_Implementation(const TArray<AActor*>& TaskEndPoints)
{
	AActor* SelectedTaskEndPointActor = nullptr;
	return GetTaskEndPointWithActor(TaskEndPoints, SelectedTaskEndPointActor);
}

int32 UTEP_OrderStrategyObj::GetTaskEndPointWithActor_Implementation(const TArray<AActor*>& TaskEndPoints, AActor*& OutTaskEndPointActor)
{
	if (TaskEndPoints.IsEmpty())
	{
		NextTaskEndPointIndex = 0;
		OutTaskEndPointActor = nullptr;
		return 0;
	}

	OutTaskEndPointActor = nullptr;
	NextTaskEndPointIndex %= TaskEndPoints.Num();
	for (int32 AttemptCount = 0; AttemptCount < TaskEndPoints.Num(); ++AttemptCount)
	{
		const int32 CurrentIndex = NextTaskEndPointIndex;
		NextTaskEndPointIndex = (NextTaskEndPointIndex + 1) % TaskEndPoints.Num();

		int32 EndPoint = 0;
		if (TryParseTaskEndPoint(TaskEndPoints[CurrentIndex], EndPoint))
		{
			OutTaskEndPointActor = TaskEndPoints[CurrentIndex];
			return EndPoint;
		}
	}

	return 0;
}
