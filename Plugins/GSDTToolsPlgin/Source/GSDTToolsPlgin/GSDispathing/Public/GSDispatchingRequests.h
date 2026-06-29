#pragma once

#include "CoreMinimal.h"
#include "GSHttpRequestHandler.h"
#include "GSJsonFileLibrary.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "GSDispatchingRequests.generated.h"

USTRUCT(BlueprintType)
struct FGSAddSimVehicleBody
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Vehicle type id. Must exist in map typeagv."))
	int32 TypeId = 2;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Number of vehicles to add."))
	int32 Count = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Initial node id. 0 auto-selects an idle buffer, charger, or cargo node."))
	int32 CodeNode = 0;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Pickup action time in seconds."))
	int32 PickTime = 10;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Putdown action time in seconds."))
	int32 PutTime = 10;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Spin time in seconds."))
	int32 SpinTime = 3;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Travel speed in millimeters per second."))
	int32 Velocity = 800;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (ToolTip = "Allowed pallet type list."))
	TArray<int32> Pallets{1, 2, 3};;
};

USTRUCT(BlueprintType)
struct FGSAddSimVehicleData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimVehicle")
	TArray<int32> VehicleIds;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimVehicle")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimVehicle")
	bool bRunning = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimVehicle")
	int32 VehicleCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimVehicle")
	FString Message;
};

USTRUCT(BlueprintType)
struct FGSAddSimTaskBody
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Task id. 0 auto-assigns."))
	int32 Id = 0;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Task type. 1 buffer, 2 pickup, 3 putdown, 4 charge, 5 move."))
	int32 TaskType = 2;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "End point map id. 0 validates only by endCode."))
	int32 EndMapId = 2;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Task point or pickup point node id."))
	int32 EndCode = 1939;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Next task point map id."))
	int32 NextMapId = 2;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Putdown point node id. Required for pickup-and-putdown tasks."))
	int32 NextCode = 1906;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Fork level at the task point."))
	int32 EndLevel = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Fork level at the next point."))
	int32 NextLevel = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Vehicle or pallet type. 0 means no restriction."))
	int32 AgvType = 1;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (ToolTip = "Task priority."))
	int32 Priority = 5;
};

USTRUCT(BlueprintType)
struct FGSAddSimTaskData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimTask")
	int32 TaskId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimTask")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimTask")
	bool bRunning = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimTask")
	int32 TaskCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AddSimTask")
	FString Message;
};

USTRUCT(BlueprintType)
struct FGSRemoveSimTaskBody
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|RemoveSimTask", meta = (ToolTip = "Task ids to remove. Ignored when removeAll is true."))
	TArray<int32> TaskIds;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|RemoveSimTask", meta = (ToolTip = "Remove all simulation tasks and ignore taskIds."))
	bool bRemoveAll = false;
};

USTRUCT(BlueprintType)
struct FGSRemoveSimTaskData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimTask")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimTask")
	FString Message;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimTask")
	TArray<int32> RemovedIds;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimTask")
	TArray<int32> NotFoundIds;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimTask")
	bool bRunning = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimTask")
	int32 VehicleCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimTask")
	int32 TaskCount = 0;
};

USTRUCT(BlueprintType)
struct FGSRemoveSimVehicleBody
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|RemoveSimVehicle", meta = (ToolTip = "Vehicle ids to remove. Ignored when removeAll is true."))
	TArray<int32> VehicleIds;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|RemoveSimVehicle", meta = (ToolTip = "Remove all simulation vehicles and ignore vehicleIds."))
	bool bRemoveAll = false;
};

USTRUCT(BlueprintType)
struct FGSRemoveSimVehicleData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimVehicle")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimVehicle")
	FString Message;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimVehicle")
	TArray<int32> RemovedIds;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimVehicle")
	TArray<int32> NotFoundIds;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimVehicle")
	bool bRunning = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimVehicle")
	int32 VehicleCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|RemoveSimVehicle")
	int32 TaskCount = 0;
};

USTRUCT(BlueprintType)
struct FGSResetSimData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|ResetSim")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|ResetSim")
	FString Message;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|ResetSim")
	bool bWasRunning = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|ResetSim")
	int32 VehicleCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|ResetSim")
	int32 TaskCount = 0;
};

USTRUCT(BlueprintType)
struct FGSStartSimBody
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|StartSim", meta = (ToolTip = "Simulation speed rate."))
	double Rate = 1.0;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|StartSim", meta = (ToolTip = "Minimum simulation loop interval in milliseconds."))
	int32 IntervalMs = 100;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|StartSim", meta = (ToolTip = "Run duration in minutes. 0 means no automatic stop."))
	int32 DurationMinutes = 0;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "GSDT Tools|Dispatching|StartSim", meta = (ToolTip = "Whether to publish monitor data."))
	bool bPublishMonitor = true;
};

USTRUCT(BlueprintType)
struct FGSStartSimData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StartSim")
	int32 VehicleCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StartSim")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StartSim")
	int32 TaskCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StartSim")
	double Rate = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StartSim")
	int32 IntervalMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StartSim")
	FString Message;
};

USTRUCT(BlueprintType)
struct FGSStopSimData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StopSim")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|StopSim")
	FString Message;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSAddSimVehicle : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSAddSimVehicleCompletedPin, const FGSAddSimVehicleData&, Data, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSAddSimVehicleFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSAddSimVehicleCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSAddSimVehicleFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|AddSimVehicle", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post", CPP_Default_Url = "http://127.0.0.1:5001/AddSimVehicle"))
	static UGSAddSimVehicle* AddSimVehicle(UObject* WorldContextObject, const FGSAddSimVehicleBody& Body, EGSHttpMethod Method = EGSHttpMethod::Post, FString Url = TEXT("http://127.0.0.1:5001/AddSimVehicle"));

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FGSAddSimVehicleData& Data, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);
	static FString BuildTextBody(const FGSAddSimVehicleBody& Body);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FGSAddSimVehicleBody Body;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	FString Url;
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

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|UpdateMap", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post", CPP_Default_Url = "http://127.0.0.1:5001/postmapandagvtype"))
	static UGSUpdateMap* UpdateMap(UObject* WorldContextObject, const FString& FilePath, EGSHttpMethod Method = EGSHttpMethod::Post, FString Url = TEXT("http://127.0.0.1:5001/postmapandagvtype"));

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

	UPROPERTY()
	TObjectPtr<UGSLoadJsonFileAsString> LoadJsonFileAction;

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FString SourceFilePath;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	FString Url;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSAddSimTask : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSAddSimTaskCompletedPin, const FGSAddSimTaskData&, Data, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSAddSimTaskFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSAddSimTaskCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSAddSimTaskFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|AddSimTask", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post", CPP_Default_Url = "http://127.0.0.1:5001/AddSimTask"))
	static UGSAddSimTask* AddSimTask(UObject* WorldContextObject, const FGSAddSimTaskBody& Body, EGSHttpMethod Method = EGSHttpMethod::Post, FString Url = TEXT("http://127.0.0.1:5001/AddSimTask"));

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FGSAddSimTaskData& Data, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);
	static FString BuildTextBody(const FGSAddSimTaskBody& Body);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FGSAddSimTaskBody Body;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	FString Url;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSStartSim : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSStartSimCompletedPin, const FGSStartSimData&, Data, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSStartSimFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSStartSimCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSStartSimFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|StartSim", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post", CPP_Default_Url = "http://127.0.0.1:5001/StartSim"))
	static UGSStartSim* StartSim(UObject* WorldContextObject, const FGSStartSimBody& Body, EGSHttpMethod Method = EGSHttpMethod::Post, FString Url = TEXT("http://127.0.0.1:5001/StartSim"));

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FGSStartSimData& Data, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);
	static FString BuildTextBody(const FGSStartSimBody& Body);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FGSStartSimBody Body;
	EGSHttpMethod Method = EGSHttpMethod::Post;
	FString Url;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSStopSim : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSStopSimCompletedPin, const FGSStopSimData&, Data, const FString&, Error);
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSStopSimFailedPin, const FString&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSStopSimCompletedPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSStopSimFailedPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|StopSim", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", CPP_Default_Method = "Post", CPP_Default_Url = "http://127.0.0.1:5001/StopSim"))
	static UGSStopSim* StopSim(UObject* WorldContextObject, EGSHttpMethod Method = EGSHttpMethod::Post, FString Url = TEXT("http://127.0.0.1:5001/StopSim"));

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	void BroadcastCompleted(const FGSStopSimData& Data, const FString& Error = FString());
	void BroadcastFailed(const FString& Error);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	EGSHttpMethod Method = EGSHttpMethod::Post;
	FString Url;
	bool bFinished = false;
};
