#pragma once

#include "CoreMinimal.h"
#include "GSHttpRequestTypes.h"
#include "Http.h"
#include "UObject/Object.h"
#include "GSHttpRequestHandler.generated.h"

UCLASS(BlueprintType)
class GSDTTOOLSPLGIN_API UGSHttpRequestHandler : public UObject
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGSHttpRequestOutput, const FGSHttpResponse&, Response);

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|HTTP")
	FOnGSHttpRequestOutput OnProgress;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|HTTP")
	FOnGSHttpRequestOutput OnHeaderReceived;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|HTTP")
	FOnGSHttpRequestOutput OnCompleted;

	UPROPERTY(BlueprintAssignable, Category = "GSDT Tools|HTTP")
	FOnGSHttpRequestOutput OnFailed;

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|HTTP", meta = (WorldContext = "WorldContextObject"))
	static UGSHttpRequestHandler* CreateHttpRequest(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|HTTP")
	bool IsProcessing() const;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP")
	bool ProcessRequest(const FGSHttpRequestOptions& InOptions);

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP")
	bool CancelRequest();

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|HTTP")
	static FString BytesToString(const TArray<uint8>& Bytes);

	UFUNCTION(BlueprintPure, Category = "GSDT Tools|HTTP")
	static TArray<uint8> StringToBytes(const FString& String);

private:
	void OnHttpRequestProgress64(FHttpRequestPtr InRequest, uint64 InSentBytes, uint64 InReceivedBytes);
	void OnHttpHeaderReceived(FHttpRequestPtr InRequest, const FString& InKey, const FString& InValue);
	void OnHttpRequestCompleted(FHttpRequestPtr InRequest, FHttpResponsePtr InResponse, bool bInSuccess);
	void FailRequest(EGSHttpRequestError InReason, const FText& InError);
	void FinishLifetime();

	static FString MethodToString(EGSHttpMethod Method);
	static FString ContentTypeToString(const FGSHttpRequestOptions& InOptions);

	FHttpRequestPtr HttpRequest;
	FGSHttpRequestOptions Options;
	FGSHttpResponse Result;
};
