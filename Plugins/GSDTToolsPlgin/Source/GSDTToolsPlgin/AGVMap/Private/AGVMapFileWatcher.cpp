#include "AGVMapFileWatcher.h"

#include "HAL/FileManager.h"

bool FAGVMapFileWatcher::GetFileTimestamp(const FString& FilePath, FDateTime& OutTimestamp)
{
	OutTimestamp = IFileManager::Get().GetTimeStamp(*FilePath);
	return OutTimestamp != FDateTime::MinValue();
}

bool FAGVMapFileWatcher::HasFileChanged(const FString& FilePath, const FDateTime& KnownTimestamp)
{
	FDateTime CurrentTimestamp;
	if (!GetFileTimestamp(FilePath, CurrentTimestamp))
	{
		return true;
	}

	return CurrentTimestamp != KnownTimestamp;
}
