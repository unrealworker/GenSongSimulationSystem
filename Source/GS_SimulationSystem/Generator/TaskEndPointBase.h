// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../Interface/EditorActorCustomParamInterface.h"
#include "GameFramework/Actor.h"
#include "TaskEndPointBase.generated.h"

class UEditorActorParamComponent;

UCLASS()
class GS_SIMULATIONSYSTEM_API ATaskEndPointBase : public AActor, public IEditorActorCustomParamInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ATaskEndPointBase();

	UFUNCTION(BlueprintPure, Category = "TaskEndPoint")
	FString GetEndPoint() const;

	virtual TMap<FString, FString> GetEditorActorCustomParam_Implementation() override;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TaskEndPoint")
	UEditorActorParamComponent* EditorActorParamComponent;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;
};
