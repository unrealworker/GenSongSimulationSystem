#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "GSHttpRequestHandler.h"
#include "GSHttpRequest.generated.h"

UCLASS()
class GSDTTOOLSPLGIN_API UGSHttpRequest : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSHttpOutputPin, const FGSHttpResponse&, Result);

	UPROPERTY(BlueprintAssignable)
	FGSHttpOutputPin Progress;

	UPROPERTY(BlueprintAssignable)
	FGSHttpOutputPin Completed;

	UPROPERTY(BlueprintAssignable)
	FGSHttpOutputPin Failed;

	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|HTTP", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject"))
	static UGSHttpRequest* AsyncHttpRequest(UObject* WorldContextObject, const FGSHttpRequestOptions& Options, UGSHttpRequestHandler*& OutHandler);

	virtual void Activate() override;

private:
	UFUNCTION()
	void OnRequestCompleted(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestFailed(const FGSHttpResponse& InResult);

	UFUNCTION()
	void OnRequestProgress(const FGSHttpResponse& InResult);

	UPROPERTY()
	TObjectPtr<UGSHttpRequestHandler> HttpRequest;

	FGSHttpRequestOptions Options;
	bool bActive = false;
};
