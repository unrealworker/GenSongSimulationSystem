// Fill out your copyright notice in the Description page of Project Settings.


#include "TaskGeneratorBase.h"

#include "EngineUtils.h"
#include "../Interface/AGVTaskDataInterface.h"
#include "../Interface/TaskEndPointProviderInterface.h"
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

void ATaskGeneratorBase::Pause()
{
	if (!GetWorld())
	{
		return;
	}

	GetWorldTimerManager().PauseTimer(GenerateTimerHandle);
}

void ATaskGeneratorBase::Resume()
{
	if (!GetWorld())
	{
		return;
	}

	LastTaskGenerateRealTimeSeconds = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().UnPauseTimer(GenerateTimerHandle);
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
	AActor* SelectedTaskEndPointActor = nullptr;
	TaskEndPoint = IsValid(TaskEndPointStrategyObj) ? TaskEndPointStrategyObj->GetTaskEndPointWithActor(GetTaskEndPoints(), SelectedTaskEndPointActor) : 0;
	return TaskEndPoint;
}

bool ATaskGeneratorBase::ConfirmGenerateTask(int32 TaskID)
{
	TObjectPtr<UPackageTaskBase>* WaitingTask = WaitingTaskPool.Find(TaskID);
	if (!WaitingTask || !IsValid(*WaitingTask))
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

	if (!(*PackageGenerator)->AddPackageTask(WaitingTask->Get()))
	{
		return false;
	}
	
	BroadcastTaskConfirmed(WaitingTask->Get());
	WaitingTaskPool.Remove(TaskID);
	WaitingTaskPackageGenerators.Remove(TaskID);
	return true;
}

UPackageTaskBase* ATaskGeneratorBase::FindTaskByID(int32 TaskID) const
{
	return AllTaskPool.FindRef(TaskID);
}

void ATaskGeneratorBase::ClearAllTasks()
{
	for (const TPair<int32, TObjectPtr<UPackageTaskBase>>& WaitingTaskPair : WaitingTaskPool)
	{
		TObjectPtr<APackageGeneratorBase>* PackageGenerator = WaitingTaskPackageGenerators.Find(WaitingTaskPair.Key);
		if (PackageGenerator && IsValid(*PackageGenerator))
		{
			(*PackageGenerator)->RecyclePackageTask(WaitingTaskPair.Value.Get());
		}
	}

	WaitingTaskPool.Empty();
	WaitingTaskPackageGenerators.Empty();
	AllTaskPool.Empty();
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
	if (!IsValid(PackageGenerator) || !PackageGenerator->bEnableTaskGeneration)
	{
		return false;
	}

	const APackageGenerator_FixedNumTaskEndPoint* CompoundGenerator = Cast<APackageGenerator_FixedNumTaskEndPoint>(PackageGenerator);
	return !CompoundGenerator || CompoundGenerator->IsPackageGeneratorModeActive();
}

bool ATaskGeneratorBase::ShouldUseAsTaskEndPoint(const AActor* TaskEndPointActor) const
{
	if (!IsValid(TaskEndPointActor))
	{
		return false;
	}

	const ITaskEndPointProviderInterface* TaskEndPointProvider = Cast<ITaskEndPointProviderInterface>(TaskEndPointActor);
	if (!TaskEndPointProvider || !TaskEndPointProvider->IsTaskEndPointEnabled())
	{
		return false;
	}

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

bool ATaskGeneratorBase::DoesTaskTypeNeedEndPoint(EGSS_PackageTaskType InPackageTaskType) const
{
	return InPackageTaskType == EGSS_PackageTaskType::AGV;
}

int32 ATaskGeneratorBase::ResolveTaskEndPointForTaskType(EGSS_PackageTaskType InPackageTaskType)
{
	AActor* SelectedTaskEndPointActor = nullptr;
	return ResolveTaskEndPointForTaskType(InPackageTaskType, SelectedTaskEndPointActor);
}

int32 ATaskGeneratorBase::ResolveTaskEndPointForTaskType(EGSS_PackageTaskType InPackageTaskType, AActor*& OutTaskEndPointActor)
{
	OutTaskEndPointActor = nullptr;
	if (!DoesTaskTypeNeedEndPoint(InPackageTaskType))
	{
		TaskEndPoint = 0;
		return TaskEndPoint;
	}

	EnsureTaskEndPointStrategyObj();
	TaskEndPoint = IsValid(TaskEndPointStrategyObj)
		? TaskEndPointStrategyObj->GetTaskEndPointWithActor(GetTaskEndPoints(), OutTaskEndPointActor)
		: 0;
	return TaskEndPoint;
}

FVector ATaskGeneratorBase::ResolveStartPointWorldLocation(APackageGeneratorBase* PackageGenerator) const
{
	return IsValid(PackageGenerator) && PackageGenerator->GetClass()->ImplementsInterface(UAGVTaskDataInterface::StaticClass())
		? IAGVTaskDataInterface::Execute_GetStartPointWorldLocation(PackageGenerator)
		: FVector::ZeroVector;
}

FVector ATaskGeneratorBase::ResolveEndPointWorldLocation(EGSS_PackageTaskType InPackageTaskType, AActor* TaskEndPointActor) const
{
	if (!DoesTaskTypeNeedEndPoint(InPackageTaskType))
	{
		return FVector::ZeroVector;
	}

	return IsValid(TaskEndPointActor) && TaskEndPointActor->GetClass()->ImplementsInterface(UAGVTaskDataInterface::StaticClass())
		? IAGVTaskDataInterface::Execute_GetEndPointWorldLocation(TaskEndPointActor)
		: FVector::ZeroVector;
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
		AActor* SelectedTaskEndPointActor = nullptr;
		const int32 CurrentTaskEndPoint = ResolveTaskEndPointForTaskType(PackageGenerator->PackageTaskType, SelectedTaskEndPointActor);
		UPackageTaskBase* NewTask = BuildWaitingTask(
			PackageGenerator,
			CurrentTaskEndPoint,
			CurrentTransportPackageNumber,
			ResolveStartPointWorldLocation(PackageGenerator),
			ResolveEndPointWorldLocation(PackageGenerator->PackageTaskType, SelectedTaskEndPointActor));
		if (!IsValid(NewTask))
		{
			continue;
		}

		// AllTaskPool exposes this task by ID as historical task data, so it must not be reused.
		NewTask->SetPreserveTaskData(true);
		WaitingTaskPool.Add(NewTask->GetTaskID(), NewTask);
		AllTaskPool.Add(NewTask->GetTaskID(), NewTask);
		WaitingTaskPackageGenerators.Add(NewTask->GetTaskID(), PackageGenerator);
		LastTaskGenerateTimeSeconds.Add(PackageGenerator, TaskGenerateElapsedSeconds);
		BroadcastTaskGenerated(NewTask);

		if (bAutoConfirmGeneratedTask)
		{
			ConfirmGenerateTask(NewTask->GetTaskID());
		}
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
	return PackageGenerator->CanGeneratePackageTask(
		TransportPackageNumber,
		WaitingTransportPackageNumber,
		GetWaitingTaskCountForGenerator(PackageGenerator),
		PackageGenerator->GetPackageTaskPool().Num());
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

		UPackageTaskBase* WaitingTask = WaitingTaskPool.FindRef(WaitingTaskPackageGenerator.Key);
		if (IsValid(WaitingTask))
		{
			WaitingTransportPackageNumber += FMath::Max(WaitingTask->GetTransportPackageNumber(), 0);
		}
	}

	return WaitingTransportPackageNumber;
}

UPackageTaskBase* ATaskGeneratorBase::BuildWaitingTask(
	APackageGeneratorBase* PackageGenerator,
	int32 EndPoint,
	int32 CurrentTransportPackageNumber,
	const FVector& StartPointWorldLocation,
	const FVector& EndPointWorldLocation)
{
	return IsValid(PackageGenerator)
		? PackageGenerator->BuildPackageTask(
			GenerateTaskID(),
			CurrentTransportPackageNumber,
			EndPoint,
			StartPointWorldLocation,
			EndPointWorldLocation)
		: nullptr;
}

void ATaskGeneratorBase::BroadcastTaskGenerated(UPackageTaskBase* GeneratedTask)
{
	OnTaskGenerated.Broadcast(GeneratedTask);
}

void ATaskGeneratorBase::BroadcastTaskConfirmed(UPackageTaskBase* ConfirmedTask)
{
	OnTaskConfirmed.Broadcast(ConfirmedTask);
}

int32 ATaskGeneratorBase::GenerateTaskID()
{
	return static_cast<int32>(FDateTime::Now().ToUnixTimestamp()) + NextTaskID++;
}
