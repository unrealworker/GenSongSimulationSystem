#include "AGVMapParser.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	template <typename T>
	bool GetNumberFieldAs(const TSharedPtr<FJsonObject>& Object, const FString& FieldName, T& OutValue)
	{
		double Value = 0.0;
		if (!Object.IsValid() || !Object->TryGetNumberField(FieldName, Value))
		{
			return false;
		}

		OutValue = static_cast<T>(Value);
		return true;
	}

	bool GetStringField(const TSharedPtr<FJsonObject>& Object, const FString& FieldName, FString& OutValue)
	{
		return Object.IsValid() && Object->TryGetStringField(FieldName, OutValue);
	}

	template <typename TStructType, typename TFunc>
	void ParseArrayField(const TSharedPtr<FJsonObject>& Object, const FString& FieldName, TArray<TStructType>& OutArray, TFunc&& ParseItem)
	{
		OutArray.Reset();
		const TArray<TSharedPtr<FJsonValue>>* JsonArray = nullptr;
		if (!Object.IsValid() || !Object->TryGetArrayField(FieldName, JsonArray) || !JsonArray)
		{
			return;
		}

		OutArray.Reserve(JsonArray->Num());
		for (const TSharedPtr<FJsonValue>& Item : *JsonArray)
		{
			TStructType ParsedItem;
			if (ParseItem(Item, ParsedItem))
			{
				OutArray.Add(MoveTemp(ParsedItem));
			}
		}
	}

	bool ParseMapNodeMesNode(const TSharedPtr<FJsonValue>& Value, FMapNodeMesNode& OutValue)
	{
		const TSharedPtr<FJsonObject> Object = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Object.IsValid())
		{
			return false;
		}

		GetNumberFieldAs(Object, TEXT("z"), OutValue.z);
		GetStringField(Object, TEXT("zoneCode"), OutValue.zoneCode);
		GetNumberFieldAs(Object, TEXT("storageType"), OutValue.storageType);
		GetStringField(Object, TEXT("UserCode"), OutValue.UserCode);
		GetStringField(Object, TEXT("Row"), OutValue.Row);
		GetStringField(Object, TEXT("Column"), OutValue.Column);
		GetStringField(Object, TEXT("Level"), OutValue.Level);
		return true;
	}

	bool ParseMapNode(const TSharedPtr<FJsonValue>& Value, FMapNode& OutValue)
	{
		const TSharedPtr<FJsonObject> Object = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Object.IsValid())
		{
			return false;
		}

		GetNumberFieldAs(Object, TEXT("cell"), OutValue.cell);
		if (Object->HasField(TEXT("stopEnable")))
		{
			OutValue.stopEnable = Object->GetBoolField(TEXT("stopEnable"));
		}
		if (Object->HasField(TEXT("enable")))
		{
			OutValue.enable = Object->GetBoolField(TEXT("enable"));
		}
		GetNumberFieldAs(Object, TEXT("PrecisepositionDrive"), OutValue.PrecisepositionDrive);
		ParseArrayField(Object, TEXT("mesNodes"), OutValue.mesNodes, ParseMapNodeMesNode);
		GetNumberFieldAs(Object, TEXT("standbytime"), OutValue.standbytime);
		GetNumberFieldAs(Object, TEXT("pickuptime"), OutValue.pickuptime);
		GetNumberFieldAs(Object, TEXT("unloadtime"), OutValue.unloadtime);
		GetStringField(Object, TEXT("crossmapnodes"), OutValue.crossmapnodes);
		GetStringField(Object, TEXT("mesname"), OutValue.mesname);
		GetStringField(Object, TEXT("workareacode"), OutValue.workareacode);
		GetStringField(Object, TEXT("ShelfSize"), OutValue.ShelfSize);
		GetStringField(Object, TEXT("CargoCoordinatesCode"), OutValue.CargoCoordinatesCode);
		GetNumberFieldAs(Object, TEXT("IsMainTrackNode"), OutValue.IsMainTrackNode);
		GetNumberFieldAs(Object, TEXT("code"), OutValue.code);
		GetStringField(Object, TEXT("region"), OutValue.region);
		GetNumberFieldAs(Object, TEXT("category"), OutValue.category);
		GetNumberFieldAs(Object, TEXT("x"), OutValue.x);
		GetNumberFieldAs(Object, TEXT("y"), OutValue.y);
		GetNumberFieldAs(Object, TEXT("z"), OutValue.z);
		GetNumberFieldAs(Object, TEXT("floor"), OutValue.floor);
		GetStringField(Object, TEXT("tagcode"), OutValue.tagcode);
		GetStringField(Object, TEXT("chargestationno"), OutValue.chargestationno);
		return true;
	}

	bool ParseMapData(const TSharedPtr<FJsonValue>& Value, FMapData& OutValue)
	{
		const TSharedPtr<FJsonObject> Object = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Object.IsValid())
		{
			return false;
		}

		ParseArrayField(Object, TEXT("nodes"), OutValue.nodes, ParseMapNode);
		ParseArrayField(Object, TEXT("roads"), OutValue.roads, [](const TSharedPtr<FJsonValue>& Item, FMapRoad& ParsedRoad)
		{
			const TSharedPtr<FJsonObject> RoadObject = Item.IsValid() ? Item->AsObject() : nullptr;
			if (!RoadObject.IsValid())
			{
				return false;
			}

			GetStringField(RoadObject, TEXT("correctionSpace"), ParsedRoad.correctionSpace);
			GetNumberFieldAs(RoadObject, TEXT("DetourLineWidthRight"), ParsedRoad.DetourLineWidthRight);
			GetNumberFieldAs(RoadObject, TEXT("DetourLineWidthLeft"), ParsedRoad.DetourLineWidthLeft);
			GetNumberFieldAs(RoadObject, TEXT("limitSpeed"), ParsedRoad.limitSpeed);
			GetNumberFieldAs(RoadObject, TEXT("defaultSpeed"), ParsedRoad.defaultSpeed);
			GetNumberFieldAs(RoadObject, TEXT("runtype"), ParsedRoad.runtype);
			GetNumberFieldAs(RoadObject, TEXT("stoptype"), ParsedRoad.stoptype);
			GetNumberFieldAs(RoadObject, TEXT("PrecisepositionDrive"), ParsedRoad.PrecisepositionDrive);
			GetNumberFieldAs(RoadObject, TEXT("nav_type"), ParsedRoad.nav_type);
			GetNumberFieldAs(RoadObject, TEXT("GoodTh"), ParsedRoad.GoodTh);
			GetNumberFieldAs(RoadObject, TEXT("NoGoodTh"), ParsedRoad.NoGoodTh);
			GetNumberFieldAs(RoadObject, TEXT("GoodsMaxWidth"), ParsedRoad.GoodsMaxWidth);
			GetNumberFieldAs(RoadObject, TEXT("HeightLimit"), ParsedRoad.HeightLimit);
			GetNumberFieldAs(RoadObject, TEXT("lasershield"), ParsedRoad.lasershield);
			GetNumberFieldAs(RoadObject, TEXT("forkPhotoelectric"), ParsedRoad.forkPhotoelectric);
			GetNumberFieldAs(RoadObject, TEXT("forkPhotoelectric_load"), ParsedRoad.forkPhotoelectric_load);
			GetNumberFieldAs(RoadObject, TEXT("NavigatorDecelerationSwitch"), ParsedRoad.NavigatorDecelerationSwitch);
			GetNumberFieldAs(RoadObject, TEXT("sensorsGroupNo"), ParsedRoad.sensorsGroupNo);
			GetNumberFieldAs(RoadObject, TEXT("code"), ParsedRoad.code);
			GetNumberFieldAs(RoadObject, TEXT("startMapCode"), ParsedRoad.startMapCode);
			GetNumberFieldAs(RoadObject, TEXT("startFloor"), ParsedRoad.startFloor);
			GetNumberFieldAs(RoadObject, TEXT("endMapCode"), ParsedRoad.endMapCode);
			GetNumberFieldAs(RoadObject, TEXT("endFloor"), ParsedRoad.endFloor);
			GetNumberFieldAs(RoadObject, TEXT("startnode"), ParsedRoad.startnode);
			GetNumberFieldAs(RoadObject, TEXT("endnode"), ParsedRoad.endnode);
			GetStringField(RoadObject, TEXT("region"), ParsedRoad.region);
			GetNumberFieldAs(RoadObject, TEXT("type"), ParsedRoad.type);
			GetNumberFieldAs(RoadObject, TEXT("category"), ParsedRoad.category);
			GetNumberFieldAs(RoadObject, TEXT("xorigin"), ParsedRoad.xorigin);
			GetNumberFieldAs(RoadObject, TEXT("yorigin"), ParsedRoad.yorigin);
			GetNumberFieldAs(RoadObject, TEXT("radius"), ParsedRoad.radius);
			GetNumberFieldAs(RoadObject, TEXT("startangle"), ParsedRoad.startangle);
			GetNumberFieldAs(RoadObject, TEXT("endangle"), ParsedRoad.endangle);
			GetNumberFieldAs(RoadObject, TEXT("controlpointcnt"), ParsedRoad.controlpointcnt);
			ParseArrayField(RoadObject, TEXT("controlpoints"), ParsedRoad.controlpoints, [](const TSharedPtr<FJsonValue>& ControlPointValue, FMapControlPoint& ParsedControlPoint)
			{
				const TSharedPtr<FJsonObject> ControlPointObject = ControlPointValue.IsValid() ? ControlPointValue->AsObject() : nullptr;
				if (!ControlPointObject.IsValid())
				{
					return false;
				}

				GetNumberFieldAs(ControlPointObject, TEXT("x"), ParsedControlPoint.x);
				GetNumberFieldAs(ControlPointObject, TEXT("y"), ParsedControlPoint.y);
				return true;
			});
			GetNumberFieldAs(RoadObject, TEXT("linedirection"), ParsedRoad.linedirection);
			GetNumberFieldAs(RoadObject, TEXT("distance"), ParsedRoad.distance);
			return true;
		});
		GetNumberFieldAs(Object, TEXT("code"), OutValue.code);
		GetStringField(Object, TEXT("name"), OutValue.name);
		GetNumberFieldAs(Object, TEXT("floor"), OutValue.floor);
		return true;
	}

	bool ParseTypeAGV(const TSharedPtr<FJsonValue>& Value, FTypeAGV& OutValue)
	{
		const TSharedPtr<FJsonObject> Object = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Object.IsValid())
		{
			return false;
		}

		GetNumberFieldAs(Object, TEXT("id"), OutValue.id);
		GetStringField(Object, TEXT("name"), OutValue.name);
		GetStringField(Object, TEXT("model"), OutValue.model);
		GetNumberFieldAs(Object, TEXT("size_l"), OutValue.size_l);
		GetNumberFieldAs(Object, TEXT("size_w"), OutValue.size_w);
		GetNumberFieldAs(Object, TEXT("size_h"), OutValue.size_h);
		GetNumberFieldAs(Object, TEXT("head"), OutValue.head);
		GetNumberFieldAs(Object, TEXT("tail"), OutValue.tail);
		GetNumberFieldAs(Object, TEXT("left"), OutValue.left);
		GetNumberFieldAs(Object, TEXT("right"), OutValue.right);
		GetNumberFieldAs(Object, TEXT("height"), OutValue.height);
		GetNumberFieldAs(Object, TEXT("wheel"), OutValue.wheel);
		GetNumberFieldAs(Object, TEXT("safe_distance"), OutValue.safe_distance);
		GetNumberFieldAs(Object, TEXT("freePathEnable"), OutValue.freePathEnable);
		GetNumberFieldAs(Object, TEXT("LoadlayerNumber"), OutValue.LoadlayerNumber);
		GetNumberFieldAs(Object, TEXT("appCallTaskVisualPickUpDistance"), OutValue.appCallTaskVisualPickUpDistance);
		GetNumberFieldAs(Object, TEXT("taskLevelJudge"), OutValue.taskLevelJudge);
		GetNumberFieldAs(Object, TEXT("forkLength"), OutValue.forkLength);
		GetNumberFieldAs(Object, TEXT("agvExpansionL"), OutValue.agvExpansionL);
		GetNumberFieldAs(Object, TEXT("agvExpansionR"), OutValue.agvExpansionR);
		GetNumberFieldAs(Object, TEXT("agvExpansionF"), OutValue.agvExpansionF);
		GetNumberFieldAs(Object, TEXT("agvExpansionB"), OutValue.agvExpansionB);
		GetNumberFieldAs(Object, TEXT("autoOnlineWidth"), OutValue.autoOnlineWidth);
		GetNumberFieldAs(Object, TEXT("autoOnlineLength"), OutValue.autoOnlineLength);
		return true;
	}

	bool ParseTypePallet(const TSharedPtr<FJsonValue>& Value, FTypePallet& OutValue)
	{
		const TSharedPtr<FJsonObject> Object = Value.IsValid() ? Value->AsObject() : nullptr;
		if (!Object.IsValid())
		{
			return false;
		}

		GetNumberFieldAs(Object, TEXT("id"), OutValue.id);
		GetStringField(Object, TEXT("name"), OutValue.name);
		GetNumberFieldAs(Object, TEXT("length"), OutValue.length);
		GetNumberFieldAs(Object, TEXT("width"), OutValue.width);
		GetNumberFieldAs(Object, TEXT("height"), OutValue.height);
		GetNumberFieldAs(Object, TEXT("palletExpansionL"), OutValue.palletExpansionL);
		GetNumberFieldAs(Object, TEXT("palletExpansionW"), OutValue.palletExpansionW);
		GetStringField(Object, TEXT("cargoRatio"), OutValue.cargoRatio);
		GetNumberFieldAs(Object, TEXT("forkDistance"), OutValue.forkDistance);
		GetNumberFieldAs(Object, TEXT("maxLoadCapacity"), OutValue.maxLoadCapacity);
		GetNumberFieldAs(Object, TEXT("maxStackHeight"), OutValue.maxStackHeight);
		return true;
	}
}

bool FAGVMapParser::ParseJsonTextToRoot(const FString& JsonText, TSharedPtr<FJsonObject>& OutRootObject, FString& OutError)
{
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, OutRootObject) || !OutRootObject.IsValid())
	{
		OutError = TEXT("Invalid map json.");
		return false;
	}

	return true;
}

bool FAGVMapParser::ParseCompleteMapData(const TSharedPtr<FJsonObject>& RootObject, FCompleteMapData& OutMapData, FString& OutError)
{
	if (!RootObject.IsValid())
	{
		OutError = TEXT("Map json root is invalid.");
		return false;
	}

	OutMapData = FCompleteMapData();
	GetNumberFieldAs(RootObject, TEXT("warehousecode"), OutMapData.warehousecode);
	GetStringField(RootObject, TEXT("version"), OutMapData.version);
	GetStringField(RootObject, TEXT("mapeditorversion"), OutMapData.mapeditorversion);
	GetStringField(RootObject, TEXT("bsplineversion"), OutMapData.bsplineversion);
	GetStringField(RootObject, TEXT("releasetime"), OutMapData.releasetime);

	const TArray<TSharedPtr<FJsonValue>>* MapsArray = nullptr;
	if (RootObject->TryGetArrayField(TEXT("maps"), MapsArray) && MapsArray)
	{
		OutMapData.maps.Reserve(MapsArray->Num());
		for (const TSharedPtr<FJsonValue>& Item : *MapsArray)
		{
			FMapData ParsedMap;
			if (ParseMapData(Item, ParsedMap))
			{
				OutMapData.maps.Add(MoveTemp(ParsedMap));
			}
		}
	}

	ParseArrayField(RootObject, TEXT("typeagv"), OutMapData.typeagv, ParseTypeAGV);
	ParseArrayField(RootObject, TEXT("typepallets"), OutMapData.typepallets, ParseTypePallet);

	UE_LOG(LogTemp, Log, TEXT("AGVMap parser complete: Maps=%d TypeAGV=%d TypePallets=%d"),
		OutMapData.maps.Num(),
		OutMapData.typeagv.Num(),
		OutMapData.typepallets.Num());

	return true;
}

bool FAGVMapParser::SerializeJsonValueToString(const TSharedPtr<FJsonValue>& Value, FString& OutValue)
{
	if (!Value.IsValid())
	{
		return false;
	}

	switch (Value->Type)
	{
	case EJson::String:
		OutValue = Value->AsString();
		return true;
	case EJson::Number:
		OutValue = FString::SanitizeFloat(Value->AsNumber());
		return true;
	case EJson::Boolean:
		OutValue = Value->AsBool() ? TEXT("true") : TEXT("false");
		return true;
	case EJson::Null:
		OutValue = TEXT("null");
		return true;
	case EJson::Array:
		{
			const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutValue);
			return FJsonSerializer::Serialize(Value->AsArray(), Writer);
		}
	case EJson::Object:
		{
			const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutValue);
			return FJsonSerializer::Serialize(Value->AsObject().ToSharedRef(), Writer);
		}
	default:
		return false;
	}
}

bool FAGVMapParser::ResolveJsonPath(const TSharedPtr<FJsonValue>& Root, const FString& Path, TSharedPtr<FJsonValue>& OutValue, FString& OutError)
{
	if (!Root.IsValid())
	{
		OutError = TEXT("Loaded JSON root is invalid.");
		return false;
	}

	OutValue = Root;
	if (Path.IsEmpty())
	{
		return true;
	}

	TArray<FString> Segments;
	Path.ParseIntoArray(Segments, TEXT("."), true);

	for (const FString& RawSegment : Segments)
	{
		FString Segment = RawSegment.TrimStartAndEnd();
		if (Segment.IsEmpty())
		{
			OutError = TEXT("Field path contains an empty segment.");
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
					OutError = FString::Printf(TEXT("Expected object before field '%s'."), *FieldName);
					return false;
				}

				const TSharedPtr<FJsonObject> Object = OutValue->AsObject();
				const TSharedPtr<FJsonValue>* FieldValue = Object.IsValid() ? Object->Values.Find(FieldName) : nullptr;
				if (!FieldValue || !FieldValue->IsValid())
				{
					OutError = FString::Printf(TEXT("Field '%s' was not found."), *FieldName);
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
					OutError = TEXT("Array index is missing a closing bracket.");
					return false;
				}

				const FString IndexText = Segment.Mid(1, CloseBracketIndex - 1);
				if (!IndexText.IsNumeric())
				{
					OutError = TEXT("Array index must be a non-negative integer.");
					return false;
				}

				const int32 ArrayIndex = FCString::Atoi(*IndexText);
				if (!OutValue.IsValid() || OutValue->Type != EJson::Array)
				{
					OutError = TEXT("Expected array before index access.");
					return false;
				}

				const TArray<TSharedPtr<FJsonValue>>& Array = OutValue->AsArray();
				if (!Array.IsValidIndex(ArrayIndex))
				{
					OutError = FString::Printf(TEXT("Array index %d is out of range."), ArrayIndex);
					return false;
				}

				OutValue = Array[ArrayIndex];
				Segment = Segment.Mid(CloseBracketIndex + 1);
			}

			if (!Segment.IsEmpty())
			{
				OutError = FString::Printf(TEXT("Invalid path segment '%s'."), *RawSegment);
				return false;
			}
		}
	}

	return true;
}
