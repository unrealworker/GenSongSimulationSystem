// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PackageTaskBase.h"
#include "PackageTask_AGV.generated.h"

USTRUCT(BlueprintType)
struct FPackageTransportTask
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask|AGV")
	int32 TaskID = 0;
	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask|AGV")
	int32 TaskType = 2;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	int32 StartPoint = 1000;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	FVector StartPointWorldLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	int32 StartMapId = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	int32 EndPoint = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	FVector EndPointWorldLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	int32 EndMapId = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	int32 TransportPackageNumber = 0;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="PackageTask|AGV")
	int32 PalletType = 1;
};

UCLASS(BlueprintType)
class GS_SIMULATIONSYSTEM_API UPackageTask_AGV : public UPackageTaskBase
{
	GENERATED_BODY()

public:
	void InitializeAGVTask(
		int32 InTaskID,
		int32 InTaskType,
		int32 InStartPoint,
		const FVector& InStartPointWorldLocation,
		int32 InStartMapId,
		int32 InEndPoint,
		const FVector& InEndPointWorldLocation,
		int32 InEndMapId,
		int32 InTransportPackageNumber,
		int32 InPalletType);

	virtual int32 GetTransportPackageNumber() const override;
	virtual int32 GetPalletType() const override;
	virtual void ResetTask() override;

	UFUNCTION(BlueprintPure, Category="PackageTask|AGV")
	FPackageTransportTask GetTaskInfo() const;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="PackageTask|AGV")
	FPackageTransportTask TransportTask;
};
