// Fill out your copyright notice in the Description page of Project Settings.


#include "PackageGeneratorBase.h"
#include "Components/SphereComponent.h"
#include "../Components/EditorActorParamComponent.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "GS_SimulationSystem/GSS_EditorActorParamKeys.h"
#include "GS_SimulationSystem/Library/GSSS_FunctionLibrary.h"
#include "PackageTask/PackageTask_AGV.h"
#include "PackageTask/PackageTask_StackerCrane.h"

// Sets default values
APackageGeneratorBase::APackageGeneratorBase()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	
	EditorActorParamComponent = CreateDefaultSubobject<UEditorActorParamComponent>(TEXT("EditorActorParamComponent"));
	OverlapSphereComponent = CreateDefaultSubobject<USphereComponent>(TEXT("OverlapSphereComponent"));
	SetRootComponent(OverlapSphereComponent);
	OverlapSphereComponent->InitSphereRadius(32.0f);
	OverlapSphereComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	OverlapSphereComponent->SetCollisionProfileName(TEXT("OverlapAll"));
	OverlapSphereComponent->SetGenerateOverlapEvents(true);
}

TMap<FString, FString> APackageGeneratorBase::GetEditorActorCustomParam_Implementation()
{
	TMap<FString, FString> CustomParam;
	CustomParam.Add(GSS_EditorActorParamKeys::GSS_BindMapPoint, FString());
	CustomParam.Add(GSS_EditorActorParamKeys::GSS_MapCode, FString());
	return EditorActorParamComponent->InitCustomParam(CustomParam);
}

FVector APackageGeneratorBase::GetStartPointWorldLocation_Implementation() const
{
	return GetActorLocation();
}

FVector APackageGeneratorBase::GetEndPointWorldLocation_Implementation() const
{
	return GetActorLocation();
}

void APackageGeneratorBase::InitializeGeneratorState(int32 InMaxPackageNumber, int32 InNowPackageNumber, int32 InPalletType)
{
	bIsGeneratorInitialized = true;
	ElapsedSimulatedTimeSeconds = 0.0f;
	MaxPackageNumber = InMaxPackageNumber;
	NowPackageNumber = InNowPackageNumber;
	ExpectantPackageNumber = InNowPackageNumber;
	CompletedPackageTaskNumber = 0;
	PalletType = InPalletType;
	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	if (PreviousTaskNumber > 0)
	{
		TArray<TObjectPtr<UPackageTaskBase>> RemovedTasks;
		PackageTaskPool.GenerateValueArray(RemovedTasks);
		PackageTaskPool.Empty();
		for (const TObjectPtr<UPackageTaskBase>& RemovedTask : RemovedTasks)
		{
			RecyclePackageTask(RemovedTask.Get());
		}
	}
	NextPackageTaskKey = 0;

	SyncTimeDilationScaleWithGameMode();
	HandleGeneratorInitialized();
	HandlePackageCountChanged();
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());

	bHasInitialGeneratorSnapshot = true;
	InitialMaxPackageNumber = MaxPackageNumber;
	InitialNowPackageNumber = NowPackageNumber;
	InitialPalletType = PalletType;
	InitialPackageTaskType = PackageTaskType;
	InitialTaskType = TaskType;
	bInitialEnableTaskGeneration = bEnableTaskGeneration;
	InitialTaskGenerateFrequencyPerHour = TaskGenerateFrequencyPerHour;
	InitialMaxTaskCount = MaxTaskCount;
}

void APackageGeneratorBase::SetNowPackageNumber(int32 InNowPackageNumber)
{
	if (NowPackageNumber == InNowPackageNumber)
	{
		return;
	}

	const int32 PreviousPackageNumber = NowPackageNumber;
	NowPackageNumber = InNowPackageNumber;
	const int32 ReservedPackageNumber = GetTotalTaskTransportPackageNumber();
	ExpectantPackageNumber = FMath::Max(NowPackageNumber - ReservedPackageNumber, 0);
	HandlePackageCountChanged();
	BroadcastPackageNumberChanged(PreviousPackageNumber, NowPackageNumber);
}

void APackageGeneratorBase::SetNowPackageNumberAfterTaskExecution(int32 InNowPackageNumber)
{
	if (NowPackageNumber == InNowPackageNumber)
	{
		return;
	}

	const int32 PreviousPackageNumber = NowPackageNumber;
	NowPackageNumber = InNowPackageNumber;
	HandlePackageCountChanged();
	BroadcastPackageNumberChanged(PreviousPackageNumber, NowPackageNumber);
}

void APackageGeneratorBase::SetTimeDilationScale(float NewTimeDilationScale)
{
	const float SanitizedTimeDilationScale = FMath::Max(NewTimeDilationScale, 0.0f);
	if (FMath::IsNearlyEqual(TimeDilationScale, SanitizedTimeDilationScale))
	{
		return;
	}

	TimeDilationScale = SanitizedTimeDilationScale;
	HandleTimeDilationScaleChanged();
}

void APackageGeneratorBase::SetTaskGenerationEnabled(bool bNewTaskGenerationEnabled)
{
	bEnableTaskGeneration = bNewTaskGenerationEnabled;
}

bool APackageGeneratorBase::GetTaskGenerationEnabled()
{
	return bEnableTaskGeneration;
}

void APackageGeneratorBase::SetTaskGenerateFrequencyPerHour(int32 NewTaskGenerateFrequencyPerHour)
{
	TaskGenerateFrequencyPerHour = FMath::Max(NewTaskGenerateFrequencyPerHour, 0);
}

void APackageGeneratorBase::SetPackageTaskType(EGSS_PackageTaskType NewPackageTaskType)
{
	PackageTaskType = NewPackageTaskType;
}

void APackageGeneratorBase::SetOverlapSphereRadius(float NewRadius)
{
	if (OverlapSphereComponent)
	{
		OverlapSphereComponent->SetSphereRadius(FMath::Max(NewRadius, 0.0f));
	}
}

float APackageGeneratorBase::GetOverlapSphereRadius() const
{
	return OverlapSphereComponent ? OverlapSphereComponent->GetUnscaledSphereRadius() : 0.0f;
}

int32 APackageGeneratorBase::GetMaxPackageNumber() const
{
	return MaxPackageNumber;
}

int32 APackageGeneratorBase::GetNowPackageNumber() const
{
	return NowPackageNumber;
}

void APackageGeneratorBase::ResetPackageGenerator()
{
	if (!bHasInitialGeneratorSnapshot)
	{
		return;
	}

	const int32 PreviousPackageNumber = NowPackageNumber;
	const int32 PreviousTaskNumber = PackageTaskPool.Num();

	if (PreviousTaskNumber > 0)
	{
		TArray<TObjectPtr<UPackageTaskBase>> RemovedTasks;
		PackageTaskPool.GenerateValueArray(RemovedTasks);
		PackageTaskPool.Empty();
		for (const TObjectPtr<UPackageTaskBase>& RemovedTask : RemovedTasks)
		{
			RecyclePackageTask(RemovedTask.Get());
		}
	}

	bIsGeneratorInitialized = true;
	ElapsedSimulatedTimeSeconds = 0.0f;
	MaxPackageNumber = InitialMaxPackageNumber;
	NowPackageNumber = InitialNowPackageNumber;
	ExpectantPackageNumber = InitialNowPackageNumber;
	CompletedPackageTaskNumber = 0;
	PalletType = InitialPalletType;
	PackageTaskType = InitialPackageTaskType;
	TaskType = InitialTaskType;
	bEnableTaskGeneration = bInitialEnableTaskGeneration;
	TaskGenerateFrequencyPerHour = InitialTaskGenerateFrequencyPerHour;
	MaxTaskCount = InitialMaxTaskCount;
	NextPackageTaskKey = 0;

	SyncTimeDilationScaleWithGameMode();
	HandleGeneratorReset();
	HandlePackageCountChanged();
	BroadcastPackageNumberChanged(PreviousPackageNumber, NowPackageNumber);
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
	BroadcastPackageGeneratorReset();
}

void APackageGeneratorBase::StopSimulation_Implementation()
{
	ResetPackageGenerator();
}

int32 APackageGeneratorBase::FindPackageGeneratorCustomParam_Implementation(const FString& Key) const
{
	bool IsValid = false;
	const FString BindMapPoint = EditorActorParamComponent
		? EditorActorParamComponent->GetCustomParam(Key, IsValid)
		: FString();
	return IsValid ? FCString::Atoi(*BindMapPoint) : 0;
}

int32 APackageGeneratorBase::GetExpectantPackageNumber() const
{
	return ExpectantPackageNumber;
}

TMap<int32, UPackageTaskBase*> APackageGeneratorBase::GetPackageTaskPool() const
{
	TMap<int32, UPackageTaskBase*> Result;
	for (const TPair<int32, TObjectPtr<UPackageTaskBase>>& TaskPair : PackageTaskPool)
	{
		Result.Add(TaskPair.Key, TaskPair.Value.Get());
	}

	return Result;
}

UPackageTaskBase* APackageGeneratorBase::CreatePackageTask(int32 TransportPackageNumber, int32 EndPoint)
{
	if (!CanAcceptPackageTask(TransportPackageNumber))
	{
		return nullptr;
	}

	UPackageTaskBase* NewTask = BuildPackageTask(GeneratePackageTaskID(), TransportPackageNumber, EndPoint);
	if (!AddPackageTask(NewTask))
	{
		RecyclePackageTask(NewTask);
		return nullptr;
	}

	return NewTask;
}

bool APackageGeneratorBase::AddPackageTask(UPackageTaskBase* NewTask)
{
	if (!IsValid(NewTask) || PackageTaskPool.Contains(NewTask->GetTaskID()) || !CanAcceptPackageTask(NewTask->GetTransportPackageNumber()))
	{
		return false;
	}

	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	PackageTaskPool.Add(NewTask->GetTaskID(), NewTask);
	ExpectantPackageNumber -= NewTask->GetTransportPackageNumber();
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
	BroadcastPackageTaskCreated(NewTask);

	return true;
}

UPackageTaskBase* APackageGeneratorBase::BuildPackageTask(
	int32 TaskID,
	int32 TransportPackageNumber,
	int32 EndPoint,
	const FVector& StartPointWorldLocation,
	const FVector& EndPointWorldLocation)
{
	UPackageTaskBase* NewTask = AcquirePackageTask(PackageTaskType);
	if (!IsValid(NewTask))
	{
		return nullptr;
	}

	switch (PackageTaskType)
	{
	case EGSS_PackageTaskType::StackerCrane:
		if (UPackageTask_StackerCrane* StackerCraneTask = Cast<UPackageTask_StackerCrane>(NewTask))
		{
			StackerCraneTask->InitializeStackerCraneTask(TaskID, TaskType, TransportPackageNumber, PalletType);
			return StackerCraneTask;
		}
		break;
	case EGSS_PackageTaskType::AGV:
	default:
		if (UPackageTask_AGV* AGVTask = Cast<UPackageTask_AGV>(NewTask))
		{
			AGVTask->InitializeAGVTask(
				TaskID,
				TaskType,
				FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_BindMapPoint),
				StartPointWorldLocation,
				FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_MapCode),
				EndPoint,
				EndPointWorldLocation,
				FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_MapCode),
				TransportPackageNumber,
				PalletType);
			return AGVTask;
		}
		break;
	}

	RecyclePackageTask(NewTask);
	return nullptr;
}

void APackageGeneratorBase::RecyclePackageTask(UPackageTaskBase* Task)
{
	if (!IsValid(Task) || Task->ShouldPreserveTaskData())
	{
		return;
	}

	AddPackageTaskToReusablePool(Task);
}

bool APackageGeneratorBase::CanAcceptPackageTask_Implementation(int32 TransportPackageNumber) const
{
	return bIsGeneratorInitialized &&
		TransportPackageNumber > 0 &&
		ExpectantPackageNumber >= TransportPackageNumber;
}

bool APackageGeneratorBase::CanGeneratePackageTask_Implementation(
	int32 TransportPackageNumber,
	int32 WaitingTransportPackageNumber,
	int32 WaitingTaskCount,
	int32 ActiveTaskCount) const
{
	if (!bIsGeneratorInitialized || !bEnableTaskGeneration || TransportPackageNumber <= 0)
	{
		return false;
	}

	if (ActiveTaskCount + WaitingTaskCount >= MaxTaskCount)
	{
		return false;
	}

	const int32 AvailablePackageNumber = ExpectantPackageNumber - FMath::Max(WaitingTransportPackageNumber, 0);
	if (AvailablePackageNumber <= 0)
	{
		return false;
	}

	const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, AvailablePackageNumber);
	return CanAcceptPackageTask(CurrentTransportPackageNumber);
}

bool APackageGeneratorBase::ExecutePackageTask(int32 TransportPackageNumber, int32 InPalletType)
{
	int32 MatchedTaskKey = INDEX_NONE;
	UPackageTaskBase* MatchedTask = nullptr;
	if (!MatchPackageTask(TransportPackageNumber, InPalletType,MatchedTaskKey, MatchedTask))
	{
		return false;
	}

	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	PackageTaskPool.Remove(MatchedTaskKey);
	SetNowPackageNumberAfterTaskExecution(FMath::Max(NowPackageNumber - MatchedTask->GetTransportPackageNumber(), 0));
	++CompletedPackageTaskNumber;
	HandlePackageTaskExecuted(MatchedTask);
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
	RecyclePackageTask(MatchedTask);

	return true;
}

bool APackageGeneratorBase::CancelPackageTask(int32 TaskKey)
{
	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	TObjectPtr<UPackageTaskBase> RemovedTask;
	if (!PackageTaskPool.RemoveAndCopyValue(TaskKey, RemovedTask))
	{
		return false;
	}

	ExpectantPackageNumber = FMath::Clamp(ExpectantPackageNumber + RemovedTask->GetTransportPackageNumber(), 0, NowPackageNumber);
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
	RecyclePackageTask(RemovedTask);
	return true;
}

void APackageGeneratorBase::ClearPackageTasks()
{
	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	if (PreviousTaskNumber > 0)
	{
		ExpectantPackageNumber = FMath::Clamp(ExpectantPackageNumber + GetTotalTaskTransportPackageNumber(), 0, NowPackageNumber);
		TArray<TObjectPtr<UPackageTaskBase>> RemovedTasks;
		PackageTaskPool.GenerateValueArray(RemovedTasks);
		PackageTaskPool.Empty();
		for (const TObjectPtr<UPackageTaskBase>& RemovedTask : RemovedTasks)
		{
			RecyclePackageTask(RemovedTask.Get());
		}
	}

	OnPackageTaskNumberChanged.Broadcast(PreviousTaskNumber, PackageTaskPool.Num());
}

bool APackageGeneratorBase::MatchPackageTask(int32 TransportPackageNumber, int32 InPalletType, int32& OutTaskKey, UPackageTaskBase*& OutTask) const
{
	if (TransportPackageNumber <= 0)
	{
		return false;
	}

	TArray<int32> TaskKeys;
	PackageTaskPool.GetKeys(TaskKeys);
	TaskKeys.Sort();

	for (const int32 TaskKey : TaskKeys)
	{
		UPackageTaskBase* Task = PackageTaskPool.FindRef(TaskKey);
		if (IsValid(Task) && Task->MatchesTransportRequest(TransportPackageNumber, InPalletType))
		{
			OutTaskKey = TaskKey;
			OutTask = Task;
			return true;
		}
	}

	return false;
}

bool APackageGeneratorBase::IsGeneratorInitialized() const
{
	return bIsGeneratorInitialized;
}

float APackageGeneratorBase::GetElapsedSimulatedTime() const
{
	return GetElapsedTimeSinceInitialized();
}

// Called when the game starts or when spawned
void APackageGeneratorBase::BeginPlay()
{
	Super::BeginPlay();

	SyncTimeDilationScaleWithGameMode();
}

void APackageGeneratorBase::HandleGeneratorInitialized()
{
}

void APackageGeneratorBase::HandlePackageCountChanged()
{
}

void APackageGeneratorBase::BroadcastPackageNumberChanged(int32 PreviousPackageNumber, int32 CurrentPackageNumber)
{
	OnPackageNumberChanged.Broadcast(PreviousPackageNumber, CurrentPackageNumber);
}

void APackageGeneratorBase::BroadcastPackageTaskNumberChanged(int32 PreviousTaskNumber, int32 CurrentTaskNumber)
{
	if (PreviousTaskNumber == CurrentTaskNumber)
	{
		return;
	}

	OnPackageTaskNumberChanged.Broadcast(PreviousTaskNumber, CurrentTaskNumber);
}

void APackageGeneratorBase::BroadcastPackageTaskCreated(UPackageTaskBase* CreatedTask)
{
	OnPackageTaskCreated.Broadcast(CreatedTask);
}

void APackageGeneratorBase::BroadcastPackageGeneratorReset()
{
	OnPackageGeneratorReset.Broadcast();
}

void APackageGeneratorBase::HandlePackageTaskExecuted(UPackageTaskBase* ExecutedTask)
{
}

void APackageGeneratorBase::HandleTimeDilationScaleChanged()
{
}

void APackageGeneratorBase::HandleGeneratorReset()
{
}

void APackageGeneratorBase::BroadcastGeneratorFinished(int32 PackageCount)
{
	OnPackageGeneratorFinished.Broadcast(GetElapsedTimeSinceInitialized(), PackageCount);
}

float APackageGeneratorBase::GetElapsedTimeSinceInitialized() const
{
	if (!bIsGeneratorInitialized)
	{
		return 0.0f;
	}

	return ElapsedSimulatedTimeSeconds;
}

int32 APackageGeneratorBase::GetTotalTaskTransportPackageNumber() const
{
	int32 TotalTaskTransportPackageNumber = 0;
	for (const TPair<int32, TObjectPtr<UPackageTaskBase>>& TaskPair : PackageTaskPool)
	{
		if (IsValid(TaskPair.Value))
		{
			TotalTaskTransportPackageNumber += FMath::Max(TaskPair.Value->GetTransportPackageNumber(), 0);
		}
	}

	return TotalTaskTransportPackageNumber;
}

int32 APackageGeneratorBase::GeneratePackageTaskID()
{
	return static_cast<int32>(FDateTime::Now().ToUnixTimestamp()) + NextPackageTaskKey++;
}

float APackageGeneratorBase::GetGameModeTimeFactor() const
{
	const AGSS_GameModeBase* GameMode = GetWorld() ? Cast<AGSS_GameModeBase>(GetWorld()->GetAuthGameMode()) : nullptr;
	return IsValid(GameMode) ? GameMode->GetTimeFactor() : 1.0f;
}

void APackageGeneratorBase::SyncTimeDilationScaleWithGameMode()
{
	SetTimeDilationScale(GetGameModeTimeFactor());
}

UPackageTaskBase* APackageGeneratorBase::AcquirePackageTask(EGSS_PackageTaskType InPackageTaskType)
{
	TArray<TObjectPtr<UPackageTaskBase>>& ReusableTaskPool = InPackageTaskType == EGSS_PackageTaskType::StackerCrane
		? ReusableStackerCraneTaskPool
		: ReusableAGVTaskPool;

	while (!ReusableTaskPool.IsEmpty())
	{
		UPackageTaskBase* ReusableTask = ReusableTaskPool.Pop();
		if (IsValid(ReusableTask))
		{
			return ReusableTask;
		}
	}

	switch (InPackageTaskType)
	{
	case EGSS_PackageTaskType::StackerCrane:
		return NewObject<UPackageTask_StackerCrane>(this);
	case EGSS_PackageTaskType::AGV:
	default:
		return NewObject<UPackageTask_AGV>(this);
	}
}

void APackageGeneratorBase::AddPackageTaskToReusablePool(UPackageTaskBase* Task)
{
	if (!IsValid(Task))
	{
		return;
	}

	const EGSS_PackageTaskType ReusableTaskType = Task->GetPackageTaskType();
	Task->ResetTask();

	if (ReusableTaskType == EGSS_PackageTaskType::StackerCrane)
	{
		ReusableStackerCraneTaskPool.Add(Task);
		return;
	}

	ReusableAGVTaskPool.Add(Task);
}

// Called every frame
void APackageGeneratorBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	SyncTimeDilationScaleWithGameMode();

	if (!bIsGeneratorInitialized)
	{
		return;
	}

	ElapsedSimulatedTimeSeconds += DeltaTime * TimeDilationScale;
}
