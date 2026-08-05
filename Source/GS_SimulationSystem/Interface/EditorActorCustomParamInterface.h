// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../Library/GSSS_FunctionLibrary.h"
#include "GSSGamePlayEventInterface.h"
#include "UObject/Interface.h"
#include "EditorActorCustomParamInterface.generated.h"

class AConveyorBase;
class UEditorActorParamComponent;

// 编辑器 Actor 自定义参数接口：用于编辑器模式下读取、写入和展示 Actor 的可编辑参数。
UINTERFACE(BlueprintType)
class GS_SIMULATIONSYSTEM_API UEditorActorCustomParamInterface : public UGSSGamePlayEventInterface
{
	GENERATED_BODY()
};

// 实现该接口的 Actor 可以接入编辑器参数系统，并继承玩法事件接口能力。
class GS_SIMULATIONSYSTEM_API IEditorActorCustomParamInterface : public IGSSGamePlayEventInterface
{
	GENERATED_BODY()

public:
	
	// 当编辑对象从控制器生产时调用,IsFormGameSaved是否从存档生成
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor")
	void EditorActorSpawnFormEAController(FTransform SpawnTransform,bool IsFormGameSaved);
	
	// 获取当前 Actor 需要暴露给编辑器的自定义参数键值表。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor|CustomParam")
	TMap<FString, FString> GetEditorActorCustomParam();

	// 获取当前 Actor 需要在 UI 编辑面板中展示的结构化参数信息。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor|UIEditorParam")
	TArray<FGSS_StructPropertyInfo> GetEditorActorUIEditorParam();
	virtual TArray<FGSS_StructPropertyInfo> GetEditorActorUIEditorParam_Implementation() { return TArray<FGSS_StructPropertyInfo>(); }

	// 使用参数组件中的数据更新当前 Actor 的自定义参数。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor|CustomParam")
	void UpdateEditorActorParam(UEditorActorParamComponent* EditorActorParamComponent);

	// 使用 UI 编辑面板提交的结构化参数更新当前 Actor。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor|UIEditorParam")
	void UpdateEditorActorUIEditorParam(const TArray<FGSS_StructPropertyInfo>& Param);
	
	// 切换到编辑器展示模式时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor|ShowMode", meta = (ForceAsFunction))
	void EnterEditorMode();
	
	// 切换到运行时展示模式时调用。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor|ShowMode", meta = (ForceAsFunction))
	void EnterRuntimeMode();
	
	// 获取当前 Actor 参与组网的输送线组件，并输出是否需要刷新。
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "EditorActor|ConveyorLineNetwork")
	TArray<USWP_ConveyorTopologyComponent*> GetRefreshConveyor(bool& bNeedRefresh);
};
