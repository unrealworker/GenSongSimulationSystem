// Fill out your copyright notice in the Description page of Project Settings.

#include "PackageTaskBase.h"

void UPackageTaskBase::GetTaskBaseInfo(int32& OutTaskID, EGSS_PackageTaskType& OutPackageTaskType) const
{
	OutTaskID = TaskID;
	OutPackageTaskType = PackageTaskType;
}

int32 UPackageTaskBase::GetTaskID() const
{
	return TaskID;
}

EGSS_PackageTaskType UPackageTaskBase::GetPackageTaskType() const
{
	return PackageTaskType;
}

int32 UPackageTaskBase::GetTransportPackageNumber() const
{
	return 0;
}

int32 UPackageTaskBase::GetPalletType() const
{
	return 0;
}

void UPackageTaskBase::InitializeTask(int32 InTaskID, EGSS_PackageTaskType InPackageTaskType)
{
	TaskID = InTaskID;
	PackageTaskType = InPackageTaskType;
	bInUse = true;
}

void UPackageTaskBase::ResetTask()
{
	TaskID = 0;
	bInUse = false;
}

bool UPackageTaskBase::MatchesTransportRequest(int32 InTransportPackageNumber, int32 InPalletType) const
{
	return InTransportPackageNumber > 0 &&
		GetTransportPackageNumber() == InTransportPackageNumber &&
		GetPalletType() == InPalletType;
}

void UPackageTaskBase::SetPreserveTaskData(bool bInPreserveTaskData)
{
	bPreserveTaskData = bInPreserveTaskData;
}

bool UPackageTaskBase::ShouldPreserveTaskData() const
{
	return bPreserveTaskData;
}
