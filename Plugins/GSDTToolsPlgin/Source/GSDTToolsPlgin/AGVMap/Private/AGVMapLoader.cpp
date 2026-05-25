#include "AGVMapLoader.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool FAGVMapLoader::ReadFileToString(const FString& FilePath, FString& OutText, FString& OutError)
{
	if (!FPaths::FileExists(FilePath))
	{
		OutError = FString::Printf(TEXT("Map json file does not exist: %s"), *FilePath);
		return false;
	}

	if (!FFileHelper::LoadFileToString(OutText, *FilePath))
	{
		OutError = FString::Printf(TEXT("Failed to read map json file: %s"), *FilePath);
		return false;
	}

	return true;
}
