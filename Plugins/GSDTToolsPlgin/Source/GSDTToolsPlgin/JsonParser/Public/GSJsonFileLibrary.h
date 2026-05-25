#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSJsonFileLibrary.generated.h"

UCLASS()
class GSDTTOOLSPLGIN_API UGSLoadJsonFileAsString : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSJsonFileOutputPin, const FString&, JsonString, const FText&, Error);

	UPROPERTY(BlueprintAssignable)
	FGSJsonFileOutputPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSJsonFileOutputPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|JSON", meta = (BlueprintInternalUseOnly = "true"))
	static UGSLoadJsonFileAsString* LoadJsonFileAsString(const FString& FilePath);

	virtual void Activate() override;

private:
	void BroadcastCompleted(const FString& JsonString);
	void BroadcastFailed(const FText& Error);

	FString SourceFilePath;
};

UCLASS()
class GSDTTOOLSPLGIN_API UGSJsonQueryLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Value By Key"))
	static void GetJsonValueByKey(const FString& JsonString, const FString& KeyPath, FString& Value, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Decode Json Escaped String"))
	static FString DecodeJsonEscapedString(const FString& EscapedString);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Array By Key"))
	static void GetJsonArrayByKey(const FString& JsonString, const FString& KeyPath, TArray<FString>& Values, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Bool By Key"))
	static void GetJsonBoolByKey(const FString& JsonString, const FString& KeyPath, bool& Value, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Integer By Key"))
	static void GetJsonIntegerByKey(const FString& JsonString, const FString& KeyPath, int32& Value, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Number By Key"))
	static void GetJsonNumberByKey(const FString& JsonString, const FString& KeyPath, double& Value, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "Get Json Integer Array By Key"))
	static void GetJsonIntegerArrayByKey(const FString& JsonString, const FString& KeyPath, TArray<int32>& Values, bool& bSuccess, FText& Error);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "AGV Name To AGV Int"))
	static int32 AGVNameToAGVInt(const FString& AGVName);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GSDT Tools|JSON", meta = (DisplayName = "AGV Int To AGV Name"))
	static FString AGVIntToAGVName(int32 AGVInt);
};
