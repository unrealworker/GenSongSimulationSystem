// Fill out your copyright notice in the Description page of Project Settings.


#include "PackageGeneratorBase.h"
#include "Components/SphereComponent.h"
#include "../Components/EditorActorParamComponent.h"
#include "GS_SimulationSystem/GSS_EditorActorParamKeys.h"
#include "GS_SimulationSystem/Library/GSSS_FunctionLibrary.h"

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

void APackageGeneratorBase::InitializeGeneratorState(int32 InMaxPackageNumber, int32 InNowPackageNumber, int32 InPalletType)
{
	bIsGeneratorInitialized = true;
	ElapsedSimulatedTimeSeconds = 0.0f;
	MaxPackageNumber = InMaxPackageNumber;
	NowPackageNumber = InNowPackageNumber;
	ExpectantPackageNumber = InNowPackageNumber;
	PalletType = InPalletType;
	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	PackageTaskPool.Empty();
	NextPackageTaskKey = 0;

	HandleGeneratorInitialized();
	HandlePackageCountChanged();
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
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
	TimeDilationScale = FMath::Max(NewTimeDilationScale, 0.0f);
	HandleTimeDilationScaleChanged();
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

TMap<int32, FPackageTransportTask> APackageGeneratorBase::GetPackageTaskPool() const
{
	return PackageTaskPool;
}

int32 APackageGeneratorBase::CreatePackageTask(int32 EndPoint, int32 TransportPackageNumber)
{
	if (!CanAcceptPackageTask(TransportPackageNumber))
	{
		return -1;
	}

	FPackageTransportTask NewTask;
	NewTask.StartPoint = FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_BindMapPoint);
	NewTask.StartMapId = FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_MapCode);
	NewTask.EndPoint = EndPoint;
	NewTask.EndMapId = FindPackageGeneratorCustomParam(GSS_EditorActorParamKeys::GSS_MapCode);
	NewTask.TransportPackageNumber = TransportPackageNumber;
	NewTask.PalletType = PalletType;
	NewTask.TaskID = NextPackageTaskKey;

	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	const int32 TaskKey = NextPackageTaskKey++;
	PackageTaskPool.Add(TaskKey, NewTask);
	ExpectantPackageNumber -= TransportPackageNumber;
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
	BroadcastPackageTaskCreated(NewTask);

	return TaskKey;
}

bool APackageGeneratorBase::AddPackageTask(const FPackageTransportTask& NewTask)
{
	if (!CanAcceptPackageTask(NewTask.TransportPackageNumber))
	{
		return false;
	}

	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	const int32 TaskKey = NextPackageTaskKey++;
	PackageTaskPool.Add(TaskKey, NewTask);
	ExpectantPackageNumber -= NewTask.TransportPackageNumber;
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
	BroadcastPackageTaskCreated(NewTask);

	return true;
}

bool APackageGeneratorBase::CanAcceptPackageTask_Implementation(int32 TransportPackageNumber) const
{
	return bIsGeneratorInitialized &&
		TransportPackageNumber > 0 &&
		ExpectantPackageNumber >= TransportPackageNumber;
}

bool APackageGeneratorBase::ExecutePackageTask(int32 TransportPackageNumber, int32 InPalletType)
{
	int32 MatchedTaskKey = INDEX_NONE;
	FPackageTransportTask MatchedTask;
	if (!MatchPackageTask(TransportPackageNumber, InPalletType,MatchedTaskKey, MatchedTask))
	{
		return false;
	}

	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	PackageTaskPool.Remove(MatchedTaskKey);
	SetNowPackageNumberAfterTaskExecution(FMath::Max(NowPackageNumber - MatchedTask.TransportPackageNumber, 0));
	HandlePackageTaskExecuted(MatchedTask);
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());

	return true;
}

bool APackageGeneratorBase::CancelPackageTask(int32 TaskKey)
{
	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	FPackageTransportTask RemovedTask;
	if (!PackageTaskPool.RemoveAndCopyValue(TaskKey, RemovedTask))
	{
		return false;
	}

	ExpectantPackageNumber = FMath::Clamp(ExpectantPackageNumber + RemovedTask.TransportPackageNumber, 0, NowPackageNumber);
	BroadcastPackageTaskNumberChanged(PreviousTaskNumber, PackageTaskPool.Num());
	return true;
}

void APackageGeneratorBase::ClearPackageTasks()
{
	const int32 PreviousTaskNumber = PackageTaskPool.Num();
	if (PreviousTaskNumber > 0)
	{
		ExpectantPackageNumber = FMath::Clamp(ExpectantPackageNumber + GetTotalTaskTransportPackageNumber(), 0, NowPackageNumber);
		PackageTaskPool.Empty();
	}

	OnPackageTaskNumberChanged.Broadcast(PreviousTaskNumber, PackageTaskPool.Num());
}

bool APackageGeneratorBase::MatchPackageTask(int32 TransportPackageNumber, int32 InPalletType, int32& OutTaskKey, FPackageTransportTask& OutTask) const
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
		const FPackageTransportTask* Task = PackageTaskPool.Find(TaskKey);
		if (Task && Task->TransportPackageNumber == TransportPackageNumber && Task->PalletType == InPalletType)
		{
			OutTaskKey = TaskKey;
			OutTask = *Task;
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

void APackageGeneratorBase::BroadcastPackageTaskCreated(const FPackageTransportTask& CreatedTask)
{
	OnPackageTaskCreated.Broadcast(CreatedTask);
}

void APackageGeneratorBase::HandlePackageTaskExecuted(const FPackageTransportTask& ExecutedTask)
{
}

void APackageGeneratorBase::HandleTimeDilationScaleChanged()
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
	for (const TPair<int32, FPackageTransportTask>& TaskPair : PackageTaskPool)
	{
		TotalTaskTransportPackageNumber += FMath::Max(TaskPair.Value.TransportPackageNumber, 0);
	}

	return TotalTaskTransportPackageNumber;
}

// Called every frame
void APackageGeneratorBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsGeneratorInitialized)
	{
		return;
	}

	ElapsedSimulatedTimeSeconds += DeltaTime * TimeDilationScale;
}
