#include "AGVMapSpawnAGVMapAsyncAction.h"

#include "AGVMapManager.h"
#include "Engine/World.h"
#include "TimerManager.h"

UAGVMapSpawnAGVMapAsyncAction* UAGVMapSpawnAGVMapAsyncAction::SpawnAGVMap(AAGVMapManager* InManager, const FString& InMapJsonPath, int32 InHISMInstanceBatchSize, int32 InPointCodeLabelBatchSize)
{
	UAGVMapSpawnAGVMapAsyncAction* Node = NewObject<UAGVMapSpawnAGVMapAsyncAction>();
	Node->Manager = InManager;
	Node->MapJsonPath = InMapJsonPath;
	Node->HISMInstanceBatchSize = InHISMInstanceBatchSize > 0 ? InHISMInstanceBatchSize : 5000;
	Node->PointCodeLabelBatchSize = InPointCodeLabelBatchSize > 0 ? InPointCodeLabelBatchSize : 1000;
	if (InManager)
	{
		Node->RegisterWithGameInstance(InManager);
	}
	return Node;
}

void UAGVMapSpawnAGVMapAsyncAction::Activate()
{
	if (bFinished || bStarted)
	{
		return;
	}

	bStarted = true;
	BroadcastProgress(10.0f);

	if (!Manager)
	{
		BroadcastFailed(FText::FromString(TEXT("AGV map manager is invalid.")));
		return;
	}

	FAGVMapSpawnResult Result;
	FText Error;
	BroadcastProgress(50.0f);
	if (!Manager->SpawnAGVMap(MapJsonPath, HISMInstanceBatchSize, PointCodeLabelBatchSize, Result, Error))
	{
		BroadcastFailed(Error);
		return;
	}

	LastResult = Result;
	PollSpawnProgress();
}

void UAGVMapSpawnAGVMapAsyncAction::PollSpawnProgress()
{
	if (bFinished)
	{
		return;
	}

	if (!Manager)
	{
		BroadcastFailed(FText::FromString(TEXT("AGV map manager is invalid.")));
		return;
	}

	if (Manager->bSpawnTaskFailed)
	{
		BroadcastFailed(Manager->LastSpawnError);
		return;
	}

	if (Manager->IsAGVMapSpawnComplete())
	{
		FAGVMapSpawnResult CompletedResult = Manager->LastSpawnResult;
		CompletedResult.ProgressPercent = 100.0f;
		BroadcastCompleted(CompletedResult);
		return;
	}

	const float CurrentProgress = Manager->GetAGVMapSpawnProgressPercent();
	BroadcastProgress(CurrentProgress);

	if (UWorld* World = Manager->GetWorld())
	{
		FTimerDelegate TimerDelegate;
		TimerDelegate.BindUObject(this, &UAGVMapSpawnAGVMapAsyncAction::PollSpawnProgress);
		World->GetTimerManager().SetTimerForNextTick(TimerDelegate);
	}
	else
	{
		BroadcastFailed(FText::FromString(TEXT("AGV map manager world is invalid.")));
	}
}

void UAGVMapSpawnAGVMapAsyncAction::BroadcastCompleted(const FAGVMapSpawnResult& Result)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	LastResult = Result;
	LastResult.Error = FText::GetEmpty();
	LastResult.ProgressPercent = 100.0f;
	Completed.Broadcast(LastResult);
	SetReadyToDestroy();
}

void UAGVMapSpawnAGVMapAsyncAction::BroadcastFailed(const FText& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	LastResult.SpawnedCount = 0;
	LastResult.Error = Error;
	LastResult.ProgressPercent = LastProgress;
	Failed.Broadcast(LastResult);
	SetReadyToDestroy();
}

void UAGVMapSpawnAGVMapAsyncAction::BroadcastProgress(float InProgress)
{
	if (bFinished)
	{
		return;
	}

	LastProgress = FMath::Clamp(InProgress, 0.0f, 100.0f);
	LastResult.ProgressPercent = LastProgress;
	LastResult.Error = FText::GetEmpty();
	Progress.Broadcast(LastResult);
}
