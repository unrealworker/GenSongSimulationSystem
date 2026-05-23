// Fill out your copyright notice in the Description page of Project Settings.


#include "TaskGeneratorBase.h"

#include "EngineUtils.h"
#include "PackageGeneratorBase.h"
#include "TaskEndPointBase.h"
#include "TaskEndPointStrategyObj/Public/TEP_OrderStrategyObj.h"
#include "TaskEndPointStrategyObj/Public/TEP_RandomStrategyObj.h"
#include "TaskEndPointStrategyObj/Public/TEP_StrategyObjBase.h"
#include "TimerManager.h"

ATaskGeneratorBase::ATaskGeneratorBase()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ATaskGeneratorBase::Start()
{
	RefreshPackageGenerators();

	if (!GetWorld())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(GenerateTimerHandle);
	GetWorldTimerManager().SetTimer(
		GenerateTimerHandle,
		this,
		&ATaskGeneratorBase::HandleGenerateTimerTick,
		FMath::Max(GenerateIntervalSeconds, KINDA_SMALL_NUMBER),
		true);
}

TArray<APackageGeneratorBase*> ATaskGeneratorBase::GetPackageGenerators() const
{
	TArray<APackageGeneratorBase*> Result;
	for (APackageGeneratorBase* PackageGenerator : PackageGenerators)
	{
		if (IsValid(PackageGenerator))
		{
			Result.Add(PackageGenerator);
		}
	}

	return Result;
}

void ATaskGeneratorBase::SetTaskEndPointStrategy(EGSS_TaskEndPointStrategy NewTaskEndPointStrategy)
{
	if (TaskEndPointStrategy == NewTaskEndPointStrategy && CachedTaskEndPointStrategy == NewTaskEndPointStrategy && IsValid(TaskEndPointStrategyObj))
	{
		return;
	}

	TaskEndPointStrategy = NewTaskEndPointStrategy;
	TaskEndPointStrategyObj = nullptr;
	EnsureTaskEndPointStrategyObj();
}

int32 ATaskGeneratorBase::GetTaskEndPoint()
{
	EnsureTaskEndPointStrategyObj();
	TaskEndPoint = IsValid(TaskEndPointStrategyObj) ? TaskEndPointStrategyObj->GetTaskEndPoint(GetTaskEndPoints()) : 0;
	return TaskEndPoint;
}

void ATaskGeneratorBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(GenerateTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void ATaskGeneratorBase::RefreshPackageGenerators()
{
	PackageGenerators.Empty();

	if (!GetWorld())
	{
		return;
	}

	for (TActorIterator<APackageGeneratorBase> It(GetWorld()); It; ++It)
	{
		PackageGenerators.Add(*It);
	}
}

TArray<ATaskEndPointBase*> ATaskGeneratorBase::GetTaskEndPoints() const
{
	TArray<ATaskEndPointBase*> Result;
	if (!GetWorld())
	{
		return Result;
	}

	for (TActorIterator<ATaskEndPointBase> It(GetWorld()); It; ++It)
	{
		Result.Add(*It);
	}

	return Result;
}

void ATaskGeneratorBase::EnsureTaskEndPointStrategyObj()
{
	if (CachedTaskEndPointStrategy == TaskEndPointStrategy && IsValid(TaskEndPointStrategyObj))
	{
		return;
	}

	CachedTaskEndPointStrategy = TaskEndPointStrategy;

	switch (TaskEndPointStrategy)
	{
	case EGSS_TaskEndPointStrategy::Random:
		TaskEndPointStrategyObj = NewObject<UTEP_RandomStrategyObj>(this);
		break;
	case EGSS_TaskEndPointStrategy::Order:
	default:
		TaskEndPointStrategyObj = NewObject<UTEP_OrderStrategyObj>(this);
		break;
	}
}

void ATaskGeneratorBase::HandleGenerateTimerTick()
{
	for (APackageGeneratorBase* PackageGenerator : PackageGenerators)
	{
		if (!CanCreateTaskForGenerator(PackageGenerator))
		{
			continue;
		}

		const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, PackageGenerator->GetExpectantPackageNumber());
		GetTaskEndPoint();
		PackageGenerator->CreatePackageTask(TaskEndPoint, CurrentTransportPackageNumber);
	}
}

bool ATaskGeneratorBase::CanCreateTaskForGenerator(const APackageGeneratorBase* PackageGenerator) const
{
	if (!IsValid(PackageGenerator) || TransportPackageNumber <= 0)
	{
		return false;
	}

	const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, PackageGenerator->GetExpectantPackageNumber());
	return PackageGenerator->CanAcceptPackageTask(CurrentTransportPackageNumber) &&
		PackageGenerator->GetPackageTaskPool().Num() < MaxTaskCountPerPackageGenerator;
}
