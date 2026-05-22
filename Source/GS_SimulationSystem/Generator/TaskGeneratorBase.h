// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TaskGeneratorBase.generated.h"

class APackageGeneratorBase;

UCLASS()
class GS_SIMULATIONSYSTEM_API ATaskGeneratorBase : public AActor
{
	GENERATED_BODY()

public:
	ATaskGeneratorBase();

	UFUNCTION(BlueprintCallable, Category="TaskGenerator")
	void Start();

	UFUNCTION(BlueprintPure, Category="TaskGenerator")
	TArray<APackageGeneratorBase*> GetPackageGenerators() const;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	float GenerateIntervalSeconds = 5.0f;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 TransportPackageNumber = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 TaskEndPoint = 0;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="TaskGenerator")
	int32 MaxTaskCountPerPackageGenerator = 30;

	UPROPERTY(BlueprintReadOnly, Category="TaskGenerator")
	TArray<TObjectPtr<APackageGeneratorBase>> PackageGenerators;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void RefreshPackageGenerators();
	void HandleGenerateTimerTick();
	bool CanCreateTaskForGenerator(const APackageGeneratorBase* PackageGenerator) const;

	FTimerHandle GenerateTimerHandle;
};
