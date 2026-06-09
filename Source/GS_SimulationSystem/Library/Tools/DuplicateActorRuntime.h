// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UObject/Object.h"
#include "DuplicateActorRuntime.generated.h"

class AActor;

UINTERFACE(BlueprintType)
class GS_SIMULATIONSYSTEM_API UDuplicateActorCopyCompletedInterface : public UInterface
{
	GENERATED_BODY()
};

class GS_SIMULATIONSYSTEM_API IDuplicateActorCopyCompletedInterface
{
	GENERATED_BODY()

public:
	//执行复制操作，完成复制时，新复制的对象调用
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "DuplicateActor")
	void OnDuplicateActorCopyCompleted(AActor* OriginalActor);
};

UCLASS()
class GS_SIMULATIONSYSTEM_API UDuplicateActorRuntime : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "DuplicateActor", meta = (AdvancedDisplay = "SpawnTransform,bUseOverrideTransform", AutoCreateRefTerm = "SpawnTransform"))
	static AActor* DuplicateActorRuntime(
		AActor* OriginalActor,
		const FTransform& SpawnTransform,
		bool bUseOverrideTransform = false);
};
