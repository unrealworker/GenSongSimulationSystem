// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GSS_TransformGizmoInterface.generated.h"

// 轴工具接口，用于重写 UpdateTransform。
UINTERFACE(BlueprintType)
class GS_SIMULATIONSYSTEM_API UGSS_TransformGizmoInterface : public UInterface
{
	GENERATED_BODY()
};

// 实现
class GS_SIMULATIONSYSTEM_API IGSS_TransformGizmoInterface
{
	GENERATED_BODY()

public:
	// 重写更新变换
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="GSS|GizmoTool")
	bool GizmoOverrideUpdateTransform(FTransform InTransform);
	virtual bool GizmoOverrideUpdateTransform_Implementation(FTransform InTransform) {return false;}
	
	// 获取自定义缩放值（覆盖正常缩放值）
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="GSS|GizmoTool")
	bool GetGizmoCustomScaleValue(FVector& InCustomScale,float& ScaleFactor);
	// 完成一次拖拽变换
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="GSS|GizmoTool")
	bool GizmoUpdateTransformFinished(FTransform InTransform, ETransformCurveChannel TransformMode);
};
