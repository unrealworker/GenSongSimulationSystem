#include "GSDispatchingActor.h"

#include "GSMQTTSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const TCHAR* AgvStatusTopic = TEXT("GS/Dispatch/agvStsPy");

	bool ReadRequiredInteger(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, int32& OutValue, FString& OutError)
	{
		if (!JsonObject.IsValid() || !JsonObject->HasTypedField<EJson::Number>(FieldName))
		{
			OutError = FString::Printf(TEXT("Missing or invalid integer field: %s"), FieldName);
			return false;
		}

		OutValue = JsonObject->GetIntegerField(FieldName);
		return true;
	}
}

AGSDispatchingActor::AGSDispatchingActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AGSDispatchingActor::BeginPlay()
{
	Super::BeginPlay();

	UGameInstance* GameInstance = GetGameInstance();
	if (!GameInstance)
	{
		const FString Error = TEXT("GSDT dispatching actor failed to get GameInstance.");
		UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
		OnDispatchingError.Broadcast(Error);
		return;
	}

	MQTTSubsystem = GameInstance->GetSubsystem<UGSMQTTSubsystem>();
	if (!MQTTSubsystem)
	{
		const FString Error = TEXT("GSDT dispatching actor failed to get GSMQTTSubsystem.");
		UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
		OnDispatchingError.Broadcast(Error);
		return;
	}

	BindMQTTEvents();

	FGSMQTTConnectionOptions Options;
	if (!MQTTSubsystem->ConnectMQTT(Options))
	{
		const FString Error = TEXT("GSDT dispatching actor failed to start MQTT connection.");
		UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
		OnDispatchingError.Broadcast(Error);
	}
}

void AGSDispatchingActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindMQTTEvents();
	Super::EndPlay(EndPlayReason);
}

void AGSDispatchingActor::SetMapManager(AAGVMapManager* InMapManager)
{
	MapManager = InMapManager;
}

void AGSDispatchingActor::HandleMQTTConnected()
{
	UE_LOG(LogTemp, Log, TEXT("GSDT dispatching MQTT connected."));
	if (MQTTSubsystem && !MQTTSubsystem->SubscribeMQTT(AgvStatusTopic, EGSMQTTQoS::AtMostOnce))
	{
		const FString Error = FString::Printf(TEXT("GSDT dispatching failed to subscribe MQTT topic: %s"), AgvStatusTopic);
		UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
		OnDispatchingError.Broadcast(Error);
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("GSDT dispatching subscribed MQTT topic: %s"), AgvStatusTopic);
	}
}

void AGSDispatchingActor::HandleMQTTDisconnected(const FString& Reason)
{
	UE_LOG(LogTemp, Warning, TEXT("GSDT dispatching MQTT disconnected: %s"), *Reason);
}

void AGSDispatchingActor::HandleMQTTReconnecting(int32 Attempt, const FString& Reason)
{
	UE_LOG(LogTemp, Warning, TEXT("GSDT dispatching MQTT reconnecting. Attempt=%d Reason=%s"), Attempt, *Reason);
}

void AGSDispatchingActor::HandleMQTTMessageReceived(const FGSMQTTMessage& Message)
{
	UE_LOG(LogTemp, Log, TEXT("GSDT dispatching MQTT payload: %s"), *Message.PayloadString);

	if (Message.Topic != AgvStatusTopic)
	{
		return;
	}

	TArray<FAgvSimulateData> DataList;
	FString Error;
	if (!TryParseAgvSimulateDataPayload(Message.PayloadString, DataList, Error))
	{
		UE_LOG(LogTemp, Error, TEXT("GSDT dispatching failed to parse AGV payload: %s Payload=%s"), *Error, *Message.PayloadString);
		OnDispatchingError.Broadcast(Error);
		return;
	}

	OnAgvSimulateDataReceived.Broadcast(DataList);
}

void AGSDispatchingActor::HandleMQTTError(const FString& Error)
{
	UE_LOG(LogTemp, Error, TEXT("GSDT dispatching MQTT error: %s"), *Error);
	OnDispatchingError.Broadcast(Error);
}

bool AGSDispatchingActor::TryParseAgvSimulateDataPayload(const FString& PayloadString, TArray<FAgvSimulateData>& OutDataList, FString& OutError) const
{
	OutDataList.Reset();

	TArray<TSharedPtr<FJsonValue>> JsonArray;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(PayloadString);
	if (!FJsonSerializer::Deserialize(Reader, JsonArray))
	{
		OutError = TEXT("Payload is not a valid JSON array.");
		return false;
	}

	for (int32 Index = 0; Index < JsonArray.Num(); ++Index)
	{
		const TSharedPtr<FJsonObject> JsonObject = JsonArray[Index].IsValid() ? JsonArray[Index]->AsObject() : nullptr;
		FAgvSimulateData Data;
		FString ItemError;
		if (!TryReadAgvSimulateDataObject(JsonObject, Data, ItemError))
		{
			UE_LOG(LogTemp, Warning, TEXT("GSDT dispatching skipped AGV item %d: %s"), Index, *ItemError);
			continue;
		}

		ApplyWorldTransform(Data);
		OutDataList.Add(MoveTemp(Data));
	}

	return true;
}

bool AGSDispatchingActor::TryReadAgvSimulateDataObject(const TSharedPtr<FJsonObject>& JsonObject, FAgvSimulateData& OutData, FString& OutError) const
{
	if (!JsonObject.IsValid())
	{
		OutError = TEXT("AGV item is not a JSON object.");
		return false;
	}

	if (!ReadRequiredInteger(JsonObject, TEXT("id"), OutData.Id, OutError)
		|| !ReadRequiredInteger(JsonObject, TEXT("x"), OutData.X, OutError)
		|| !ReadRequiredInteger(JsonObject, TEXT("y"), OutData.Y, OutError)
		|| !ReadRequiredInteger(JsonObject, TEXT("th"), OutData.Th, OutError)
		|| !ReadRequiredInteger(JsonObject, TEXT("status"), OutData.Status, OutError)
		|| !ReadRequiredInteger(JsonObject, TEXT("mapid"), OutData.MapId, OutError)
		|| !ReadRequiredInteger(JsonObject, TEXT("typeid"), OutData.TypeId, OutError))
	{
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* RouteValues = nullptr;
	if (JsonObject->TryGetArrayField(TEXT("route"), RouteValues) && RouteValues)
	{
		OutData.Route.Reserve(RouteValues->Num());
		for (const TSharedPtr<FJsonValue>& RouteValue : *RouteValues)
		{
			if (RouteValue.IsValid() && RouteValue->Type == EJson::Number)
			{
				OutData.Route.Add(static_cast<int32>(RouteValue->AsNumber()));
			}
		}
	}

	return true;
}

void AGSDispatchingActor::ApplyWorldTransform(FAgvSimulateData& Data) const
{
	AAGVMapManager* ResolvedMapManager = MapManager.Get();
	if (!ResolvedMapManager)
	{
		// 调度 Actor 未显式绑定 Manager 时，尝试使用场景中的地图管理器，避免数据一直保持默认零坐标。
		ResolvedMapManager = Cast<AAGVMapManager>(UGameplayStatics::GetActorOfClass(GetWorld(), AAGVMapManager::StaticClass()));
	}

	if (!ResolvedMapManager)
	{
		UE_LOG(LogTemp, Warning, TEXT("GSDT dispatching failed to convert AGV %d map pose: MapManager is not set."), Data.Id);
		return;
	}

	FVector WorldLocation;
	FRotator WorldRotation;
	FText Error;
	if (ResolvedMapManager->ConvertMapPoseToWorldTransform(Data.MapId, Data.X, Data.Y, Data.Th, WorldLocation, WorldRotation, Error))
	{
		Data.WorldLocation = WorldLocation;
		Data.WorldRotation = WorldRotation;
		Data.bHasWorldTransform = true;
		UE_LOG(LogTemp, Verbose, TEXT("GSDT dispatching converted AGV %d: MapId=%d X=%d Y=%d Th=%d WorldLocation=%s WorldRotation=%s"),
			Data.Id,
			Data.MapId,
			Data.X,
			Data.Y,
			Data.Th,
			*WorldLocation.ToString(),
			*WorldRotation.ToString());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("GSDT dispatching failed to convert AGV %d map pose: MapId=%d X=%d Y=%d Th=%d Error=%s"),
			Data.Id,
			Data.MapId,
			Data.X,
			Data.Y,
			Data.Th,
			*Error.ToString());
	}
}

void AGSDispatchingActor::BindMQTTEvents()
{
	if (!MQTTSubsystem)
	{
		return;
	}

	MQTTSubsystem->OnMQTTConnected.AddUniqueDynamic(this, &AGSDispatchingActor::HandleMQTTConnected);
	MQTTSubsystem->OnMQTTDisconnected.AddUniqueDynamic(this, &AGSDispatchingActor::HandleMQTTDisconnected);
	MQTTSubsystem->OnMQTTReconnecting.AddUniqueDynamic(this, &AGSDispatchingActor::HandleMQTTReconnecting);
	MQTTSubsystem->OnMQTTMessageReceived.AddUniqueDynamic(this, &AGSDispatchingActor::HandleMQTTMessageReceived);
	MQTTSubsystem->OnMQTTError.AddUniqueDynamic(this, &AGSDispatchingActor::HandleMQTTError);
}

void AGSDispatchingActor::UnbindMQTTEvents()
{
	if (!MQTTSubsystem)
	{
		return;
	}

	MQTTSubsystem->OnMQTTConnected.RemoveDynamic(this, &AGSDispatchingActor::HandleMQTTConnected);
	MQTTSubsystem->OnMQTTDisconnected.RemoveDynamic(this, &AGSDispatchingActor::HandleMQTTDisconnected);
	MQTTSubsystem->OnMQTTReconnecting.RemoveDynamic(this, &AGSDispatchingActor::HandleMQTTReconnecting);
	MQTTSubsystem->OnMQTTMessageReceived.RemoveDynamic(this, &AGSDispatchingActor::HandleMQTTMessageReceived);
	MQTTSubsystem->OnMQTTError.RemoveDynamic(this, &AGSDispatchingActor::HandleMQTTError);
	MQTTSubsystem = nullptr;
}
