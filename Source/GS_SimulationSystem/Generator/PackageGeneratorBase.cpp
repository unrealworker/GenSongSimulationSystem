// Fill out your copyright notice in the Description page of Project Settings.


#include "PackageGeneratorBase.h"

// Sets default values
APackageGeneratorBase::APackageGeneratorBase()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
}

void APackageGeneratorBase::InitializeGeneratorState(int32 InMaxPackageNumber, int32 InNowPackageNumber)
{
	bIsGeneratorInitialized = true;
	ElapsedSimulatedTimeSeconds = 0.0f;
	MaxPackageNumber = InMaxPackageNumber;
	NowPackageNumber = InNowPackageNumber;

	HandleGeneratorInitialized();
	HandlePackageCountChanged();
}

void APackageGeneratorBase::SetNowPackageNumber(int32 InNowPackageNumber)
{
	if (NowPackageNumber == InNowPackageNumber)
	{
		return;
	}

	NowPackageNumber = InNowPackageNumber;
	HandlePackageCountChanged();
}

void APackageGeneratorBase::SetTimeDilationScale(float NewTimeDilationScale)
{
	TimeDilationScale = FMath::Max(NewTimeDilationScale, 0.0f);
	HandleTimeDilationScaleChanged();
}

int32 APackageGeneratorBase::GetMaxPackageNumber() const
{
	return MaxPackageNumber;
}

int32 APackageGeneratorBase::GetNowPackageNumber() const
{
	return NowPackageNumber;
}

bool APackageGeneratorBase::IsGeneratorInitialized() const
{
	return bIsGeneratorInitialized;
}

float APackageGeneratorBase::GetElapsedSimulatedTime() const
{
	return GetElapsedTimeSinceInitialized();
}

// Called when the game starts or when spawned
void APackageGeneratorBase::BeginPlay()
{
	Super::BeginPlay();
	
}

void APackageGeneratorBase::HandleGeneratorInitialized()
{
}

void APackageGeneratorBase::HandlePackageCountChanged()
{
}

void APackageGeneratorBase::HandleTimeDilationScaleChanged()
{
}

void APackageGeneratorBase::BroadcastGeneratorFinished(int32 PackageCount)
{
	OnPackageGeneratorFinished.Broadcast(GetElapsedTimeSinceInitialized(), PackageCount);
}

float APackageGeneratorBase::GetElapsedTimeSinceInitialized() const
{
	if (!bIsGeneratorInitialized)
	{
		return 0.0f;
	}

	return ElapsedSimulatedTimeSeconds;
}

// Called every frame
void APackageGeneratorBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsGeneratorInitialized)
	{
		return;
	}

	ElapsedSimulatedTimeSeconds += DeltaTime * TimeDilationScale;
}

