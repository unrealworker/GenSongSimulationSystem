// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "EditorActorCustomParamInterface.generated.h"

class UEditorActorParamComponent;

UINTERFACE(BlueprintType)
class GS_SIMULATIONSYSTEM_API UEditorActorCustomParamInterface : public UInterface
{
	GENERATED_BODY()
};

class GS_SIMULATIONSYSTEM_API IEditorActorCustomParamInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActorCustomParam")
	TMap<FString, FString> GetEditorActorCustomParam();

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActorCustomParam")
	void UpdateEditorActorParam(UEditorActorParamComponent* EditorActorParamComponent);
};
