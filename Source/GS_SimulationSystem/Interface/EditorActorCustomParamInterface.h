// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../Library/GSSS_FunctionLibrary.h"
#include "UObject/Interface.h"
#include "EditorActorCustomParamInterface.generated.h"

class AConveyorBase;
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

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActorUIEditorParam")
	TArray<FGSS_StructPropertyInfo> GetEditorActorUIEditorParam();
	virtual TArray<FGSS_StructPropertyInfo> GetEditorActorUIEditorParam_Implementation() { return TArray<FGSS_StructPropertyInfo>(); }

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActorCustomParam")
	void UpdateEditorActorParam(UEditorActorParamComponent* EditorActorParamComponent);

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActorUIEditorParam")
	void UpdateEditorActorUIEditorParam(const TArray<FGSS_StructPropertyInfo>& Param);
	
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActorShowMode", meta = (ForceAsFunction))
	void EnterEditorMode();
	
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActorShowMode", meta = (ForceAsFunction))
	void EnterRuntimeMode();
	//移动时，刷新位置改变了的输送线组网
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "ConveyorLineNetwork")
	TArray<USWP_ConveyorTopologyComponent*> RefreshConveyorNetworkWhileMoving(bool& bNeedRefresh);
	
};
