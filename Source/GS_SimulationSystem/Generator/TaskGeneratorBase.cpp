// Fill out your copyright notice in the Description page of Project Settings.


#include "TaskGeneratorBase.h"

#include "EngineUtils.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "PackageGeneratorBase.h"
#include "PackageGenerator_FixedNumTaskEndPoint.h"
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
	if (GetWorld())
	{
		TaskGenerateElapsedSeconds = 0.0f;
		LastTaskGenerateRealTimeSeconds = GetWorld()->GetTimeSeconds();
		LastTaskGenerateTimeSeconds.Empty();
	}

	RefreshPackageGenerators();

	if (AGSS_GameModeBase* GameMode = GetWorld() ? Cast<AGSS_GameModeBase>(GetWorld()->GetAuthGameMode()) : nullptr)
	{
		GameMode->OnFlowStateChanged.AddUniqueDynamic(this, &ATaskGeneratorBase::HandleFlowStateChanged);
	}

	if (!GetWorld())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(GenerateTimerHandle);
	GetWorldTimerManager().SetTimer(
		GenerateTimerHandle,
		this,
		&ATaskGeneratorBase::HandleGenerateTimerTick,
		1.0f,
		true);
}

void ATaskGeneratorBase::Stop()
{
	if (AGSS_GameModeBase* GameMode = GetWorld() ? Cast<AGSS_GameModeBase>(GetWorld()->GetAuthGameMode()) : nullptr)
	{
		GameMode->OnFlowStateChanged.RemoveDynamic(this, &ATaskGeneratorBase::HandleFlowStateChanged);
	}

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
		if (IsValid(PackageGenerator) && ShouldUseAsPackageGenerator(PackageGenerator))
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

	if (!ShouldUseAsPackageGenerator(*PackageGenerator))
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
	LastTaskGenerateTimeSeconds.Empty();

	RefreshPackageGenerators();
	for (APackageGeneratorBase* PackageGenerator : PackageGenerators)
	{
		if (IsValid(PackageGenerator) && PackageGenerator->GetPackageTaskPool().Num() > 0)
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
		if (!LastTaskGenerateTimeSeconds.Contains(*It))
		{
			LastTaskGenerateTimeSeconds.Add(*It, TaskGenerateElapsedSeconds);
		}
	}
}

void ATaskGeneratorBase::HandleFlowStateChanged(EGSS_FlowState NewFlowState)
{
	ClearAllTasks();
}

TArray<AActor*> ATaskGeneratorBase::GetTaskEndPoints() const
{
	TArray<AActor*> Result;
	if (!GetWorld())
	{
		return Result;
	}

	for (TActorIterator<ATaskEndPointBase> It(GetWorld()); It; ++It)
	{
		if (ShouldUseAsTaskEndPoint(*It))
		{
			Result.Add(*It);
		}
	}

	for (TActorIterator<APackageGenerator_FixedNumTaskEndPoint> It(GetWorld()); It; ++It)
	{
		if (ShouldUseAsTaskEndPoint(*It))
		{
			Result.Add(*It);
		}
	}

	return Result;
}

bool ATaskGeneratorBase::ShouldUseAsPackageGenerator(const APackageGeneratorBase* PackageGenerator) const
{
	if (!IsValid(PackageGenerator))
	{
		return false;
	}

	const APackageGenerator_FixedNumTaskEndPoint* CompoundGenerator = Cast<APackageGenerator_FixedNumTaskEndPoint>(PackageGenerator);
	return !CompoundGenerator || CompoundGenerator->IsPackageGeneratorModeActive();
}

bool ATaskGeneratorBase::ShouldUseAsTaskEndPoint(const AActor* TaskEndPointActor) const
{
	const APackageGenerator_FixedNumTaskEndPoint* CompoundEndPoint = Cast<APackageGenerator_FixedNumTaskEndPoint>(TaskEndPointActor);
	return !CompoundEndPoint || CompoundEndPoint->IsTaskEndPointModeActive();
}

bool ATaskGeneratorBase::IsTaskGenerateIntervalReady(const APackageGeneratorBase* PackageGenerator) const
{
	if (!IsValid(PackageGenerator))
	{
		return false;
	}

	const float* LastGenerateTimeSeconds = LastTaskGenerateTimeSeconds.Find(PackageGenerator);
	return LastGenerateTimeSeconds == nullptr ||
		TaskGenerateElapsedSeconds - *LastGenerateTimeSeconds >= GetTaskGenerateIntervalSeconds(PackageGenerator);
}

float ATaskGeneratorBase::GetTaskGenerateIntervalSeconds(const APackageGeneratorBase* PackageGenerator) const
{
	if (!IsValid(PackageGenerator) || PackageGenerator->TaskGenerateFrequencyPerHour <= 0)
	{
		return TNumericLimits<float>::Max();
	}

	return 3600.0f / static_cast<float>(PackageGenerator->TaskGenerateFrequencyPerHour);
}

float ATaskGeneratorBase::GetCurrentTimeFactor() const
{
	const AGSS_GameModeBase* GameMode = GetWorld() ? Cast<AGSS_GameModeBase>(GetWorld()->GetAuthGameMode()) : nullptr;
	return IsValid(GameMode) ? GameMode->GetTimeFactor() : 1.0f;
}

void ATaskGeneratorBase::UpdateTaskGenerateElapsedSeconds()
{
	if (!GetWorld())
	{
		return;
	}

	const float CurrentRealTimeSeconds = GetWorld()->GetTimeSeconds();
	const float DeltaRealTimeSeconds = FMath::Max(CurrentRealTimeSeconds - LastTaskGenerateRealTimeSeconds, 0.0f);
	TaskGenerateElapsedSeconds += DeltaRealTimeSeconds * GetCurrentTimeFactor();
	LastTaskGenerateRealTimeSeconds = CurrentRealTimeSeconds;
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
	UpdateTaskGenerateElapsedSeconds();

	for (APackageGeneratorBase* PackageGenerator : PackageGenerators)
	{
		if (!CanCreateTaskForGenerator(PackageGenerator))
		{
			continue;
		}

		const int32 AvailablePackageNumber = PackageGenerator->GetExpectantPackageNumber() - GetWaitingTransportPackageNumberForGenerator(PackageGenerator);
		const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, AvailablePackageNumber);
		const int32 CurrentTaskEndPoint = GetTaskEndPoint();
		const FPackageTransportTask NewTask = BuildWaitingTask(PackageGenerator, CurrentTaskEndPoint, CurrentTransportPackageNumber);
		WaitingTaskPool.Add(NewTask.TaskID, NewTask);
		WaitingTaskPackageGenerators.Add(NewTask.TaskID, PackageGenerator);
		LastTaskGenerateTimeSeconds.Add(PackageGenerator, TaskGenerateElapsedSeconds);
		BroadcastTaskGenerated(NewTask, PackageGenerator->bCanGenerateAGVTask);
	}
}

bool ATaskGeneratorBase::CanCreateTaskForGenerator(const APackageGeneratorBase* PackageGenerator) const
{
	if (!IsValid(PackageGenerator) || TransportPackageNumber <= 0)
	{
		return false;
	}

	if (!ShouldUseAsPackageGenerator(PackageGenerator))
	{
		return false;
	}

	if (!IsTaskGenerateIntervalReady(PackageGenerator))
	{
		return false;
	}

	const int32 WaitingTransportPackageNumber = GetWaitingTransportPackageNumberForGenerator(PackageGenerator);
	const int32 AvailablePackageNumber = PackageGenerator->GetExpectantPackageNumber() - WaitingTransportPackageNumber;
	const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, AvailablePackageNumber);
	const int32 CurrentTaskCount = PackageGenerator->GetPackageTaskPool().Num() + GetWaitingTaskCountForGenerator(PackageGenerator);
	return PackageGenerator->CanAcceptPackageTask(CurrentTransportPackageNumber) &&
		CurrentTaskCount < PackageGenerator->MaxTaskCount;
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

void ATaskGeneratorBase::BroadcastTaskGenerated(const FPackageTransportTask& GeneratedTask, bool bGenerateAGVTask)
{
	OnTaskGenerated.Broadcast(GeneratedTask, bGenerateAGVTask);
}
