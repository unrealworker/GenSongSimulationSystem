#pragma once

#include "CoreMinimal.h"
#include "SWPEditorTools/SWP_ShelfSlotExclusionTool.h"
#include "GSS_AGVMapPointActorBase.generated.h"

/**
 * AGV 地图点类型映射 Actor 的工程桥接基类。
 * 派生类既可显示对应设备，也会用排除体积阻止该编号位置生成货架货位。
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSSAGVMapPointActorBase : public ASWP_ShelfSlotExclusionTool
{
	GENERATED_BODY()

public:
	AGSSAGVMapPointActorBase();

	/** 初始化地图节点身份、排列编号和货位排除范围。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	void InitializeFromMapNode(
		int32 InMapCode,
		int64 InNodeCode,
		int32 InNodeCategory,
		int32 InRowIndex,
		int32 InColumnIndex,
		const FVector& InExclusionExtent);

	/** 节点所属地图 Code。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 MapCode = 0;

	/** 原始 AGV 地图节点 Code。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int64 NodeCode = 0;

	/** 原始 AGV 地图节点 category。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 NodeCategory = 0;

	/** 节点占用的逻辑排号。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 RowIndex = 1;

	/** 节点占用的逻辑列号。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 ColumnIndex = 1;
};
