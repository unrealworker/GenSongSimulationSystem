// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../Interface/AGVTaskDataInterface.h"
#include "../Interface/EditorActorCustomParamInterface.h"
#include "../Interface/TaskEndPointProviderInterface.h"
#include "GameFramework/Actor.h"
#include "TaskEndPointBase.generated.h"

class UEditorActorParamComponent;

UCLASS()
class GS_SIMULATIONSYSTEM_API ATaskEndPointBase : public AActor, public IEditorActorCustomParamInterface, public ITaskEndPointProviderInterface, public IAGVTaskDataInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ATaskEndPointBase();

	UFUNCTION(BlueprintPure, Category = "TaskEndPoint")
	FString GetEndPoint() const;

	UFUNCTION(BlueprintCallable, Category = "TaskEndPoint")
	void SetTaskEndPointEnabled(bool bNewEnabled);

	UFUNCTION(BlueprintPure, Category = "TaskEndPoint")
	bool GetTaskEndPointEnabled() const;

	virtual FString GetTaskEndPointValue() const override;
	virtual bool IsTaskEndPointEnabled() const override;
	virtual FVector GetStartPointWorldLocation_Implementation() const override;
	virtual FVector GetEndPointWorldLocation_Implementation() const override;

	virtual TMap<FString, FString> GetEditorActorCustomParam_Implementation() override;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TaskEndPoint")
	UEditorActorParamComponent* EditorActorParamComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TaskEndPoint")
	bool bTaskEndPointEnabled = true;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;
};
