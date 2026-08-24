#pragma once

#include "CoreMinimal.h"
#include "GSS_MapShelfGeneratorBase.h"
#include "AGSSCustomRegionShelfGenerator.generated.h"

/**
 * 普通 AGV 的自定义区域货架生成器。
 *
 * 使用说明：
 * 1. 指定一张已经由 AGVMapManager 生成的单层地图 MapCode。
 * 2. 移动/缩放 SelectionVolume 框选需要生成货架的区域；运行时也会显示该体积线框。
 * 3. NodeCategoryFilter 为空表示不按类别过滤；填写类别后与体积筛选取交集。
 * 4. 设置 StartRow、StartColumn、StartLevel 和 ManualLevelCount。
 * 5. 可分别设置 RowSortDirection、ColumnSortDirection 控制排号和列号正反向。
 * 6. 依次调用 AnalyzeCustomRegion、PreviewAnalysis（可选）和 ConfirmGenerateShelves。
 * 一条逻辑排只生成一个货架 Actor；缺失列按完整排列层保留理论编号和 Safe 定位，但不会生成货位或物理结构。
 */
UCLASS(BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSSCustomRegionShelfGenerator : public AGSSMapShelfGeneratorBase
{
	GENERATED_BODY()

public:
	AGSSCustomRegionShelfGenerator();

	/** 在指定单层地图中对体积内节点执行自定义区域货架分析。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool AnalyzeCustomRegion(FText& OutError);

	/** 详情面板按钮：执行自定义区域货架分析。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "分析自定义区域", DisplayPriority = "20"))
	void AnalyzeCustomRegionInEditor();

protected:
	/** 自动选择 SelectionVolume 内占比最高的已生成地图。 */
	virtual int32 ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError) override;
	virtual void CustomizeAnalysisResult() override;
};
