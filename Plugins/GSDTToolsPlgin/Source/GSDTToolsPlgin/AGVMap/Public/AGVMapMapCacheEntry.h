#pragma once

#include "CoreMinimal.h"
#include "GS_AGVMapTypes.h"

class FJsonObject;

struct GSDTTOOLSPLGIN_API FAGVMapCacheEntry
{
	FString NormalizedPath;
	FDateTime FileTimestamp;
	FCompleteMapData ParsedMapData;
	TSharedPtr<FJsonObject> JsonRoot;
};
