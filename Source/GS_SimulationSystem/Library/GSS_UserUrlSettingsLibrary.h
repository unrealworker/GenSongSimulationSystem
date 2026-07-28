#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSS_UserUrlSettingsLibrary.generated.h"

UCLASS()
class GS_SIMULATIONSYSTEM_API UGSS_UserUrlSettingsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "GSS|User URL Settings")
	static bool SaveUserUrl(FName UrlKey, const FString& Url);

	UFUNCTION(BlueprintCallable, Category = "GSS|User URL Settings")
	static bool LoadUserUrl(FName UrlKey, const FString& DefaultUrl, FString& OutUrl);

	UFUNCTION(BlueprintCallable, Category = "GSS|User URL Settings")
	static bool SaveUserUrls(const TMap<FName, FString>& Urls);

	UFUNCTION(BlueprintCallable, Category = "GSS|User URL Settings")
	static bool LoadUserUrls(const TArray<FName>& UrlKeys, const TMap<FName, FString>& DefaultUrls, TMap<FName, FString>& OutUrls);
};
