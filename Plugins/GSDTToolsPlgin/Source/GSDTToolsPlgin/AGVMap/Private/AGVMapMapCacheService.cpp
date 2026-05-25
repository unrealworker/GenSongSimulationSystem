#include "AGVMapMapCacheService.h"

#include "AGVMapFileWatcher.h"
#include "AGVMapLoader.h"
#include "AGVMapParser.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/Paths.h"

namespace
{
	TMap<FString, TSharedPtr<FAGVMapCacheEntry>> GAGVMapCache;
	FCriticalSection GAGVMapCacheMutex;

	bool GetNumberFieldAs(const TSharedPtr<FJsonObject>& Object, const FString& FieldName, int32& OutValue)
	{
		double Value = 0.0;
		if (!Object.IsValid() || !Object->TryGetNumberField(FieldName, Value))
		{
			return false;
		}

		OutValue = static_cast<int32>(Value);
		return true;
	}
}

FString FAGVMapMapCacheService::NormalizeMapPath(const FString& InPath)
{
	FString Path = InPath;
	if (Path.IsEmpty())
	{
		return Path;
	}

	if (FPaths::IsRelative(Path))
	{
		Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Path);
	}

	FPaths::NormalizeFilename(Path);
	return Path;
}

bool FAGVMapMapCacheService::LoadMapJson(const FString& MapJsonPath, FString& OutNormalizedPath, FCompleteMapData& OutMapData, FString& OutError)
{
	const FString NormalizedPath = NormalizeMapPath(MapJsonPath);
	if (NormalizedPath.IsEmpty())
	{
		OutError = TEXT("Map json path is empty.");
		return false;
	}

	const TSharedPtr<FAGVMapCacheEntry> Entry = FindOrLoadCacheEntry(NormalizedPath, false, OutError);
	if (!Entry.IsValid())
	{
		return false;
	}

	OutNormalizedPath = NormalizedPath;
	OutMapData = Entry->ParsedMapData;
	return true;
}

bool FAGVMapMapCacheService::RefreshMapCache(const FString& LoadedMapPath, FCompleteMapData& OutMapData, FString& OutError)
{
	if (LoadedMapPath.IsEmpty())
	{
		OutError = TEXT("No map has been loaded yet.");
		return false;
	}

	RemoveCacheEntry(LoadedMapPath);
	const TSharedPtr<FAGVMapCacheEntry> Entry = FindOrLoadCacheEntry(LoadedMapPath, true, OutError);
	if (!Entry.IsValid())
	{
		return false;
	}

	OutMapData = Entry->ParsedMapData;
	return true;
}

void FAGVMapMapCacheService::ClearMapCache(const FString& LoadedMapPath, bool bClearAllCache)
{
	if (bClearAllCache)
	{
		ClearAllCache();
	}
	else if (!LoadedMapPath.IsEmpty())
	{
		RemoveCacheEntry(LoadedMapPath);
	}
}

bool FAGVMapMapCacheService::GetLoadedMapData(const FString& LoadedMapPath, const FCompleteMapData& LoadedMapData, FCompleteMapData& OutMapData, FString& OutError)
{
	if (LoadedMapPath.IsEmpty())
	{
		OutError = TEXT("No map has been loaded yet.");
		return false;
	}

	OutMapData = LoadedMapData;
	return true;
}

bool FAGVMapMapCacheService::GetFieldAsString(const FString& LoadedMapPath, const FString& FieldPath, FString& OutValue, FString& OutError)
{
	TSharedPtr<FJsonValue> JsonValue;
	if (!TryGetResolvedJsonValue(LoadedMapPath, FieldPath, JsonValue, OutError))
	{
		return false;
	}

	if (!FAGVMapParser::SerializeJsonValueToString(JsonValue, OutValue))
	{
		OutError = TEXT("Failed to convert field value to string.");
		return false;
	}

	return true;
}

bool FAGVMapMapCacheService::GetFieldAsInt(const FString& LoadedMapPath, const FString& FieldPath, int32& OutValue, FString& OutError)
{
	FString TextValue;
	if (!GetFieldAsString(LoadedMapPath, FieldPath, TextValue, OutError))
	{
		return false;
	}

	OutValue = FCString::Atoi(*TextValue);
	return true;
}

bool FAGVMapMapCacheService::GetFieldAsFloat(const FString& LoadedMapPath, const FString& FieldPath, float& OutValue, FString& OutError)
{
	FString TextValue;
	if (!GetFieldAsString(LoadedMapPath, FieldPath, TextValue, OutError))
	{
		return false;
	}

	OutValue = FCString::Atof(*TextValue);
	return true;
}

bool FAGVMapMapCacheService::GetFieldAsBool(const FString& LoadedMapPath, const FString& FieldPath, bool& OutValue, FString& OutError)
{
	FString TextValue;
	if (!GetFieldAsString(LoadedMapPath, FieldPath, TextValue, OutError))
	{
		return false;
	}

	OutValue = TextValue.Equals(TEXT("true"), ESearchCase::IgnoreCase) || TextValue == TEXT("1");
	return true;
}

TSharedPtr<FAGVMapCacheEntry> FAGVMapMapCacheService::FindOrLoadCacheEntry(const FString& NormalizedPath, bool bForceRefresh, FString& OutError)
{
	if (NormalizedPath.IsEmpty())
	{
		OutError = TEXT("Map json path is empty.");
		return nullptr;
	}

	{
		FScopeLock Lock(&GAGVMapCacheMutex);
		if (!bForceRefresh)
		{
			if (const TSharedPtr<FAGVMapCacheEntry>* CachedEntry = GAGVMapCache.Find(NormalizedPath))
			{
				if (CachedEntry->IsValid() && !IsCacheEntryStale(*CachedEntry))
				{
					return *CachedEntry;
				}
			}
		}
	}

	TSharedPtr<FAGVMapCacheEntry> NewEntry;
	if (!ParseMapFile(NormalizedPath, NewEntry, OutError))
	{
		return nullptr;
	}

	StoreCacheEntry(NormalizedPath, NewEntry);
	return NewEntry;
}

void FAGVMapMapCacheService::StoreCacheEntry(const FString& NormalizedPath, const TSharedPtr<FAGVMapCacheEntry>& Entry)
{
	FScopeLock Lock(&GAGVMapCacheMutex);
	GAGVMapCache.Add(NormalizedPath, Entry);
}

void FAGVMapMapCacheService::RemoveCacheEntry(const FString& NormalizedPath)
{
	FScopeLock Lock(&GAGVMapCacheMutex);
	GAGVMapCache.Remove(NormalizedPath);
}

void FAGVMapMapCacheService::ClearAllCache()
{
	FScopeLock Lock(&GAGVMapCacheMutex);
	GAGVMapCache.Empty();
}

bool FAGVMapMapCacheService::ParseMapFile(const FString& NormalizedPath, TSharedPtr<FAGVMapCacheEntry>& OutEntry, FString& OutError)
{
	FString JsonText;
	if (!FAGVMapLoader::ReadFileToString(NormalizedPath, JsonText, OutError))
	{
		return false;
	}

	TSharedPtr<FJsonObject> RootObject;
	if (!FAGVMapParser::ParseJsonTextToRoot(JsonText, RootObject, OutError))
	{
		return false;
	}

	TSharedPtr<FAGVMapCacheEntry> Entry = MakeShared<FAGVMapCacheEntry>();
	Entry->NormalizedPath = NormalizedPath;
	if (!FAGVMapFileWatcher::GetFileTimestamp(NormalizedPath, Entry->FileTimestamp))
	{
		OutError = FString::Printf(TEXT("Failed to get file timestamp: %s"), *NormalizedPath);
		return false;
	}

	Entry->JsonRoot = RootObject;
	if (!FAGVMapParser::ParseCompleteMapData(RootObject, Entry->ParsedMapData, OutError))
	{
		return false;
	}

	OutEntry = Entry;
	return true;
}

bool FAGVMapMapCacheService::IsCacheEntryStale(const TSharedPtr<FAGVMapCacheEntry>& Entry)
{
	if (!Entry.IsValid())
	{
		return true;
	}

	return FAGVMapFileWatcher::HasFileChanged(Entry->NormalizedPath, Entry->FileTimestamp);
}

bool FAGVMapMapCacheService::TryGetResolvedJsonValue(const FString& LoadedMapPath, const FString& FieldPath, TSharedPtr<FJsonValue>& OutValue, FString& OutError)
{
	if (LoadedMapPath.IsEmpty())
	{
		OutError = TEXT("No map has been loaded yet.");
		return false;
	}

	FScopeLock Lock(&GAGVMapCacheMutex);
	const TSharedPtr<FAGVMapCacheEntry>* Entry = GAGVMapCache.Find(LoadedMapPath);
	if (!Entry || !Entry->IsValid())
	{
		OutError = TEXT("Loaded map cache is missing.");
		return false;
	}

	return FAGVMapParser::ResolveJsonPath(MakeShared<FJsonValueObject>((*Entry)->JsonRoot.ToSharedRef()), FieldPath, OutValue, OutError);
}
