#pragma once

#include "CoreMinimal.h"
#include "AGVMapManager.h"
#include "GSMQTTTypes.h"
#include "GSDispatchingRequests.h"
#include "Dom/JsonObject.h"
#include "GameFramework/Actor.h"
#include "GSDispatchingActor.generated.h"

class UGSMQTTSubsystem;

USTRUCT(BlueprintType)
struct FAgvSimulateData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 Id = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 X = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 Y = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 Th = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 Status = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 MapId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 TypeId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	int32 TaskId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	TArray<int32> Route;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	int32 RouteCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	int32 PlannedRouteCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	int32 SamePositionTicks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	int32 StoppedMilliseconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	bool bWaitingRoute = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	bool bTemporaryTask = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	FString DiagnosticReason;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	FString DiagnosticReasonChinese;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV|Diagnostic")
	FString WaitReason;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	bool bHasWorldTransform = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|Dispatching|AGV")
	FRotator WorldRotation = FRotator::ZeroRotator;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSDispatchingErrorPin, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSAgvSimulateDataReceivedPin, const TArray<FAgvSimulateData>&, DataList);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSDispatchingUpdateMapCompletedPin, const FString&, ResultContentAsString, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSDispatchingAddSimVehicleCompletedPin, const FGSAddSimVehicleData&, Data, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSDispatchingAddSimTaskCompletedPin, const FGSAddSimTaskData&, Data, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSDispatchingStartSimCompletedPin, const FGSStartSimData&, Data, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSDispatchingStopSimCompletedPin, const FGSStopSimData&, Data, const FString&, Error);

UCLASS(BlueprintType, Blueprintable)
class GSDTTOOLSPLGIN_API AGSDispatchingActor : public AActor
{
	GENERATED_BODY()

public:
	AGSDispatchingActor();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|Dispatching")
	TObjectPtr<AAGVMapManager> MapManager;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|Dispatching|Local")
	FGSDispatchingErrorPin OnDispatchingError;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|Dispatching|Local")
	FGSAgvSimulateDataReceivedPin OnAgvSimulateDataReceived;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Dispatching")
	void SetMapManager(AAGVMapManager* InMapManager);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleMQTTConnected();

	UFUNCTION()
	void HandleMQTTDisconnected(const FString& Reason);

	UFUNCTION()
	void HandleMQTTReconnecting(int32 Attempt, const FString& Reason);

	UFUNCTION()
	void HandleMQTTMessageReceived(const FGSMQTTMessage& Message);

	UFUNCTION()
	void HandleMQTTError(const FString& Error);

	bool TryParseAgvSimulateDataPayload(const FString& PayloadString, TArray<FAgvSimulateData>& OutDataList, FString& OutError) const;
	bool TryReadAgvSimulateDataObject(const TSharedPtr<FJsonObject>& JsonObject, FAgvSimulateData& OutData, FString& OutError) const;
	void ApplyWorldTransform(FAgvSimulateData& Data) const;
	void BindMQTTEvents();
	void UnbindMQTTEvents();

	UPROPERTY(Transient)
	TObjectPtr<UGSMQTTSubsystem> MQTTSubsystem;
};
