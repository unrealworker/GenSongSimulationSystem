// Fill out your copyright notice in the Description page of Project Settings.


#include "PackageGenerator_FixedNum.h"

#include "TimerManager.h"

void APackageGenerator_FixedNum::InitGenerator(
	int32 MaxPakNumber,
	int32 NowPakNumber,
	float TimeInterval,
	int32 IncreaseCount,
	int32 InPalletType,
	int32 InTaskGenerateFrequencyPerHour,
	EGSS_PackageTaskType InPackageTaskType)
{
	const int32 SanitizedMaxPackageNumber = FMath::Max(MaxPakNumber, 0);

	IncreaseIntervalSeconds = FMath::Max(TimeInterval, KINDA_SMALL_NUMBER);
	IncreasePackageCount = FMath::Max(IncreaseCount, 0);
	InitialIncreaseIntervalSeconds = IncreaseIntervalSeconds;
	InitialIncreasePackageCount = IncreasePackageCount;
	RemovedPackageCount = 0;
	SetTaskGenerateFrequencyPerHour(InTaskGenerateFrequencyPerHour);
	SetPackageTaskType(InPackageTaskType);

	InitializeGeneratorState(
		SanitizedMaxPackageNumber,
		FMath::Clamp(NowPakNumber, 0, SanitizedMaxPackageNumber),
		InPalletType);
}

void APackageGenerator_FixedNum::AddPackage_Implementation(int32 Count)
{
	if (!bIsGeneratorInitialized || Count <= 0)
	{
		return;
	}

	const int32 NextPackageNumber = FMath::Clamp(NowPackageNumber + Count, 0, MaxPackageNumber);
	const int32 AddedPackageNumber = NextPackageNumber - NowPackageNumber;
	if (AddedPackageNumber <= 0)
	{
		return;
	}

	SetNowPackageNumber(NextPackageNumber);
}

void APackageGenerator_FixedNum::RemovePackage_Implementation(int32 Count)
{
	if (!bIsGeneratorInitialized || Count <= 0)
	{
		return;
	}

	const int32 RemovablePackageNumber = FMath::Min(Count, ExpectantPackageNumber);
	if (RemovablePackageNumber <= 0)
	{
		return;
	}

	const int32 PreviousPackageNumber = NowPackageNumber;
	const int32 NextPackageNumber = FMath::Max(NowPackageNumber - RemovablePackageNumber, 0);

	RemovedPackageCount += PreviousPackageNumber - NextPackageNumber;
	SetNowPackageNumber(NextPackageNumber);
}

void APackageGenerator_FixedNum::HandleGeneratorInitialized()
{
	Super::HandleGeneratorInitialized();
	UpdateIncreaseTimer();
}

void APackageGenerator_FixedNum::HandlePackageCountChanged()
{
	Super::HandlePackageCountChanged();
	UpdateCompletionTimer();
	UpdateIncreaseTimer();
	UpdateOverflowTimer();
}

void APackageGenerator_FixedNum::HandlePackageTaskExecuted(UPackageTaskBase* ExecutedTask)
{
	Super::HandlePackageTaskExecuted(ExecutedTask);
	if (IsValid(ExecutedTask))
	{
		RemovedPackageCount += ExecutedTask->GetTransportPackageNumber();
	}
}

void APackageGenerator_FixedNum::HandleTimeDilationScaleChanged()
{
	Super::HandleTimeDilationScaleChanged();
	UpdateIncreaseTimer();
}

void APackageGenerator_FixedNum::HandleGeneratorReset()
{
	Super::HandleGeneratorReset();
	ClearGeneratorTimers();
	IncreaseIntervalSeconds = InitialIncreaseIntervalSeconds;
	IncreasePackageCount = InitialIncreasePackageCount;
	RemovedPackageCount = 0;
	RefreshGeneratorTimers();
}

void APackageGenerator_FixedNum::BeginPlay()
{
	Super::BeginPlay();

	RefreshGeneratorTimers();
}

void APackageGenerator_FixedNum::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearGeneratorTimers();

	Super::EndPlay(EndPlayReason);
}

void APackageGenerator_FixedNum::RefreshGeneratorTimers()
{
	UpdateCompletionTimer();
	UpdateIncreaseTimer();
	UpdateOverflowTimer();
}

void APackageGenerator_FixedNum::ClearGeneratorTimers()
{
	if (!GetWorld())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(CompletionEventTimerHandle);
	GetWorldTimerManager().ClearTimer(IncreaseTimerHandle);
	GetWorldTimerManager().ClearTimer(OverflowEventTimerHandle);
}

void APackageGenerator_FixedNum::UpdateCompletionTimer()
{
	if (!bIsGeneratorInitialized || !GetWorld())
	{
		return;
	}

	if (NowPackageNumber == 0)
	{
		if (!GetWorldTimerManager().IsTimerActive(CompletionEventTimerHandle))
		{
			GetWorldTimerManager().SetTimer(
				CompletionEventTimerHandle,
				this,
				&APackageGenerator_FixedNum::BroadcastCompletionIfEmpty,
				1.0f,
				true);
		}

		return;
	}

	GetWorldTimerManager().ClearTimer(CompletionEventTimerHandle);
}

void APackageGenerator_FixedNum::UpdateIncreaseTimer()
{
	if (!bIsGeneratorInitialized || !GetWorld())
	{
		return;
	}

	if (TimeDilationScale <= 0.0f || IncreasePackageCount <= 0)
	{
		GetWorldTimerManager().ClearTimer(IncreaseTimerHandle);
		return;
	}

	if (NowPackageNumber < MaxPackageNumber)
	{
		const float ActualIntervalSeconds = IncreaseIntervalSeconds / TimeDilationScale;

		//时间间隔或时间系数改变，刷新计时器
		if (!GetWorldTimerManager().IsTimerActive(IncreaseTimerHandle) ||
			!FMath::IsNearlyEqual(GetWorldTimerManager().GetTimerRate(IncreaseTimerHandle), ActualIntervalSeconds))
		{
			GetWorldTimerManager().ClearTimer(IncreaseTimerHandle);
			GetWorldTimerManager().SetTimer(
				IncreaseTimerHandle,
				this,
				&APackageGenerator_FixedNum::HandleIncreaseTimerTick,
				ActualIntervalSeconds,
				true);
		}

		return;
	}

	GetWorldTimerManager().ClearTimer(IncreaseTimerHandle);
}

void APackageGenerator_FixedNum::UpdateOverflowTimer()
{
	if (!bIsGeneratorInitialized || !GetWorld())
	{
		return;
	}

	if (NowPackageNumber >= MaxPackageNumber)
	{
		if (!GetWorldTimerManager().IsTimerActive(OverflowEventTimerHandle))
		{
			GetWorldTimerManager().SetTimer(
				OverflowEventTimerHandle,
				this,
				&APackageGenerator_FixedNum::BroadcastOverflowIfFull,
				1.0f,
				true);
		}

		return;
	}

	GetWorldTimerManager().ClearTimer(OverflowEventTimerHandle);
}

void APackageGenerator_FixedNum::HandleIncreaseTimerTick()
{
	if (NowPackageNumber >= MaxPackageNumber)
	{
		GetWorldTimerManager().ClearTimer(IncreaseTimerHandle);
		UpdateOverflowTimer();
		return;
	}

	AddPackage(IncreasePackageCount);
}

void APackageGenerator_FixedNum::BroadcastCompletionIfEmpty()
{
	if (NowPackageNumber != 0)
	{
		GetWorldTimerManager().ClearTimer(CompletionEventTimerHandle);
		return;
	}

	BroadcastGeneratorFinished(RemovedPackageCount);
}

void APackageGenerator_FixedNum::BroadcastOverflowIfFull()
{
	if (NowPackageNumber < MaxPackageNumber)
	{
		GetWorldTimerManager().ClearTimer(OverflowEventTimerHandle);
		return;
	}

	OnPackageOverflow.Broadcast();
}
