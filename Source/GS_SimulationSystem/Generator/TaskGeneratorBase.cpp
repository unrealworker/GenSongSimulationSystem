// Fill out your copyright notice in the Description page of Project Settings.


#include "TaskGeneratorBase.h"

#include "EngineUtils.h"
#include "PackageGeneratorBase.h"
#include "TimerManager.h"

ATaskGeneratorBase::ATaskGeneratorBase()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ATaskGeneratorBase::Start()
{
	RefreshPackageGenerators();

	if (!GetWorld())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(GenerateTimerHandle);
	GetWorldTimerManager().SetTimer(
		GenerateTimerHandle,
		this,
		&ATaskGeneratorBase::HandleGenerateTimerTick,
		FMath::Max(GenerateIntervalSeconds, KINDA_SMALL_NUMBER),
		true);
}

TArray<APackageGeneratorBase*> ATaskGeneratorBase::GetPackageGenerators() const
{
	TArray<APackageGeneratorBase*> Result;
	for (APackageGeneratorBase* PackageGenerator : PackageGenerators)
	{
		if (IsValid(PackageGenerator))
		{
			Result.Add(PackageGenerator);
		}
	}

	return Result;
}

void ATaskGeneratorBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(GenerateTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void ATaskGeneratorBase::RefreshPackageGenerators()
{
	PackageGenerators.Empty();

	if (!GetWorld())
	{
		return;
	}

	for (TActorIterator<APackageGeneratorBase> It(GetWorld()); It; ++It)
	{
		PackageGenerators.Add(*It);
	}
}

void ATaskGeneratorBase::HandleGenerateTimerTick()
{
	for (APackageGeneratorBase* PackageGenerator : PackageGenerators)
	{
		if (!CanCreateTaskForGenerator(PackageGenerator))
		{
			continue;
		}

		const int32 CurrentTransportPackageNumber = FMath::Min(TransportPackageNumber, PackageGenerator->GetExpectantPackageNumber());
		PackageGenerator->CreatePackageTask(TaskEndPoint, CurrentTransportPackageNumber);
	}
}

bool ATaskGeneratorBase::CanCreateTaskForGenerator(const APackageGeneratorBase* PackageGenerator) const
{
	return IsValid(PackageGenerator) &&
		PackageGenerator->IsGeneratorInitialized() &&
		TransportPackageNumber > 0 &&
		PackageGenerator->GetExpectantPackageNumber() > 0 &&
		PackageGenerator->GetPackageTaskPool().Num() < MaxTaskCountPerPackageGenerator;
}
