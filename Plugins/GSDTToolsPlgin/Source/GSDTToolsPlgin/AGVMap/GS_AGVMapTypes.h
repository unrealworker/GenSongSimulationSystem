#pragma once

#include "CoreMinimal.h"
#include "GS_AGVMapTypes.generated.h"

USTRUCT(BlueprintType)
struct FMapNodeMesNode
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 z = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString zoneCode;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 storageType = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString UserCode;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString Row;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString Column;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString Level;
};

USTRUCT(BlueprintType)
struct FMapCarOffset
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 level = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 x = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 y = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 th = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 z = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 tasktype = 0;
};

USTRUCT(BlueprintType)
struct FMapAllowTakeGoods
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 typeagvid = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 allowtakegoods = 0;
};

USTRUCT(BlueprintType)
struct FMapPosOffset
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 carid = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapCarOffset> car_offsets;
};

USTRUCT(BlueprintType)
struct FMapNode
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 cell = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	bool stopEnable = true;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	bool enable = true;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 PrecisepositionDrive = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapNodeMesNode> mesNodes;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapAllowTakeGoods> allowtakegoods;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapPosOffset> posoffsets;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 standbytime = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 pickuptime = 15;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 unloadtime = 15;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString crossmapnodes;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FString> relatedcode;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString mesname;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString workareacode;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<int64> related;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString ShelfSize;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString CargoCoordinatesCode;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 IsMainTrackNode = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int64 code = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString region;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 category = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 x = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 y = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 z = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 floor = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString tagcode;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString chargestationno;
};

USTRUCT(BlueprintType)
struct FMapKeyValue
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString key;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString value;
};

USTRUCT(BlueprintType)
struct FMapLaserSetGroup
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 type = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapKeyValue> laserset;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapKeyValue> loadlaserset;
};

USTRUCT(BlueprintType)
struct FMapRelationProperty
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 typeagvid = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	bool isEffective = true;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 pass_enable = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 rotenable = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 endpointrotenable = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 rotdirection = 4;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	float beginth = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	float endth = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString safe_distance;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 cargoFlationHead = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 cargoFlationTail = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 cargoFlationLeft = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 cargoFlationRight = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 maxCargoHead = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 maxCargoTail = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 maxCargoLeft = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 maxCargoRight = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvFlationHead = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvFlationTail = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvFlationLeft = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvFlationRight = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FString> modes;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 obstacleNumber = 0;
};

USTRUCT(BlueprintType)
struct FMapControlPoint
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 x = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 y = 0;
};

USTRUCT(BlueprintType)
struct FMapRoad
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString correctionSpace;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 DetourLineWidthRight = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 DetourLineWidthLeft = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 limitSpeed = 1500;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 defaultSpeed = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 runtype = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 stoptype = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 PrecisepositionDrive = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 nav_type = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 GoodTh = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 NoGoodTh = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 GoodsMaxWidth = 10000;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 HeightLimit = 10000;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 lasershield = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapLaserSetGroup> lasersets;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 forkPhotoelectric = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 forkPhotoelectric_load = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 NavigatorDecelerationSwitch = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 sensorsGroupNo = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapRelationProperty> relationpropertys;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int64 code = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 startMapCode = 61;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 startFloor = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 endMapCode = 61;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 endFloor = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int64 startnode = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int64 endnode = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString region;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 type = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 category = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 xorigin = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 yorigin = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 radius = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	float startangle = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	float endangle = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 controlpointcnt = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapControlPoint> controlpoints;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 linedirection = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 distance = 0;
};

USTRUCT(BlueprintType)
struct FMapArea
{
	GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct FMapZone
{
	GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct FMapCargo
{
	GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct FMapData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapNode> nodes;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapRoad> roads;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapArea> mapareas;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapZone> zones;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapCargo> cargos;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 code = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString name;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 floor = 1;
};

USTRUCT(BlueprintType)
struct FCargoInfo
{
	GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct FSensorsGroup
{
	GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct FTypeAGV
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 id = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString name;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString model;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 size_l = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 size_w = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 size_h = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 head = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 tail = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 left = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 right = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 height = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 wheel = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 safe_distance = 1000;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 freePathEnable = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 LoadlayerNumber = 1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 appCallTaskVisualPickUpDistance = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 taskLevelJudge = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 forkLength = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvExpansionL = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvExpansionR = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvExpansionF = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 agvExpansionB = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 autoOnlineWidth = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 autoOnlineLength = 0;
};

USTRUCT(BlueprintType)
struct FTypePallet
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 id = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString name;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 length = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 width = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 height = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 palletExpansionL = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 palletExpansionW = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString cargoRatio;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 forkDistance = -1;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 maxLoadCapacity = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 maxStackHeight = 0;
};

USTRUCT(BlueprintType)
struct FMapCell
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 code = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString value;
};

USTRUCT(BlueprintType)
struct FCompleteMapData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	int32 warehousecode = 0;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapData> maps;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FCargoInfo> cargoInfos;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FSensorsGroup> sensorsGroups;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FTypeAGV> typeagv;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FTypePallet> typepallets;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	TArray<FMapCell> cells;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString version;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString mapeditorversion;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString bsplineversion;

	UPROPERTY(BlueprintReadWrite, Category = "AGVMap")
	FString releasetime;
};
