// Fill out your copyright notice in the Description page of Project Settings.

#include "PackageTask_AGV.h"

void UPackageTask_AGV::InitializeAGVTask(
	int32 InTaskID,
	int32 InTaskType,
	int32 InStartPoint,
	const FVector& InStartPointWorldLocation,
	int32 InStartMapId,
	int32 InEndPoint,
	const FVector& InEndPointWorldLocation,
	int32 InEndMapId,
	int32 InTransportPackageNumber,
	int32 InPalletType)
{
	InitializeTask(InTaskID, EGSS_PackageTaskType::AGV);

	TransportTask.TaskID = InTaskID;
	TransportTask.TaskType = InTaskType;
	TransportTask.StartPoint = InStartPoint;
	TransportTask.StartPointWorldLocation = InStartPointWorldLocation;
	TransportTask.StartMapId = InStartMapId;
	TransportTask.EndPoint = InEndPoint;
	TransportTask.EndPointWorldLocation = InEndPointWorldLocation;
	TransportTask.EndMapId = InEndMapId;
	TransportTask.TransportPackageNumber = InTransportPackageNumber;
	TransportTask.PalletType = InPalletType;
}

int32 UPackageTask_AGV::GetTransportPackageNumber() const
{
	return TransportTask.TransportPackageNumber;
}

int32 UPackageTask_AGV::GetPalletType() const
{
	return TransportTask.PalletType;
}

void UPackageTask_AGV::ResetTask()
{
	Super::ResetTask();
	TransportTask = FPackageTransportTask();
}

FPackageTransportTask UPackageTask_AGV::GetTaskInfo() const
{
	return TransportTask;
}
