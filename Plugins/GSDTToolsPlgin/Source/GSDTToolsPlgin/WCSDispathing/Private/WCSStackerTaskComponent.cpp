#include "WCSStackerTaskComponent.h"

#include "Engine/GameInstance.h"
#include "WCSDispatchSubsystem.h"

UWCSStackerTaskComponent::UWCSStackerTaskComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWCSStackerTaskComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWCSDispatchSubsystem* Subsystem = ResolveSubsystem())
	{
		Subsystem->RegisterStackerComponent(this);
	}
}

void UWCSStackerTaskComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWCSDispatchSubsystem* Subsystem = ResolveSubsystem())
	{
		Subsystem->UnregisterStackerComponent(this);
	}

	Super::EndPlay(EndPlayReason);
}

void UWCSStackerTaskComponent::RequestOutboundTask(const FString& TaskId, int32 PreferredEntryConveyorCode)
{
	bBusy = true;
	CurrentTaskId = TaskId;
	OnRequestOutboundTask.Broadcast(TaskId, PreferredEntryConveyorCode);
}

void UWCSStackerTaskComponent::RequestPutToEntry(const FString& TaskId, int32 EntryConveyorCode)
{
	bBusy = true;
	CurrentTaskId = TaskId;
	OnRequestPutToEntry.Broadcast(TaskId, EntryConveyorCode);
}

void UWCSStackerTaskComponent::RequestPickupFromExit(const FString& TaskId, int32 ExitConveyorCode)
{
	bBusy = true;
	CurrentTaskId = TaskId;
	OnRequestPickupFromExit.Broadcast(TaskId, ExitConveyorCode);
}

bool UWCSStackerTaskComponent::ConfirmPutToEntry(const FString& TaskId, int32 EntryConveyorCode, AActor* MaterialActor, FString& OutError)
{
	UWCSDispatchSubsystem* Subsystem = ResolveSubsystem();
	if (!Subsystem)
	{
		OutError = TEXT("WCS dispatch subsystem is not available.");
		return false;
	}

	const bool bResult = Subsystem->ConfirmPutToEntry(TaskId, EntryConveyorCode, MaterialActor, OutError);
	if (bResult)
	{
		MarkIdleIfTaskMatches(TaskId);
	}
	return bResult;
}

bool UWCSStackerTaskComponent::ConfirmPickupFromExit(const FString& TaskId, int32 ExitConveyorCode, FString& OutError)
{
	UWCSDispatchSubsystem* Subsystem = ResolveSubsystem();
	if (!Subsystem)
	{
		OutError = TEXT("WCS dispatch subsystem is not available.");
		return false;
	}

	const bool bResult = Subsystem->ConfirmPickupFromExit(TaskId, ExitConveyorCode, OutError);
	if (bResult)
	{
		MarkIdleIfTaskMatches(TaskId);
	}
	return bResult;
}

bool UWCSStackerTaskComponent::SupportsEntry(int32 EntryConveyorCode) const
{
	return EntryConveyorCode == 0 || BoundEntryCodes.Num() == 0 || BoundEntryCodes.Contains(EntryConveyorCode);
}

bool UWCSStackerTaskComponent::SupportsExit(int32 ExitConveyorCode) const
{
	return ExitConveyorCode == 0 || BoundExitCodes.Num() == 0 || BoundExitCodes.Contains(ExitConveyorCode);
}

void UWCSStackerTaskComponent::MarkIdleIfTaskMatches(const FString& TaskId)
{
	if (CurrentTaskId == TaskId)
	{
		bBusy = false;
		CurrentTaskId.Reset();
	}
}

UWCSDispatchSubsystem* UWCSStackerTaskComponent::ResolveSubsystem() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const UGameInstance* GameInstance = World->GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UWCSDispatchSubsystem>() : nullptr;
}
