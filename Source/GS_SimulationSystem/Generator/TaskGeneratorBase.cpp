// Fill out your copyright notice in the Description page of Project Settings.


#include "TaskGeneratorBase.h"

#include "EngineUtils.h"
#include "PackageGeneratorBase.h"
#include "TaskEndPointBase.h"
#include "GS_SimulationSystem/GSS_EditorActorParamKeys.h"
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

void ATaskGeneratorBase::Stop()
{
	if (!GetWorld())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(GenerateTimerHandle);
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

bool ATaskGeneratorBase::ConfirmGenerateTask(int32 TaskID)
{
	const FPackageTransportTask* WaitingTask = WaitingTaskPool.Find(TaskID);
	if (!WaitingTask)
	{
		return false;
	}

	TObjectPtr<APackageGeneratorBase>* PackageGenerator = WaitingTaskPackageGenerators.Find(TaskID);
	if (!PackageGenerator || !IsValid(*PackageGenerator))
	{
		return false;
	}

	if (!(*PackageGenerator)->AddPackageTask(*WaitingTask))
	{
		return false;
	}

	WaitingTaskPool.Remove(TaskID);
	WaitingTaskPackageGenerators.Remove(TaskID);
	return true;
}

void ATaskGeneratorBase::ClearAllTasks()
{
	WaitingTaskPool.Empty();
	WaitingTaskPackageGenerators.Empty();

	RefreshPackageGenerators();
	for (APackageGeneratorBase* PackageGenerator : PackageGenerators)
	{
		if (IsValid(PackageGenerator))
		{
			PackageGenerator->ClearPackageTasks();
		}
	}
}

void ATaskGeneratorBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Stop();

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

		const int32 AvailablePackageNumber = PackageGenerator->GetExpectantPackageNumber() - GetWaitingTransportPackageNumberForGenerator(PackageGenerator);
		const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, AvailablePackageNumber);
		GetTaskEndPoint();
		const FPackageTransportTask NewTask = BuildWaitingTask(PackageGenerator, TaskEndPoint, CurrentTransportPackageNumber);
		WaitingTaskPool.Add(NewTask.TaskID, NewTask);
		WaitingTaskPackageGenerators.Add(NewTask.TaskID, PackageGenerator);
		BroadcastTaskGenerated(NewTask);
	}
}

bool ATaskGeneratorBase::CanCreateTaskForGenerator(const APackageGeneratorBase* PackageGenerator) const
{
	if (!IsValid(PackageGenerator) || TransportPackageNumber <= 0)
	{
		return false;
	}

	const int32 WaitingTransportPackageNumber = GetWaitingTransportPackageNumberForGenerator(PackageGenerator);
	const int32 AvailablePackageNumber = PackageGenerator->GetExpectantPackageNumber() - WaitingTransportPackageNumber;
	const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, AvailablePackageNumber);
	const int32 CurrentTaskCount = PackageGenerator->GetPackageTaskPool().Num() + GetWaitingTaskCountForGenerator(PackageGenerator);
	return PackageGenerator->CanAcceptPackageTask(CurrentTransportPackageNumber) &&
		CurrentTaskCount < MaxTaskCountPerPackageGenerator;
}

int32 ATaskGeneratorBase::GetWaitingTaskCountForGenerator(const APackageGeneratorBase* PackageGenerator) const
{
	int32 WaitingTaskCount = 0;
	for (const TPair<int32, TObjectPtr<APackageGeneratorBase>>& WaitingTaskPackageGenerator : WaitingTaskPackageGenerators)
	{
		if (WaitingTaskPackageGenerator.Value == PackageGenerator)
		{
			++WaitingTaskCount;
		}
	}

	return WaitingTaskCount;
}

int32 ATaskGeneratorBase::GetWaitingTransportPackageNumberForGenerator(const APackageGeneratorBase* PackageGenerator) const
{
	int32 WaitingTransportPackageNumber = 0;
	for (const TPair<int32, TObjectPtr<APackageGeneratorBase>>& WaitingTaskPackageGenerator : WaitingTaskPackageGenerators)
	{
		if (WaitingTaskPackageGenerator.Value != PackageGenerator)
		{
			continue;
		}

		const FPackageTransportTask* WaitingTask = WaitingTaskPool.Find(WaitingTaskPackageGenerator.Key);
		if (WaitingTask)
		{
			WaitingTransportPackageNumber += FMath::Max(WaitingTask->TransportPackageNumber, 0);
		}
	}

	return WaitingTransportPackageNumber;
}

FPackageTransportTask ATaskGeneratorBase::BuildWaitingTask(const APackageGeneratorBase* PackageGenerator, int32 EndPoint, int32 CurrentTransportPackageNumber)
{
	FPackageTransportTask NewTask;
	NewTask.TaskID = static_cast<int32>(FDateTime::Now().ToUnixTimestamp()) + NextTaskID++;
	NewTask.StartPoint = PackageGenerator->FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_BindMapPoint);
	NewTask.StartMapId = PackageGenerator->FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_MapCode);
	NewTask.EndPoint = EndPoint;
	NewTask.EndMapId = PackageGenerator->FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_MapCode);
	NewTask.TransportPackageNumber = CurrentTransportPackageNumber;
	NewTask.PalletType = PackageGenerator->PalletType;

	return NewTask;
}

void ATaskGeneratorBase::BroadcastTaskGenerated(const FPackageTransportTask& GeneratedTask)
{
	OnTaskGenerated.Broadcast(GeneratedTask);
}
