#pragma once
#include "CoreMinimal.h"
#include "GS_Enum.generated.h"

//编辑对象类型
UENUM(BlueprintType)
enum class EGSS_EditorActorType : uint8
{
	Buildings = 0 UMETA(DisplayName="建筑"),
	Agv = 1 UMETA(DisplayName="AGV"),
	FourWayAgv = 2 UMETA(DisplayName="穿梭车"),
	StackerCrane = 3 UMETA(DisplayName="堆垛机"),
	Rgv = 4 UMETA(DisplayName="RGV"),
	Conveyor = 5 UMETA(DisplayName="输送线"),
	Shelf = 6 UMETA(DisplayName="货架"),
	Package = 7 UMETA(DisplayName="货物"),
	Other = 8 UMETA(DisplayName="其他")
};

//监控模式类型
UENUM(BlueprintType)
enum class EGSS_MonitorModeType : uint8
{
	SS_Warehouse = 0 UMETA(DisplayName="立库"),
	Agv = 1 UMETA(DisplayName="AGV"),
	Mixture = 2 UMETA(DisplayName="立库+AGV")
};

// AGV 地图货架长度方向的来源。
UENUM(BlueprintType)
enum class EGSS_AGVShelfDirectionMode : uint8
{
	// 根据候选点最近邻分布自动推断。
	Auto = 0 UMETA(DisplayName="自动推断"),
	// 使用地图 Actor 本地 X 正方向，地图旋转后方向同步旋转。
	MapX = 1 UMETA(DisplayName="地图 X 轴"),
	// 使用地图 Actor 本地 Y 反方向，适配地图 JSON 与 UE5 坐标系手性差异。
	MapY = 2 UMETA(DisplayName="地图 Y 轴"),
	// 使用自定义世界 Yaw 角。
	CustomYaw = 3 UMETA(DisplayName="自定义角度")
};

// AGV 货架排号或列号的几何排序方向。
UENUM(BlueprintType)
enum class EGSS_AGVShelfIndexSortDirection : uint8
{
	// 沿投影坐标从小到大编号，保持默认行为。
	Forward = 0 UMETA(DisplayName="正向"),
	// 沿投影坐标从大到小编号。
	Reverse = 1 UMETA(DisplayName="反向")
};

// 多层 AGV 地图的 XY 对齐方式。
UENUM(BlueprintType)
enum class EGSS_AGVMapLayerAlignmentMode : uint8
{
	// 使用地图全部启用节点进行鲁棒点云位移配准，不按节点类别筛选。
	CargoPointRobust = 0 UMETA(DisplayName="启用点鲁棒对齐"),
	// 使用每层配置的手动 XY 位移，不执行自动配准。
	ManualOffset = 1 UMETA(DisplayName="手动位移"),
	// 使用配置的基础层节点和当前层节点作为对齐锚点。
	AnchorNode = 2 UMETA(DisplayName="节点锚点")
};
