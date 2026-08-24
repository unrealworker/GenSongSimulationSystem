#pragma once

#include "CoreMinimal.h"
#include "GSS_MapShelfGeneratorBase.h"
#include "SWP_Enum.h"
#include "AGSSDenseWarehouseShelfGenerator.generated.h"

struct FPropertyChangedEvent;
class UStaticMeshComponent;
class UMaterialInterface;
class ULineBatchComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGSS_DenseWarehousePreviewStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSS_DenseWarehousePreviewProgress, float, ProgressPercent, FText, CurrentStage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSS_DenseWarehousePreviewFinished, bool, bSuccess, FText, Error);

/**
 * 四向车密集库货架生成器。
 *
 * 使用说明：
 * 1. 将 AGVMapManager 指向已经加载并生成地图的管理器。
 * 2. 将 SelectionVolume 完整罩住目标地图；每张地图的所有启用节点都必须在体积内。
 * 3. 生成器会从被完整罩住的地图中选择 MapCode 最小者作为最低层底图。
 * 4. 在 GenerationParams.WarehouseLayerGroups 中配置该仓库的地图数组，Layers[0] 为底图，后续元素按层序填写上层地图 Code。
 * 5. 推荐调用 StartDenseWarehousePreview，一次完成底图选择、分析、逐层对齐、真实货架清理和预览构建。
 * 6. 通过 OnDensePreviewStarted、OnDensePreviewProgress、OnDensePreviewFinished 驱动运行时 UI；再次开始会取消旧任务。
 * 7. 需要手工控制时，先调用 AnalyzeSelectedMap 和 AlignConfiguredMapLayers，再检查/修改 AnalysisResult.Rows 并调用 ConfirmGenerateShelves。
 * 8. 同一逻辑排始终生成一个显式列布局货架 Actor；平行偏移线以不同局部 Y 保留，缺失列或超大间距会在同一 Actor 内中断物理结构。
 * 9. 底图建立完整逻辑矩阵；上层地图对齐后会逐格核对，缺失点仅剔除对应层的物理货位，仍可用 GetCargoWorldTransformSafe 查询理论位置。
 * 10. 密集模式始终使用底图全部启用节点建立排和列；NodeCategoryFilter、bUseVolumeFilter 和 bRequireMesNode 不筛选节点。
 * 11. Auto 分别按地图 X/Y 世界轴分析全部点并选择长排轴；NodeCategoryActorClassMap 仅替换生成类，不删除编号占位。
 * 12. RowSortDirection 和 ColumnSortDirection 可分别设置排号、列号正向或反向；默认均为正向。
 * 13. 有效映射点独占线按顺序并入下一实体排；末尾没有实体排时生成全列剔除的逻辑排，电梯 Actor 仅显示。
 * 地图不提供货架深度、层高等信息，ShelfDepth、LevelHeight、StartRow、StartColumn、StartLevel 需要人工确认。
 */
UCLASS(BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSSDenseWarehouseShelfGenerator : public AGSSMapShelfGeneratorBase
{
	GENERATED_BODY()

public:
	AGSSDenseWarehouseShelfGenerator();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 分帧预览每帧允许的最大工作时间，单位毫秒。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "0.5"))
	float DensePreviewFrameBudgetMs = 4.0f;

	/** 密集库真实货架 Title 牌子生成位置。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|货架显示")
	ESWP_ShelfTitleDisplaySide DenseShelfTitleDisplaySide = ESWP_ShelfTitleDisplaySide::Both;

	/** 密集库真实货架脚生成位置。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|货架显示")
	ESWP_ShelfFootDisplaySide DenseShelfFootDisplaySide = ESWP_ShelfFootDisplaySide::Bottom;

	/** 作用范围 Cube 材质；为空时隐藏 Cube，保持现有 SelectionVolume 线框显示。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TObjectPtr<UMaterialInterface> ScopeVolumeMaterial = nullptr;

	/** 可上材质的作用范围 Cube；位置、旋转和尺寸跟随 SelectionVolume。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TObjectPtr<UStaticMeshComponent> ScopeVolumeCube = nullptr;

	/** 是否显示密集库顶部排列层覆盖图。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图")
	bool bShowDenseWarehouseLayoutOverlay = true;

	/** 覆盖图相对最高货架层的顶部高度。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图", meta = (ClampMin = "0.0"))
	float DenseWarehouseLayoutOverlayHeightOffset = 300.0f;

	/** 顶部横纵线条的显示粗细。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图", meta = (ClampMin = "0.1"))
	float DenseWarehouseLayoutOverlayLineThickness = 4.0f;

	/** 交叉点库位编号文本的世界尺寸。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图", meta = (ClampMin = "1.0"))
	float DenseWarehouseLayoutOverlayTextSize = 24.0f;

	/** 库位编号相对横纵线条的额外 Z 轴高度，确保文字显示在线条上方。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图", meta = (ClampMin = "0.0"))
	float DenseWarehouseLayoutOverlayTextHeightOffset = 20.0f;

	/** 有实体货架交点的默认颜色，默认天蓝色。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图")
	FLinearColor DenseWarehouseLayoutPhysicalColor = FLinearColor(0.15f, 0.65f, 0.0f, 1.0f);

	/** 仅有排列层占位但没有物理货架交点的默认颜色，默认浅灰色。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图")
	FLinearColor DenseWarehouseLayoutMissingColor = FLinearColor(0.65f, 0.65f, 0.65f, 1.0f);

	/** 电梯交点的默认颜色，默认橙色。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成|排列层覆盖图")
	FLinearColor DenseWarehouseLayoutElevatorColor = FLinearColor(1.0f, 0.35f, 0.05f, 1.0f);

	/** 密集库一键预览任务成功启动时广播。 */
	UPROPERTY(BlueprintAssignable, Category = "AGV货架生成")
	FGSS_DenseWarehousePreviewStarted OnDensePreviewStarted;

	/** 密集库一键预览进度或阶段变化时广播。 */
	UPROPERTY(BlueprintAssignable, Category = "AGV货架生成")
	FGSS_DenseWarehousePreviewProgress OnDensePreviewProgress;

	/** 密集库一键预览成功、失败或被替换取消时广播。 */
	UPROPERTY(BlueprintAssignable, Category = "AGV货架生成")
	FGSS_DenseWarehousePreviewFinished OnDensePreviewFinished;

	/** 编辑器按钮使用的待追加地图 Code；设置后调用 AddPendingWarehouseMapLayerInEditor 加入当前仓库层级。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int32 PendingLayerMapCode = 0;

	/** 当前仓库从低到高的地图 Code 镜像；仅用于细节面板只读展示。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TArray<int32> CurrentWarehouseLayerCodes;

	/** 当前仓库层级的文字摘要；仅用于细节面板快速查看。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	FString CurrentWarehouseLayerSummary;

	/**
	 * 完整体积选取最小 MapCode 底图并分析密集库货架行。
	 * 当体积选中的底图与当前不同，会清理本生成器的旧仓库会话并以新底图重新开始；体积和材质配置会保留。
	 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool AnalyzeDenseMap(FText& OutError);

	/** 通过地图 Code 自动包围地图，设置其为底图并完成密集库分析。VolumePadding 为包围体各方向额外留白，默认 100cm。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成", meta = (CPP_Default_VolumePadding = "100.0"))
	bool ConfigureDenseBaseMapAndAnalyze(int32 MapCode, FText& OutError, float VolumePadding);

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

	/** 启动分帧一键预览；再次调用会取消本生成器的旧任务并重新开始。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool StartDenseWarehousePreview(FText& OutError);

	/** 取消当前分帧预览，恢复本任务已经修改的地图。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	void CancelDenseWarehousePreview();

	/** 查询密集库一键预览是否正在分帧执行。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	bool IsDenseWarehousePreviewLoading() const;

	/** 获取密集库一键预览当前进度，范围 0 到 100。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	float GetDenseWarehousePreviewProgress() const;

	/** 生成前按当前层级地图刷新逐层货位剔除，保证手工对齐流程与一键预览一致。 */
	virtual bool ConfirmGenerateShelves(FText& OutError) override;

	/** 清理层级配准缓存时，同时清理本生成器的一键预览分析缓存。 */
	virtual void ClearLayerAlignmentCache() override;

	/** 详情面板按钮：执行密集库底图选择和货架分析。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "分析密集库底图", DisplayPriority = "10"))
	void AnalyzeDenseMapInEditor();

	/** 详情面板按钮：将当前 MapCode 确认为最低层底图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "确认底图为第一层", DisplayPriority = "40"))
	void ConfirmBaseMapAsFirstLayerInEditor();

	/** 详情面板按钮：把 PendingLayerMapCode 追加到当前仓库层级末尾。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "追加上层地图", DisplayPriority = "50"))
	void AddPendingWarehouseMapLayerInEditor();

	/** 详情面板按钮：从当前仓库层级移除 PendingLayerMapCode 指定的上层地图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "移除上层地图", DisplayPriority = "60"))
	void RemovePendingWarehouseMapLayerInEditor();

	/** 详情面板按钮：清空上层地图，仅保留当前底图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "清空上层地图", DisplayPriority = "70"))
	void ClearWarehouseMapLayersInEditor();

	/** 详情面板按钮：启动分帧密集库一键预览。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "开始密集库预览", DisplayPriority = "90"))
	void StartDenseWarehousePreviewInEditor();

	/** 详情面板按钮：取消当前分帧密集库预览。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "取消密集库预览", DisplayPriority = "100"))
	void CancelDenseWarehousePreviewInEditor();

	/** 根据当前分析结果生成顶部横纵排列线和库位编号；重复调用会刷新覆盖图。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成|排列层覆盖图")
	bool GenerateDenseWarehouseLayoutOverlay(FText& OutError);

	/** 详情面板按钮：根据当前分析结果生成顶部排列层覆盖图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "生成排列层覆盖图", DisplayPriority = "160"))
	void GenerateDenseWarehouseLayoutOverlayInEditor();

	/** 清除顶部排列线和所有库位编号文本。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "清除排列层覆盖图", DisplayPriority = "170"))
	void ClearDenseWarehouseLayoutOverlay();

	/** 只切换顶部排列覆盖图显示，不重新分析或生成。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成|排列层覆盖图")
	void SetDenseWarehouseLayoutOverlayVisible(bool bVisible);

#if WITH_DEV_AUTOMATION_TESTS
	/** 自动化测试入口：直接申请指定地图的会话占用锁。 */
	bool AcquireDensePreviewMapLocksForTest(const TArray<int32>& MapCodes, FText& OutError);
	/** 自动化测试入口：释放本生成器持有的会话占用锁。 */
	void ReleaseDensePreviewMapLocksForTest();
	/** 自动化测试入口：立即同步作用范围 Cube。 */
	void SyncScopeVolumeCubeForTest();
#endif

protected:
	virtual int32 ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError) override;
	virtual void CustomizeAnalysisResult() override;
	/** 密集库忽略类别和 MES 完整性筛选，始终使用底图全部启用节点建立几何排列层。 */
	virtual bool UsesDenseGeometryTopology() const override;
	virtual void ResetDerivedGeneratorState() override;
	virtual void ApplySpawnedShelfConfiguration(ASWP_ShelfBase* Shelf) override;
	virtual bool ValidateMapOperationAccess(const TArray<int32>& MapCodes, FText& OutError) const override;
	virtual bool ValidateShelfGenerationStart(FText& OutError) const override;
	virtual void OnPreviewVisualizationUpdated() override;
	virtual void OnGenerationVisualizationUpdated(bool bSuccess) override;
	virtual void OnPreviewVisualizationCleared() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	enum class EDensePreviewStage : uint8
	{
		Idle,
		Analyze,
		AlignLayers,
		PreparePreview,
		BuildPreview,
		Commit
	};

	int32 EnsureWarehouseLayerGroupForBaseMap(int32 BaseMapCode);
	int32 FindWarehouseLayerGroupForMap(int32 MapCode) const;
	void RefreshWarehouseLayerDisplayFields();
	void MarkLayerConfigDirty();
	void SyncScopeVolumeCube();
	void ClearDenseWarehouseLayoutOverlayComponents();
	FLinearColor GetDenseWarehouseLayoutColor(uint8 State) const;
	void TickDenseWarehousePreview();
	void SetDensePreviewProgress(float NewProgress, const FText& NewStage);
	void FinishDenseWarehousePreview(bool bSuccess, const FText& Error, bool bRestoreMapTransforms);
	void RestoreDensePreviewMapTransforms();
	void ReleaseDensePreviewMapLocks();
	bool AcquireDensePreviewMapLocks(const TArray<int32>& MapCodes, uint64 TaskId, FText& OutError);
	uint32 BuildDensePreviewAnalysisSignature(AAGVMapManager* Manager, AGVMapActorBase* MapActor) const;
	/** 根据已完成对齐的各上层地图点位，为底图逻辑矩阵写入逐层货位剔除信息。 */
	bool ApplyDenseLayerSlotExclusions(
		const FGSS_AGVMapWarehouseLayerGroup& Group,
		AAGVMapManager* Manager,
		FGSS_AGVMapShelfAnalysisResult& InOutResult,
		FText& OutError);

	EDensePreviewStage DensePreviewStage = EDensePreviewStage::Idle;
	uint64 DensePreviewTaskId = 0;
	float DensePreviewProgressPercent = 0.0f;
	FText DensePreviewStageText;
	TWeakObjectPtr<AAGVMapManager> DensePreviewManager;
	FGSS_AGVMapWarehouseLayerGroup DensePreviewGroup;
	TArray<int32> DensePreviewLockedMapCodes;
	TMap<int32, FTransform> DensePreviewOriginalMapTransforms;
	FGSS_AGVMapShelfAnalysisResult DensePreviewStagedAnalysis;
	TArray<FTransform> DensePreviewTransforms;
	int32 DensePreviewLayerIndex = 1;
	int32 DensePreviewTransformIndex = 0;
	bool bDensePreviewInternalOperation = false;
	/** 当前一次按 Code 强制分析的底图，保证自动包围后不受其它地图 Code 干扰。 */
	int32 ForcedAnalysisMapCode = 0;
	bool bHasDensePreviewAnalysisCache = false;
	uint32 DensePreviewAnalysisCacheSignature = 0;
	TWeakObjectPtr<AAGVMapManager> DensePreviewAnalysisCacheManager;
	TWeakObjectPtr<AGVMapActorBase> DensePreviewAnalysisCacheActor;
	FGSS_AGVMapShelfAnalysisResult DensePreviewAnalysisCache;

	/** 顶部覆盖图线条组件；只保存批量线段，不参与碰撞和导航。 */
	UPROPERTY(Transient)
	TObjectPtr<ULineBatchComponent> DenseWarehouseLayoutOverlayLines = nullptr;

	/** 顶部覆盖图的库位编号文本组件集合。 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> DenseWarehouseLayoutOverlayLabels;
};
