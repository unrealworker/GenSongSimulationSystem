#include "WCSDispatchSubsystem.h"

#include "Algo/Sort.h"
#include "Containers/Queue.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool UWCSDispatchSubsystem::UploadConveyorTopology(const TArray<FWCSConveyorTopologyNode>& Nodes, FString& OutError)
{
	if (Nodes.Num() == 0)
	{
		OutError = TEXT("Conveyor topology is empty.");
		return false;
	}

	TopologyByCode.Reset();
	PreviousCodesByCode.Reset();
	EntryCodes.Reset();
	ExitCodes.Reset();
	ConveyorStates.Reset();
	TasksById.Reset();
	MaterialsByTaskId.Reset();
	PendingTaskIds.Reset();

	for (const FWCSConveyorTopologyNode& Node : Nodes)
	{
		if (Node.ConveyorCode <= 0)
		{
			OutError = FString::Printf(TEXT("Invalid conveyor code: %d"), Node.ConveyorCode);
			return false;
		}

		if (TopologyByCode.Contains(Node.ConveyorCode))
		{
			OutError = FString::Printf(TEXT("Duplicated conveyor code: %d"), Node.ConveyorCode);
			return false;
		}

		TopologyByCode.Add(Node.ConveyorCode, Node);

		FWCSConveyorRuntimeState RuntimeState;
		RuntimeState.ConveyorCode = Node.ConveyorCode;
		ConveyorStates.Add(Node.ConveyorCode, RuntimeState);

		if (Node.ConveyorType == EWCSConveyorType::Entry)
		{
			EntryCodes.Add(Node.ConveyorCode);
		}
		else if (Node.ConveyorType == EWCSConveyorType::Exit)
		{
			ExitCodes.Add(Node.ConveyorCode);
		}
	}

	for (const TPair<int32, FWCSConveyorTopologyNode>& Pair : TopologyByCode)
	{
		for (const int32 NextCode : Pair.Value.NextConveyorCodes)
		{
			if (!TopologyByCode.Contains(NextCode))
			{
				OutError = FString::Printf(TEXT("Conveyor %d points to missing conveyor %d."), Pair.Key, NextCode);
				return false;
			}
			PreviousCodesByCode.FindOrAdd(NextCode).Add(Pair.Key);
		}
	}

	if (!ValidateTopology(OutError))
	{
		return false;
	}

	BroadcastDiagnostic(FString::Printf(TEXT("WCS topology uploaded: conveyors=%d entries=%d exits=%d"), TopologyByCode.Num(), EntryCodes.Num(), ExitCodes.Num()));
	return true;
}

bool UWCSDispatchSubsystem::UploadConveyorTopologyFromJson(const FString& JsonString, FString& OutError)
{
	TSharedPtr<FJsonObject> RootObject;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		OutError = TEXT("Failed to parse conveyor topology json.");
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* ConveyorValues = nullptr;
	if (!RootObject->TryGetArrayField(TEXT("conveyors"), ConveyorValues))
	{
		OutError = TEXT("Topology json does not contain conveyors array.");
		return false;
	}

	TArray<FWCSConveyorTopologyNode> Nodes;
	for (const TSharedPtr<FJsonValue>& Value : *ConveyorValues)
	{
		const TSharedPtr<FJsonObject> Object = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Object.IsValid())
		{
			OutError = TEXT("Topology conveyors array contains a non-object item.");
			return false;
		}

		FWCSConveyorTopologyNode Node;
		Node.ConveyorCode = Object->GetIntegerField(TEXT("code"));
		Node.ConveyorType = static_cast<EWCSConveyorType>(Object->GetIntegerField(TEXT("type")));

		const TArray<TSharedPtr<FJsonValue>>* NextValues = nullptr;
		if (Object->TryGetArrayField(TEXT("next"), NextValues))
		{
			for (const TSharedPtr<FJsonValue>& NextValue : *NextValues)
			{
				Node.NextConveyorCodes.Add(static_cast<int32>(NextValue->AsNumber()));
			}
		}

		Nodes.Add(Node);
	}

	return UploadConveyorTopology(Nodes, OutError);
}

bool UWCSDispatchSubsystem::UploadConveyorTopologyFromFile(const FString& FilePath, FString& OutError)
{
	if (FilePath.IsEmpty())
	{
		OutError = TEXT("Topology file path is empty.");
		return false;
	}

	FString FullPath = FPaths::ConvertRelativePathToFull(FilePath);
	FPaths::NormalizeFilename(FullPath);
	if (!FPaths::FileExists(FullPath))
	{
		OutError = FString::Printf(TEXT("Topology file does not exist: %s"), *FullPath);
		return false;
	}

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *FullPath))
	{
		OutError = FString::Printf(TEXT("Failed to read topology file: %s"), *FullPath);
		return false;
	}

	return UploadConveyorTopologyFromJson(JsonString, OutError);
}

bool UWCSDispatchSubsystem::SubmitOutboundTask(int32 TargetExitCode, int32 Priority, FString& OutTaskId, FString& OutError)
{
	if (TopologyByCode.Num() == 0)
	{
		OutError = TEXT("Upload conveyor topology before submitting outbound tasks.");
		return false;
	}

	if (TargetExitCode != 0)
	{
		const FWCSConveyorTopologyNode* TargetNode = TopologyByCode.Find(TargetExitCode);
		if (!TargetNode || TargetNode->ConveyorType != EWCSConveyorType::Exit)
		{
			OutError = FString::Printf(TEXT("Target exit conveyor %d is not a valid exit."), TargetExitCode);
			return false;
		}
	}

	FWCSTaskRuntime Task;
	Task.TaskId = GenerateTaskId();
	Task.TargetExitCode = TargetExitCode;
	Task.Priority = Priority;
	Task.State = EWCSTaskState::WaitingEntryPut;
	Task.CreatedTimeSeconds = FPlatformTime::Seconds();
	Task.LastStateChangeTimeSeconds = Task.CreatedTimeSeconds;

	TasksById.Add(Task.TaskId, Task);
	PendingTaskIds.Add(Task.TaskId);
	OutTaskId = Task.TaskId;

	OnTaskCreated.Broadcast(Task.TaskId);
	return true;
}

bool UWCSDispatchSubsystem::SubmitInboundTask(int32 EntryCode, int32 TargetExitCode, int32 Priority, FString& OutTaskId, FString& OutError)
{
	const FWCSConveyorTopologyNode* EntryNode = TopologyByCode.Find(EntryCode);
	if (!EntryNode || EntryNode->ConveyorType != EWCSConveyorType::Entry)
	{
		OutError = FString::Printf(TEXT("Entry conveyor %d is not a valid entry."), EntryCode);
		return false;
	}

	if (!SubmitOutboundTask(TargetExitCode, Priority, OutTaskId, OutError))
	{
		return false;
	}

	FWCSTaskRuntime* Task = TasksById.Find(OutTaskId);
	if (Task)
	{
		Task->EntryCode = EntryCode;
	}
	return true;
}

bool UWCSDispatchSubsystem::CancelTask(const FString& TaskId, FString& OutError)
{
	FWCSTaskRuntime* Task = TasksById.Find(TaskId);
	if (!Task)
	{
		OutError = FString::Printf(TEXT("Task not found: %s"), *TaskId);
		return false;
	}

	PendingTaskIds.Remove(TaskId);

	if (FWCSMaterialRuntime* Material = MaterialsByTaskId.Find(TaskId))
	{
		ReleaseConveyor(Material->CurrentConveyorCode, TaskId);
		MaterialsByTaskId.Remove(TaskId);
	}

	for (TPair<int32, FWCSConveyorRuntimeState>& Pair : ConveyorStates)
	{
		if (Pair.Value.ReservedByTaskId == TaskId)
		{
			Pair.Value.ReservedByTaskId.Reset();
		}
		Pair.Value.WaitingTaskIds.Remove(TaskId);
	}

	SetTaskState(*Task, EWCSTaskState::Cancelled);
	BroadcastMaterialPositions();
	if (!HasActiveMaterials())
	{
		StopDispatchTimer();
	}
	return true;
}

void UWCSDispatchSubsystem::PauseAllTasks()
{
	bDispatchPaused = true;
	StopDispatchTimer();
	BroadcastDiagnostic(TEXT("All WCS dispatch tasks paused."));
}

void UWCSDispatchSubsystem::ResumeAllTasks()
{
	if (!bDispatchPaused)
	{
		return;
	}

	bDispatchPaused = false;
	if (HasActiveMaterials())
	{
		StartDispatchTimer();
	}
	BroadcastDiagnostic(TEXT("All WCS dispatch tasks resumed."));
}

bool UWCSDispatchSubsystem::ClearTask(const FString& TaskId, FString& OutError)
{
	if (!TasksById.Contains(TaskId) && !MaterialsByTaskId.Contains(TaskId))
	{
		OutError = FString::Printf(TEXT("Task not found: %s"), *TaskId);
		return false;
	}

	RemoveTaskRuntime(TaskId);
	BroadcastMaterialPositions();

	if (!HasActiveMaterials())
	{
		StopDispatchTimer();
	}
	else if (!bDispatchPaused)
	{
		StartDispatchTimer();
	}

	BroadcastDiagnostic(FString::Printf(TEXT("Task cleared: %s."), *TaskId));
	return true;
}

void UWCSDispatchSubsystem::ClearAllTasks()
{
	StopDispatchTimer();
	bDispatchPaused = false;

	for (TPair<int32, FWCSConveyorRuntimeState>& Pair : ConveyorStates)
	{
		if (!Pair.Value.OccupiedByTaskId.IsEmpty())
		{
			OnConveyorReleased.Broadcast(Pair.Key, Pair.Value.OccupiedByTaskId);
		}
		Pair.Value.OccupiedByTaskId.Reset();
		Pair.Value.ReservedByTaskId.Reset();
		Pair.Value.WaitingTaskIds.Reset();
	}

	TasksById.Reset();
	MaterialsByTaskId.Reset();
	PendingTaskIds.Reset();

	BroadcastMaterialPositions();
	BroadcastDiagnostic(TEXT("All WCS dispatch tasks cleared."));
}

bool UWCSDispatchSubsystem::ConfirmPutToEntry(const FString& TaskId, int32 EntryConveyorCode, FString& OutError)
{
	FWCSTaskRuntime* Task = TasksById.Find(TaskId);
	if (!Task)
	{
		OutError = FString::Printf(TEXT("Task not found: %s"), *TaskId);
		return false;
	}

	if (Task->State != EWCSTaskState::WaitingEntryPut && Task->State != EWCSTaskState::Pending)
	{
		OutError = FString::Printf(TEXT("Task %s is not waiting for entry confirmation."), *TaskId);
		return false;
	}

	const FWCSConveyorTopologyNode* EntryNode = TopologyByCode.Find(EntryConveyorCode);
	if (!EntryNode || EntryNode->ConveyorType != EWCSConveyorType::Entry)
	{
		OutError = FString::Printf(TEXT("Confirmed conveyor %d is not a valid entry."), EntryConveyorCode);
		return false;
	}

	if (!IsConveyorAvailableForTask(EntryConveyorCode, TaskId))
	{
		OutError = FString::Printf(TEXT("Entry conveyor %d is not available for task %s."), EntryConveyorCode, *TaskId);
		return false;
	}

	int32 TargetExitCode = 0;
	TArray<int32> PlannedPath;
	if (!ChooseBestExit(EntryConveyorCode, Task->TargetExitCode, TargetExitCode, PlannedPath, OutError))
	{
		return false;
	}

	PendingTaskIds.Remove(TaskId);
	Task->EntryCode = EntryConveyorCode;
	Task->TargetExitCode = TargetExitCode;
	SetTaskState(*Task, EWCSTaskState::ActiveOnConveyor);

	FWCSMaterialRuntime Material;
	Material.TaskId = TaskId;
	Material.CurrentConveyorCode = EntryConveyorCode;
	Material.TargetExitCode = TargetExitCode;
	Material.PlannedPath = PlannedPath;
	Material.PathIndex = 0;
	Material.State = EWCSMaterialState::OnConveyor;
	MaterialsByTaskId.Add(TaskId, Material);

	OccupyConveyor(EntryConveyorCode, TaskId);

	StartDispatchTimer();
	BroadcastMaterialPositions();
	return true;
}

bool UWCSDispatchSubsystem::ConfirmMaterialArrived(const FString& TaskId, int32 ConveyorCode, FString& OutError)
{
	FWCSMaterialRuntime* Material = MaterialsByTaskId.Find(TaskId);
	if (!Material)
	{
		OutError = FString::Printf(TEXT("Material for task not found: %s"), *TaskId);
		return false;
	}

	if (!TopologyByCode.Contains(ConveyorCode))
	{
		OutError = FString::Printf(TEXT("Confirmed conveyor does not exist: %d"), ConveyorCode);
		return false;
	}

	if (Material->State != EWCSMaterialState::Moving)
	{
		if (Material->CurrentConveyorCode == ConveyorCode)
		{
			return true;
		}

		OutError = FString::Printf(TEXT("Task %s is not waiting for a material arrival confirmation."), *TaskId);
		return false;
	}

	if (Material->PendingMoveConveyorCode != ConveyorCode)
	{
		OutError = FString::Printf(TEXT("Task %s expected arrival at conveyor %d, but received %d."), *TaskId, Material->PendingMoveConveyorCode, ConveyorCode);
		return false;
	}

	const int32 PreviousCode = Material->CurrentConveyorCode;
	ReleaseConveyor(PreviousCode, TaskId);
	OccupyConveyor(ConveyorCode, TaskId);

	Material->PreviousConveyorCode = PreviousCode;
	Material->CurrentConveyorCode = ConveyorCode;
	Material->PendingMoveConveyorCode = 0;
	Material->State = EWCSMaterialState::OnConveyor;
	Material->BlockReason.Reset();
	Material->PathIndex = Material->PlannedPath.IndexOfByKey(ConveyorCode);
	if (Material->PathIndex == INDEX_NONE)
	{
		Material->PathIndex = 0;
	}

	TryDispatchActiveMaterials();
	BroadcastMaterialPositions();
	return true;
}

bool UWCSDispatchSubsystem::ConfirmPickupFromExit(const FString& TaskId, int32 ExitConveyorCode, FString& OutError)
{
	FWCSTaskRuntime* Task = TasksById.Find(TaskId);
	FWCSMaterialRuntime* Material = MaterialsByTaskId.Find(TaskId);
	if (!Task || !Material)
	{
		OutError = FString::Printf(TEXT("Task or material not found for exit pickup: %s"), *TaskId);
		return false;
	}

	if (Material->CurrentConveyorCode != ExitConveyorCode)
	{
		OutError = FString::Printf(TEXT("Task %s is on conveyor %d, not exit %d."), *TaskId, Material->CurrentConveyorCode, ExitConveyorCode);
		return false;
	}

	const FWCSConveyorTopologyNode* ExitNode = TopologyByCode.Find(ExitConveyorCode);
	if (!ExitNode || ExitNode->ConveyorType != EWCSConveyorType::Exit)
	{
		OutError = FString::Printf(TEXT("Conveyor %d is not a valid exit."), ExitConveyorCode);
		return false;
	}

	ReleaseConveyor(ExitConveyorCode, TaskId);
	Material->State = EWCSMaterialState::Completed;
	MaterialsByTaskId.Remove(TaskId);
	SetTaskState(*Task, EWCSTaskState::Completed);

	BroadcastMaterialPositions();
	if (!HasActiveMaterials())
	{
		StopDispatchTimer();
	}
	return true;
}

bool UWCSDispatchSubsystem::GetTaskState(const FString& TaskId, FWCSTaskRuntime& OutTask, FString& OutError) const
{
	const FWCSTaskRuntime* Task = TasksById.Find(TaskId);
	if (!Task)
	{
		OutError = FString::Printf(TEXT("Task not found: %s"), *TaskId);
		return false;
	}

	OutTask = *Task;
	return true;
}

bool UWCSDispatchSubsystem::GetConveyorState(int32 ConveyorCode, FWCSConveyorRuntimeState& OutState, FString& OutError) const
{
	const FWCSConveyorRuntimeState* State = ConveyorStates.Find(ConveyorCode);
	if (!State)
	{
		OutError = FString::Printf(TEXT("Conveyor not found: %d"), ConveyorCode);
		return false;
	}

	OutState = *State;
	return true;
}

bool UWCSDispatchSubsystem::IsConveyorOccupied(int32 ConveyorCode, FString& OutTaskId, FString& OutError) const
{
	OutTaskId.Reset();
	OutError.Reset();

	const FWCSConveyorRuntimeState* State = ConveyorStates.Find(ConveyorCode);
	if (!State)
	{
		OutError = FString::Printf(TEXT("Conveyor not found: %d"), ConveyorCode);
		return false;
	}

	if (State->OccupiedByTaskId.IsEmpty())
	{
		return false;
	}

	OutTaskId = State->OccupiedByTaskId;
	return true;
}

TArray<FWCSMaterialRuntime> UWCSDispatchSubsystem::GetAllActiveMaterials() const
{
	TArray<FWCSMaterialRuntime> Result;
	MaterialsByTaskId.GenerateValueArray(Result);
	return Result;
}

bool UWCSDispatchSubsystem::GetMaterialState(const FString& TaskId, FWCSMaterialRuntime& OutMaterial, FString& OutError) const
{
	const FWCSMaterialRuntime* Material = MaterialsByTaskId.Find(TaskId);
	if (!Material)
	{
		OutError = FString::Printf(TEXT("Material for task not found: %s"), *TaskId);
		return false;
	}

	OutMaterial = *Material;
	return true;
}

TArray<FWCSTaskRuntime> UWCSDispatchSubsystem::GetPendingTasks() const
{
	TArray<FWCSTaskRuntime> Result;
	for (const FString& TaskId : PendingTaskIds)
	{
		if (const FWCSTaskRuntime* Task = TasksById.Find(TaskId))
		{
			Result.Add(*Task);
		}
	}
	return Result;
}

TArray<FWCSTaskRuntime> UWCSDispatchSubsystem::GetBlockedTasks() const
{
	TArray<FWCSTaskRuntime> Result;
	for (const TPair<FString, FWCSMaterialRuntime>& Pair : MaterialsByTaskId)
	{
		if (!Pair.Value.BlockReason.IsEmpty())
		{
			if (const FWCSTaskRuntime* Task = TasksById.Find(Pair.Key))
			{
				Result.Add(*Task);
			}
		}
	}
	return Result;
}

FString UWCSDispatchSubsystem::GetDispatchDiagnostics() const
{
	return LastDiagnostic;
}

void UWCSDispatchSubsystem::SetDispatchSpeedMultiplier(float InMultiplier)
{
	DispatchSpeedMultiplier = FMath::Max(InMultiplier, 0.01f);

	if (UWorld* World = GetWorld())
	{
		if (World->GetTimerManager().IsTimerActive(DispatchTimerHandle))
		{
			StartDispatchTimer();
		}
	}

	BroadcastDiagnostic(FString::Printf(TEXT("Dispatch speed multiplier set to %.2f, effective interval %.3fs."),
		DispatchSpeedMultiplier,
		GetEffectiveDispatchIntervalSeconds()));
}

float UWCSDispatchSubsystem::GetEffectiveDispatchIntervalSeconds() const
{
	const float SafeBaseInterval = FMath::Max(DispatchUpdateIntervalSeconds, 0.05f);
	const float SafeMultiplier = FMath::Max(DispatchSpeedMultiplier, 0.01f);
	return FMath::Max(SafeBaseInterval / SafeMultiplier, 0.05f);
}

bool UWCSDispatchSubsystem::IsDispatchPaused() const
{
	return bDispatchPaused;
}

void UWCSDispatchSubsystem::Deinitialize()
{
	StopDispatchTimer();
	Super::Deinitialize();
}

FString UWCSDispatchSubsystem::GenerateTaskId()
{
	++TaskSequence;
	return FString::Printf(TEXT("WCS-%s-%04d"), *FDateTime::Now().ToString(TEXT("%Y%m%d%H%M%S")), TaskSequence);
}

void UWCSDispatchSubsystem::SetTaskState(FWCSTaskRuntime& Task, EWCSTaskState NewState)
{
	if (Task.State == NewState)
	{
		return;
	}

	Task.State = NewState;
	Task.LastStateChangeTimeSeconds = FPlatformTime::Seconds();
	OnTaskStateChanged.Broadcast(Task.TaskId, NewState);
}

bool UWCSDispatchSubsystem::ValidateTopology(FString& OutError) const
{
	if (EntryCodes.Num() == 0)
	{
		OutError = TEXT("Topology has no entry conveyors.");
		return false;
	}

	if (ExitCodes.Num() == 0)
	{
		OutError = TEXT("Topology has no exit conveyors.");
		return false;
	}

	for (const int32 EntryCode : EntryCodes)
	{
		bool bCanReachExit = false;
		for (const int32 ExitCode : ExitCodes)
		{
			TArray<int32> Path;
			FString PathError;
			if (BuildPath(EntryCode, ExitCode, Path, PathError))
			{
				bCanReachExit = true;
				break;
			}
		}

		if (!bCanReachExit)
		{
			OutError = FString::Printf(TEXT("Entry conveyor %d cannot reach any exit conveyor."), EntryCode);
			return false;
		}
	}

	return true;
}

bool UWCSDispatchSubsystem::BuildPath(int32 StartCode, int32 TargetCode, TArray<int32>& OutPath, FString& OutError) const
{
	OutPath.Reset();
	if (!TopologyByCode.Contains(StartCode) || !TopologyByCode.Contains(TargetCode))
	{
		OutError = FString::Printf(TEXT("Cannot build path from %d to %d because one conveyor is missing."), StartCode, TargetCode);
		return false;
	}

	TQueue<int32> Queue;
	TMap<int32, int32> Previous;
	Queue.Enqueue(StartCode);
	Previous.Add(StartCode, StartCode);

	while (!Queue.IsEmpty())
	{
		int32 CurrentCode = 0;
		Queue.Dequeue(CurrentCode);

		if (CurrentCode == TargetCode)
		{
			break;
		}

		const FWCSConveyorTopologyNode* Node = TopologyByCode.Find(CurrentCode);
		if (!Node)
		{
			continue;
		}

		for (const int32 NextCode : Node->NextConveyorCodes)
		{
			if (!Previous.Contains(NextCode))
			{
				Previous.Add(NextCode, CurrentCode);
				Queue.Enqueue(NextCode);
			}
		}
	}

	if (!Previous.Contains(TargetCode))
	{
		OutError = FString::Printf(TEXT("No path from conveyor %d to conveyor %d."), StartCode, TargetCode);
		return false;
	}

	TArray<int32> ReversePath;
	int32 Cursor = TargetCode;
	while (Cursor != StartCode)
	{
		ReversePath.Add(Cursor);
		Cursor = Previous[Cursor];
	}
	ReversePath.Add(StartCode);

	for (int32 Index = ReversePath.Num() - 1; Index >= 0; --Index)
	{
		OutPath.Add(ReversePath[Index]);
	}

	return true;
}

bool UWCSDispatchSubsystem::ChooseBestExit(int32 EntryCode, int32 RequestedExitCode, int32& OutExitCode, TArray<int32>& OutPath, FString& OutError) const
{
	if (RequestedExitCode != 0)
	{
		const FWCSConveyorTopologyNode* ExitNode = TopologyByCode.Find(RequestedExitCode);
		if (!ExitNode || ExitNode->ConveyorType != EWCSConveyorType::Exit)
		{
			OutError = FString::Printf(TEXT("Requested exit conveyor %d is not a valid exit."), RequestedExitCode);
			return false;
		}

		if (!BuildPath(EntryCode, RequestedExitCode, OutPath, OutError))
		{
			return false;
		}

		OutExitCode = RequestedExitCode;
		return true;
	}

	int32 BestScore = MAX_int32;
	int32 BestExit = 0;
	TArray<int32> BestPath;

	for (const int32 ExitCode : ExitCodes)
	{
		TArray<int32> CandidatePath;
		FString PathError;
		if (!BuildPath(EntryCode, ExitCode, CandidatePath, PathError))
		{
			continue;
		}

		const int32 Score = ScoreExitPath(ExitCode, CandidatePath);
		if (Score < BestScore || (Score == BestScore && (BestExit == 0 || ExitCode < BestExit)))
		{
			BestScore = Score;
			BestExit = ExitCode;
			BestPath = CandidatePath;
		}
	}

	if (BestExit == 0)
	{
		OutError = FString::Printf(TEXT("No reachable exit for entry conveyor %d."), EntryCode);
		return false;
	}

	OutExitCode = BestExit;
	OutPath = BestPath;
	return true;
}

int32 UWCSDispatchSubsystem::ScoreExitPath(int32 ExitCode, const TArray<int32>& Path) const
{
	int32 Score = Path.Num();
	for (const int32 ConveyorCode : Path)
	{
		if (const FWCSConveyorRuntimeState* State = ConveyorStates.Find(ConveyorCode))
		{
			if (State->bLocked)
			{
				Score += 100000;
			}
			if (!State->OccupiedByTaskId.IsEmpty())
			{
				Score += ConveyorCode == ExitCode ? 10000 : 1000;
			}
			if (!State->ReservedByTaskId.IsEmpty())
			{
				Score += 500;
			}
			Score += State->WaitingTaskIds.Num() * 100;
		}
	}
	return Score;
}

bool UWCSDispatchSubsystem::IsConveyorAvailableForTask(int32 ConveyorCode, const FString& TaskId) const
{
	const FWCSConveyorRuntimeState* State = ConveyorStates.Find(ConveyorCode);
	if (!State || State->bLocked)
	{
		return false;
	}

	const bool bOccupiedByOther = !State->OccupiedByTaskId.IsEmpty() && State->OccupiedByTaskId != TaskId;
	const bool bReservedByOther = !State->ReservedByTaskId.IsEmpty() && State->ReservedByTaskId != TaskId;
	return !bOccupiedByOther && !bReservedByOther;
}

void UWCSDispatchSubsystem::OccupyConveyor(int32 ConveyorCode, const FString& TaskId)
{
	FWCSConveyorRuntimeState* State = ConveyorStates.Find(ConveyorCode);
	if (!State)
	{
		return;
	}

	State->OccupiedByTaskId = TaskId;
	State->ReservedByTaskId.Reset();
	State->WaitingTaskIds.Remove(TaskId);
	OnConveyorOccupied.Broadcast(ConveyorCode, TaskId);
}

void UWCSDispatchSubsystem::ReleaseConveyor(int32 ConveyorCode, const FString& TaskId)
{
	FWCSConveyorRuntimeState* State = ConveyorStates.Find(ConveyorCode);
	if (!State || State->OccupiedByTaskId != TaskId)
	{
		return;
	}

	State->OccupiedByTaskId.Reset();
	State->WaitingTaskIds.Remove(TaskId);
	OnConveyorReleased.Broadcast(ConveyorCode, TaskId);
}

void UWCSDispatchSubsystem::ClearReservation(int32 ConveyorCode, const FString& TaskId)
{
	FWCSConveyorRuntimeState* State = ConveyorStates.Find(ConveyorCode);
	if (State && State->ReservedByTaskId == TaskId)
	{
		State->ReservedByTaskId.Reset();
	}
}

void UWCSDispatchSubsystem::MarkTaskBlocked(const FString& TaskId, const FString& Reason)
{
	if (FWCSMaterialRuntime* Material = MaterialsByTaskId.Find(TaskId))
	{
		Material->BlockReason = Reason;
	}

	OnTaskBlocked.Broadcast(TaskId, Reason);
}

void UWCSDispatchSubsystem::TryDispatchActiveMaterials()
{
	TArray<FString> TaskIds;
	MaterialsByTaskId.GetKeys(TaskIds);
	TaskIds.Sort([this](const FString& A, const FString& B)
	{
		const FWCSTaskRuntime* TaskA = TasksById.Find(A);
		const FWCSTaskRuntime* TaskB = TasksById.Find(B);
		if (!TaskA || !TaskB)
		{
			return A < B;
		}
		if (TaskA->Priority != TaskB->Priority)
		{
			return TaskA->Priority > TaskB->Priority;
		}
		return TaskA->CreatedTimeSeconds < TaskB->CreatedTimeSeconds;
	});

	for (const FString& TaskId : TaskIds)
	{
		FWCSMaterialRuntime* Material = MaterialsByTaskId.Find(TaskId);
		if (!Material || Material->State == EWCSMaterialState::Completed)
		{
			continue;
		}

		if (Material->CurrentConveyorCode == Material->TargetExitCode)
		{
			TryRequestExitPickup(*Material);
			continue;
		}

		if (Material->PlannedPath.Num() == 0 || !Material->PlannedPath.Contains(Material->CurrentConveyorCode))
		{
			FString PathError;
			if (!BuildPath(Material->CurrentConveyorCode, Material->TargetExitCode, Material->PlannedPath, PathError))
			{
				Material->State = EWCSMaterialState::BlockedByNextOccupied;
				MarkTaskBlocked(TaskId, PathError);
				continue;
			}
		}

		Material->PathIndex = Material->PlannedPath.IndexOfByKey(Material->CurrentConveyorCode);
		const int32 NextIndex = Material->PathIndex + 1;
		if (!Material->PlannedPath.IsValidIndex(NextIndex))
		{
			TryRequestExitPickup(*Material);
			continue;
		}

		const int32 NextConveyorCode = Material->PlannedPath[NextIndex];
		if (!IsConveyorAvailableForTask(NextConveyorCode, TaskId))
		{
			FWCSConveyorRuntimeState* NextState = ConveyorStates.Find(NextConveyorCode);
			if (NextState)
			{
				NextState->WaitingTaskIds.AddUnique(TaskId);
			}
			Material->State = NextConveyorCode == Material->TargetExitCode ? EWCSMaterialState::BlockedByExit : EWCSMaterialState::BlockedByNextOccupied;
			MarkTaskBlocked(TaskId, FString::Printf(TEXT("Task %s waits for conveyor %d."), *TaskId, NextConveyorCode));
			continue;
		}

		const int32 PreviousCode = Material->CurrentConveyorCode;
		ReleaseConveyor(PreviousCode, TaskId);
		OccupyConveyor(NextConveyorCode, TaskId);

		Material->PreviousConveyorCode = PreviousCode;
		Material->CurrentConveyorCode = NextConveyorCode;
		Material->PendingMoveConveyorCode = 0;
		Material->PathIndex = NextIndex;
		Material->State = EWCSMaterialState::OnConveyor;
		Material->BlockReason.Reset();
		if (FWCSTaskRuntime* Task = TasksById.Find(TaskId))
		{
			SetTaskState(*Task, EWCSTaskState::ActiveOnConveyor);
		}
		OnMaterialMoveRequested.Broadcast(TaskId, PreviousCode, NextConveyorCode);
	}
}

void UWCSDispatchSubsystem::TryRequestExitPickup(FWCSMaterialRuntime& Material)
{
	if (Material.bExitPickupRequested)
	{
		return;
	}

	Material.State = EWCSMaterialState::WaitingExitPickup;
	Material.bExitPickupRequested = true;

	if (FWCSTaskRuntime* Task = TasksById.Find(Material.TaskId))
	{
		SetTaskState(*Task, EWCSTaskState::WaitingExitPickup);
	}

	OnMaterialArrivedExit.Broadcast(Material.TaskId, Material.TargetExitCode);
}

void UWCSDispatchSubsystem::StartDispatchTimer()
{
	if (bDispatchPaused)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Interval = GetEffectiveDispatchIntervalSeconds();
	World->GetTimerManager().SetTimer(DispatchTimerHandle, this, &UWCSDispatchSubsystem::TickDispatch, Interval, true, Interval);
}

void UWCSDispatchSubsystem::StopDispatchTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DispatchTimerHandle);
	}
}

void UWCSDispatchSubsystem::TickDispatch()
{
	if (bDispatchPaused)
	{
		StopDispatchTimer();
		return;
	}

	if (!HasActiveMaterials())
	{
		StopDispatchTimer();
		return;
	}

	TryDispatchActiveMaterials();
	BroadcastMaterialPositions();
}

void UWCSDispatchSubsystem::BroadcastMaterialPositions()
{
	TArray<FWCSMaterialPositionUpdate> Updates;
	for (const TPair<FString, FWCSMaterialRuntime>& Pair : MaterialsByTaskId)
	{
		const FWCSMaterialRuntime& Material = Pair.Value;
		if (Material.State == EWCSMaterialState::Completed)
		{
			continue;
		}

		FWCSMaterialPositionUpdate Update;
		Update.TaskId = Material.TaskId;
		Update.PreviousConveyorCode = Material.PreviousConveyorCode;
		Update.CurrentConveyorCode = Material.CurrentConveyorCode;
		Update.TargetExitCode = Material.TargetExitCode;
		Update.State = Material.State;
		Update.Progress = 1.0f;
		Update.BlockReason = Material.BlockReason;

		const int32 CurrentIndex = Material.PlannedPath.IndexOfByKey(Material.CurrentConveyorCode);
		if (Material.PlannedPath.IsValidIndex(CurrentIndex + 1))
		{
			Update.NextConveyorCode = Material.PlannedPath[CurrentIndex + 1];
		}

		Updates.Add(Update);
	}

	OnMaterialPositionsUpdated.Broadcast(Updates);
}

bool UWCSDispatchSubsystem::HasActiveMaterials() const
{
	for (const TPair<FString, FWCSMaterialRuntime>& Pair : MaterialsByTaskId)
	{
		if (Pair.Value.State != EWCSMaterialState::Completed)
		{
			return true;
		}
	}
	return false;
}

void UWCSDispatchSubsystem::BroadcastDiagnostic(const FString& Message)
{
	LastDiagnostic = Message;
	OnDispatchDiagnosticUpdated.Broadcast(Message);
}

void UWCSDispatchSubsystem::RemoveTaskRuntime(const FString& TaskId)
{
	PendingTaskIds.Remove(TaskId);
	MaterialsByTaskId.Remove(TaskId);
	TasksById.Remove(TaskId);

	for (TPair<int32, FWCSConveyorRuntimeState>& Pair : ConveyorStates)
	{
		if (Pair.Value.OccupiedByTaskId == TaskId)
		{
			Pair.Value.OccupiedByTaskId.Reset();
			OnConveyorReleased.Broadcast(Pair.Key, TaskId);
		}

		if (Pair.Value.ReservedByTaskId == TaskId)
		{
			Pair.Value.ReservedByTaskId.Reset();
		}

		Pair.Value.WaitingTaskIds.Remove(TaskId);
	}
}
