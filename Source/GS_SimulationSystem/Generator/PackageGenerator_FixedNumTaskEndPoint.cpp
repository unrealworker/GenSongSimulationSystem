// Fill out your copyright notice in the Description page of Project Settings.


#include "PackageGenerator_FixedNumTaskEndPoint.h"

#include "../Components/EditorActorParamComponent.h"
#include "../GSS_EditorActorParamKeys.h"

FString APackageGenerator_FixedNumTaskEndPoint::GetEndPoint() const
{
	bool IsValid = false;
	return EditorActorParamComponent ? EditorActorParamComponent->GetCustomParam(GSS_EditorActorParamKeys::GSS_BindMapPoint, IsValid) : FString();
}

void APackageGenerator_FixedNumTaskEndPoint::SetTaskEndPointEnabled(bool bNewEnabled)
{
	bTaskEndPointEnabled = bNewEnabled;
}

bool APackageGenerator_FixedNumTaskEndPoint::GetTaskEndPointEnabled() const
{
	return bTaskEndPointEnabled;
}

FString APackageGenerator_FixedNumTaskEndPoint::GetTaskEndPointValue() const
{
	return GetEndPoint();
}

bool APackageGenerator_FixedNumTaskEndPoint::IsTaskEndPointEnabled() const
{
	return bTaskEndPointEnabled;
}

void APackageGenerator_FixedNumTaskEndPoint::ReceiveFlowStateChanged_Implementation(EGSS_FlowState NewFlowState)
{
}

bool APackageGenerator_FixedNumTaskEndPoint::IsPackageGeneratorModeActive() const
{
	return GetFlowState() == EGSS_FlowState::Outbound;
}

bool APackageGenerator_FixedNumTaskEndPoint::IsTaskEndPointModeActive() const
{
	return GetFlowState() == EGSS_FlowState::Inbound;
}

void APackageGenerator_FixedNumTaskEndPoint::BeginPlay()
{
	if (AGSS_GameModeBase* GameMode = GetGSSGameMode())
	{
		GameMode->OnFlowStateChanged.AddUniqueDynamic(this, &APackageGenerator_FixedNumTaskEndPoint::HandleFlowStateChanged);
	}

	if (IsPackageGeneratorModeActive())
	{
		APackageGenerator_FixedNum::BeginPlay();
		return;
	}

	APackageGeneratorBase::BeginPlay();
}

void APackageGenerator_FixedNumTaskEndPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AGSS_GameModeBase* GameMode = GetGSSGameMode())
	{
		GameMode->OnFlowStateChanged.RemoveDynamic(this, &APackageGenerator_FixedNumTaskEndPoint::HandleFlowStateChanged);
	}

	APackageGenerator_FixedNum::EndPlay(EndPlayReason);
}

void APackageGenerator_FixedNumTaskEndPoint::Tick(float DeltaTime)
{
	if (IsPackageGeneratorModeActive())
	{
		APackageGeneratorBase::Tick(DeltaTime);
		return;
	}

	AActor::Tick(DeltaTime);
}

void APackageGenerator_FixedNumTaskEndPoint::HandleGeneratorInitialized()
{
	if (IsPackageGeneratorModeActive())
	{
		APackageGenerator_FixedNum::HandleGeneratorInitialized();
	}
}

void APackageGenerator_FixedNumTaskEndPoint::HandlePackageCountChanged()
{
	if (IsPackageGeneratorModeActive())
	{
		APackageGenerator_FixedNum::HandlePackageCountChanged();
	}
}

void APackageGenerator_FixedNumTaskEndPoint::HandlePackageTaskExecuted(UPackageTaskBase* ExecutedTask)
{
	if (IsPackageGeneratorModeActive())
	{
		APackageGenerator_FixedNum::HandlePackageTaskExecuted(ExecutedTask);
	}
}

void APackageGenerator_FixedNumTaskEndPoint::HandleTimeDilationScaleChanged()
{
	if (IsPackageGeneratorModeActive())
	{
		APackageGenerator_FixedNum::HandleTimeDilationScaleChanged();
	}
}

bool APackageGenerator_FixedNumTaskEndPoint::CanAcceptPackageTask_Implementation(int32 TransportPackageNumber) const
{
	return IsPackageGeneratorModeActive() && APackageGenerator_FixedNum::CanAcceptPackageTask_Implementation(TransportPackageNumber);
}

void APackageGenerator_FixedNumTaskEndPoint::AddPackage_Implementation(int32 Count)
{
	if (!IsPackageGeneratorModeActive())
	{
		return;
	}

	APackageGenerator_FixedNum::AddPackage_Implementation(Count);
}

void APackageGenerator_FixedNumTaskEndPoint::RemovePackage_Implementation(int32 Count)
{
	if (!IsPackageGeneratorModeActive())
	{
		return;
	}

	APackageGenerator_FixedNum::RemovePackage_Implementation(Count);
}

void APackageGenerator_FixedNumTaskEndPoint::HandleFlowStateChanged(EGSS_FlowState NewFlowState)
{
	if (PackageTaskPool.Num() > 0)
	{
		ClearPackageTasks();
	}

	ClearGeneratorTimers();

	if (NewFlowState == EGSS_FlowState::Outbound)
	{
		RefreshGeneratorTimers();
	}
}

EGSS_FlowState APackageGenerator_FixedNumTaskEndPoint::GetFlowState() const
{
	const AGSS_GameModeBase* GameMode = GetGSSGameMode();
	return GameMode ? GameMode->GetFlowState() : EGSS_FlowState::Outbound;
}

AGSS_GameModeBase* APackageGenerator_FixedNumTaskEndPoint::GetGSSGameMode() const
{
	return GetWorld() ? Cast<AGSS_GameModeBase>(GetWorld()->GetAuthGameMode()) : nullptr;
}
