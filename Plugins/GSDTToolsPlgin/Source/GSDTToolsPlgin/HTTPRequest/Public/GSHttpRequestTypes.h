#pragma once

#include "CoreMinimal.h"
#include "GSHttpRequestTypes.generated.h"

UENUM(BlueprintType)
enum class EGSHttpMethod : uint8
{
	Get UMETA(DisplayName = "GET"),
	Post UMETA(DisplayName = "POST"),
	Put UMETA(DisplayName = "PUT"),
	Delete UMETA(DisplayName = "DELETE"),
	Head UMETA(DisplayName = "HEAD"),
	Patch UMETA(DisplayName = "PATCH")
};

UENUM(BlueprintType)
enum class EGSHttpBodyType : uint8
{
	None UMETA(DisplayName = "None"),
	Text UMETA(DisplayName = "Text"),
	Bytes UMETA(DisplayName = "Bytes"),
	File UMETA(DisplayName = "File")
};

UENUM(BlueprintType)
enum class EGSHttpContentType : uint8
{
	Custom UMETA(DisplayName = "Custom"),
	ApplicationJson UMETA(DisplayName = "application/json"),
	TextPlain UMETA(DisplayName = "text/plain"),
	FormUrlEncoded UMETA(DisplayName = "application/x-www-form-urlencoded"),
	MultipartFormData UMETA(DisplayName = "multipart/form-data"),
	OctetStream UMETA(DisplayName = "application/octet-stream")
};

UENUM(BlueprintType)
enum class EGSHttpRequestError : uint8
{
	None UMETA(DisplayName = "None"),
	Connection UMETA(DisplayName = "Connection"),
	InvalidBody UMETA(DisplayName = "InvalidBody"),
	InvalidResponse UMETA(DisplayName = "InvalidResponse"),
	FailedRequest UMETA(DisplayName = "FailedRequest"),
	InvalidRequest UMETA(DisplayName = "InvalidRequest"),
	TimedOut UMETA(DisplayName = "TimedOut"),
	Canceled UMETA(DisplayName = "Canceled")
};

USTRUCT(BlueprintType)
struct FGSHttpRequestOptions
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	EGSHttpMethod Method = EGSHttpMethod::Get;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	FString Url;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	TMap<FString, FString> Headers;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	float Timeout = -1.0f;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	EGSHttpContentType ContentType = EGSHttpContentType::Custom;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	FString CustomContentType;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	EGSHttpBodyType BodyType = EGSHttpBodyType::None;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	FString TextBody;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	TArray<uint8> BytesBody;

	UPROPERTY(BlueprintReadWrite, Category = "GSDT Tools|HTTP")
	FString FilepathBody;
};

USTRUCT(BlueprintType)
struct FGSHttpResponse
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	bool bIsFinished = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	bool bIsCanceled = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	bool bIsTimedOut = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	bool bWasSuccessful = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	bool bIsResponseCodeOk = false;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	int32 Code = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	TMap<FString, FString> Headers;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	FString ContentType;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	FString ContentAsString;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	TArray<uint8> ContentAsBytes;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	float ElapsedTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	FString Status;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	int64 BytesSent = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	int64 BytesReceived = 0;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	float DownloadPercentage = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	float UploadPercentage = -1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	EGSHttpRequestError ErrorReason = EGSHttpRequestError::None;

	UPROPERTY(BlueprintReadOnly, Category = "GSDT Tools|HTTP")
	FText Error;
};
