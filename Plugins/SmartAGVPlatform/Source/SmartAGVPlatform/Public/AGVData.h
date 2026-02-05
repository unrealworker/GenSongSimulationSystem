// Fill out your copyright notice in the Description page of Project Settings.

#pragma once
#include "CoreMinimal.h"
#include "AGVData.generated.h"

/**
 * 车辆状态信息结构体
 * 包含车辆的各种运行状态、位置、路径等信息
 */
USTRUCT(BlueprintType)
struct FStr_AGVInfo
{
    GENERATED_BODY()

    // 车辆号
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    int32 CarrierId = 0;

    // 车辆类别
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    int32 CarrierType = 0;

    // 车辆模式
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    int32 ControlMode = 0;

    // 路径状态
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    int32 RouteStatus = 0;

    // 路径参数1
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    int64 RouteValue1 = 0;

    // 路径参数2
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    int64 RouteValue2 = 0;

    // 当前地图号
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    int32 MapId = 0;

    // 当前的X坐标值
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Location")
    float Location_X = 0;

    // 当前的Y坐标值
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Location")
    float Location_Y = 0;

    // 当前的Z坐标值
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Location")
    float Location_Z = 0;

    // 小车车头方向与X轴夹角，角度*100
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    float Attitude = 0;

    // 当前电量
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Power")
    float Power = 0;

    // 预警电量
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Power")
    float WarningPower = 0;

    // 小车自身状态
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    int32 CarrierStatus = 0;

    // 小车系统状态
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    int32 CarrierSystemStatus = 0;

    // 小车阻塞值，通常是车号
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    int32 CarrierSystemBlockParameter = 0;

    // 车辆实际待行驶路径长度
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Route")
    int32 Length = 0;

    // 车辆实际待行驶路径编号
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Route")
    TArray<FString> Numbers;

    // 调度下发待行驶路径长度
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Route")
    int32 RouteLength = 0;

    // 调度下发待行驶路径编号
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Route")
    TArray<FString> RouteNumbers;

    // 调度下发全局行驶路径长度
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Route")
    int32 FullRouteLength = 0;

    // 调度下发全局行驶路径编号
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Route")
    TArray<FString> FullRouteNumbers;

    // 小车故障总数
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Error")
    int32 ErrorNum = 0;

    // 小车故障编号列表
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Error")
    TArray<int32> ErrorNo;

    // 车辆速度，单位(厘米，其他单位自行转换)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info")
    float Speed = 0;

    // 1.故障态 2.充电态 3.工作态 4.空闲态 5.离线态 6.警告态 7.提示态 (6，7目前不存在值)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    int32 HUDStatus = 0;
    
    //任务起点货位编号，"01-006-002"
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    FString StartStorageCode = "";
    
    //任务终点货位编号，"01-006-001"
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    FString EndStorageCode = "";
    
    //任务起点，11922
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    FString TaskStartPoint = "";
    
    //任务终点，11923
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Status")
    FString TaskEndPoint = "";
    
    // agv操作类型(1-空车移动，2-取货任务，3-放货任务，4-充电任务，5-载货移动)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrier Info|Error")
    int32 TaskOperation = 0;
};