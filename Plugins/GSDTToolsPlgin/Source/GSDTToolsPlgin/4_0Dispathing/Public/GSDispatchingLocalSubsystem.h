#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Containers/Queue.h"
#include "Containers/Ticker.h"
#include "GSDispatchingActor.h"
#include "Dom/JsonObject.h"
#include "HAL/CriticalSection.h"
#include "HAL/ThreadSafeBool.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/Function.h"
#include "GSDispatchingLocalSubsystem.generated.h"

UCLASS(BlueprintType)
class GSDTTOOLSPLGIN_API UGSDispatchingLocalSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|Dispatching|Local")
	FGSDispatchingErrorPin OnDispatchingError;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|Dispatching|Local")
	FGSAgvSimulateDataReceivedPin OnAgvSimulateDataReceived;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool InitializeLocalDispatch(FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	void SetMapManager(AAGVMapManager* InMapManager);

	bool UpdateMapFileAsync(const FString& FilePath, TFunction<void(bool bSuccess, const FString& ResultContentAsString, const FString& Error)> Completion, FString& Error);
	bool AddSimVehicleLocalAsync(const FGSAddSimVehicleBody& Body, TFunction<void(bool bSuccess, const FGSAddSimVehicleData& Data, const FString& Error)> Completion, FString& Error);
	bool AddSimTaskLocalAsync(const FGSAddSimTaskBody& Body, TFunction<void(bool bSuccess, const FGSAddSimTaskData& Data, const FString& Error)> Completion, FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool AddSimVehicleLocal(const FGSAddSimVehicleBody& Body, FGSAddSimVehicleData& Data, FString& ResultContentAsString, FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool AddSimTaskLocal(const FGSAddSimTaskBody& Body, FGSAddSimTaskData& Data, FString& ResultContentAsString, FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool RemoveSimTaskLocal(const FGSRemoveSimTaskBody& Body, FGSRemoveSimTaskData& Data, FString& ResultContentAsString, FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool RemoveSimVehicleLocal(const FGSRemoveSimVehicleBody& Body, FGSRemoveSimVehicleData& Data, FString& ResultContentAsString, FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool ResetSimLocal(FGSResetSimData& Data, FString& ResultContentAsString, FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool StartSimLocal(const FGSStartSimBody& Body, FGSStartSimData& Data, FString& ResultContentAsString, FString& Error);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local")
	bool StopSimLocal(FGSStopSimData& Data, FString& ResultContentAsString, FString& Error);

	virtual void Deinitialize() override;

private:
	struct FWorkerResponse
	{
		bool bSuccess = false;
		FString Payload;
		FString Error;
	};

	struct FPendingAsyncWorkerResponse
	{
		TFunction<void(const FWorkerResponse&)> Completion;
		double DeadlineSeconds = 0.0;
		FString Command;
	};

	struct FQueuedWorkerCommand
	{
		int32 RequestId = 0;
		FString Command;
		FString RequestJson;
	};

	bool EnsureLoaded(FString& Error);
	bool StartWorker(FString& Error);
	void StopWorker();
	bool ConnectWorkerPipes(const FString& InputPipeName, const FString& OutputPipeName, FString& Error);
	bool InvokeWorkerCommand(const FString& Command, const FString& RequestJson, FString& ResultContentAsString, FString& Error);
	bool InvokeWorkerCommandAsync(const FString& Command, const FString& RequestJson, TFunction<void(const FWorkerResponse&)> Completion, FString& Error);
	bool SendWorkerCommand(int32 RequestId, const FString& Command, const FString& RequestJson, FString& Error);
	void QueueWorkerCommandForSend(int32 RequestId, const FString& Command, const FString& RequestJson);
	void WorkerSendLoop();
	void StopWorkerSendTask();
	void StartWorkerReader();
	void StopWorkerReader();
	void WorkerReaderLoop(void* PipeHandle);
	bool ReadWorkerMessageBlocking(void* PipeHandle, FString& OutMessage, FString& OutError) const;
	bool PumpWorkerOutput();
	bool HandleWorkerProtocolMessage(const FString& Json);
	bool PollWorker(float DeltaTime);
	void FailPendingAsyncResponse(int32 RequestId, const FString& Error);
	void FailPendingAsyncResponses(const FString& Error);
	bool TryParseAgvSimulateDataPayload(const FString& PayloadString, TArray<FAgvSimulateData>& OutDataList, FString& OutError) const;
	bool TryReadAgvSimulateDataObject(const TSharedPtr<FJsonObject>& JsonObject, FAgvSimulateData& OutData, FString& OutError) const;
	void ApplyWorldTransform(FAgvSimulateData& Data) const;
	void BroadcastAgvStatusPayload(const FString& Payload);

	static FString BuildAddSimVehicleJson(const FGSAddSimVehicleBody& Body);
	static FString BuildAddSimTaskJson(const FGSAddSimTaskBody& Body);
	static FString BuildRemoveSimTaskJson(const FGSRemoveSimTaskBody& Body);
	static FString BuildRemoveSimVehicleJson(const FGSRemoveSimVehicleBody& Body);
	static FString BuildStartSimJson(const FGSStartSimBody& Body);
	static bool TryReadCommonResponse(const FString& ResultContent, bool& bOutSuccess, FString& OutMessage, FString& OutError);
	static bool TryReadAddSimVehicleData(const FString& ResultContent, FGSAddSimVehicleData& OutData, FString& OutError);
	static bool TryReadAddSimTaskData(const FString& ResultContent, FGSAddSimTaskData& OutData, FString& OutError);
	static bool TryReadRemoveSimTaskData(const FString& ResultContent, FGSRemoveSimTaskData& OutData, FString& OutError);
	static bool TryReadRemoveSimVehicleData(const FString& ResultContent, FGSRemoveSimVehicleData& OutData, FString& OutError);
	static bool TryReadResetSimData(const FString& ResultContent, FGSResetSimData& OutData, FString& OutError);
	static bool TryReadStartSimData(const FString& ResultContent, FGSStartSimData& OutData, FString& OutError);
	static bool TryReadStopSimData(const FString& ResultContent, FGSStopSimData& OutData, FString& OutError);
	static bool TryReadJsonObject(const FString& Json, TSharedPtr<FJsonObject>& OutObject, FString& OutError);
	static FString GetWorkerExecutablePath();

	UPROPERTY(Transient)
	TObjectPtr<AAGVMapManager> MapManager;

	FProcHandle WorkerProcess;
	void* WorkerInputPipeHandle = nullptr;
	void* WorkerOutputPipeHandle = nullptr;
	int32 NextRequestId = 1;
	TMap<int32, FWorkerResponse> PendingResponses;
	TMap<int32, FPendingAsyncWorkerResponse> PendingAsyncResponses;
	TQueue<FQueuedWorkerCommand, EQueueMode::Mpsc> WorkerSendQueue;
	FCriticalSection WorkerResponseMutex;
	FCriticalSection WorkerSendMutex;
	FCriticalSection WorkerSendStateMutex;
	FTSTicker::FDelegateHandle WorkerPollTickerHandle;
	TFuture<void> WorkerSendTask;
	TFuture<void> WorkerReaderTask;
	FThreadSafeBool bWorkerSendStopping = false;
	FThreadSafeBool bWorkerReaderStopping = false;
	bool bWorkerSendTaskActive = false;

	bool bLoaded = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FGSDispatchUpdateMapFileOutputPin, bool, bSuccess, const FString&, ResultContentAsString, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSDispatchAddSimVehicleLocalOutputPin, const FGSAddSimVehicleData&, Data, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSDispatchAddSimTaskLocalOutputPin, const FGSAddSimTaskData&, Data, const FString&, Error);

UCLASS()
class GSDTTOOLSPLGIN_API UGSUpdateDispatchMapFromFileAsync : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FGSDispatchUpdateMapFileOutputPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSDispatchUpdateMapFileOutputPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Update Map From File Async"))
	static UGSUpdateDispatchMapFromFileAsync* UpdateMapFromFileAsync(UObject* WorldContextObject, UGSDispatchingLocalSubsystem* Target, const FString& FilePath);

	virtual void Activate() override;

private:
	void Finish(bool bSuccess, const FString& ResultContentAsString, const FString& Error);
	bool HandleTimeout(float DeltaTime);
	UGSDispatchingLocalSubsystem* ResolveTarget() const;

	UPROPERTY()
	TObjectPtr<UObject> WorldContextObject;

	UPROPERTY()
	TObjectPtr<UGSDispatchingLocalSubsystem> TargetSubsystem;

	FString SourceFilePath;
	FTSTicker::FDelegateHandle TimeoutTickerHandle;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSAddSimVehicleLocalAsync : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FGSDispatchAddSimVehicleLocalOutputPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSDispatchAddSimVehicleLocalOutputPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Add Sim Vehicle Local Async"))
	static UGSAddSimVehicleLocalAsync* AddSimVehicleLocalAsync(UObject* WorldContextObject, UGSDispatchingLocalSubsystem* Target, const FGSAddSimVehicleBody& Body);

	virtual void Activate() override;

private:
	void Finish(bool bSuccess, const FGSAddSimVehicleData& Data, const FString& Error);
	bool HandleTimeout(float DeltaTime);
	UGSDispatchingLocalSubsystem* ResolveTarget() const;

	UPROPERTY()
	TObjectPtr<UObject> WorldContextObject;

	UPROPERTY()
	TObjectPtr<UGSDispatchingLocalSubsystem> TargetSubsystem;

	FGSAddSimVehicleBody Body;
	FTSTicker::FDelegateHandle TimeoutTickerHandle;
	bool bFinished = false;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSAddSimTaskLocalAsync : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FGSDispatchAddSimTaskLocalOutputPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSDispatchAddSimTaskLocalOutputPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching|Local", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Add Sim Task Local Async"))
	static UGSAddSimTaskLocalAsync* AddSimTaskLocalAsync(UObject* WorldContextObject, UGSDispatchingLocalSubsystem* Target, const FGSAddSimTaskBody& Body);

	virtual void Activate() override;

private:
	void Finish(bool bSuccess, const FGSAddSimTaskData& Data, const FString& Error);
	bool HandleTimeout(float DeltaTime);
	UGSDispatchingLocalSubsystem* ResolveTarget() const;

	UPROPERTY()
	TObjectPtr<UObject> WorldContextObject;

	UPROPERTY()
	TObjectPtr<UGSDispatchingLocalSubsystem> TargetSubsystem;

	FGSAddSimTaskBody Body;
	FTSTicker::FDelegateHandle TimeoutTickerHandle;
	bool bFinished = false;
};
