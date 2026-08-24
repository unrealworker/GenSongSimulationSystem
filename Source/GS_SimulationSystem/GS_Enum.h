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
