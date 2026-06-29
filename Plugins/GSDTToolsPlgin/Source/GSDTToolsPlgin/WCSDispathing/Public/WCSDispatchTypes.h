#pragma once

#include "CoreMinimal.h"
#include "WCSDispatchTypes.generated.h"

UENUM(BlueprintType)
enum class EWCSConveyorType : uint8
{
	Normal = 0 UMETA(DisplayName = "Normal"),
	Entry = 1 UMETA(DisplayName = "Entry"),
	Exit = 2 UMETA(DisplayName = "Exit")
};

UENUM(BlueprintType)
enum class EWCSTaskState : uint8
{
	Pending UMETA(DisplayName = "Pending"),
	WaitingEntryPut UMETA(DisplayName = "Waiting Entry Put"),
	ActiveOnConveyor UMETA(DisplayName = "Active On Conveyor"),
	WaitingExitPickup UMETA(DisplayName = "Waiting Exit Pickup"),
	Completed UMETA(DisplayName = "Completed"),
	Failed UMETA(DisplayName = "Failed"),
	Cancelled UMETA(DisplayName = "Cancelled")
};

UENUM(BlueprintType)
enum class EWCSMaterialState : uint8
{
	WaitingEntryAck UMETA(DisplayName = "Waiting Entry Ack"),
	OnConveyor UMETA(DisplayName = "On Conveyor"),
	Moving UMETA(DisplayName = "Moving"),
	BlockedByNextOccupied UMETA(DisplayName = "Blocked By Next Occupied"),
	BlockedByExit UMETA(DisplayName = "Blocked By Exit"),
	WaitingExitPickup UMETA(DisplayName = "Waiting Exit Pickup"),
	Completed UMETA(DisplayName = "Completed")
};

USTRUCT(BlueprintType)
struct GSDTTOOLSPLGIN_API FWCSConveyorTopologyNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching")
	int32 ConveyorCode = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching")
	TArray<int32> NextConveyorCodes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|WCS Dispatching")
	EWCSConveyorType ConveyorType = EWCSConveyorType::Normal;
};

USTRUCT(BlueprintType)
struct GSDTTOOLSPLGIN_API FWCSTaskRuntime
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString TaskId;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 EntryCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 TargetExitCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 Priority = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	EWCSTaskState State = EWCSTaskState::Pending;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString LastError;

	double CreatedTimeSeconds = 0.0;
	double LastStateChangeTimeSeconds = 0.0;
};

USTRUCT(BlueprintType)
struct GSDTTOOLSPLGIN_API FWCSMaterialRuntime
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString TaskId;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 PreviousConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 CurrentConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 PendingMoveConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 TargetExitCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	TArray<int32> PlannedPath;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 PathIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	EWCSMaterialState State = EWCSMaterialState::WaitingEntryAck;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString BlockReason;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	bool bExitPickupRequested = false;
};

USTRUCT(BlueprintType)
struct GSDTTOOLSPLGIN_API FWCSMaterialPositionUpdate
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString TaskId;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 PreviousConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 CurrentConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 NextConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 TargetExitCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	EWCSMaterialState State = EWCSMaterialState::WaitingEntryAck;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	float Progress = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString BlockReason;
};

USTRUCT(BlueprintType)
struct GSDTTOOLSPLGIN_API FWCSConveyorRuntimeState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	int32 ConveyorCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString OccupiedByTaskId;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString ReservedByTaskId;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	TArray<FString> WaitingTaskIds;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	bool bLocked = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|WCS Dispatching")
	FString LockReason;
};
