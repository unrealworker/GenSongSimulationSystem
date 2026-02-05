// Fill out your copyright notice in the Description page of Project Settings.

#pragma once
#include "CoreMinimal.h"
#include "DataProtocol.generated.h"

UENUM(BlueprintType)
enum class ESWP_ShelfType : uint8 // 货架的类型
{
	Normal UMETA(DisplayName = "Normal"), // 常规
	AGV UMETA(DisplayName = "AGV"), // AGV货架
	FourDirCar UMETA(DisplayName = "FourDirCar"), // 四向车货架
	CarLine UMETA(DisplayName = "CarLine") // 四向车轨道（空货架）
};

UENUM(BlueprintType)
enum class ESWP_ProjectType : uint8 // 项目的类型
{
	Ware UMETA(DisplayName = "ware"), // 立体库项目
	AGV UMETA(DisplayName = "AGV"), // AGV项目
	Ware_AGV UMETA(DisplayName = "mix"), // 混合项目
};

//设备状态类型
UENUM(BlueprintType)
enum class ESWP_DeviceActionStateCode : uint8
{
	InPreparation = 0					UMETA(DisplayName="待命准备中"),
	WaitingWithOutGoods = 2				UMETA(DisplayName="无货待命"),
	WalkingWithOutGoods = 3				UMETA(DisplayName="无货行走"),
	RequestPick = 4						UMETA(DisplayName="请求取货"),
	Picking = 5							UMETA(DisplayName="取货中"),
	PickComplete = 6					UMETA(DisplayName="取货完成"),
	WaitingWithGoods = 7				UMETA(DisplayName="有货待命"),
	WalkingWithGoods = 8				UMETA(DisplayName="有货行走"),
	RequestPut = 9						UMETA(DisplayName="请求允许放货"),
	Putting = 10						UMETA(DisplayName="放货中"),
	PutComplete = 11					UMETA(DisplayName="放货完成"),
	TaskComplete = 12					UMETA(DisplayName="任务完成"),

	WaitConvPickRecive = 40				UMETA(DisplayName="等待输送线取货回复"),
	WaitConvPutRecive = 41				UMETA(DisplayName="等待输送线放货回复"),
	NoGoodsAlarm = 42					UMETA(DisplayName="无货报警"),
	HaveGoodsAlarm = 43					UMETA(DisplayName="有货报警"),

	Suspending = 50						UMETA(DisplayName="任务暂停中"),
	Suspended = 51						UMETA(DisplayName="任务被暂停设备已停止动作"),
	RebootSuspended = 52				UMETA(DisplayName="开机重启有未完成任务"),

	GotoChargingStation = 60			UMETA(DisplayName="前往充电站"),
	Charging = 61						UMETA(DisplayName="充电中"),
	AllowTakeBettery = 62				UMETA(DisplayName="允许取电池"),
	AllowReplaceBettery = 63			UMETA(DisplayName="允许换电池"),
	TemperatureMeasurement = 64			UMETA(DisplayName="测温"),
	Rotate = 65							UMETA(DisplayName="旋转")
};

//任务方向类型
UENUM(BlueprintType)
enum class ESWP_TaskDirectionType : uint8
{
	Moving = 0				UMETA(DisplayName="移动"),
	EnterWarehouse = 1		UMETA(DisplayName="入库"),
	LeaveWarehouse = 2		UMETA(DisplayName="出库"),
	ChangePlace = 3			UMETA(DisplayName="移库"),
	ReturnPlace = 4			UMETA(DisplayName="回库")
};

//驱动设备类型
UENUM(BlueprintType)
enum class ESWP_DeviceObjType : uint8
{
	Null = 0				UMETA(DisplayName="无"),
	StackerCrane = 1		UMETA(DisplayName="堆垛机"),
	RGV = 2					UMETA(DisplayName="RGV"),
	Conveyor = 3			UMETA(DisplayName="输送线"),
	FourDirectionCar = 4	UMETA(DisplayName="四向车")
};

/*        ************************** 各结构体类型*********************************   */

//代表托盘行列排的结构体
USTRUCT(BlueprintType)
struct FSWP_Str_Line_Col_High
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Line/Col/High")
	int32 Line = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Line/Col/High")
	int32 Col = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Line/Col/High")
	int32 High = 1;
};

//WCS的实时数据类型
USTRUCT(BlueprintType)
struct FSWP_Str_WcsInfo
{
	GENERATED_BODY()

	// 任务号 000000000000001
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString TaskCode;
	// 当前设备编号，堆垛机1001 输送线2222
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString CurrentDeviceName;
	// 任务正在执行设备类型  1 堆垛机 2 RGV 3  输送线 4 四向车
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString CurrentDeviceType;
	// 主任务当前执行位置(如:01-02-001) 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString CurrentUserCode;
	// 任务方向 0移动 1入库 2出库 3移库 4回库
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString TaskDirection;
	// 任务起点
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString StartCode;
	// 任务终点 02-05-005  01-05-005
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString EndCode;
	// 当前执行设备的业务状态码
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WCS Code")
	FString CurrentDeviceActionStateCode;

	/*     [Description("待命准备中")] InPreparation = 0,
	 [Description("无货待命")] WaitingWithOutGoods = 2,
	 [Description("无货行走")] WalkingWithOutGoods = 3,
	 [Description("请求取货")] RequestPick = 4,
	 [Description("取货中")] Picking = 5,
	 [Description("取货完成")] PickComplete = 6,
	 [Description("有货待命")] WaitingWithGoods = 7,
	 [Description("有货行走")] WalkingWithGoods = 8,
	 [Description("请求允许放货")] RequestPut = 9,
	 [Description("放货中")] Putting = 10,
	 [Description("放货完成")] PutComplete = 11,
	 [Description("任务完成")] TaskComplete = 12,
	 [Description("等待输送线取货回复")] WaitConvPickRecive = 40,
	 [Description("等待输送线放货回复")] WaitConvPutRecive = 41,
	 [Description("无货报警")] NoGoodsAlarm = 42,
	 [Description("有货报警")] HaveGoodsAlarm = 43,

	 [Description("任务暂停中")] Suspending = 50,
	 [Description("任务被暂停设备已停止动作")] Suspended = 51,
	 [Description("开机重启有未完成任务")] RebootSuspended = 52,
	 [Description("前往充电站")] GotoChargingStation = 60,
	 [Description("充电中")] Charging = 61,
	 [Description("允许取电池")] AllowTakeBettery = 62,
	 [Description("允许换电池")] AllowReplaceBettery = 63,
	 [Description("测温")] TemperatureMeasurement = 64,
	 [Description("旋转")] Rotate = 65,*/
};