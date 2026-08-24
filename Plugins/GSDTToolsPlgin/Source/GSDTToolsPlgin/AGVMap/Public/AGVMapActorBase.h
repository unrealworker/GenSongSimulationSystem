#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GS_AGVMapTypes.h"
#include "AGVMapRebuilder.h"
#include "AGVMapActorBase.generated.h"

class UArrowComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class UTextRenderComponent;

USTRUCT(BlueprintType)
struct FAGVMapInfo
{
	GENERATED_BODY()

	/** 地图 code 编码。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	int32 Code = 0;

	/** 地图名称。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	FString Name;

	/** 地图所在楼层。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	int32 Floor = 1;
};

USTRUCT(BlueprintType)
struct FAGVMapSpawnResult
{
	GENERATED_BODY()

	/** 本次地图生成出的点和线实例总数。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	int32 SpawnedCount = 0;

	/** 生成失败或解析失败时返回的错误原因。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	FText Error;

	/** 当前生成进度，范围 0 到 100。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	float ProgressPercent = 0.0f;

	/** JSON 中解析到的地图基础信息数组。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TArray<FAGVMapInfo> MapInfos;

	/** JSON 中 typeagv 字段解析出的 AGV 类型信息。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TArray<FTypeAGV> TypeAGVInfos;

	/** JSON 中 typepallets 字段解析出的托盘类型信息。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TArray<FTypePallet> TypePalletInfos;

	/** 本次生成地图的二维包围范围中心点。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	FVector BoundsCenter = FVector::ZeroVector;

	/** 本次生成地图二维包围范围的对角线长度。 */
	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	float BoundsDiagonalLength = 0.0f;
};

USTRUCT(BlueprintType)
struct FAGVMapCategoryPointConfig
{
	GENERATED_BODY()

	/** 该类型点使用的静态模型；为空时回退到默认路线节点模型。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** 该类型点使用的材质；为空时回退到 Mat_Point。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TObjectPtr<UMaterialInterface> Material = nullptr;

	/** 该类型点的统一缩放值；为 0 时回退到 PointScale。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	float Scale = 0.0f;

	/** 是否开启该类型点的碰撞检测。仅在 Scale > 0 时生效，否则回退到 bEnablePointCollision。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	bool bEnableCollision = false;

	/** 碰撞对象类型，用于自定义射线检测通道。默认 WorldStatic。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TEnumAsByte<ECollisionChannel> CollisionObjectType = ECC_WorldStatic;
};

/** 持久化地图的轻量渲染外观；只保存模型和首个材质槽，不保存 HISM 实例数据。 */
USTRUCT()
struct FAGVMapPersistentHISMVisualConfig
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Material = nullptr;
};

/** AGV 地图各点类型与道路的持久化外观配置。 */
USTRUCT()
struct FAGVMapPersistentRenderConfig
{
	GENERATED_BODY()

	UPROPERTY()
	FAGVMapPersistentHISMVisualConfig WayPoint;
	UPROPERTY()
	FAGVMapPersistentHISMVisualConfig ElevatorPoint;
	UPROPERTY()
	FAGVMapPersistentHISMVisualConfig CargoPoint;
	UPROPERTY()
	FAGVMapPersistentHISMVisualConfig CachePoint;
	UPROPERTY()
	FAGVMapPersistentHISMVisualConfig ChargerPoint;
	UPROPERTY()
	FAGVMapPersistentHISMVisualConfig Road;
};

USTRUCT(BlueprintType)
struct FAGVMapGenerateConfig
{
	GENERATED_BODY()

	/** 生成地图点实例时使用的材质。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TObjectPtr<UMaterialInterface> Mat_Point = nullptr;

	/** 生成地图道路实例时使用的材质。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	TObjectPtr<UMaterialInterface> Mat_Road = nullptr;

	/** DrawRouteByNodeCodesArr 动态高亮路线使用的材质。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|Route")
	TObjectPtr<UMaterialInterface> Mat_RouteHighlight = nullptr;

	/** JSON 地图 X 坐标转换到世界坐标时使用的缩放比例。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	float ScaleX = 0.1f;

	/** JSON 地图 Y 坐标转换到世界坐标时使用的缩放比例。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	float ScaleY = 0.1f;

	/** 点实例模型的统一缩放值。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	float PointScale = 4.0f;

	/** 是否开启点实例组件的 Query 碰撞，用于射线检测 HISM_Point。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	bool bEnablePointCollision = true;

	/** 道路实例模型的 Y 轴粗细缩放值。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	float RoadScale = 1.0f;

	/** DrawRouteByNodeCodesArr 动态高亮路线的 Y 轴粗细倍率。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|Route", meta = (ClampMin = "0.01"))
	float RouteHighlightScale = 1.3f;

	/** 是否在每个点上显示点 code。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|PointCode")
	bool bShowPointCode = true;

	/** 点 code 文字大小系数；最终大小会结合 PointScale 和 code 长度自动压缩。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|PointCode", meta = (ClampMin = "0.01"))
	float PointCodeScale = 1.0f;

	/** 点 code 文字相对点中心的高度偏移，用于避免和点模型重叠闪烁。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|PointCode")
	float PointCodeHeightOffset = 1.0f;

	/** 点 code 文字颜色。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|PointCode")
	FColor PointCodeColor = FColor::White;

	/** 电梯点 (category=4) 的显示配置。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
	FAGVMapCategoryPointConfig ElevatorPoint;

	/** 货位点 (category=5) 的显示配置。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
	FAGVMapCategoryPointConfig CargoPoint;

	/** 缓存位 (category=6) 的显示配置。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
	FAGVMapCategoryPointConfig CachePoint;

	/** 充电桩 (category=7) 的显示配置。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
	FAGVMapCategoryPointConfig ChargerPoint;

};

/** 动态路线查找用的无向节点对 Key，保证 A-B 和 B-A 命中同一条道路。 */
struct FRouteRoadPairKey
{
	int64 NodeA = 0;
	int64 NodeB = 0;

	FRouteRoadPairKey() = default;

	FRouteRoadPairKey(int64 InNodeA, int64 InNodeB)
	{
		NodeA = FMath::Min(InNodeA, InNodeB);
		NodeB = FMath::Max(InNodeA, InNodeB);
	}

	friend bool operator==(const FRouteRoadPairKey& Left, const FRouteRoadPairKey& Right)
	{
		return Left.NodeA == Right.NodeA && Left.NodeB == Right.NodeB;
	}

	friend uint32 GetTypeHash(const FRouteRoadPairKey& Key)
	{
		return HashCombine(::GetTypeHash(Key.NodeA), ::GetTypeHash(Key.NodeB));
	}
};

/** 动态路线节点缓存，避免高频路线刷新时反复遍历地图节点数组。 */
struct FRouteNodeLookupEntry
{
	const FMapNode* Node = nullptr;
	FAGVMapInfo MapInfo;
};

UCLASS(BlueprintType, Blueprintable)
class GSDTTOOLSPLGIN_API AGVMapActorBase : public AActor
{
	GENERATED_BODY()

public:
	AGVMapActorBase();

	/** 控制地图点、道路、坐标缩放和材质的生成参数。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
	FAGVMapGenerateConfig GenerateConfig;

	/** 按点 code 查询已生成地图中该点的世界坐标和所属地图信息。 */
	bool GetGeneratedNodeWorldLocationByCode(int64 NodeCode, FVector& OutWorldLocation, FAGVMapInfo& OutMapInfo, FText& OutError) const;

	/** 获取当前 Actor 对应的完整 FMapData 地图信息。 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|AGVMap")
	bool GetGeneratedMapData(FMapData& OutMapData, FText& OutError) const;

	/** 将地图原始坐标转换到当前地图 Actor 的世界坐标，Z 使用当前地图 Actor 的 Z。 */
	bool ConvertMapCoordinateToWorldLocation(int32 MapX, int32 MapY, FVector& OutWorldLocation, FText& OutError) const;

	/** 将地图原始坐标和地图局部角度转换到当前地图 Actor 的世界位置和世界朝向。 */
	bool ConvertMapPoseToWorldTransform(int32 MapX, int32 MapY, int32 MapYawDegrees, FVector& OutWorldLocation, FRotator& OutWorldRotation, FText& OutError) const;

	/**
	 * 根据点 HISM 射线命中的 HitItem 实例索引获取点 code。
	 * @param HitComponent 射线命中的 HISM 组件。
	 * @param HitItem HitResult.HitItem 返回的 HISM 实例索引。
	 * @param OutNodeCode 输出命中的点 code。
	 * @param OutError 输出失败原因。
	 * @return 查询成功时返回 true。
	 */
	bool GetGeneratedPointCodeByHitItem(UPrimitiveComponent* HitComponent, int32 HitItem, int64& OutNodeCode, FText& OutError) const;

	/** 按 AGVId 和点编码数组动态创建或更新一条路线高亮；点数组为空时销毁该 AGVId 的路线组件。 */
	bool DrawRouteByNodeCodesArr(int32 AGVId, const TArray<int32>& NodeCodes, TArray<FMapRoad>& OutRoads, FText& OutError);

	void ApplyLoadedMapData(const FString& InLoadedMapPath, const FCompleteMapData& InLoadedMapData);

	bool BuildGeneratedMapFromLoadedData(
		const FString& InLoadedMapPath,
		const FCompleteMapData& InLoadedMapData,
		int32 MapCode,
		int32& OutSpawnedCount,
		FBox& OutBounds,
		FText& OutError,
		int32 HISMInstanceBatchSize = 5000,
		int32 PointCodeLabelBatchSize = 1000);

	bool RebuildGeneratedMapFromCurrentState(FText& OutError);

	/** 当前地图 Actor 的分帧生成是否已经完成。 */
	bool IsGeneratedMapBuildComplete() const;

	/** 查询当前会话的节点坐标和路线索引是否已由持久化地图数据恢复。 */
	bool IsGeneratedMapRuntimeStateReady() const;

	/** 仅恢复节点坐标和路线查询缓存，不修改已保存的 HISM 实例、模型、材质或地图变换。 */
	bool RestoreGeneratedMapRuntimeState(FText& OutError);

	/** 当前地图 Actor 的分帧生成进度，范围 0 到 100。 */
	float GetGeneratedMapBuildProgressPercent() const;

	/**
	 * 将生成完成后的查询状态写回 Actor。
	 * @param InNodeWorldLocationByCode 点 code 到世界坐标的查询表。
	 * @param InCoordinateSystem 本次生成使用的坐标系。
	 * @param InGeneratedMapCodes 本次生成包含的地图 code 数组。
	 */
	void ApplyGeneratedMapState(
		const TMap<int64, FVector>& InNodeWorldLocationByCode,
		const TMap<int32, TArray<int64>>& InPointCodesByCategory,
		const FAGVMapCoordinateSystem& InCoordinateSystem,
		const TArray<int32>& InGeneratedMapCodes);

	/** 在地图实例生成完成后刷新点 code 文本标签。 */
	void RebuildPointCodeLabels();

	/** 刷新所有已创建高亮路线组件的材质。 */
	void RefreshRouteHighlightMaterial();

	/** 按缓存的点数组重新生成所有已绘制的高亮路线。 */
	bool RebuildActiveRoutes(FText& OutError);

	/** 根据 category 获取对应的点 HISM 组件静态方法。 */
	static UHierarchicalInstancedStaticMeshComponent* GetPointHISMByCategory(AGVMapActorBase* Actor, int32 Category);

	/** 判断指定 HISM 组件是否为本 Actor 管理的点 HISM 之一，用于 Manager 匹配射线命中。 */
	bool IsOwnedPointHISM(const UHierarchicalInstancedStaticMeshComponent* Component) const;

	/** 根据 category 获取对应的显示配置，category=1 返回空配置触发回退。 */
	const FAGVMapCategoryPointConfig& GetCategoryPointConfig(int32 Category) const;

	/** AGV 地图 Actor 的默认根组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> DefaultSceneRoot;

	/** 用于批量绘制地图点的 HISM 组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point;

	/** 用于批量绘制地图道路的 HISM 组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Road;

	/** 用于批量绘制电梯点 (category=4) 的 HISM 组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Elevator;

	/** 用于批量绘制货位点 (category=5) 的 HISM 组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Cargo;

	/** 用于批量绘制缓存位 (category=6) 的 HISM 组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Cache;

	/** 用于批量绘制充电桩 (category=7) 的 HISM 组件。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Charger;

	/** 地图 JSON 的 X 坐标会沿该箭头方向生成。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UArrowComponent> Arrow;

	/** 地图 JSON 的 Y 坐标会沿该箭头方向生成。 */
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UArrowComponent> Arrow1;

protected:
	/** Actor 开始运行时执行默认初始化。 */
	virtual void BeginPlay() override;

	/** 低频更新点 code 文本的镜头范围可见性。 */
	virtual void Tick(float DeltaSeconds) override;

private:
	/** 仅用于当前会话的完整 JSON 数据；持久化地图只保存 GeneratedMapData，避免每张地图重复保存整份 JSON。 */
	UPROPERTY(Transient)
	FString LoadedMapPath;

	UPROPERTY(Transient)
	FCompleteMapData LoadedMapData;

	/** 当前 Actor 生成并管理的单张地图数据。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	FMapData GeneratedMapData;

	TMap<int64, FVector> GeneratedNodeWorldLocationByCode;

	/** 按 HISM 组件索引的点 code 查询表，每个点 HISM 组件对应其独立数组。 */
	TMap<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>, TArray<int64>> PointCodeIndexByHISM;

	FAGVMapCoordinateSystem GeneratedCoordinateSystem;

	/** 本 Actor 已生成地图的 Code；持久化编辑器地图重开关卡后据此恢复查询和渲染状态。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
	TArray<int32> GeneratedMapCodes;

	/** 持久化地图的轻量外观配置，防止临时 HISM 组件丢失蓝图或实例设置的模型与材质。 */
	UPROPERTY()
	FAGVMapPersistentRenderConfig PersistentRenderConfig;

	/** 动态路线道路索引，按相邻节点对 O(1) 查询道路。 */
	TMap<FRouteRoadPairKey, const FMapRoad*> RouteRoadByNodePair;

	/** 动态路线节点索引，按节点 code O(1) 查询原始节点和地图信息。 */
	TMap<int64, FRouteNodeLookupEntry> RouteNodeByCode;

	/** 曲线路径采样缓存，缓存缩放后的地图局部采样点，路线刷新时只做坐标转换。 */
	TMap<FRouteRoadPairKey, TArray<FVector2D>> RouteCurveSamplePointsByRoadPair;

	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> RouteComponentByAGVId;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextRenderComponent>> PointCodeTextComponents;

	float PointCodeVisibilityUpdateAccumulator = 0.0f;

	FTransform LastPointCodeActorTransform = FTransform::Identity;

	/** 每帧写入 HISM 的最大实例数量。 */
	int32 CurrentHISMInstanceBatchSize = 5000;

	/** 每帧扫描和创建点码的最大节点数量。 */
	int32 CurrentPointCodeLabelBatchSize = 1000;

	/** 正在等待分帧写入的点实例 Transform，按 category 分桶。 */
	TMap<int32, TArray<FTransform>> PendingPointTransformsByCategory;

	/** 正在等待分帧写入的道路实例 Transform。 */
	TArray<FTransform> PendingRoadInstanceTransforms;

	/** 各 category 下一批要写入的点实例下标。 */
	TMap<int32, int32> NextPointInstanceIndexByCategory;

	/** 下一批要写入的道路实例下标。 */
	int32 NextRoadInstanceIndex = 0;

	/** 本次 HISM 分帧任务的总实例数量。 */
	int32 TotalPendingInstanceCount = 0;

	/** 本次 HISM 分帧任务已经写入的实例数量。 */
	int32 SpawnedPendingInstanceCount = 0;

	/** HISM 实例是否仍在分帧写入。 */
	bool bIncrementalInstanceBuildActive = false;

	/** 点码是否仍在延后分帧初始化。 */
	bool bPointCodeLabelBuildActive = false;

	/** 初次点码视野扫描的节点列表。 */
	TArray<int64> PendingPointCodeLabelNodeCodes;

	/** 初次点码视野扫描的下一个节点下标。 */
	int32 NextPointCodeLabelIndex = 0;

	/** 已经创建过点码组件的节点集合，避免相机移动时重复创建。 */
	TSet<int64> CreatedPointCodeLabelNodeCodes;

	/** 低频视野刷新时继续扫描的节点下标。 */
	int32 NextVisiblePointCodeRefreshIndex = 0;

	TMap<int32, TArray<int32>> LastRouteNodeCodesByAGVId;

	TMap<int32, TArray<FMapRoad>> LastRouteRoadsByAGVId;

	TMap<int32, FTransform> LastRouteActorTransformByAGVId;

	/** 等待在 Tick 中写入 HISM_Route 的动态路线实例，避免在外部消息回调里直接重建 HISM 实例树。 */
	TMap<int32, TArray<FTransform>> PendingRouteTransformsByAGVId;

	/**
	 * 获取或创建指定 AGVId 对应的动态路线 HISM 组件。
	 * @param AGVId AGV 编号。
	 * @param OutError 输出失败原因。
	 * @return 成功时返回路线组件指针。
	 */
	UHierarchicalInstancedStaticMeshComponent* GetOrCreateRouteComponent(int32 AGVId, FText& OutError);

	/** 销毁指定 AGVId 对应的动态路线组件。 */
	void DestroyRouteComponent(int32 AGVId);

	/** 销毁当前 Actor 上全部动态路线组件。 */
	void DestroyAllRouteComponents();

	/** 根据已生成点位置创建点 code 文本组件。 */
	void BuildPointCodeLabels();

	/** 清理全部点 code 文本组件。 */
	void ClearPointCodeLabels();

	/** 根据当前玩家相机视口隐藏镜头外的点 code 文本。 */
	void UpdatePointCodeLabelVisibility();

	/** 相机移动后按批量补建新进入视野的点 code 文本。 */
	void CreateVisiblePointCodeLabelsForCurrentView(int32 MaxNodesToScan);

	/** 每帧分批写入点和线 HISM 实例。 */
	void TickIncrementalInstanceBuild();

	/** 在 Actor Tick 中集中刷新动态路线 HISM 实例。 */
	void TickRouteUpdates();

	/** 开始延后、按视野分帧创建点 code 文本。 */
	void StartPointCodeLabelBuild();

	/** 每帧分批扫描可见点并创建点 code 文本。 */
	void TickPointCodeLabelBuild();

	/** 按当前状态决定是否需要启用 Tick。 */
	void RefreshTickEnabled();
	void CapturePersistentRenderConfig();
	void ApplyPersistentRenderConfig();
	const FAGVMapPersistentHISMVisualConfig& GetPersistentVisualConfig(int32 Category) const;

	/** 判断节点是否位于当前玩家视口附近。 */
	bool IsNodeLocationInViewport(const FVector& WorldLocation) const;

	/** 创建单个点 code 文本组件。 */
	UTextRenderComponent* CreatePointCodeLabelComponent(int64 NodeCode, const FVector& WorldLocation);

	FAGVMapCoordinateSystem BuildCurrentCoordinateSystem() const;
	/** 重建 DrawRouteByNodeCodesArr 使用的道路、节点和曲线采样缓存。 */
	void RebuildRouteLookupCaches();
	bool GetCurrentNodeWorldLocationByCode(int64 NodeCode, FVector& OutWorldLocation, FAGVMapInfo* OutMapInfo, FText& OutError) const;
};
