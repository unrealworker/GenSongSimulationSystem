#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "RGV/RGVTrackPathComponent.h"
#include "Shelf/SWP_ShelfByColumnLayout.h"
#include "GS_Enum.h"
#include "GS_Struct_ActorEditorParam.generated.h"

class ASWP_ShelfBase;
class AGSSAGVMapPointActorBase;

// 一张仓库上层地图相对于最低层地图的匹配配置。
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_AGVMapLayerMatch
{
	GENERATED_BODY()

	// 上层地图代码；数组顺序决定从低到高的层序。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int32 MapCode = 0;

	// 是否使用本项手动 XY 修正；自动对齐后叠加该修正量。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bUseManualXYOffset = false;

	// 本层相对于自动结果的 XY 修正，单位为 Unreal 世界单位。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	FVector2D ManualXYOffset = FVector2D::ZeroVector;

	// 是否覆盖统一层间距；关闭时使用仓库组或生成器的层间距。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bOverrideZOffset = false;

	// 覆盖本层的绝对 Z 偏移，基于最低层地图 Actor 的 Z，单位为 Unreal 世界单位。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	float ZOffset = 0.0f;

	// 节点锚点模式使用的基础层节点编码。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int64 BaseAnchorNodeCode = 0;

	// 节点锚点模式使用的本层节点编码。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int64 LayerAnchorNodeCode = 0;
};

// 一个仓库的多层 AGV 地图配置，最低层作为货架生成基准。
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_AGVMapWarehouseLayerGroup
{
	GENERATED_BODY()

	// 仅用于编辑器和运行时 UI 标识该仓库组。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	FString WarehouseName;

	// 按从低到高排列的地图配置；Layers[0] 必须是最低层底图，后续元素为上层地图。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<FGSS_AGVMapLayerMatch> Layers;

	// XY 对齐策略；默认使用地图全部启用节点进行鲁棒配准。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	EGSS_AGVMapLayerAlignmentMode AlignmentMode = EGSS_AGVMapLayerAlignmentMode::CargoPointRobust;

	// 对齐点判定容差，单位为 Unreal 世界单位。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1.0"))
	float AlignmentTolerance = 50.0f;

	// 鲁棒配准至少需要的启用节点内点数量。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 MinimumAlignmentInliers = 3;

	// 统一层间 Z 距离；小于等于零时使用生成器 LevelHeight。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "0.0"))
	float LayerSpacing = 0.0f;
};

//结构基类
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	TMap<FString,FString> PropertyNameMap;
};
//输送线编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_ConveyorEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	//Group-第一个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 300.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Width = 120.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Height = 87.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 Number = 1;
	//Group-第二个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName1 = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	TArray<int32> CodeList;
};

//输送线-接驳位编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_DockingConveyorEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	//Group-第一个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 300.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Width = 120.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Height = 87.;
	//Group-第二个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName1 = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 Code = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 BindCode = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName2 = TEXT("监控参数");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 BindColumn = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 BindLevel = 1;
};

//RGV编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_RGVEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()

	FGSS_RGVEditorParamInfo()
	{
		PropertyNameMap.Add(TEXT("TrackType"), TEXT("轨道类型"));
		PropertyNameMap.Add(TEXT("Length"), TEXT("长度"));
		PropertyNameMap.Add(TEXT("Width"), TEXT("宽度"));
		PropertyNameMap.Add(TEXT("LoopMovementDirection"), TEXT("环形方向"));
	}

	//Group-第一个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = TEXT("RGV参数");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	ERGVTrackType TrackType = ERGVTrackType::Straight;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 1000.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Width = 500.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	ERGVLoopMovementDirection LoopMovementDirection = ERGVLoopMovementDirection::Clockwise;
};

//堆垛机关联货架编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SCShelfEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()

	FGSS_SCShelfEditorParamInfo()
	{
		PropertyNameMap.Add(TEXT("LineNum"), TEXT("货架排号"));
	}
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 LineNum = 1;
};
//直线堆垛机编辑参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_SLStackerCraneEditorParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	
	//Group-第一个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 Code = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 300.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Height = 1000.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 ColumnNum = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 LayerNum = 8;
	//默认物料占比
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float DefaultPackageRate = 0.5;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleNameAnima = "AnimationGroup";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float MoveSpeed = 400.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float InPackageTime = 6.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float OutPackageTime = 6.;
	
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName1 = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf1Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf1Param;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf2Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf2Param;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf3Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf3Param;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	bool EnableShelf_Shelf4Param = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FGSS_SCShelfEditorParamInfo Shelf4Param;
	
};

/*物料生成器——自定义AGV取货区参数结构
 *配合自定义取货区域组件使用，组件上不止一个取货点
 *遍历范围内所有取货区域组件，找到最近的取货点（SWP类型+Code），在此生成特效或这，通过这个信息回传“已经取走物料”信号。
 */
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_PG_AGVPickupArea_ParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 100.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Width = 100.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Height = 150.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FString BindActorName_ReadOnly = "";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FString BindCode_ReadOnly = "";
};

//物料生成器参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_PackageGenerator_ParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	
	//Group-第一个分组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = "DefaultGroupName";
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 PackageNumber = 60;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Length = 300.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Width = 120.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Height = 87.;
};

//提升机参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_Elevator_ParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float StartHeight = 320;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float ContentHeight = 300;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float EndHeight = 300;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 ContentNumber = 3;
	//宽度
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Width = 240.;
	//纵深
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float Depth = 240.;
};

// AGV 地图货架生成参数。长度、深度、层高和容差均使用 Unreal 世界单位。
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_AGVMapShelfGenerationParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()

	// 选择 AAGVMapManager 中已经生成的地图代码。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int32 MapCode = 0;

	// 自定义区域模式的节点 category 筛选；空数组表示不筛选。密集模式始终使用全部启用节点，此项不生效。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<int32> NodeCategoryFilter;

	// 自定义区域模式开启后只分析 SelectionVolume 内的节点；密集模式中体积只负责完全笼罩并选择底图。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bUseVolumeFilter = true;

	// 货架行编号的起始排号；整体模式和自定义区域模式都按几何行序递增。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 StartRow = 1;

	// 每条几何行的起始列号；缺失点不会压缩连续列范围。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 StartColumn = 1;

	// 货架第一层编号；整体模式通常对应最低层地图，区域模式由用户手动设置。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 StartLevel = 1;

	// 自定义区域模式使用的手动层数；整体模式由多层地图组数量覆盖。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 ManualLevelCount = 1;

	// 自定义区域模式开启后忽略没有 mesNodes 的节点；密集模式不依赖 MES，此项不生效。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bRequireMesNode = false;

	// 货架本地 X 正方向的来源；MapX 使用地图 Actor Forward，MapY 使用地图 Actor Right 的反方向。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	EGSS_AGVShelfDirectionMode ShelfDirectionMode = EGSS_AGVShelfDirectionMode::Auto;

	// 逻辑排按 Across 投影的编号方向；正向从小到大，反向从大到小。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	EGSS_AGVShelfIndexSortDirection RowSortDirection = EGSS_AGVShelfIndexSortDirection::Forward;

	// 全局列按 Along 投影的编号方向；正向从小到大，反向从大到小。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	EGSS_AGVShelfIndexSortDirection ColumnSortDirection = EGSS_AGVShelfIndexSortDirection::Forward;

	// 自定义方向模式使用的世界 Yaw 角，单位为度。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	float CustomYawDegrees = 0.0f;

	// 排聚类允许的世界单位误差；RowSortDirection 只改变编号方向，不改变几何归组。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "0.1"))
	float RowTolerance = 25.0f;

	// 物理货架中断距离；大于零时相邻有效货位超过此距离即中断结构，零时按典型货位长度自动判断。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "0.0"))
	float ColumnGapTolerance = 0.0f;

	// 货位长度；小于等于 0 时由候选点相邻投影距离的中位数推断。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "0.0"))
	float SlotLength = 0.0f;

	// 货架深度，地图没有该信息，需要人工确认。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1.0"))
	float ShelfDepth = 100.0f;

	// 货架层高，地图没有该信息，需要人工确认。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1.0"))
	float LevelHeight = 100.0f;

	// 货架底板相对于地图点高度的偏移。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	float BaseHeight = 0.0f;

	// 缺失 mesNodes.Level 时使用的默认层数。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 DefaultLevelCount = 1;

	// 兼容旧蓝图字段；显式列布局始终保留完整排列层索引，不再改变缺失列处理。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bFillMissingColumns = false;

	// 兼容旧蓝图的层缺口参数；新生成器由地图层组或 ManualLevelCount 决定层数。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bFillMissingLevels = false;

	// 每帧最多生成的货架 Actor 数量，运行时和编辑器均用于降低卡顿。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 GenerateBatchSize = 50;

	// 正式生成所使用的货架 Actor/Blueprint 类；必须继承 ASWP_ShelfBase。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TSubclassOf<ASWP_ShelfBase> ShelfClass = nullptr;

	// 点类型到独立 Actor 类的映射；未映射类型继续按货架点处理。
	// 默认由生成器加入 category=4 的 Cube 电梯类。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TMap<int32, TSubclassOf<AGSSAGVMapPointActorBase>> NodeCategoryActorClassMap;

	// 仓库多层地图配置；每组最低层作为货架分析基准。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<FGSS_AGVMapWarehouseLayerGroup> WarehouseLayerGroups;

	// 统一层间 Z 距离；小于等于零时沿用 LevelHeight。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "0.0"))
	float MapLayerSpacing = 0.0f;
};

	// 一条候选逻辑货架行，可在 AnalyzeSelectedMap 后由编辑器或运行时 UI 手动修改。
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_AGVMapShelfRow
{
	GENERATED_BODY()

	// 是否在 ConfirmGenerateShelves 时生成该段。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bEnabled = true;

	// 货架行号，直接写入 ASWP_ShelfBase::RowIndex。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int32 RowIndex = 1;

	// 第一列编号，直接写入 ASWP_ShelfBase::StartColumn。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int32 StartColumn = 1;

	// 连续列数量，直接写入 ASWP_ShelfBase::ColumnCount。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 ColumnCount = 1;

	// 第一层编号，直接写入 ASWP_ShelfBase::StartLevel。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	int32 StartLevel = 1;

	// 层数，直接写入 ASWP_ShelfBase::LevelCount。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成", meta = (ClampMin = "1"))
	int32 LevelCount = 1;

	// 兼容旧蓝图的第一列理论货位中心世界坐标；显式布局生成优先使用 ActorWorldLocation 和 ColumnLayouts。
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	FVector FirstSlotWorldLocation = FVector::ZeroVector;

	// 显式列布局货架的世界原点，局部 X 最小端、局部 Y 中心。
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	FVector ActorWorldLocation = FVector::ZeroVector;

	// 货架长度方向的世界 Yaw 角。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	float WorldYawDegrees = 0.0f;

	// 从 StartColumn 开始的完整排列层列布局；排除列仅供 Safe 定位，不生成货位或结构。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<FSWP_ShelfColumnLayout> ColumnLayouts;

	// 仅指定层的逻辑库位剔除项；不会拆分货架 Actor，仍可通过 Safe 接口查询理论位置。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<FSWP_ShelfSlotLevelExclusion> SlotLevelExclusions;

	// 本段包含的地图节点编码，供调试、人工删改和后续货位绑定使用。
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<int64> NodeCodes;

	// 本段是否使用了推断的列、层或间距。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	bool bHasInferredValues = false;

	// 分析阶段产生的中文告警。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TArray<FString> Warnings;
};

// 一个需要按点类型独立生成 Actor 的地图节点；该节点仍占用逻辑排中的列号。
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_AGVMapMappedNode
{
	GENERATED_BODY()

	// 是否在确认生成时创建该映射 Actor。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	bool bEnabled = true;

	// 节点所属地图 Code。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 MapCode = 0;

	// 原始 AGV 地图节点 Code。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int64 NodeCode = 0;

	// 原始 AGV 地图节点 category，用于查找 NodeCategoryActorClassMap。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 NodeCategory = 0;

	// 节点占用的逻辑排号。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 RowIndex = 1;

	// 节点占用的逻辑列号；该列不会生成货架货位。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 ColumnIndex = 1;

	// 第一层编号，供映射 Actor 的排除体积覆盖对应货架层。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 StartLevel = 1;

	// 需要覆盖的层数；密集模式取地图组层数，自定义模式取手动层数。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 LevelCount = 1;

	// 节点在最低层地图中的世界坐标，已经包含 BaseHeight。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	FVector WorldLocation = FVector::ZeroVector;

	// 所属货架物理段的世界 Yaw，用于让排除体积与货架方向一致。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	float WorldYawDegrees = 0.0f;
};

// AGV 地图货架分析统计和可人工确认的候选行集合。
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_AGVMapShelfAnalysisResult
{
	GENERATED_BODY()

	// 分析是否成功完成。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	bool bSuccess = false;

	// 选定的地图代码。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 MapCode = 0;

	// 参与分析的物理节点数；密集模式统计底图的全部启用节点，自定义区域模式统计筛选后的节点。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 FilteredNodeCount = 0;

	// 展开后的层位记录数量。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 CandidateSlotCount = 0;

	// 最终识别出的候选货架段数。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 ShelfRowCount = 0;

	// 最终识别出的独立映射节点数量。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	int32 MappedNodeCount = 0;

	// 自动推断的货位长度；单位为 Unreal 世界单位。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	float InferredSlotLength = 0.0f;

	// 自动推断的世界方向角。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	float InferredWorldYawDegrees = 0.0f;

	// 全局分析告警。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AGV货架生成")
	TArray<FString> Warnings;

	// 可编辑的候选货架段。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<FGSS_AGVMapShelfRow> Rows;

	// 可编辑的映射节点；禁用后不生成对应 Actor，但仍保留分析编号信息。
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AGV货架生成")
	TArray<FGSS_AGVMapMappedNode> MappedNodes;
};
