#include "WCSMaterialFlowComponent.h"

#include "Engine/GameInstance.h"
#include "WCSDispatchSubsystem.h"

UWCSMaterialFlowComponent::UWCSMaterialFlowComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWCSMaterialFlowComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWCSDispatchSubsystem* Subsystem = ResolveSubsystem())
	{
		Subsystem->RegisterMaterialComponent(this);
	}
}

void UWCSMaterialFlowComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWCSDispatchSubsystem* Subsystem = ResolveSubsystem())
	{
		Subsystem->UnregisterMaterialComponent(this);
	}

	Super::EndPlay(EndPlayReason);
}

void UWCSMaterialFlowComponent::InitializeMaterialFlow(const FString& InTaskId, int32 InitialConveyorCode)
{
	TaskId = InTaskId;
	CurrentConveyorCode = InitialConveyorCode;
	TargetConveyorCode = InitialConveyorCode;
	bMoveInProgress = false;

	if (UWCSDispatchSubsystem* Subsystem = ResolveSubsystem())
	{
		Subsystem->RegisterMaterialComponent(this);
	}
}

void UWCSMaterialFlowComponent::RequestMoveToConveyor(const FString& InTaskId, int32 FromConveyorCode, int32 ToConveyorCode)
{
	TaskId = InTaskId;
	CurrentConveyorCode = FromConveyorCode;
	TargetConveyorCode = ToConveyorCode;
	bMoveInProgress = true;
	OnRequestMoveToConveyor.Broadcast(InTaskId, FromConveyorCode, ToConveyorCode);
}

bool UWCSMaterialFlowComponent::ConfirmArrivedConveyor(FString& OutError)
{
	return ConfirmMaterialArrived(TaskId, TargetConveyorCode, OutError);
}

bool UWCSMaterialFlowComponent::ConfirmMaterialArrived(const FString& InTaskId, int32 ConveyorCode, FString& OutError)
{
	UWCSDispatchSubsystem* Subsystem = ResolveSubsystem();
	if (!Subsystem)
	{
		OutError = TEXT("WCS dispatch subsystem is not available.");
		return false;
	}

	const bool bResult = Subsystem->ConfirmMaterialArrived(InTaskId, ConveyorCode, OutError);
	if (bResult)
	{
		TaskId = InTaskId;
		CurrentConveyorCode = ConveyorCode;
		TargetConveyorCode = ConveyorCode;
		bMoveInProgress = false;
	}
	return bResult;
}

UWCSDispatchSubsystem* UWCSMaterialFlowComponent::ResolveSubsystem() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const UGameInstance* GameInstance = World->GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UWCSDispatchSubsystem>() : nullptr;
}
