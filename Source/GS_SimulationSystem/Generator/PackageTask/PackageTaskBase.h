// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "PackageTaskBase.generated.h"

UENUM(BlueprintType)
enum class EGSS_PackageTaskType : uint8
{
	AGV = 0 UMETA(DisplayName="AGV"),
	StackerCrane = 1 UMETA(DisplayName="StackerCrane")
};

UCLASS(Abstract, BlueprintType)
class GS_SIMULATIONSYSTEM_API UPackageTaskBase : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="PackageTask")
	void GetTaskBaseInfo(int32& OutTaskID, EGSS_PackageTaskType& OutPackageTaskType) const;

	UFUNCTION(BlueprintPure, Category="PackageTask")
	int32 GetTaskID() const;

	UFUNCTION(BlueprintPure, Category="PackageTask")
	EGSS_PackageTaskType GetPackageTaskType() const;

	UFUNCTION(BlueprintPure, Category="PackageTask")
	virtual int32 GetTransportPackageNumber() const;

	UFUNCTION(BlueprintPure, Category="PackageTask")
	virtual int32 GetPalletType() const;

	virtual void InitializeTask(int32 InTaskID, EGSS_PackageTaskType InPackageTaskType);
	virtual void ResetTask();
	virtual bool MatchesTransportRequest(int32 InTransportPackageNumber, int32 InPalletType) const;
	void SetPreserveTaskData(bool bInPreserveTaskData);
	bool ShouldPreserveTaskData() const;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="PackageTask")
	int32 TaskID = 0;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="PackageTask")
	EGSS_PackageTaskType PackageTaskType = EGSS_PackageTaskType::AGV;

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category="PackageTask")
	bool bInUse = false;

private:
	// Tasks retained by ATaskGeneratorBase history must never enter a reusable pool.
	bool bPreserveTaskData = false;
};
