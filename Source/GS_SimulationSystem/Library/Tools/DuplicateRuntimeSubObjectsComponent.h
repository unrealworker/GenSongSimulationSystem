// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DuplicateRuntimeSubObjectsComponent.generated.h"

class AActor;

UCLASS(ClassGroup=(GS), meta=(BlueprintSpawnableComponent))
class GS_SIMULATIONSYSTEM_API UDuplicateRuntimeSubObjectsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDuplicateRuntimeSubObjectsComponent();

	UFUNCTION(BlueprintCallable, Category = "DuplicateActor")
	void AddRuntimeSubObjectToDuplicate(AActor* Actor);

	UFUNCTION(BlueprintCallable, Category = "DuplicateActor")
	void RemoveRuntimeSubObjectToDuplicate(AActor* Actor);

	UFUNCTION(BlueprintCallable, Category = "DuplicateActor")
	void ClearRuntimeSubObjectsToDuplicate();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DuplicateActor")
	TArray<TObjectPtr<AActor>> RuntimeSubObjectsToDuplicate;
};
