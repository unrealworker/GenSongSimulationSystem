// Fill out your copyright notice in the Description page of Project Settings.


#include "../Public/TEP_RandomStrategyObj.h"

int32 UTEP_RandomStrategyObj::GetTaskEndPoint_Implementation(const TArray<AActor*>& TaskEndPoints)
{
	AActor* SelectedTaskEndPointActor = nullptr;
	return GetTaskEndPointWithActor(TaskEndPoints, SelectedTaskEndPointActor);
}

int32 UTEP_RandomStrategyObj::GetTaskEndPointWithActor_Implementation(const TArray<AActor*>& TaskEndPoints, AActor*& OutTaskEndPointActor)
{
	if (TaskEndPoints.IsEmpty())
	{
		OutTaskEndPointActor = nullptr;
		return 0;
	}

	OutTaskEndPointActor = nullptr;
	const int32 StartIndex = FMath::RandRange(0, TaskEndPoints.Num() - 1);
	for (int32 AttemptCount = 0; AttemptCount < TaskEndPoints.Num(); ++AttemptCount)
	{
		const int32 CurrentIndex = (StartIndex + AttemptCount) % TaskEndPoints.Num();

		int32 EndPoint = 0;
		if (TryParseTaskEndPoint(TaskEndPoints[CurrentIndex], EndPoint))
		{
			OutTaskEndPointActor = TaskEndPoints[CurrentIndex];
			return EndPoint;
		}
	}

	return 0;
}
