#include "GSJsonFileLibrary.h"

#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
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

	bool JsonNumberToInteger(const TSharedPtr<FJsonValue>& Value, int32& OutValue)
	{
		if (!Value.IsValid() || Value->Type != EJson::Number)
		{
			return false;
		}

		const double Number = Value->AsNumber();
		const int32 IntegerValue = FMath::TruncToInt(Number);
		if (!FMath::IsNearlyEqual(Number, static_cast<double>(IntegerValue)))
		{
			return false;
		}

		OutValue = IntegerValue;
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

FString UGSJsonQueryLibrary::DecodeJsonEscapedString(const FString& EscapedString)
{
	if (!EscapedString.Contains(TEXT("\\")))
	{
		return EscapedString;
	}

	FString WrappedString = TEXT("\"");
	for (int32 Index = 0; Index < EscapedString.Len(); ++Index)
	{
		const TCHAR Character = EscapedString[Index];
		if (Character == TEXT('"'))
		{
			WrappedString += TEXT("\\\"");
		}
		else
		{
			WrappedString.AppendChar(Character);
		}
	}
	WrappedString += TEXT("\"");

	TSharedPtr<FJsonValue> DecodedValue;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(WrappedString);
	if (FJsonSerializer::Deserialize(Reader, DecodedValue) && DecodedValue.IsValid() && DecodedValue->Type == EJson::String)
	{
		return DecodedValue->AsString();
	}

	return EscapedString;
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

void UGSJsonQueryLibrary::GetJsonBoolByKey(const FString& JsonString, const FString& KeyPath, bool& Value, bool& bSuccess, FText& Error)
{
	Value = false;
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

	if (!FoundValue.IsValid() || FoundValue->Type != EJson::Boolean)
	{
		Error = FText::FromString(FString::Printf(TEXT("Resolved JSON value at '%s' is not a boolean."), *KeyPath));
		return;
	}

	Value = FoundValue->AsBool();
	bSuccess = true;
}

void UGSJsonQueryLibrary::GetJsonIntegerByKey(const FString& JsonString, const FString& KeyPath, int32& Value, bool& bSuccess, FText& Error)
{
	Value = 0;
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

	if (!JsonNumberToInteger(FoundValue, Value))
	{
		Error = FText::FromString(FString::Printf(TEXT("Resolved JSON value at '%s' is not an integer."), *KeyPath));
		return;
	}

	bSuccess = true;
}

void UGSJsonQueryLibrary::GetJsonNumberByKey(const FString& JsonString, const FString& KeyPath, double& Value, bool& bSuccess, FText& Error)
{
	Value = 0.0;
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

	if (!FoundValue.IsValid() || FoundValue->Type != EJson::Number)
	{
		Error = FText::FromString(FString::Printf(TEXT("Resolved JSON value at '%s' is not a number."), *KeyPath));
		return;
	}

	Value = FoundValue->AsNumber();
	bSuccess = true;
}

void UGSJsonQueryLibrary::GetJsonIntegerArrayByKey(const FString& JsonString, const FString& KeyPath, TArray<int32>& Values, bool& bSuccess, FText& Error)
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
		Error = FText::FromString(FString::Printf(TEXT("Resolved JSON value at '%s' is not an array."), *KeyPath));
		return;
	}

	const TArray<TSharedPtr<FJsonValue>>& Array = FoundValue->AsArray();
	Values.Reserve(Array.Num());
	for (int32 Index = 0; Index < Array.Num(); ++Index)
	{
		int32 ItemValue = 0;
		if (!JsonNumberToInteger(Array[Index], ItemValue))
		{
			Error = FText::FromString(FString::Printf(TEXT("Array item %d at '%s' is not an integer."), Index, *KeyPath));
			Values.Reset();
			return;
		}

		Values.Add(ItemValue);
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
