#pragma once

#include "CoreMinimal.h"
#include "GSS_MapShelfGeneratorBase.h"
#include "AGSSDenseWarehouseShelfGenerator.generated.h"

struct FPropertyChangedEvent;

/**
 * 四向车密集库货架生成器。
 *
 * 使用说明：
 * 1. 将 AGVMapManager 指向已经加载并生成地图的管理器。
 * 2. 将 SelectionVolume 完整罩住目标地图；每张地图的所有启用节点都必须在体积内。
 * 3. 生成器会从被完整罩住的地图中选择 MapCode 最小者作为最低层底图。
 * 4. 在 GenerationParams.WarehouseLayerGroups 中配置该仓库的地图数组，Layers[0] 为底图，后续元素按层序填写上层地图 Code。
 * 5. 先调用 AnalyzeSelectedMap，再检查/修改 AnalysisResult.Rows，最后调用 ConfirmGenerateShelves。
 * 6. 需要移动重叠的多层地图时，先调用 AlignConfiguredMapLayers，再分析和生成货架。
 * 7. 同一逻辑排始终生成一个显式列布局货架 Actor；平行偏移线以不同局部 Y 保留，缺失列或超大间距会在同一 Actor 内中断物理结构。
 * 8. 密集模式始终使用底图全部启用节点建立排和列；NodeCategoryFilter、bUseVolumeFilter 和 bRequireMesNode 不筛选节点。
 * 9. Auto 分别按地图 X/Y 世界轴分析全部点并选择长排轴；NodeCategoryActorClassMap 仅替换生成类，不删除编号占位。
 * 10. RowSortDirection 和 ColumnSortDirection 可分别设置排号、列号正向或反向；默认均为正向。
 * 11. 有效映射点独占线按顺序并入下一实体排；末尾没有实体排时生成全列剔除的逻辑排，电梯 Actor 仅显示。
 * 地图不提供货架深度、层高等信息，ShelfDepth、LevelHeight、StartRow、StartColumn、StartLevel 需要人工确认。
 */
UCLASS(BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSSDenseWarehouseShelfGenerator : public AGSSMapShelfGeneratorBase
{
	GENERATED_BODY()

public:
	AGSSDenseWarehouseShelfGenerator();

	/** 编辑器按钮使用的待追加地图 Code；设置后调用 AddPendingWarehouseMapLayerInEditor 加入当前仓库层级。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int32 PendingLayerMapCode = 0;

	/** 当前仓库从低到高的地图 Code 镜像；仅用于细节面板只读展示。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TArray<int32> CurrentWarehouseLayerCodes;

	/** 当前仓库层级的文字摘要；仅用于细节面板快速查看。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	FString CurrentWarehouseLayerSummary;

	/** 完整体积选取最小 MapCode 底图并分析密集库货架行。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool AnalyzeDenseMap(FText& OutError);

	/** 将当前 MapCode 确认为最低层底图，并保证它位于当前仓库 Layers[0]。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool ConfirmBaseMapAsFirstLayer(FText& OutError);

	/** 使用完整地图 Code 数组设置当前仓库层级；数组第一个元素会成为最低层底图。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool SetWarehouseMapLayers(const TArray<int32>& MapCodes, FText& OutError);

	/** 向当前仓库层级末尾追加一张上层地图；重复 Code 会被忽略并视为成功。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool AddWarehouseMapLayer(int32 MapCode, FText& OutError);

	/** 从当前仓库层级中移除指定地图；不允许移除最低层底图。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool RemoveWarehouseMapLayer(int32 MapCode, FText& OutError);

	/** 清空当前仓库的上层地图，仅保留当前 MapCode 作为最低层底图。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool ClearWarehouseMapLayers(FText& OutError);

	/** 获取当前仓库从低到高的地图 Code 数组。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	TArray<int32> GetWarehouseMapLayers() const;

	/** 详情面板按钮：执行密集库底图选择和货架分析。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成")
	void AnalyzeDenseMapInEditor();

	/** 详情面板按钮：将当前 MapCode 确认为最低层底图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成")
	void ConfirmBaseMapAsFirstLayerInEditor();

	/** 详情面板按钮：把 PendingLayerMapCode 追加到当前仓库层级末尾。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成")
	void AddPendingWarehouseMapLayerInEditor();

	/** 详情面板按钮：从当前仓库层级移除 PendingLayerMapCode 指定的上层地图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成")
	void RemovePendingWarehouseMapLayerInEditor();

	/** 详情面板按钮：清空上层地图，仅保留当前底图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成")
	void ClearWarehouseMapLayersInEditor();

protected:
	virtual int32 ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError) override;
	virtual void CustomizeAnalysisResult() override;
	/** 密集库忽略类别和 MES 完整性筛选，始终使用底图全部启用节点建立几何排列层。 */
	virtual bool UsesDenseGeometryTopology() const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	int32 EnsureWarehouseLayerGroupForBaseMap(int32 BaseMapCode);
	int32 FindWarehouseLayerGroupForMap(int32 MapCode) const;
	void RefreshWarehouseLayerDisplayFields();
	void MarkLayerConfigDirty();
};
