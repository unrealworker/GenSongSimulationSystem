#pragma once

#include "CoreMinimal.h"
#include "GSHttpRequestHandler.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSJsonFileLibrary.generated.h"

USTRUCT(BlueprintType)
struct FGSAddSimVehicleBody
{
	GENERATED_BODY()

	// 车型 ID；须存在于地图 typeagv
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Vehicle type id. Must exist in map typeagv."))
	int32 TypeId = 0;

	// 添加数量
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Number of vehicles to add."))
	int32 Count = 1;

	// 初始节点号；0 表示自动选取空闲缓存/充电/货位点
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Initial node id. 0 auto-selects an idle buffer, charger, or cargo node."))
	int32 CodeNode = 0;

	// 取货动作时间（秒），用于仿真推进
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Pickup action time in seconds."))
	int32 PickTime = 15;

	// 放货动作时间（秒）
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Putdown action time in seconds."))
	int32 PutTime = 15;

	// 自旋时间（秒）
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Spin time in seconds."))
	int32 SpinTime = 5;

	// 行走速度（毫米/秒）
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Travel speed in millimeters per second."))
	int32 Velocity = 700;

	// 可执行托盘类型列表
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (ToolTip = "Allowed pallet type list."))
	TArray<int32> Pallets;
};

USTRUCT(BlueprintType)
struct FGSAddSimTaskBody
{
	GENERATED_BODY()

	// 任务号；0 或未填时自动分配
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Task id. 0 auto-assigns."))
	int32 Id = 0;

	// 任务类型：1 缓存、2 取货、3 放货、4 充电、5 移动等
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Task type. 1 buffer, 2 pickup, 3 putdown, 4 charge, 5 move."))
	int32 TaskType = 2;

	// 任务点地图号；0 表示仅按 endCode 校验
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "End point map id. 0 validates only by endCode."))
	int32 EndMapId = 0;

	// 任务点/取货点节点号
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Task point or pickup point node id."))
	int32 EndCode = 0;

	// 下一段任务点地图号
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Next task point map id."))
	int32 NextMapId = 0;

	// 放货点节点号；取放货任务需填写
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Putdown point node id. Required for pickup-and-putdown tasks."))
	int32 NextCode = 0;

	// 任务点货叉层
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Fork level at the task point."))
	int32 EndLevel = 1;

	// 下一段货叉层
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Fork level at the next point."))
	int32 NextLevel = 1;

	// 指定车型/托盘类型；0 表示不限制
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Vehicle or pallet type. 0 means no restriction."))
	int32 AgvType = 0;

	// 优先级
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|AddSimTask", meta = (ToolTip = "Task priority."))
	int32 Priority = 1;
};

USTRUCT(BlueprintType)
struct FGSStartSimBody
{
	GENERATED_BODY()

	// 仿真倍速（影响取放货等待、行走折算）
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|StartSim", meta = (ToolTip = "Simulation speed rate."))
	double Rate = 1.0;

	// 仿真循环最小间隔（毫秒）
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|StartSim", meta = (ToolTip = "Minimum simulation loop interval in milliseconds."))
	int32 IntervalMs = 100;

	// 运行时长（分钟）；0 表示不自动停止
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|StartSim", meta = (ToolTip = "Run duration in minutes. 0 means no automatic stop."))
	int32 DurationMinutes = 0;

	// 是否发布监控
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|HTTP|StartSim", meta = (ToolTip = "Whether to publish monitor data."))
	bool bPublishMonitor = true;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSLoadJsonFileAsString : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSJsonFileOutputPin, const FString&, JsonString, const FText&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSJsonFileOutputPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSJsonFileOutputPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP", meta = (BlueprintInternalUseOnly = "true"))
	static UGSLoadJsonFileAsString* LoadJsonFileAsString(const FString& FilePath);

	virtual void Activate() override;

private:
	void BroadcastCompleted(const FString& JsonString);
	void BroadcastFailed(const FText& Error);

	FString SourceFilePath;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSJsonQueryLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Value By Key"))
	static void GetJsonValueByKey(const FString& JsonString, const FString& KeyPath, FString& Value, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Array By Key"))
	static void GetJsonArrayByKey(const FString& JsonString, const FString& KeyPath, TArray<FString>& Values, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "AGV Name To AGV Int"))
	static int32 AGVNameToAGVInt(const FString& AGVName);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "AGV Int To AGV Name"))
	static FString AGVIntToAGVName(int32 AGVInt);
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSAddSimVehicle : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSAddSimVehicleCompletedPin, const FString&, ResultContentAsString, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSAddSimVehicleFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSAddSimVehicleCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSAddSimVehicleFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP|AddSimVehicle", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post"))
	static UGSAddSimVehicle* AddSimVehicle(UObject* WorldContextObject, const FGSAddSimVehicleBody& Body, EGSHttpMethod Method = EGSHttpMethod::Post);

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FString& ResultContentAsString, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);
	static FString BuildTextBody(const FGSAddSimVehicleBody& Body);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FGSAddSimVehicleBody Body;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSUpdateMap : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSUpdateMapCompletedPin, const FString&, ResultContentAsString, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSUpdateMapFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSUpdateMapCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSUpdateMapFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP|UpdateMap", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post"))
	static UGSUpdateMap* UpdateMap(UObject* WorldContextObject, const FString& FilePath, EGSHttpMethod Method = EGSHttpMethod::Post);

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnJsonFileLoaded(const FString& JsonString, const FText& Error);

	UFUNCTION()
	void OnJsonFileFailed(const FString& JsonString, const FText& Error);

	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void StartHttpRequest(const FString& JsonString);
	void BroadcastCompleted(const FString& ResultContentAsString, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);
	static FString BuildHttpErrorText(const FGSHttpResponse& InResult);

	UPROPERTY()
	TObjectPtr<UGSLoadJsonFileAsString> LoadJsonFileAction;

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FString SourceFilePath;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSAddSimTask : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSAddSimTaskCompletedPin, const FString&, ResultContentAsString, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSAddSimTaskFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSAddSimTaskCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSAddSimTaskFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP|AddSimTask", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post"))
	static UGSAddSimTask* AddSimTask(UObject* WorldContextObject, const FGSAddSimTaskBody& Body, EGSHttpMethod Method = EGSHttpMethod::Post);

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FString& ResultContentAsString, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);
	static FString BuildTextBody(const FGSAddSimTaskBody& Body);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FGSAddSimTaskBody Body;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSStartSim : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSStartSimCompletedPin, const FString&, ResultContentAsString, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSStartSimFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSStartSimCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSStartSimFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP|StartSim", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post"))
	static UGSStartSim* StartSim(UObject* WorldContextObject, const FGSStartSimBody& Body, EGSHttpMethod Method = EGSHttpMethod::Post);

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FString& ResultContentAsString, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);
	static FString BuildTextBody(const FGSStartSimBody& Body);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FGSStartSimBody Body;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSStopSim : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSStopSimCompletedPin, const FString&, ResultContentAsString, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSStopSimFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSStopSimCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSStopSimFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP|StopSim", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post"))
	static UGSStopSim* StopSim(UObject* WorldContextObject, EGSHttpMethod Method = EGSHttpMethod::Post);

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FString& ResultContentAsString, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	EGSHttpMethod Method = EGSHttpMethod::Post;
	bool bFinished = false;
};
