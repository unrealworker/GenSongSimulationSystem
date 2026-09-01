#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "RGV/RGVTrackPathComponent.h"
#include "Shelf/SWP_ShelfByColumnLayout.h"
#include "GS_Enum.h"
#include "../../Plugins/SmartAGVPlatform/Source/SmartAGVPlatform/Public/WarehouseMapGeneration/SmartAGVMapShelfTypes.h"
#include "GS_Struct_ActorEditorParam.generated.h"

class ASWP_ShelfBase;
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

//密集库生成器参数结构
USTRUCT(BlueprintType)
struct GS_SIMULATIONSYSTEM_API FGSS_DenseWarehouseShelfGenerator_ParamInfo : public FGSS_EditorParamBaseInfo
{
	GENERATED_BODY()
	FGSS_DenseWarehouseShelfGenerator_ParamInfo()
	{
		PropertyNameMap.Add(TEXT("BindMapCode_ReadOnly"), TEXT("绑定地图"));
		PropertyNameMap.Add(TEXT("ShelfDirection"), TEXT("货架方向"));
		PropertyNameMap.Add(TEXT("RowSortDirection"), TEXT("排顺序"));
		PropertyNameMap.Add(TEXT("ColumnSortDirection"), TEXT("列顺序"));
		PropertyNameMap.Add(TEXT("StartRow"), TEXT("起始排号"));
		PropertyNameMap.Add(TEXT("StartColumn"), TEXT("起始列号"));
		PropertyNameMap.Add(TEXT("StartLevel"), TEXT("起始层号"));
		PropertyNameMap.Add(TEXT("ShelfWidth"), TEXT("货位深度"));
		PropertyNameMap.Add(TEXT("LevelHeight"), TEXT("货位高度"));
		PropertyNameMap.Add(TEXT("LayerCount"), TEXT("货架层数"));
		PropertyNameMap.Add(TEXT("MapCodeArray"), TEXT("每层地图编号"));
		
		PropertyNameMap.Add(TEXT("DenseShelfTitleDisplaySide"), TEXT("标牌生成类型"));
		PropertyNameMap.Add(TEXT("DenseShelfFootDisplaySide"), TEXT("货架支脚类型"));
		PropertyNameMap.Add(TEXT("FootHeight"), TEXT("支脚高度"));
	}
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FString BindMapCode_ReadOnly = TEXT("无");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	EGSS_AGVShelfDirectionMode ShelfDirection = EGSS_AGVShelfDirectionMode::Auto;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	EGSS_AGVShelfIndexSortDirection RowSortDirection = EGSS_AGVShelfIndexSortDirection::Forward;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	EGSS_AGVShelfIndexSortDirection ColumnSortDirection = EGSS_AGVShelfIndexSortDirection::Forward;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 StartRow = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 StartColumn = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 StartLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float ShelfWidth = 107.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float LevelHeight = 200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	int32 LayerCount = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	TArray<int32> MapCodeArray;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	FName GroupTitleName = TEXT("外观配置");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	ESWP_ShelfTitleDisplaySide DenseShelfTitleDisplaySide = ESWP_ShelfTitleDisplaySide::Both;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	ESWP_ShelfFootDisplaySide DenseShelfFootDisplaySide = ESWP_ShelfFootDisplaySide::Bottom;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSS_ActorEditorParam")
	float FootHeight = 100.0f;
	
};
