// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PackageGenerator_FixedNum.h"
#include "../GamePlay/GSS_GameModeBase.h"
#include "../Interface/FlowStateReceiverInterface.h"
#include "../Interface/TaskEndPointProviderInterface.h"
#include "PackageGenerator_FixedNumTaskEndPoint.generated.h"

UCLASS()
class GS_SIMULATIONSYSTEM_API APackageGenerator_FixedNumTaskEndPoint : public APackageGenerator_FixedNum, public ITaskEndPointProviderInterface, public IFlowStateReceiverInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="TaskEndPoint")
	FString GetEndPoint() const;

	UFUNCTION(BlueprintCallable, Category="TaskEndPoint")
	void SetTaskEndPointEnabled(bool bNewEnabled);

	UFUNCTION(BlueprintPure, Category="TaskEndPoint")
	bool GetTaskEndPointEnabled() const;

	virtual FString GetTaskEndPointValue() const override;
	virtual bool IsTaskEndPointEnabled() const override;
	virtual void ReceiveFlowStateChanged_Implementation(EGSS_FlowState NewFlowState) override;

	UFUNCTION(BlueprintPure, Category="TaskGenerator")
	bool IsPackageGeneratorModeActive() const;

	UFUNCTION(BlueprintPure, Category="TaskEndPoint")
	bool IsTaskEndPointModeActive() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void HandleGeneratorInitialized() override;
	virtual void HandlePackageCountChanged() override;
	virtual void HandlePackageTaskExecuted(UPackageTaskBase* ExecutedTask) override;
	virtual void HandleTimeDilationScaleChanged() override;
	virtual bool CanAcceptPackageTask_Implementation(int32 TransportPackageNumber) const override;
	virtual void AddPackage_Implementation(int32 Count) override;
	virtual void RemovePackage_Implementation(int32 Count) override;

private:
	UFUNCTION()
	void HandleFlowStateChanged(EGSS_FlowState NewFlowState);

	EGSS_FlowState GetFlowState() const;
	AGSS_GameModeBase* GetGSSGameMode() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="TaskEndPoint", meta=(AllowPrivateAccess="true"))
	bool bTaskEndPointEnabled = true;
};
