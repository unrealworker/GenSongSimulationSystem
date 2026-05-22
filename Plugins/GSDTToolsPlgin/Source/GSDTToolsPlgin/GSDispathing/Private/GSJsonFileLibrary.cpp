#include "GSJsonFileLibrary.h"

#include "Async/Async.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "UObject/EnumProperty.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	constexpr int32 MinAGVId = 1;
	constexpr int32 MaxAGVId = 10000;

	FString GetAGVNameMapFilePath()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("GSDTTools"), TEXT("AGVname.json"));
	}

	TSharedRef<FJsonObject> CreateEmptyAGVNameMap()
	{
		TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
		Root->SetNumberField(TEXT("NextId"), MinAGVId);
		Root->SetObjectField(TEXT("Mappings"), MakeShared<FJsonObject>());
		return Root;
	}

	bool SaveAGVNameMap(const TSharedRef<FJsonObject>& Root)
	{
		const FString FilePath = GetAGVNameMapFilePath();
		const FString Directory = FPaths::GetPath(FilePath);
		if (!IFileManager::Get().MakeDirectory(*Directory, true))
		{
			return false;
		}

		FString JsonString;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
		return FJsonSerializer::Serialize(Root, Writer) && FFileHelper::SaveStringToFile(JsonString, *FilePath);
	}

	TSharedRef<FJsonObject> LoadAGVNameMap()
	{
		const FString FilePath = GetAGVNameMapFilePath();
		FString JsonString;
		if (FFileHelper::LoadFileToString(JsonString, *FilePath))
		{
			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				const TSharedPtr<FJsonObject>* Mappings = nullptr;
				if (!Root->TryGetObjectField(TEXT("Mappings"), Mappings) || !Mappings || !Mappings->IsValid())
				{
					Root->SetObjectField(TEXT("Mappings"), MakeShared<FJsonObject>());
				}

				if (!Root->HasTypedField<EJson::Number>(TEXT("NextId")))
				{
					Root->SetNumberField(TEXT("NextId"), MinAGVId);
				}

				return Root.ToSharedRef();
			}
		}

		TSharedRef<FJsonObject> Root = CreateEmptyAGVNameMap();
		SaveAGVNameMap(Root);
		return Root;
	}

	TSharedRef<FJsonObject> GetAGVNameMappings(const TSharedRef<FJsonObject>& Root)
	{
		const TSharedPtr<FJsonObject>* Mappings = nullptr;
		if (Root->TryGetObjectField(TEXT("Mappings"), Mappings) && Mappings && Mappings->IsValid())
		{
			return (*Mappings).ToSharedRef();
		}

		TSharedRef<FJsonObject> EmptyMappings = MakeShared<FJsonObject>();
		Root->SetObjectField(TEXT("Mappings"), EmptyMappings);
		return EmptyMappings;
	}

	int32 FindMaxAGVId(const TSharedRef<FJsonObject>& Mappings)
	{
		int32 MaxId = 0;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Mappings->Values)
		{
			if (Pair.Value.IsValid() && Pair.Value->Type == EJson::Number)
			{
				MaxId = FMath::Max(MaxId, static_cast<int32>(Pair.Value->AsNumber()));
			}
		}
		return MaxId;
	}

	bool ParseJsonRoot(const FString& JsonString, TSharedPtr<FJsonValue>& OutRoot, FText& OutError)
	{
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
		if (!FJsonSerializer::Deserialize(Reader, OutRoot) || !OutRoot.IsValid())
		{
			OutError = FText::FromString(TEXT("Invalid JSON string."));
			return false;
		}

		return true;
	}

	bool SerializeJsonValue(const TSharedPtr<FJsonValue>& Value, FString& OutString)
	{
		if (!Value.IsValid())
		{
			return false;
		}

		switch (Value->Type)
		{
		case EJson::String:
			OutString = Value->AsString();
			return true;
		case EJson::Number:
			OutString = FString::SanitizeFloat(Value->AsNumber());
			return true;
		case EJson::Boolean:
			OutString = Value->AsBool() ? TEXT("true") : TEXT("false");
			return true;
		case EJson::Null:
			OutString = TEXT("null");
			return true;
		case EJson::Object:
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object.IsValid())
			{
				return false;
			}

			const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutString);
			return FJsonSerializer::Serialize(Object.ToSharedRef(), Writer);
		}
		case EJson::Array:
		{
			const TArray<TSharedPtr<FJsonValue>>& Array = Value->AsArray();
			const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutString);
			return FJsonSerializer::Serialize(Array, Writer);
		}
		default:
			return false;
		}
	}

	bool ReadArrayIndex(const FString& Text, int32& Index)
	{
		if (Text.IsEmpty() || !Text.IsNumeric())
		{
			return false;
		}

		Index = FCString::Atoi(*Text);
		return Index >= 0;
	}

	bool ResolveJsonPath(const TSharedPtr<FJsonValue>& Root, const FString& KeyPath, TSharedPtr<FJsonValue>& OutValue, FText& OutError)
	{
		if (!Root.IsValid())
		{
			OutError = FText::FromString(TEXT("Invalid JSON root."));
			return false;
		}

		OutValue = Root;
		if (KeyPath.IsEmpty())
		{
			return true;
		}

		TArray<FString> Segments;
		KeyPath.ParseIntoArray(Segments, TEXT("."), true);

		for (const FString& RawSegment : Segments)
		{
			FString Segment = RawSegment.TrimStartAndEnd();
			if (Segment.IsEmpty())
			{
				OutError = FText::FromString(TEXT("Key path contains an empty segment."));
				return false;
			}

			while (!Segment.IsEmpty())
			{
				const int32 BracketIndex = Segment.Find(TEXT("["));
				const FString FieldName = BracketIndex == INDEX_NONE ? Segment : Segment.Left(BracketIndex);

				if (!FieldName.IsEmpty())
				{
					if (!OutValue.IsValid() || OutValue->Type != EJson::Object)
					{
						OutError = FText::FromString(FString::Printf(TEXT("Expected object before key '%s'."), *FieldName));
						return false;
					}

					const TSharedPtr<FJsonObject> Object = OutValue->AsObject();
					const TSharedPtr<FJsonValue>* FieldValue = Object.IsValid() ? Object->Values.Find(FieldName) : nullptr;
					if (!FieldValue || !FieldValue->IsValid())
					{
						OutError = FText::FromString(FString::Printf(TEXT("Key '%s' was not found."), *FieldName));
						return false;
					}

					OutValue = *FieldValue;
				}

				if (BracketIndex == INDEX_NONE)
				{
					break;
				}

				Segment = Segment.Mid(BracketIndex);
				while (Segment.StartsWith(TEXT("[")))
				{
					const int32 CloseBracketIndex = Segment.Find(TEXT("]"));
					if (CloseBracketIndex == INDEX_NONE)
					{
						OutError = FText::FromString(TEXT("Array index is missing a closing bracket."));
						return false;
					}

					int32 ArrayIndex = INDEX_NONE;
					if (!ReadArrayIndex(Segment.Mid(1, CloseBracketIndex - 1), ArrayIndex))
					{
						OutError = FText::FromString(TEXT("Array index must be a non-negative integer."));
						return false;
					}

					if (!OutValue.IsValid() || OutValue->Type != EJson::Array)
					{
						OutError = FText::FromString(TEXT("Expected array before index access."));
						return false;
					}

					const TArray<TSharedPtr<FJsonValue>>& Array = OutValue->AsArray();
					if (!Array.IsValidIndex(ArrayIndex))
					{
						OutError = FText::FromString(FString::Printf(TEXT("Array index %d is out of range."), ArrayIndex));
						return false;
					}

					OutValue = Array[ArrayIndex];
					Segment = Segment.Mid(CloseBracketIndex + 1);
				}

				if (!Segment.IsEmpty())
				{
					OutError = FText::FromString(FString::Printf(TEXT("Invalid path segment '%s'."), *RawSegment));
					return false;
				}
			}
		}

		return true;
	}
}

UGSLoadJsonFileAsString* UGSLoadJsonFileAsString::LoadJsonFileAsString(const FString& FilePath)
{
	UGSLoadJsonFileAsString* Node = NewObject<UGSLoadJsonFileAsString>();
	Node->SourceFilePath = FilePath;
	Node->AddToRoot();
	return Node;
}

void UGSLoadJsonFileAsString::Activate()
{
	const FString FilePath = SourceFilePath;

	Async(EAsyncExecution::ThreadPool, [this, FilePath]()
	{
		FString JsonString;
		FString ErrorMessage;
		bool bSuccess = false;

		if (FilePath.IsEmpty())
		{
			ErrorMessage = TEXT("JSON file path is empty.");
		}
		else if (!FFileHelper::LoadFileToString(JsonString, *FilePath))
		{
			ErrorMessage = FString::Printf(TEXT("Failed to read JSON file: %s"), *FilePath);
		}
		else
		{
			TSharedPtr<FJsonValue> JsonValue;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
			if (FJsonSerializer::Deserialize(Reader, JsonValue) && JsonValue.IsValid())
			{
				bSuccess = true;
			}
			else
			{
				ErrorMessage = FString::Printf(TEXT("Invalid JSON file: %s"), *FilePath);
			}
		}

		AsyncTask(ENamedThreads::GameThread, [this, JsonString = MoveTemp(JsonString), ErrorMessage = MoveTemp(ErrorMessage), bSuccess]()
		{
			if (bSuccess)
			{
				BroadcastCompleted(JsonString);
			}
			else
			{
				BroadcastFailed(FText::FromString(ErrorMessage));
			}
		});
	});
}

void UGSLoadJsonFileAsString::BroadcastCompleted(const FString& JsonString)
{
	if (Completed.IsBound())
	{
		Completed.Broadcast(JsonString, FText::GetEmpty());
	}
	RemoveFromRoot();
}

void UGSLoadJsonFileAsString::BroadcastFailed(const FText& Error)
{
	if (Failed.IsBound())
	{
		Failed.Broadcast(FString(), Error);
	}
	RemoveFromRoot();
}

void UGSJsonQueryLibrary::GetJsonValueByKey(const FString& JsonString, const FString& KeyPath, FString& Value, bool& bSuccess, FText& Error)
{
	Value.Reset();
	bSuccess = false;
	Error = FText::GetEmpty();

	TSharedPtr<FJsonValue> Root;
	if (!ParseJsonRoot(JsonString, Root, Error))
	{
		return;
	}

	TSharedPtr<FJsonValue> FoundValue;
	if (!ResolveJsonPath(Root, KeyPath, FoundValue, Error))
	{
		return;
	}

	if (!SerializeJsonValue(FoundValue, Value))
	{
		Error = FText::FromString(TEXT("Failed to convert JSON value to string."));
		return;
	}

	bSuccess = true;
}

void UGSJsonQueryLibrary::GetJsonArrayByKey(const FString& JsonString, const FString& KeyPath, TArray<FString>& Values, bool& bSuccess, FText& Error)
{
	Values.Reset();
	bSuccess = false;
	Error = FText::GetEmpty();

	TSharedPtr<FJsonValue> Root;
	if (!ParseJsonRoot(JsonString, Root, Error))
	{
		return;
	}

	TSharedPtr<FJsonValue> FoundValue;
	if (!ResolveJsonPath(Root, KeyPath, FoundValue, Error))
	{
		return;
	}

	if (!FoundValue.IsValid() || FoundValue->Type != EJson::Array)
	{
		Error = FText::FromString(TEXT("Resolved JSON value is not an array."));
		return;
	}

	const TArray<TSharedPtr<FJsonValue>>& Array = FoundValue->AsArray();
	Values.Reserve(Array.Num());
	for (const TSharedPtr<FJsonValue>& Item : Array)
	{
		FString ItemString;
		if (!SerializeJsonValue(Item, ItemString))
		{
			Error = FText::FromString(TEXT("Failed to convert array item to string."));
			Values.Reset();
			return;
		}

		Values.Add(MoveTemp(ItemString));
	}

	bSuccess = true;
}

int32 UGSJsonQueryLibrary::AGVNameToAGVInt(const FString& AGVName)
{
	const FString TrimmedAGVName = AGVName.TrimStartAndEnd();
	if (TrimmedAGVName.IsEmpty())
	{
		return 0;
	}

	TSharedRef<FJsonObject> Root = LoadAGVNameMap();
	TSharedRef<FJsonObject> Mappings = GetAGVNameMappings(Root);

	double ExistingId = 0.0;
	if (Mappings->TryGetNumberField(TrimmedAGVName, ExistingId))
	{
		const int32 AGVId = static_cast<int32>(ExistingId);
		return AGVId >= MinAGVId && AGVId <= MaxAGVId ? AGVId : 0;
	}

	int32 NextId = MinAGVId;
	double StoredNextId = 0.0;
	if (Root->TryGetNumberField(TEXT("NextId"), StoredNextId))
	{
		NextId = FMath::Max(MinAGVId, static_cast<int32>(StoredNextId));
	}

	const int32 MaxExistingId = FindMaxAGVId(Mappings);
	NextId = FMath::Max(NextId, MaxExistingId + 1);
	if (NextId > MaxAGVId)
	{
		return 0;
	}

	Mappings->SetNumberField(TrimmedAGVName, NextId);
	Root->SetNumberField(TEXT("NextId"), NextId + 1);

	if (!SaveAGVNameMap(Root))
	{
		return 0;
	}

	return NextId;
}

FString UGSJsonQueryLibrary::AGVIntToAGVName(int32 AGVInt)
{
	if (AGVInt < MinAGVId || AGVInt > MaxAGVId)
	{
		return TEXT("未创建AGVname");
	}

	TSharedRef<FJsonObject> Root = LoadAGVNameMap();
	TSharedRef<FJsonObject> Mappings = GetAGVNameMappings(Root);

	for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Mappings->Values)
	{
		if (Pair.Value.IsValid() && Pair.Value->Type == EJson::Number && static_cast<int32>(Pair.Value->AsNumber()) == AGVInt)
		{
			return Pair.Key;
		}
	}

	return TEXT("未创建AGVname");
}

UGSAddSimVehicle* UGSAddSimVehicle::AddSimVehicle(UObject* WorldContextObject, const FGSAddSimVehicleBody& Body, EGSHttpMethod Method)
{
	UGSAddSimVehicle* Node = NewObject<UGSAddSimVehicle>();
	Node->Body = Body;
	Node->Method = Method;
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	Node->HttpRequest->AddToRoot();
	Node->AddToRoot();
	return Node;
}

void UGSAddSimVehicle::Activate()
{
	if (!HttpRequest)
	{
		BroadcastFailed(TEXT("接口不通: Failed to create HTTP request."));
		return;
	}

	HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSAddSimVehicle::OnRequestCompleted);
	HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSAddSimVehicle::OnRequestFailed);

	FGSHttpRequestOptions Options;
	Options.Method = Method;
	Options.Url = TEXT("http://127.0.0.1:5001/AddSimVehicle");
	Options.Timeout = 10.0f;
	Options.ContentType = EGSHttpContentType::ApplicationJson;
	Options.BodyType = EGSHttpBodyType::Text;
	Options.TextBody = BuildTextBody(Body);

	if (!HttpRequest->ProcessRequest(Options))
	{
		if (!bFinished)
		{
			BroadcastFailed(TEXT("接口不通: Failed to start AddSimVehicle request."));
		}
	}
}

void UGSAddSimVehicle::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	FString ResultContent = InResult.ContentAsString.TrimStartAndEnd();
	if (!ResultContent.IsEmpty() && ResultContent[0] == static_cast<TCHAR>(0xFEFF))
	{
		ResultContent.RightChopInline(1, EAllowShrinking::No);
	}

	FString ResultValue;
	bool bSuccess = false;
	FText ParseError;
	UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, TEXT("success"), ResultValue, bSuccess, ParseError);

	if (!bSuccess)
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ParseError.ToString()));
		return;
	}

	if (ResultValue.Equals(TEXT("true"), ESearchCase::IgnoreCase))
	{
		BroadcastCompleted(ResultContent);
		return;
	}

	BroadcastFailed(TEXT("success 为 false"));
}

void UGSAddSimVehicle::OnRequestFailed(const FGSHttpResponse& InResult)
{
	if (!InResult.ContentAsString.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.ContentAsString));
		return;
	}

	if (!InResult.Error.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.Error.ToString()));
		return;
	}

	if (const UEnum* ErrorEnum = StaticEnum<EGSHttpRequestError>())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ErrorEnum->GetDisplayNameTextByValue(static_cast<int64>(InResult.ErrorReason)).ToString()));
		return;
	}

	BroadcastFailed(InResult.Status.IsEmpty() ? TEXT("接口不通: AddSimVehicle request failed.") : FString::Printf(TEXT("接口不通: %s"), *InResult.Status));
}

void UGSAddSimVehicle::BroadcastCompleted(const FString& ResultContentAsString, const FString& Error)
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

UGSUpdateMap* UGSUpdateMap::UpdateMap(UObject* WorldContextObject, const FString& FilePath, EGSHttpMethod Method)
{
	UGSUpdateMap* Node = NewObject<UGSUpdateMap>();
	Node->SourceFilePath = FilePath;
	Node->Method = Method;
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	Node->HttpRequest->AddToRoot();
	Node->AddToRoot();
	return Node;
}

void UGSUpdateMap::Activate()
{
	LoadJsonFileAction = UGSLoadJsonFileAsString::LoadJsonFileAsString(SourceFilePath);
	if (!LoadJsonFileAction)
	{
		BroadcastFailed(TEXT("接口不通: failed to create JSON file loader."));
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
	BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *Error.ToString()));
}

void UGSUpdateMap::StartHttpRequest(const FString& JsonString)
{
	if (!HttpRequest)
	{
		BroadcastFailed(TEXT("接口不通: failed to create HTTP request."));
		return;
	}

	HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSUpdateMap::OnRequestCompleted);
	HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSUpdateMap::OnRequestFailed);

	FGSHttpRequestOptions Options;
	Options.Method = Method;
	Options.Url = TEXT("http://127.0.0.1:5001/postmapandagvtype");
	Options.Timeout = 10.0f;
	Options.ContentType = EGSHttpContentType::ApplicationJson;
	Options.BodyType = EGSHttpBodyType::Text;
	Options.TextBody = JsonString;

	if (!HttpRequest->ProcessRequest(Options))
	{
		if (!bFinished)
		{
			BroadcastFailed(TEXT("接口不通: failed to start UpdateMap request."));
		}
	}
}

void UGSUpdateMap::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	FString ResultContent = InResult.ContentAsString.TrimStartAndEnd();
	if (!ResultContent.IsEmpty() && ResultContent[0] == static_cast<TCHAR>(0xFEFF))
	{
		ResultContent.RightChopInline(1, EAllowShrinking::No);
	}

	FString ResultValue;
	bool bSuccess = false;
	FText ParseError;
	UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, TEXT("result"), ResultValue, bSuccess, ParseError);

	if (!bSuccess)
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ParseError.ToString()));
		return;
	}

	if (ResultValue.Equals(TEXT("true"), ESearchCase::IgnoreCase))
	{
		BroadcastCompleted(ResultContent);
		return;
	}

	BroadcastFailed(TEXT("result 为 false"));
}

void UGSUpdateMap::OnRequestFailed(const FGSHttpResponse& InResult)
{
	BroadcastFailed(BuildHttpErrorText(InResult));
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
	RemoveFromRoot();
}

FString UGSUpdateMap::BuildHttpErrorText(const FGSHttpResponse& InResult)
{
	if (!InResult.ContentAsString.IsEmpty())
	{
		return FString::Printf(TEXT("接口不通: %s"), *InResult.ContentAsString);
	}

	if (!InResult.Error.IsEmpty())
	{
		return FString::Printf(TEXT("接口不通: %s"), *InResult.Error.ToString());
	}

	if (const UEnum* ErrorEnum = StaticEnum<EGSHttpRequestError>())
	{
		return FString::Printf(TEXT("接口不通: %s"), *ErrorEnum->GetDisplayNameTextByValue(static_cast<int64>(InResult.ErrorReason)).ToString());
	}

	return InResult.Status.IsEmpty() ? TEXT("接口不通: UpdateMap request failed.") : FString::Printf(TEXT("接口不通: %s"), *InResult.Status);
}

UGSAddSimTask* UGSAddSimTask::AddSimTask(UObject* WorldContextObject, const FGSAddSimTaskBody& Body, EGSHttpMethod Method)
{
	UGSAddSimTask* Node = NewObject<UGSAddSimTask>();
	Node->Body = Body;
	Node->Method = Method;
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	Node->HttpRequest->AddToRoot();
	Node->AddToRoot();
	return Node;
}

void UGSAddSimTask::Activate()
{
	if (!HttpRequest)
	{
		BroadcastFailed(TEXT("接口不通: Failed to create HTTP request."));
		return;
	}

	HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSAddSimTask::OnRequestCompleted);
	HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSAddSimTask::OnRequestFailed);

	FGSHttpRequestOptions Options;
	Options.Method = Method;
	Options.Url = TEXT("http://127.0.0.1:5001/AddSimTask");
	Options.Timeout = 10.0f;
	Options.ContentType = EGSHttpContentType::ApplicationJson;
	Options.BodyType = EGSHttpBodyType::Text;
	Options.TextBody = BuildTextBody(Body);

	if (!HttpRequest->ProcessRequest(Options))
	{
		if (!bFinished)
		{
			BroadcastFailed(TEXT("接口不通: Failed to start AddSimTask request."));
		}
	}
}

void UGSAddSimTask::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	FString ResultContent = InResult.ContentAsString.TrimStartAndEnd();
	if (!ResultContent.IsEmpty() && ResultContent[0] == static_cast<TCHAR>(0xFEFF))
	{
		ResultContent.RightChopInline(1, EAllowShrinking::No);
	}

	FString ResultValue;
	bool bSuccess = false;
	FText ParseError;
	UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, TEXT("success"), ResultValue, bSuccess, ParseError);

	if (!bSuccess)
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ParseError.ToString()));
		return;
	}

	if (ResultValue.Equals(TEXT("true"), ESearchCase::IgnoreCase))
	{
		BroadcastCompleted(ResultContent);
		return;
	}

	BroadcastFailed(TEXT("success 为 false"));
}

void UGSAddSimTask::OnRequestFailed(const FGSHttpResponse& InResult)
{
	if (!InResult.ContentAsString.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.ContentAsString));
		return;
	}

	if (!InResult.Error.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.Error.ToString()));
		return;
	}

	if (const UEnum* ErrorEnum = StaticEnum<EGSHttpRequestError>())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ErrorEnum->GetDisplayNameTextByValue(static_cast<int64>(InResult.ErrorReason)).ToString()));
		return;
	}

	BroadcastFailed(InResult.Status.IsEmpty() ? TEXT("接口不通: AddSimTask request failed.") : FString::Printf(TEXT("接口不通: %s"), *InResult.Status));
}

void UGSAddSimTask::BroadcastCompleted(const FString& ResultContentAsString, const FString& Error)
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

UGSStartSim* UGSStartSim::StartSim(UObject* WorldContextObject, const FGSStartSimBody& Body, EGSHttpMethod Method)
{
	UGSStartSim* Node = NewObject<UGSStartSim>();
	Node->Body = Body;
	Node->Method = Method;
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	Node->HttpRequest->AddToRoot();
	Node->AddToRoot();
	return Node;
}

void UGSStartSim::Activate()
{
	if (!HttpRequest)
	{
		BroadcastFailed(TEXT("接口不通: Failed to create HTTP request."));
		return;
	}

	HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSStartSim::OnRequestCompleted);
	HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSStartSim::OnRequestFailed);

	FGSHttpRequestOptions Options;
	Options.Method = Method;
	Options.Url = TEXT("http://127.0.0.1:5001/StartSim");
	Options.Timeout = 10.0f;
	Options.ContentType = EGSHttpContentType::ApplicationJson;
	Options.BodyType = EGSHttpBodyType::Text;
	Options.TextBody = BuildTextBody(Body);

	if (!HttpRequest->ProcessRequest(Options))
	{
		if (!bFinished)
		{
			BroadcastFailed(TEXT("接口不通: Failed to start StartSim request."));
		}
	}
}

void UGSStartSim::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	FString ResultContent = InResult.ContentAsString.TrimStartAndEnd();
	if (!ResultContent.IsEmpty() && ResultContent[0] == static_cast<TCHAR>(0xFEFF))
	{
		ResultContent.RightChopInline(1, EAllowShrinking::No);
	}

	FString ResultValue;
	bool bSuccess = false;
	FText ParseError;
	UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, TEXT("success"), ResultValue, bSuccess, ParseError);

	if (!bSuccess)
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ParseError.ToString()));
		return;
	}

	if (ResultValue.Equals(TEXT("true"), ESearchCase::IgnoreCase))
	{
		BroadcastCompleted(ResultContent);
		return;
	}

	BroadcastFailed(TEXT("success 为 false"));
}

void UGSStartSim::OnRequestFailed(const FGSHttpResponse& InResult)
{
	if (!InResult.ContentAsString.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.ContentAsString));
		return;
	}

	if (!InResult.Error.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.Error.ToString()));
		return;
	}

	if (const UEnum* ErrorEnum = StaticEnum<EGSHttpRequestError>())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ErrorEnum->GetDisplayNameTextByValue(static_cast<int64>(InResult.ErrorReason)).ToString()));
		return;
	}

	BroadcastFailed(InResult.Status.IsEmpty() ? TEXT("接口不通: StartSim request failed.") : FString::Printf(TEXT("接口不通: %s"), *InResult.Status));
}

void UGSStartSim::BroadcastCompleted(const FString& ResultContentAsString, const FString& Error)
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

UGSStopSim* UGSStopSim::StopSim(UObject* WorldContextObject, EGSHttpMethod Method)
{
	UGSStopSim* Node = NewObject<UGSStopSim>();
	Node->Method = Method;
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	Node->HttpRequest->AddToRoot();
	Node->AddToRoot();
	return Node;
}

void UGSStopSim::Activate()
{
	if (!HttpRequest)
	{
		BroadcastFailed(TEXT("接口不通: Failed to create HTTP request."));
		return;
	}

	HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSStopSim::OnRequestCompleted);
	HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSStopSim::OnRequestFailed);

	FGSHttpRequestOptions Options;
	Options.Method = Method;
	Options.Url = TEXT("http://127.0.0.1:5001/StopSim");
	Options.Timeout = 10.0f;
	Options.ContentType = EGSHttpContentType::ApplicationJson;
	Options.BodyType = EGSHttpBodyType::None;

	if (!HttpRequest->ProcessRequest(Options))
	{
		if (!bFinished)
		{
			BroadcastFailed(TEXT("接口不通: Failed to start StopSim request."));
		}
	}
}

void UGSStopSim::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	FString ResultContent = InResult.ContentAsString.TrimStartAndEnd();
	if (!ResultContent.IsEmpty() && ResultContent[0] == static_cast<TCHAR>(0xFEFF))
	{
		ResultContent.RightChopInline(1, EAllowShrinking::No);
	}

	FString ResultValue;
	bool bSuccess = false;
	FText ParseError;
	UGSJsonQueryLibrary::GetJsonValueByKey(ResultContent, TEXT("success"), ResultValue, bSuccess, ParseError);

	if (!bSuccess)
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ParseError.ToString()));
		return;
	}

	if (ResultValue.Equals(TEXT("true"), ESearchCase::IgnoreCase))
	{
		BroadcastCompleted(ResultContent);
		return;
	}

	BroadcastFailed(TEXT("success 为 false"));
}

void UGSStopSim::OnRequestFailed(const FGSHttpResponse& InResult)
{
	if (!InResult.ContentAsString.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.ContentAsString));
		return;
	}

	if (!InResult.Error.IsEmpty())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *InResult.Error.ToString()));
		return;
	}

	if (const UEnum* ErrorEnum = StaticEnum<EGSHttpRequestError>())
	{
		BroadcastFailed(FString::Printf(TEXT("接口不通: %s"), *ErrorEnum->GetDisplayNameTextByValue(static_cast<int64>(InResult.ErrorReason)).ToString()));
		return;
	}

	BroadcastFailed(InResult.Status.IsEmpty() ? TEXT("接口不通: StopSim request failed.") : FString::Printf(TEXT("接口不通: %s"), *InResult.Status));
}

void UGSStopSim::BroadcastCompleted(const FString& ResultContentAsString, const FString& Error)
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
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

	if (HttpRequest && HttpRequest->IsRooted())
	{
		HttpRequest->RemoveFromRoot();
	}
	RemoveFromRoot();
}
