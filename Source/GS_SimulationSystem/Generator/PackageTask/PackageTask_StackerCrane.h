// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PackageTaskBase.h"
#include "PackageTask_StackerCrane.generated.h"

USTRUCT(BlueprintType)
struct FPackageStackerCraneTask
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask|StackerCrane")
	int32 TaskID = 0;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask|StackerCrane")
	int32 TaskType = 0;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask|StackerCrane")
	int32 TransportPackageNumber = 0;

	UPROPERTY(BlueprintReadOnly, EditAnywhere, Category="PackageTask|StackerCrane")
	int32 PalletType = 1;
};

UCLASS(BlueprintType)
class GS_SIMULATIONSYSTEM_API UPackageTask_StackerCrane : public UPackageTaskBase
{
	GENERATED_BODY()

public:
	void InitializeStackerCraneTask(
		int32 InTaskID,
		int32 InTaskType,
		int32 InTransportPackageNumber,
		int32 InPalletType);

	virtual int32 GetTransportPackageNumber() const override;
	virtual int32 GetPalletType() const override;
	virtual void ResetTask() override;

	FPackageStackerCraneTask ToStackerCraneTaskData() const;

	UFUNCTION(BlueprintPure, Category="PackageTask|StackerCrane")
	FPackageStackerCraneTask GetTaskInfo() const;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="PackageTask|StackerCrane")
	int32 TaskType = 0;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="PackageTask|StackerCrane")
	int32 TransportPackageNumber = 0;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="PackageTask|StackerCrane")
	int32 PalletType = 1;
};
