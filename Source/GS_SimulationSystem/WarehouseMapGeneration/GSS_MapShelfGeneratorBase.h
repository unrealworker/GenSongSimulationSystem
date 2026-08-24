#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../GS_Struct_ActorEditorParam.h"
#include "GSS_MapShelfGeneratorBase.generated.h"

class AAGVMapManager;
class AGVMapActorBase;
class AGSSAGVMapPointActorBase;
class ASWP_ShelfBase;
class UBoxComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class USWP_ShelfController;
struct FPropertyChangedEvent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSS_WarehouseShelfGenerationProgress, float, ProgressPercent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSS_WarehouseShelfGenerationFinished, bool, bSuccess);

/**
 * AGV 地图货架生成共享基类，仅供密集库和自定义区域生成器复用。
 * 该类为抽象类，不应直接放置到关卡中；请使用 AGSSDenseWarehouseShelfGenerator 或
 * AGSSCustomRegionShelfGenerator。
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSSMapShelfGeneratorBase : public AActor
{
	GENERATED_BODY()

public:
	AGSSMapShelfGeneratorBase();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool ShouldTickIfViewportsOnly() const override;

	/** 地图插件中负责加载和生成地图的管理器。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TObjectPtr<AAGVMapManager> MapManager = nullptr;

	/** 货架筛选、分析和生成参数；MapCode 选择要处理的地图。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	FGSS_AGVMapShelfGenerationParamInfo GenerationParams;

	/** 自定义区域模式用于圈选节点；密集模式用于完全笼罩地图并选择 Code 最小的底图。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TObjectPtr<UBoxComponent> SelectionVolume = nullptr;

	/** 分析后可人工修改的候选货架行集合。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	FGSS_AGVMapShelfAnalysisResult AnalysisResult;

	/** 当前生成器创建的货架 Actor；清理时只处理这些对象。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TArray<TObjectPtr<ASWP_ShelfBase>> GeneratedShelves;

	/** 当前生成器按点类型映射创建的设备 Actor。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TArray<TObjectPtr<AGSSAGVMapPointActorBase>> GeneratedMappedActors;

	/** 货架控制器，生成完成后会刷新其货架索引。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TObjectPtr<USWP_ShelfController> ShelfController = nullptr;

	/** 分帧生成进度，范围 0 到 100。 */
	UPROPERTY(BlueprintAssignable, Category = "AGV货架生成")
	FGSS_WarehouseShelfGenerationProgress OnGenerationProgress;

	/** 分帧生成结束时广播，参数表示是否成功。 */
	UPROPERTY(BlueprintAssignable, Category = "AGV货架生成")
	FGSS_WarehouseShelfGenerationFinished OnGenerationFinished;

	/** 分析指定地图并更新 AnalysisResult，不创建正式货架。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool AnalyzeSelectedMap(FText& OutError);

	/** 根据当前 AnalysisResult 创建临时货架段预览。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool PreviewAnalysis(FText& OutError);

	/** 清理临时预览组件。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	void ClearPreview();

	/** 初始化生成器：清理生成内容、分析结果、缓存和层级配置，并恢复默认参数。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "初始化生成器", DisplayPriority = "5"))
	void ResetGeneratorToDefaults();

	/** 使用当前可编辑的 AnalysisResult 分帧生成正式货架。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	virtual bool ConfirmGenerateShelves(FText& OutError);

	/** 删除本生成器创建的货架和映射设备，不影响场景中的手工 Actor。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	void ClearGeneratedShelves();

	/** 将配置的仓库组上层地图对齐到底层地图并按层序设置 Z 位移。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	bool AlignConfiguredMapLayers(FText& OutError);

	/** 清理当前生成器在本次编辑器或运行时会话中保存的地图点分布与层级配准缓存。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	virtual void ClearLayerAlignmentCache();

	/** 详情面板按钮：分析当前 MapCode。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "分析当前地图", DisplayPriority = "30"))
	void AnalyzeSelectedMapInEditor();

	/** 详情面板按钮：预览当前分析结果。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "预览当前分析结果", DisplayPriority = "110"))
	void PreviewAnalysisInEditor();

	/** 详情面板按钮：确认生成货架。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "确认生成货架", DisplayPriority = "120"))
	void ConfirmGenerateShelvesInEditor();

	/** 详情面板按钮：对齐配置的多层地图。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "对齐配置的多层地图", DisplayPriority = "80"))
	void AlignConfiguredMapLayersInEditor();

	/** 详情面板按钮：清理本次会话的地图层级对齐缓存。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "清理地图对齐缓存", DisplayPriority = "150"))
	void ClearLayerAlignmentCacheInEditor();

	/** 详情面板按钮：清理正式货架。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "清理正式货架", DisplayPriority = "140"))
	void ClearGeneratedShelvesInEditor();

	/** 详情面板按钮：清理临时预览。 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "AGV货架生成", meta = (DisplayName = "清理预览货架", DisplayPriority = "130"))
	void ClearPreviewInEditor();

	/** 获取最近一次分析结果的副本，供运行时 UI 查询。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	FGSS_AGVMapShelfAnalysisResult GetLastAnalysisResult() const;

	/** 获取当前候选货架行，供运行时 UI 编辑。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	TArray<FGSS_AGVMapShelfRow> GetAnalysisRows() const;

	/** 获取本生成器当前创建且仍然有效的货架，供运行时 UI 查询。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	TArray<ASWP_ShelfBase*> GetGeneratedShelves() const;

	/** 获取本生成器当前创建且仍然有效的点类型映射 Actor。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	TArray<AGSSAGVMapPointActorBase*> GetGeneratedMappedActors() const;

	/** 写回运行时 UI 修改后的候选货架行。 */
	UFUNCTION(BlueprintCallable, Category = "AGV货架生成")
	void SetAnalysisRows(const TArray<FGSS_AGVMapShelfRow>& InRows);

	/** 获取最近一次错误或告警文本。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	FText GetLastError() const;

	/** 查询是否正在分帧生成。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	bool IsGenerating() const;

	/** 获取当前分帧生成进度，范围 0 到 100。 */
	UFUNCTION(BlueprintPure, Category = "AGV货架生成")
	float GetGenerationProgress() const;

#if WITH_DEV_AUTOMATION_TESTS
	/** 自动化测试入口：直接使用世界坐标和可选行列元数据验证排、列分析，不读取或修改地图文件。 */
	bool AnalyzePointLayoutForTest(
		const TArray<FVector>& WorldLocations,
		const TArray<int32>& Categories,
		const TArray<int32>& MetadataRows,
		const TArray<int32>& MetadataColumns,
		FVector Direction,
		float SlotLength,
		FText& OutError);
	/** 自动化测试入口：验证可信 MES Column 在世界空间中推断出的货架长度轴。 */
	bool ResolveMetadataWorldShelfAxisForTest(
		const TArray<FVector>& WorldLocations,
		const TArray<int32>& Categories,
		const TArray<int32>& MetadataRows,
		const TArray<int32>& MetadataColumns,
		FVector& OutDirection) const;
	/** 自动化测试入口：使用全部世界点比较 MapX/MapY 的密集货架几何质量。 */
	bool ResolveDenseGeometryDirectionForTest(
		const TArray<FVector>& WorldLocations,
		FVector MapXDirection,
		FVector MapYDirection,
		EGSS_AGVShelfDirectionMode& OutDirectionMode) const;
	/** 自动化测试入口：取得与 PreviewAnalysis 完全相同的预览实例世界变换。 */
	void BuildPreviewWorldTransformsForTest(TArray<FTransform>& OutTransforms) const;
	/** 自动化测试入口：确认预览组件不继承生成器的位置、旋转和缩放。 */
	bool IsPreviewComponentWorldSpaceIsolatedForTest() const;
	/** 自动化测试入口：验证自动修正量和手动相对偏移使用正确的 Actor 坐标基准。 */
	FVector BuildLayerAlignmentTargetForTest(
		FVector BaseActorLocation,
		FVector CurrentLayerActorLocation,
		FVector2D XYOffset,
		float ZOffset,
		bool bOffsetFromCurrentLayer) const;
	/** 自动化测试入口：验证层级配准前采用底图旋转和缩放，同时保留上层地图位置。 */
	FTransform BuildLayerPreAlignmentTransformForTest(const FTransform& BaseTransform, const FTransform& LayerTransform) const;
	/** 自动化测试入口：设置并刷新当前与暂存预览材质。 */
	void SetPreviewShelfMaterialForTest(UMaterialInterface* Material);
	/** 自动化测试入口：确认当前与暂存预览都通过覆盖材质使用指定材质。 */
	bool DoPreviewComponentsUseMaterialForTest(UMaterialInterface* Material) const;
#endif

protected:
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	/** 供派生流程取得地图管理器；不会改变生成参数。 */
	bool ResolveMapManagerForWorkflow(AAGVMapManager*& OutManager, FText& OutError) const;
	/** 为指定地图生成独立分析结果，不清理或覆盖当前公开分析和预览。 */
	bool BuildStagedAnalysisForMapCode(int32 MapCode, FGSS_AGVMapShelfAnalysisResult& OutResult, FText& OutError);
	/** 对齐仓库组中的单张上层地图，供分帧流程逐层调用。 */
	bool AlignConfiguredMapLayer(const FGSS_AGVMapWarehouseLayerGroup& Group, int32 LayerIndex, AAGVMapManager* Manager, FText& OutError);
	/** 根据指定分析结果构建预览世界变换，不修改当前预览组件。 */
	void BuildPreviewWorldTransformsForResult(const FGSS_AGVMapShelfAnalysisResult& Result, TArray<FTransform>& OutTransforms) const;
	/** 清空并准备隐藏的暂存预览组件。 */
	bool BeginStagedPreview(FText& OutError);
	/** 向暂存预览组件添加一个世界变换实例。 */
	bool AddStagedPreviewInstance(const FTransform& WorldTransform);
	/** 提交暂存预览并替换当前可见预览。 */
	bool CommitStagedPreview(FText& OutError);
	/** 丢弃未提交的暂存预览。 */
	void DiscardStagedPreview();
	/** 提交派生流程已经验证完成的分析结果。 */
	void CommitStagedAnalysis(int32 MapCode, const FGSS_AGVMapShelfAnalysisResult& Result);
	/** 写入派生流程的最近错误。 */
	void SetWorkflowLastError(const FText& Error);
	/** 派生生成器可阻止其它实例访问正在占用的地图。 */
	virtual bool ValidateMapOperationAccess(const TArray<int32>& MapCodes, FText& OutError) const;
	/** 派生生成器可阻止正式货架生成与其它流程并发。 */
	virtual bool ValidateShelfGenerationStart(FText& OutError) const;
	/** 预览结果提交后通知派生生成器刷新附加可视化。 */
	virtual void OnPreviewVisualizationUpdated();
	/** 正式货架生成完成后通知派生生成器刷新附加可视化。 */
	virtual void OnGenerationVisualizationUpdated(bool bSuccess);
	/** 预览清除后通知派生生成器清理附加可视化。 */
	virtual void OnPreviewVisualizationCleared();

private:
	struct FSlotMetadata;
	struct FNodeCandidate;
	struct FMetadataTrustContext;
	struct FDenseAxisScore;
	struct FLayerPointCacheEntry
	{
		int32 MapCode = 0;
		TWeakObjectPtr<AAGVMapManager> Manager;
		TWeakObjectPtr<AGVMapActorBase> MapActor;
		TArray<FVector> LocalLocations;
	};
	struct FLayerPairAlignmentCacheEntry
	{
		int32 BaseMapCode = 0;
		int32 LayerMapCode = 0;
		float Tolerance = 0.0f;
		int32 MinimumInliers = 0;
		TWeakObjectPtr<AAGVMapManager> Manager;
		TWeakObjectPtr<AGVMapActorBase> BaseMapActor;
		TWeakObjectPtr<AGVMapActorBase> LayerMapActor;
		FVector TargetPositionInBaseSpace = FVector::ZeroVector;
	};

	bool ResolveMapManager(AAGVMapManager*& OutManager, FText& OutError) const;
	/** 允许不同生成模式决定实际用于分析的地图代码。 */
	virtual int32 ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError);
	/** 允许不同生成模式在几何行分析完成后覆盖层数等模式参数。 */
	virtual void CustomizeAnalysisResult();
	/** 密集模式返回 true，使方向、排和列始终由选定地图的全部启用节点决定。 */
	virtual bool UsesDenseGeometryTopology() const;
	/** 派生生成器恢复自己的附加运行状态和可视化。 */
	virtual void ResetDerivedGeneratorState();
	/** 派生生成器在正式货架刷新前覆盖货架显示配置。 */
	virtual void ApplySpawnedShelfConfiguration(ASWP_ShelfBase* Shelf);
	bool BuildAnalysisForMap(const struct FMapData& MapData, AAGVMapManager* Manager, FText& OutError);
	/** 汇总会影响分析和预览几何的输入，用于判断预览前是否需要自动重新分析。 */
	uint32 BuildAnalysisInputSignature(AAGVMapManager* Manager, int32 MapCode) const;
	bool IsWorldPointInsideSelectionVolume(const FVector& WorldPoint) const;
	bool BuildShelfRows(const TArray<FNodeCandidate>& Candidates, FVector Direction, float SlotLength, FText& OutError);
	FVector ResolveShelfDirection(const TArray<FNodeCandidate>& Candidates, AAGVMapManager* Manager, float& OutYaw, FText& OutError);
	float InferSlotLength(const TArray<FNodeCandidate>& Candidates, FVector Direction) const;
	/** 统计指定世界轴形成的有效排覆盖率、典型点数和跨度，供密集模式 Auto 比较。 */
	bool EvaluateDenseShelfAxis(const TArray<FNodeCandidate>& Candidates, FVector Direction, FDenseAxisScore& OutScore) const;
	/** 统计每种节点类别的行列分布，用于识别并忽略批量默认的 1/1/1 元数据。 */
	FMetadataTrustContext BuildMetadataTrustContext(const TArray<FNodeCandidate>& Candidates) const;
	/** 仅返回所属类别确实形成二维网格、且行列组合不过度重复的可信元数据。 */
	const FSlotMetadata* FindTrustedMetadata(const FNodeCandidate& Candidate, const FMetadataTrustContext& Context) const;
	/** 汇总每条可信逻辑排的 Column 世界方向，输出不区分正负号的货架长度轴。 */
	bool TryResolveMetadataWorldShelfAxis(const TArray<FNodeCandidate>& Candidates, FVector& OutDirection) const;
	/** 判断 MES Row 是否比 Column 更贴近当前货架长度方向；为 true 时交换二者的排列含义。 */
	bool ShouldSwapMetadataAxes(const TArray<FNodeCandidate>& Candidates, FVector Direction, const FMetadataTrustContext& Context) const;
	void AddAnalysisWarning(const FString& Warning);

	bool SpawnShelfForRow(const FGSS_AGVMapShelfRow& Row, AAGVMapManager* Manager, FText& OutError);
	bool SpawnMappedActorForNode(const FGSS_AGVMapMappedNode& MappedNode, FText& OutError);
	void GenerateNextBatch();
	void FinishGeneration(bool bSuccess);
	/** 根据当前分析结果构建预览实例世界变换，预览显示和自动化测试共用。 */
	void BuildPreviewWorldTransforms(TArray<FTransform>& OutTransforms) const;
	void BuildPreviewWorldTransforms(const FGSS_AGVMapShelfAnalysisResult& Result, TArray<FTransform>& OutTransforms) const;
	/** 将预览组件固定为单位世界变换，防止父级旋转和非等比缩放使实例产生剪切。 */
	void PreparePreviewComponentForWorldInstances();
	/** 将预览材质同步到当前和暂存 HISM；材质为空时清除覆盖。 */
	void RefreshPreviewShelfMaterial();
	void ClearPreviewInternal();
	void SetLastError(const FText& Error);
	FName GetGeneratedShelfTag() const;

protected:
	/** 收集指定地图所有启用节点的世界坐标，供多层地图鲁棒对齐使用，不按 category 排除节点。 */
	bool CollectEnabledNodeWorldLocations(int32 MapCode, AAGVMapManager* Manager, AGVMapActorBase* MapActor, TArray<FVector>& OutLocations, bool& bOutCacheHit, FText& OutError);

private:
	/** 根据启用节点的位移投票计算基础层与上层地图的 XY 平移及内点数量。 */
	bool ComputeRobustLayerOffset(const TArray<FVector>& BaseLocations, const TArray<FVector>& LayerLocations, float Tolerance, int32 MinimumInliers, FVector2D& OutOffset, int32& OutInlierCount) const;
	/** 按仓库组配置解析对齐偏移，并返回该偏移应基于当前上层 Actor 还是底图 Actor 应用。 */
	bool ResolveLayerAlignmentOffset(const FGSS_AGVMapWarehouseLayerGroup& Group, const FGSS_AGVMapLayerMatch& Layer, AAGVMapManager* Manager, AGVMapActorBase* BaseMapActor, AGVMapActorBase* LayerMapActor, FVector2D& OutOffset, bool& bOutOffsetFromCurrentLayer, bool& bOutAlignmentCacheHit, FText& OutError);
	/** 根据偏移语义计算上层地图 Actor 的最终位置；XY 与 Z 分别处理，避免重复叠加底图坐标。 */
	FVector BuildLayerAlignmentTarget(FVector BaseActorLocation, FVector CurrentLayerActorLocation, FVector2D XYOffset, float ZOffset, bool bOffsetFromCurrentLayer) const;
	/** 构造配准计算前的上层地图 Transform：位置不变，旋转和缩放与底图完全一致。 */
	FTransform BuildLayerPreAlignmentTransform(const FTransform& BaseTransform, const FTransform& LayerTransform) const;

	/** 生成器自身的根组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AGV货架生成", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> DefaultSceneRoot = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> PreviewInstances = nullptr;

	/** 分帧流程使用的隐藏预览缓冲区，成功后与当前预览交换。 */
	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> StagedPreviewInstances = nullptr;

	/** 预览货架材质；为空时使用引擎 Cube 默认材质。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMaterialInterface> PreviewShelfMaterial = nullptr;

	UPROPERTY(Transient)
	TArray<FGSS_AGVMapShelfRow> PendingGenerationRows;

	UPROPERTY(Transient)
	TArray<FGSS_AGVMapMappedNode> PendingMappedNodes;

	int32 PendingGenerationIndex = 0;
	int32 PendingMappedIndex = 0;
	int32 PendingGenerationCount = 0;
	int32 AnalysisMapCode = 0;
	uint32 AnalysisInputSignature = 0;
	float GenerationProgressPercent = 0.0f;
	bool bGenerationActive = false;

	/** 当前会话内按地图保存的本地点分布；不序列化到关卡或资产。 */
	TArray<FLayerPointCacheEntry> LayerPointCache;

	/** 当前会话内按底图和上层地图保存的鲁棒配准结果；不包含手动修正和 Z 高度。 */
	TArray<FLayerPairAlignmentCacheEntry> LayerPairAlignmentCache;

	/** 最近一次分析、预览、对齐或生成错误；编辑器按钮失败时可直接在细节面板查看。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成", meta = (AllowPrivateAccess = "true"))
	FText LastError;
};
