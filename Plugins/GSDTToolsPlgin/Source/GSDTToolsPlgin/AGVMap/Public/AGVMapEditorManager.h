#pragma once

#include "CoreMinimal.h"
#include "AGVMapManager.h"
#include "AGVMapEditorManager.generated.h"

/**
 * 可将 AGV 地图直接生成并保存到关卡的编辑器专用管理器。
 * 使用说明：将地图 JSON 放入 Content/AGVJsonMap，配置 EditorMapFileName 和 Config.MapActorClass 后，点击“生成或恢复并保存 AGV 地图”；
 * 保存 Level 后，重开关卡会自动恢复地图查询索引，可直接供密集库生成器分析、对齐和生成货架。
 */
UCLASS(BlueprintType, Blueprintable)
class GSDTTOOLSPLGIN_API AAGVMapEditorManager : public AAGVMapManager
{
	GENERATED_BODY()

public:
	/** 编辑器同步生成时使用的 AGV 地图 JSON 文件名，例如 FSGTMap.json；文件固定放在 Content/AGVJsonMap。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|编辑器配置")
	FString EditorMapFileName;

	/** 编辑器生成前用于初始化地图 Actor 的批量参数；随后会同步完成构建，保证可立即使用。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|编辑器配置", meta = (ClampMin = "1"))
	int32 EditorHISMInstanceBatchSize = 5000;

	/** 编辑器生成前用于初始化点位编号标签的批量参数；随后会同步完成构建，保证可立即使用。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|编辑器配置", meta = (ClampMin = "1"))
	int32 EditorPointCodeLabelBatchSize = 1000;

	/** 最近一次编辑器地图操作的结果；点击详情面板按钮后可直接查看成功或失败原因。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GSDT Tools|AGVMap|编辑器配置")
	FText LastEditorMapOperationResult;

	/** 同步读取 JSON；已存在相同 MapCode 的已保存地图时只恢复，不会重复创建。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|编辑器操作")
	bool GeneratePersistentAGVMapsInEditor(FText& OutError);

	/** 详情面板按钮：生成或恢复可随 Level 保存的 AGV 地图。 */
	UFUNCTION(CallInEditor, Category = "GSDT Tools|AGVMap|编辑器操作", meta = (DisplayName = "生成或恢复并保存 AGV 地图", DisplayPriority = "10"))
	void GeneratePersistentAGVMapsInEditorButton();

	/** 删除本管理器现有的已保存地图后按 JSON 重新创建；不会清理任何密集库生成器创建的货架。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|编辑器操作")
	bool ForceRegeneratePersistentAGVMapsInEditor(FText& OutError);

	/** 详情面板按钮：强制删除本管理器的已保存地图后重新生成，不会清理密集库货架。 */
	UFUNCTION(CallInEditor, Category = "GSDT Tools|AGVMap|编辑器操作", meta = (DisplayName = "强制重新生成 AGV 地图", DisplayPriority = "15"))
	void ForceRegeneratePersistentAGVMapsInEditorButton();

	/** 删除后按 JSON 重新创建地图，同时按 MapCode 恢复已有地图的世界位置、旋转和缩放。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|编辑器操作")
	bool ForceRegeneratePersistentAGVMapsKeepTransformInEditor(FText& OutError);

	/** 详情面板按钮：强制重新生成，但保留每张已调整地图的世界变换。 */
	UFUNCTION(CallInEditor, Category = "GSDT Tools|AGVMap|编辑器操作", meta = (DisplayName = "保留地图变换并强制重新生成", DisplayPriority = "16"))
	void ForceRegeneratePersistentAGVMapsKeepTransformInEditorButton();

	/** 重新扫描当前 Level 中附着到本管理器的地图 Actor，并恢复按 MapCode 查询的索引。 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|AGVMap|编辑器操作")
	bool RestorePersistentAGVMapIndex(FText& OutError);

	/** 关卡重新打开后按需恢复地图索引与临时渲染数据，供密集库生成器调用。 */
	virtual bool EnsureGeneratedMapIndex(FText& OutError) override;

	/** 详情面板按钮：恢复已保存地图的 MapCode 查询索引。 */
	UFUNCTION(CallInEditor, Category = "GSDT Tools|AGVMap|编辑器操作", meta = (DisplayName = "恢复已保存 AGV 地图索引", DisplayPriority = "20"))
	void RestorePersistentAGVMapIndexButton();

protected:
	virtual void BeginPlay() override;
	virtual void PostLoad() override;

private:
	bool GeneratePersistentAGVMapsInEditorInternal(bool bForceRegenerate, bool bPreserveExistingTransforms, FText& OutError);
	bool RestorePersistentAGVMapIndexInternal(bool bRebuildMapState, FText& OutError);
};
