// Fill out your copyright notice in the Description page of Project Settings.


#include "PackageGenerator_FixedTiming.h"

#include "TimerManager.h"

void APackageGenerator_FixedTiming::InitGenerator(
	float DurationSeconds,
	int32 InPalletType,
	int32 InTaskGenerateFrequencyPerHour,
	EGSS_PackageTaskType InPackageTaskType)
{
	CountdownDurationSeconds = FMath::Max(DurationSeconds, 0.0f);
	InitialCountdownDurationSeconds = CountdownDurationSeconds;
	RemovedPackageCount = 0;
	bHasFinished = false;
	SetTaskGenerateFrequencyPerHour(InTaskGenerateFrequencyPerHour);
	SetPackageTaskType(InPackageTaskType);

	InitializeGeneratorState(0, 0, InPalletType);
}

int32 APackageGenerator_FixedTiming::GetRemovedPackageCount() const
{
	return RemovedPackageCount;
}

void APackageGenerator_FixedTiming::AddPackage_Implementation(int32 Count)
{
}

void APackageGenerator_FixedTiming::RemovePackage_Implementation(int32 Count)
{
	if (!bIsGeneratorInitialized || bHasFinished || Count <= 0)
	{
		return;
	}

	RemovedPackageCount += Count;
}

void APackageGenerator_FixedTiming::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsGeneratorInitialized || bHasFinished)
	{
		return;
	}

	if (GetElapsedTimeSinceInitialized() < CountdownDurationSeconds)
	{
		return;
	}

	bHasFinished = true;
	UpdateFinishedEventTimer();
}

void APackageGenerator_FixedTiming::HandleGeneratorInitialized()
{
	Super::HandleGeneratorInitialized();

	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(FinishedEventTimerHandle);
	}
}

void APackageGenerator_FixedTiming::HandleGeneratorReset()
{
	Super::HandleGeneratorReset();
	CountdownDurationSeconds = InitialCountdownDurationSeconds;
	RemovedPackageCount = 0;
	bHasFinished = false;

	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(FinishedEventTimerHandle);
	}
}

void APackageGenerator_FixedTiming::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld())
	{
		GetWorldTimerManager().ClearTimer(FinishedEventTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void APackageGenerator_FixedTiming::UpdateFinishedEventTimer()
{
	if (!GetWorld())
	{
		return;
	}

	if (!GetWorldTimerManager().IsTimerActive(FinishedEventTimerHandle))
	{
		GetWorldTimerManager().SetTimer(
			FinishedEventTimerHandle,
			this,
			&APackageGenerator_FixedTiming::BroadcastFinishedCount,
			1.0f,
			true);
	}
}

void APackageGenerator_FixedTiming::BroadcastFinishedCount()
{
	if (!bHasFinished)
	{
		GetWorldTimerManager().ClearTimer(FinishedEventTimerHandle);
		return;
	}

	BroadcastGeneratorFinished(RemovedPackageCount);
}
