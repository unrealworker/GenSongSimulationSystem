// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "DuplicateActorRuntime.generated.h"

class AActor;

UCLASS()
class GS_SIMULATIONSYSTEM_API UDuplicateActorRuntime : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "GSDT|Actor", meta = (AdvancedDisplay = "SpawnTransform,bUseOverrideTransform", AutoCreateRefTerm = "SpawnTransform"))
	static AActor* DuplicateActorRuntime(
		AActor* OriginalActor,
		const FTransform& SpawnTransform,
		bool bUseOverrideTransform = false);
};
