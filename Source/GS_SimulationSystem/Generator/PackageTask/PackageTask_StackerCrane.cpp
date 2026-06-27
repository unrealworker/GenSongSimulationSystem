// Fill out your copyright notice in the Description page of Project Settings.

#include "PackageTask_StackerCrane.h"

void UPackageTask_StackerCrane::InitializeStackerCraneTask(
	int32 InTaskID,
	int32 InTaskType,
	int32 InTransportPackageNumber,
	int32 InPalletType)
{
	InitializeTask(InTaskID, EGSS_PackageTaskType::StackerCrane);

	TaskType = InTaskType;
	TransportPackageNumber = InTransportPackageNumber;
	PalletType = InPalletType;
}

int32 UPackageTask_StackerCrane::GetTransportPackageNumber() const
{
	return TransportPackageNumber;
}

int32 UPackageTask_StackerCrane::GetPalletType() const
{
	return PalletType;
}

void UPackageTask_StackerCrane::ResetTask()
{
	Super::ResetTask();
	TaskType = 0;
	TransportPackageNumber = 0;
	PalletType = 1;
}

FPackageStackerCraneTask UPackageTask_StackerCrane::ToStackerCraneTaskData() const
{
	FPackageStackerCraneTask TaskData;
	TaskData.TaskID = TaskID;
	TaskData.TaskType = TaskType;
	TaskData.TransportPackageNumber = TransportPackageNumber;
	TaskData.PalletType = PalletType;
	return TaskData;
}

FPackageStackerCraneTask UPackageTask_StackerCrane::GetTaskInfo() const
{
	return ToStackerCraneTaskData();
}
