#include "GSDispatchingRequests.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/EnumProperty.h"

namespace
{
	constexpr float DispatchingRequestTimeout = 10.0f;

	FString TrimResponseContent(const FGSHttpResponse& InResult)
	{
		FString ResultContent = InResult.ContentAsString.TrimStartAndEnd();
		if (!ResultContent.IsEmpty() && ResultContent[0] == static_cast<TCHAR>(0xFEFF))
		{
			ResultContent.RightChopInline(1, EAllowShrinking::No);
		}
		return ResultContent;
	}

	FGSHttpRequestOptions BuildJsonRequestOptions(EGSHttpMethod Method, const FString& Url, EGSHttpBodyType BodyType, const FString& TextBody = FString())
	{
		FGSHttpRequestOptions Options;
		Options.Method = Method;
		Options.Url = Url;
		Options.Timeout = DispatchingRequestTimeout;
		Options.ContentType = EGSHttpContentType::ApplicationJson;
		Options.BodyType = BodyType;
		Options.TextBody = TextBody;
		return Options;
	}

	FString FormatHttpErrorText(const FGSHttpResponse& InResult, const FString& RequestName)
	{
		if (!InResult.ContentAsString.IsEmpty())
		{
			return FString::Printf(TEXT("Interface unreachable: %s"), *InResult.ContentAsString);
		}

		if (!InResult.Error.IsEmpty())
		{
			return FString::Printf(TEXT("Interface unreachable: %s"), *InResult.Error.ToString());
		}

		if (const UEnum* ErrorEnum = StaticEnum<EGSHttpRequestError>())
		{
			return FString::Printf(TEXT("Interface unreachable: %s"), *ErrorEnum->GetDisplayNameTextByValue(static_cast<int64>(InResult.ErrorReason)).ToString());
		}

		return InResult.Status.IsEmpty()
			? FString::Printf(TEXT("Interface unreachable: %s request failed."), *RequestName)
			: FString::Printf(TEXT("Interface unreachable: %s"), *InResult.Status);
	}

	bool IsResponseFlagTrue(const FString& ResultContent, const FString& FieldName, FString& OutError)
	{
		FString ResultValue;
		bool bSuccess = false;
		FText ParseError;
		UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, FieldName, ResultValue, bSuccess, ParseError);

		if (!bSuccess)
		{
			OutError = FString::Printf(TEXT("Interface unreachable: %s"), *ParseError.ToString());
			return false;
		}

		if (!ResultValue.Equals(TEXT("true"), ESearchCase::IgnoreCase))
		{
			OutError = FString::Printf(TEXT("%s is false"), *FieldName);
			return false;
		}

		return true;
	}

	bool IsUpdateMapResultTrue(const FString& ResultContent, FString& OutError)
	{
		FString Message;
		bool bMsgSuccess = false;
		FText MsgError;
		UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, TEXT("msg"), Message, bMsgSuccess, MsgError);

		bool bResult = false;
		bool bResultSuccess = false;
		FText ResultError;
		UGSJsonQueryLibrary::GetJsonBoolByKey(ResultContent, TEXT("result"), bResult, bResultSuccess, ResultError);
		if (!bResultSuccess)
		{
			OutError = Message.IsEmpty()
				? FString::Printf(TEXT("Invalid response: %s"), *ResultError.ToString())
				: FString::Printf(TEXT("Invalid response: %s msg=%s"), *ResultError.ToString(), *Message);
			return false;
		}

		if (!bResult)
		{
			OutError = Message.IsEmpty()
				? TEXT("Invalid response: result is false.")
				: FString::Printf(TEXT("Invalid response: result is false. msg=%s"), *Message);
			return false;
		}

		return true;
	}

	FString BuildInvalidResponseError(const FString& Detail, const FString& Message)
	{
		return Message.IsEmpty()
			? FString::Printf(TEXT("Invalid response: %s"), *Detail)
			: FString::Printf(TEXT("Invalid response: %s message=%s"), *Detail, *Message);
	}

	bool TryReadAddSimVehicleData(const FString& ResultContent, FGSAddSimVehicleData& OutData, FString& OutError)
	{
		bool bSuccess = false;
		FText Error;

		UGSJsonQueryLibrary::GetJsonIntegerArrayByKey(ResultContent, TEXT("data.vehicleIds"), OutData.VehicleIds, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		UGSJsonQueryLibrary::GetJsonBoolByKey(ResultContent, TEXT("data.running"), OutData.bRunning, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		UGSJsonQueryLibrary::GetJsonIntegerByKey(ResultContent, TEXT("data.vehicleCount"), OutData.VehicleCount, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		return true;
	}

	bool TryReadAddSimTaskData(const FString& ResultContent, FGSAddSimTaskData& OutData, FString& OutError)
	{
		bool bSuccess = false;
		FText Error;

		UGSJsonQueryLibrary::GetJsonIntegerByKey(ResultContent, TEXT("data.taskId"), OutData.TaskId, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		UGSJsonQueryLibrary::GetJsonBoolByKey(ResultContent, TEXT("data.running"), OutData.bRunning, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		UGSJsonQueryLibrary::GetJsonIntegerByKey(ResultContent, TEXT("data.taskCount"), OutData.TaskCount, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		return true;
	}

	bool TryReadStartSimData(const FString& ResultContent, FGSStartSimData& OutData, FString& OutError)
	{
		bool bSuccess = false;
		FText Error;

		UGSJsonQueryLibrary::GetJsonIntegerByKey(ResultContent, TEXT("data.vehicleCount"), OutData.VehicleCount, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		UGSJsonQueryLibrary::GetJsonIntegerByKey(ResultContent, TEXT("data.taskCount"), OutData.TaskCount, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		UGSJsonQueryLibrary::GetJsonNumberByKey(ResultContent, TEXT("data.rate"), OutData.Rate, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		UGSJsonQueryLibrary::GetJsonIntegerByKey(ResultContent, TEXT("data.intervalMs"), OutData.IntervalMs, bSuccess, Error);
		if (!bSuccess)
		{
			OutError = Error.ToString();
			return false;
		}

		return true;
	}

	FString ReadDecodedMessage(const FString& ResultContent)
	{
		FString Message;
		bool bMessageSuccess = false;
		FText MessageError;
		UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, TEXT("message"), Message, bMessageSuccess, MessageError);
		return bMessageSuccess ? UGSJsonQueryLibrary::DecodeJsonEscapedString(Message) : FString();
	}

	bool TryReadResponseSuccess(const FString& ResultContent, const FString& Message, bool& bOutSuccess, FString& OutError)
	{
		bool bSuccessParsed = false;
		FText SuccessError;
		UGSJsonQueryLibrary::GetJsonBoolByKey(ResultContent, TEXT("success"), bOutSuccess, bSuccessParsed, SuccessError);
		if (!bSuccessParsed)
		{
			OutError = BuildInvalidResponseError(SuccessError.ToString(), Message);
			return false;
		}

		return true;
	}

	void ReleaseHttpRequestRoot(UGSHttpRequestHandler* HttpRequest)
	{
		if (HttpRequest && HttpRequest->IsRooted())
		{
			HttpRequest->RemoveFromRoot();
		}
	}

	bool TryProcessRequest(UGSHttpRequestHandler* HttpRequest, const FGSHttpRequestOptions& Options, FString& OutError, const FString& RequestName)
	{
		if (!HttpRequest)
		{
			OutError = TEXT("Interface unreachable: failed to create HTTP request.");
			return false;
		}

		if (Options.Url.IsEmpty())
		{
			OutError = FString::Printf(TEXT("Interface unreachable: %s URL is empty."), *RequestName);
			return false;
		}

		if (!HttpRequest->ProcessRequest(Options))
		{
			OutError = FString::Printf(TEXT("Interface unreachable: failed to start %s request."), *RequestName);
			return false;
		}

		return true;
	}
}

UGSAddSimVehicle* UGSAddSimVehicle::AddSimVehicle(UObject* WorldContextObject, const FGSAddSimVehicleBody& Body, EGSHttpMethod Method, FString Url)
{
	UGSAddSimVehicle* Node = NewObject<UGSAddSimVehicle>();
	Node->Body = Body;
	Node->Method = Method;
	Node->Url = MoveTemp(Url);
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	if (Node->HttpRequest)
	{
		Node->HttpRequest->AddToRoot();
	}
	Node->AddToRoot();
	return Node;
}

void UGSAddSimVehicle::Activate()
{
	if (HttpRequest)
	{
		HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSAddSimVehicle::OnRequestCompleted);
		HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSAddSimVehicle::OnRequestFailed);
	}

	FString Error;
	if (!TryProcessRequest(HttpRequest, BuildJsonRequestOptions(Method, Url, EGSHttpBodyType::Text, BuildTextBody(Body)), Error, TEXT("AddSimVehicle")))
	{
		BroadcastFailed(Error);
	}
}

void UGSAddSimVehicle::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	const FString ResultContent = TrimResponseContent(InResult);

	const FString Message = ReadDecodedMessage(ResultContent);

	bool bSuccessValue = false;
	FString SuccessError;
	if (!TryReadResponseSuccess(ResultContent, Message, bSuccessValue, SuccessError))
	{
		BroadcastFailed(SuccessError);
		return;
	}

	FGSAddSimVehicleData Data;
	Data.bSuccess = bSuccessValue;
	if (bSuccessValue)
	{
		FString DataError;
		if (!TryReadAddSimVehicleData(ResultContent, Data, DataError))
		{
			BroadcastFailed(BuildInvalidResponseError(DataError, Message));
			return;
		}
	}

	Data.Message = Message;
	BroadcastCompleted(Data);
}

void UGSAddSimVehicle::OnRequestFailed(const FGSHttpResponse& InResult)
{
	BroadcastFailed(FormatHttpErrorText(InResult, TEXT("AddSimVehicle")));
}

void UGSAddSimVehicle::BroadcastCompleted(const FGSAddSimVehicleData& Data, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Completed.IsBound())
	{
		Completed.Broadcast(Data, Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

void UGSAddSimVehicle::BroadcastFailed(const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Failed.IsBound())
	{
		Failed.Broadcast(Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

FString UGSAddSimVehicle::BuildTextBody(const FGSAddSimVehicleBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetNumberField(TEXT("typeId"), Body.TypeId);
	JsonObject->SetNumberField(TEXT("count"), Body.Count);
	JsonObject->SetNumberField(TEXT("codeNode"), Body.CodeNode);
	JsonObject->SetNumberField(TEXT("pickTime"), Body.PickTime);
	JsonObject->SetNumberField(TEXT("putTime"), Body.PutTime);
	JsonObject->SetNumberField(TEXT("spinTime"), Body.SpinTime);
	JsonObject->SetNumberField(TEXT("velocity"), Body.Velocity);

	TArray<TSharedPtr<FJsonValue>> PalletValues;
	PalletValues.Reserve(Body.Pallets.Num());
	for (const int32 Pallet : Body.Pallets)
	{
		PalletValues.Add(MakeShared<FJsonValueNumber>(Pallet));
	}
	JsonObject->SetArrayField(TEXT("pallets"), PalletValues);

	FString TextBody;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&TextBody);
	FJsonSerializer::Serialize(JsonObject, Writer);
	return TextBody;
}

UGSUpdateMap* UGSUpdateMap::UpdateMap(UObject* WorldContextObject, const FString& FilePath, EGSHttpMethod Method, FString Url)
{
	UGSUpdateMap* Node = NewObject<UGSUpdateMap>();
	Node->SourceFilePath = FilePath;
	Node->Method = Method;
	Node->Url = MoveTemp(Url);
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	if (Node->HttpRequest)
	{
		Node->HttpRequest->AddToRoot();
	}
	Node->AddToRoot();
	return Node;
}

void UGSUpdateMap::Activate()
{
	LoadJsonFileAction = UGSLoadJsonFileAsString::LoadJsonFileAsString(SourceFilePath);
	if (!LoadJsonFileAction)
	{
		BroadcastFailed(TEXT("Interface unreachable: failed to create JSON file loader."));
		return;
	}

	LoadJsonFileAction->Completed.AddUniqueDynamic(this, &UGSUpdateMap::OnJsonFileLoaded);
	LoadJsonFileAction->Failed.AddUniqueDynamic(this, &UGSUpdateMap::OnJsonFileFailed);
	LoadJsonFileAction->Activate();
}

void UGSUpdateMap::OnJsonFileLoaded(const FString& JsonString, const FText& Error)
{
	StartHttpRequest(JsonString);
}

void UGSUpdateMap::OnJsonFileFailed(const FString& JsonString, const FText& Error)
{
	BroadcastFailed(FString::Printf(TEXT("Interface unreachable: %s"), *Error.ToString()));
}

void UGSUpdateMap::StartHttpRequest(const FString& JsonString)
{
	if (HttpRequest)
	{
		HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSUpdateMap::OnRequestCompleted);
		HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSUpdateMap::OnRequestFailed);
	}

	FString Error;
	if (!TryProcessRequest(HttpRequest, BuildJsonRequestOptions(Method, Url, EGSHttpBodyType::Text, JsonString), Error, TEXT("UpdateMap")))
	{
		BroadcastFailed(Error);
	}
}

void UGSUpdateMap::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	const FString ResultContent = TrimResponseContent(InResult);
	FString Error;
	if (IsUpdateMapResultTrue(ResultContent, Error))
	{
		BroadcastCompleted(ResultContent);
		return;
	}

	BroadcastFailed(Error);
}

void UGSUpdateMap::OnRequestFailed(const FGSHttpResponse& InResult)
{
	BroadcastFailed(FormatHttpErrorText(InResult, TEXT("UpdateMap")));
}

void UGSUpdateMap::BroadcastCompleted(const FString& ResultContentAsString, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Completed.IsBound())
	{
		Completed.Broadcast(ResultContentAsString, Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

void UGSUpdateMap::BroadcastFailed(const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Failed.IsBound())
	{
		Failed.Broadcast(Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

UGSAddSimTask* UGSAddSimTask::AddSimTask(UObject* WorldContextObject, const FGSAddSimTaskBody& Body, EGSHttpMethod Method, FString Url)
{
	UGSAddSimTask* Node = NewObject<UGSAddSimTask>();
	Node->Body = Body;
	Node->Method = Method;
	Node->Url = MoveTemp(Url);
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	if (Node->HttpRequest)
	{
		Node->HttpRequest->AddToRoot();
	}
	Node->AddToRoot();
	return Node;
}

void UGSAddSimTask::Activate()
{
	if (HttpRequest)
	{
		HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSAddSimTask::OnRequestCompleted);
		HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSAddSimTask::OnRequestFailed);
	}

	FString Error;
	if (!TryProcessRequest(HttpRequest, BuildJsonRequestOptions(Method, Url, EGSHttpBodyType::Text, BuildTextBody(Body)), Error, TEXT("AddSimTask")))
	{
		BroadcastFailed(Error);
	}
}

void UGSAddSimTask::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	const FString ResultContent = TrimResponseContent(InResult);

	const FString Message = ReadDecodedMessage(ResultContent);

	bool bSuccessValue = false;
	FString SuccessError;
	if (!TryReadResponseSuccess(ResultContent, Message, bSuccessValue, SuccessError))
	{
		BroadcastFailed(SuccessError);
		return;
	}

	FGSAddSimTaskData Data;
	Data.bSuccess = bSuccessValue;
	if (bSuccessValue)
	{
		FString DataError;
		if (!TryReadAddSimTaskData(ResultContent, Data, DataError))
		{
			BroadcastFailed(BuildInvalidResponseError(DataError, Message));
			return;
		}
	}

	Data.Message = Message;
	BroadcastCompleted(Data);
}

void UGSAddSimTask::OnRequestFailed(const FGSHttpResponse& InResult)
{
	BroadcastFailed(FormatHttpErrorText(InResult, TEXT("AddSimTask")));
}

void UGSAddSimTask::BroadcastCompleted(const FGSAddSimTaskData& Data, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Completed.IsBound())
	{
		Completed.Broadcast(Data, Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

void UGSAddSimTask::BroadcastFailed(const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Failed.IsBound())
	{
		Failed.Broadcast(Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

FString UGSAddSimTask::BuildTextBody(const FGSAddSimTaskBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetNumberField(TEXT("id"), Body.Id);
	JsonObject->SetNumberField(TEXT("taskType"), Body.TaskType);
	JsonObject->SetNumberField(TEXT("endMapId"), Body.EndMapId);
	JsonObject->SetNumberField(TEXT("endCode"), Body.EndCode);
	JsonObject->SetNumberField(TEXT("nextMapId"), Body.NextMapId);
	JsonObject->SetNumberField(TEXT("nextCode"), Body.NextCode);
	JsonObject->SetNumberField(TEXT("endLevel"), Body.EndLevel);
	JsonObject->SetNumberField(TEXT("nextLevel"), Body.NextLevel);
	JsonObject->SetNumberField(TEXT("agvType"), Body.AgvType);
	JsonObject->SetNumberField(TEXT("priority"), Body.Priority);

	FString TextBody;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&TextBody);
	FJsonSerializer::Serialize(JsonObject, Writer);
	return TextBody;
}

UGSStartSim* UGSStartSim::StartSim(UObject* WorldContextObject, const FGSStartSimBody& Body, EGSHttpMethod Method, FString Url)
{
	UGSStartSim* Node = NewObject<UGSStartSim>();
	Node->Body = Body;
	Node->Method = Method;
	Node->Url = MoveTemp(Url);
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	if (Node->HttpRequest)
	{
		Node->HttpRequest->AddToRoot();
	}
	Node->AddToRoot();
	return Node;
}

void UGSStartSim::Activate()
{
	if (HttpRequest)
	{
		HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSStartSim::OnRequestCompleted);
		HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSStartSim::OnRequestFailed);
	}

	FString Error;
	if (!TryProcessRequest(HttpRequest, BuildJsonRequestOptions(Method, Url, EGSHttpBodyType::Text, BuildTextBody(Body)), Error, TEXT("StartSim")))
	{
		BroadcastFailed(Error);
	}
}

void UGSStartSim::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	const FString ResultContent = TrimResponseContent(InResult);

	const FString Message = ReadDecodedMessage(ResultContent);

	bool bSuccessValue = false;
	FString SuccessError;
	if (!TryReadResponseSuccess(ResultContent, Message, bSuccessValue, SuccessError))
	{
		BroadcastFailed(SuccessError);
		return;
	}

	FGSStartSimData Data;
	Data.bSuccess = bSuccessValue;
	if (bSuccessValue)
	{
		FString DataError;
		if (!TryReadStartSimData(ResultContent, Data, DataError))
		{
			BroadcastFailed(BuildInvalidResponseError(DataError, Message));
			return;
		}
	}

	Data.Message = Message;
	BroadcastCompleted(Data);
}

void UGSStartSim::OnRequestFailed(const FGSHttpResponse& InResult)
{
	BroadcastFailed(FormatHttpErrorText(InResult, TEXT("StartSim")));
}

void UGSStartSim::BroadcastCompleted(const FGSStartSimData& Data, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Completed.IsBound())
	{
		Completed.Broadcast(Data, Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

void UGSStartSim::BroadcastFailed(const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Failed.IsBound())
	{
		Failed.Broadcast(Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

FString UGSStartSim::BuildTextBody(const FGSStartSimBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetNumberField(TEXT("rate"), Body.Rate);
	JsonObject->SetNumberField(TEXT("intervalMs"), Body.IntervalMs);
	JsonObject->SetNumberField(TEXT("durationMinutes"), Body.DurationMinutes);
	JsonObject->SetBoolField(TEXT("publishMonitor"), Body.bPublishMonitor);

	FString TextBody;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&TextBody);
	FJsonSerializer::Serialize(JsonObject, Writer);
	return TextBody;
}

UGSStopSim* UGSStopSim::StopSim(UObject* WorldContextObject, EGSHttpMethod Method, FString Url)
{
	UGSStopSim* Node = NewObject<UGSStopSim>();
	Node->Method = Method;
	Node->Url = MoveTemp(Url);
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	if (Node->HttpRequest)
	{
		Node->HttpRequest->AddToRoot();
	}
	Node->AddToRoot();
	return Node;
}

void UGSStopSim::Activate()
{
	if (HttpRequest)
	{
		HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSStopSim::OnRequestCompleted);
		HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSStopSim::OnRequestFailed);
	}

	FString Error;
	if (!TryProcessRequest(HttpRequest, BuildJsonRequestOptions(Method, Url, EGSHttpBodyType::None), Error, TEXT("StopSim")))
	{
		BroadcastFailed(Error);
	}
}

void UGSStopSim::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	const FString ResultContent = TrimResponseContent(InResult);

	const FString Message = ReadDecodedMessage(ResultContent);

	bool bSuccessValue = false;
	FString SuccessError;
	if (!TryReadResponseSuccess(ResultContent, Message, bSuccessValue, SuccessError))
	{
		BroadcastFailed(SuccessError);
		return;
	}

	FGSStopSimData Data;
	Data.bSuccess = bSuccessValue;
	Data.Message = Message;
	BroadcastCompleted(Data);
}

void UGSStopSim::OnRequestFailed(const FGSHttpResponse& InResult)
{
	BroadcastFailed(FormatHttpErrorText(InResult, TEXT("StopSim")));
}

void UGSStopSim::BroadcastCompleted(const FGSStopSimData& Data, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Completed.IsBound())
	{
		Completed.Broadcast(Data, Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}

void UGSStopSim::BroadcastFailed(const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (Failed.IsBound())
	{
		Failed.Broadcast(Error);
	}

	ReleaseHttpRequestRoot(HttpRequest);
	RemoveFromRoot();
}
