#include "GSS_UserUrlSettingsLibrary.h"

#include "CoreGlobals.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* UserUrlSettingsSection = TEXT("GSS.HomeUrls");

	bool IsValidUrlKey(FName UrlKey)
	{
		return !UrlKey.IsNone();
	}
}

bool UGSS_UserUrlSettingsLibrary::SaveUserUrl(FName UrlKey, const FString& Url)
{
	if (GConfig == nullptr || !IsValidUrlKey(UrlKey))
	{
		return false;
	}

	GConfig->SetString(UserUrlSettingsSection, *UrlKey.ToString(), *Url, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	return true;
}

bool UGSS_UserUrlSettingsLibrary::LoadUserUrl(FName UrlKey, const FString& DefaultUrl, FString& OutUrl)
{
	OutUrl = DefaultUrl;
	if (GConfig == nullptr || !IsValidUrlKey(UrlKey))
	{
		return false;
	}

	return GConfig->GetString(UserUrlSettingsSection, *UrlKey.ToString(), OutUrl, GGameUserSettingsIni);
}

bool UGSS_UserUrlSettingsLibrary::SaveUserUrls(const TMap<FName, FString>& Urls)
{
	if (GConfig == nullptr)
	{
		return false;
	}

	bool bSavedAny = false;
	for (const TPair<FName, FString>& UrlPair : Urls)
	{
		if (!IsValidUrlKey(UrlPair.Key))
		{
			continue;
		}

		GConfig->SetString(UserUrlSettingsSection, *UrlPair.Key.ToString(), *UrlPair.Value, GGameUserSettingsIni);
		bSavedAny = true;
	}

	if (bSavedAny)
	{
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	return bSavedAny;
}

bool UGSS_UserUrlSettingsLibrary::LoadUserUrls(const TArray<FName>& UrlKeys, const TMap<FName, FString>& DefaultUrls, TMap<FName, FString>& OutUrls)
{
	OutUrls.Reset();
	if (GConfig == nullptr)
	{
		return false;
	}

	bool bLoadedAny = false;
	for (const FName UrlKey : UrlKeys)
	{
		if (!IsValidUrlKey(UrlKey))
		{
			continue;
		}

		FString LoadedUrl;
		if (const FString* DefaultUrl = DefaultUrls.Find(UrlKey))
		{
			LoadedUrl = *DefaultUrl;
		}

		if (GConfig->GetString(UserUrlSettingsSection, *UrlKey.ToString(), LoadedUrl, GGameUserSettingsIni))
		{
			bLoadedAny = true;
		}

		OutUrls.Add(UrlKey, LoadedUrl);
	}

	return bLoadedAny;
}
