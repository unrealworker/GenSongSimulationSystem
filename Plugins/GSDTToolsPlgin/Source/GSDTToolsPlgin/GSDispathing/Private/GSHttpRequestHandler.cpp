#include "GSHttpRequestHandler.h"

#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"

#define LOCTEXT_NAMESPACE "GSHttpRequestHandler"

UGSHttpRequestHandler* UGSHttpRequestHandler::CreateHttpRequest(const UObject* WorldContextObject)
{
	return NewObject<UGSHttpRequestHandler>();
}

bool UGSHttpRequestHandler::IsProcessing() const
{
	return HttpRequest.IsValid() && HttpRequest->GetStatus() == EHttpRequestStatus::Processing;
}

bool UGSHttpRequestHandler::ProcessRequest(const FGSHttpRequestOptions& InOptions)
{
	if (IsProcessing())
	{
		return false;
	}

	if (InOptions.Url.IsEmpty())
	{
		FailRequest(EGSHttpRequestError::InvalidRequest, LOCTEXT("InvalidURL", "Invalid URL provided for the request."));
		return false;
	}

	Options = InOptions;
	Result = FGSHttpResponse();

	HttpRequest = FHttpModule::Get().CreateRequest();
	if (!HttpRequest.IsValid())
	{
		FailRequest(EGSHttpRequestError::InvalidRequest, LOCTEXT("InvalidRequest", "Failed to create HTTP request."));
		return false;
	}

	HttpRequest->SetVerb(MethodToString(Options.Method));
	HttpRequest->SetURL(Options.Url);

	for (const TPair<FString, FString>& Header : Options.Headers)
	{
		HttpRequest->SetHeader(Header.Key, Header.Value);
	}

	const FString ContentType = ContentTypeToString(Options);
	if (!ContentType.IsEmpty())
	{
		HttpRequest->SetHeader(TEXT("Content-Type"), ContentType);
	}

	if (Options.Timeout > 0.0f)
	{
		HttpRequest->SetTimeout(Options.Timeout);
	}

	switch (Options.BodyType)
	{
	case EGSHttpBodyType::None:
		break;
	case EGSHttpBodyType::Text:
		HttpRequest->SetContentAsString(Options.TextBody);
		break;
	case EGSHttpBodyType::Bytes:
		HttpRequest->SetContent(Options.BytesBody);
		break;
	case EGSHttpBodyType::File:
		if (!HttpRequest->SetContentAsStreamedFile(Options.FilepathBody))
		{
			FailRequest(EGSHttpRequestError::InvalidBody, LOCTEXT("InvalidFileBody", "Invalid filepath for HTTP request body."));
			return false;
		}
		break;
	default:
		break;
	}

	HttpRequest->OnRequestProgress64().BindUObject(this, &UGSHttpRequestHandler::OnHttpRequestProgress64);
	HttpRequest->OnHeaderReceived().BindUObject(this, &UGSHttpRequestHandler::OnHttpHeaderReceived);
	HttpRequest->OnProcessRequestComplete().BindUObject(this, &UGSHttpRequestHandler::OnHttpRequestCompleted);

	return HttpRequest->ProcessRequest();
}

bool UGSHttpRequestHandler::CancelRequest()
{
	if (!IsProcessing())
	{
		return false;
	}

	Result.bIsCanceled = true;
	HttpRequest->CancelRequest();
	return true;
}

FString UGSHttpRequestHandler::BytesToString(const TArray<uint8>& Bytes)
{
	if (Bytes.IsEmpty())
	{
		return FString();
	}

	const FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
	return FString(Converter.Length(), Converter.Get());
}

TArray<uint8> UGSHttpRequestHandler::StringToBytes(const FString& String)
{
	TArray<uint8> Bytes;
	const FTCHARToUTF8 Converter(*String);
	Bytes.Append(reinterpret_cast<const uint8*>(Converter.Get()), Converter.Length());
	return Bytes;
}

void UGSHttpRequestHandler::OnHttpRequestProgress64(FHttpRequestPtr InRequest, uint64 InSentBytes, uint64 InReceivedBytes)
{
	Result.BytesSent = static_cast<int64>(InSentBytes);
	Result.BytesReceived = static_cast<int64>(InReceivedBytes);

	if (InRequest.IsValid())
	{
		const int32 UploadLength = InRequest->GetContent().Num();
		if (UploadLength > 0)
		{
			Result.UploadPercentage = (static_cast<float>(InSentBytes) / static_cast<float>(UploadLength)) * 100.0f;
		}

		const FHttpResponsePtr Response = InRequest->GetResponse();
		if (Response.IsValid() && Response->GetContentLength() > 0)
		{
			Result.DownloadPercentage = (static_cast<float>(InReceivedBytes) / static_cast<float>(Response->GetContentLength())) * 100.0f;
		}
	}

	if (OnProgress.IsBound())
	{
		OnProgress.Broadcast(Result);
	}
}

void UGSHttpRequestHandler::OnHttpHeaderReceived(FHttpRequestPtr InRequest, const FString& InKey, const FString& InValue)
{
	Result.Headers.Add(InKey, InValue);
	if (InKey.Equals(TEXT("Content-Type"), ESearchCase::IgnoreCase))
	{
		Result.ContentType = InValue;
	}

	if (OnHeaderReceived.IsBound())
	{
		OnHeaderReceived.Broadcast(Result);
	}
}

void UGSHttpRequestHandler::OnHttpRequestCompleted(FHttpRequestPtr InRequest, FHttpResponsePtr InResponse, bool bInSuccess)
{
	if (!InRequest.IsValid())
	{
		FailRequest(EGSHttpRequestError::InvalidRequest, LOCTEXT("CompletedInvalidRequest", "Invalid request object."));
		return;
	}

	Result.ElapsedTime = InRequest->GetElapsedTime();
	Result.Status = EHttpRequestStatus::ToString(InRequest->GetStatus());
	Result.bIsFinished = EHttpRequestStatus::IsFinished(InRequest->GetStatus());

	if (InResponse.IsValid())
	{
		Result.Code = InResponse->GetResponseCode();
		Result.ContentType = InResponse->GetContentType();
		Result.bIsResponseCodeOk = EHttpResponseCodes::IsOk(Result.Code);
		Result.ContentAsString = InResponse->GetContentAsString();
		Result.ContentAsBytes = InResponse->GetContent();

		for (const FString& Header : InResponse->GetAllHeaders())
		{
			FString Key;
			FString Value;
			if (Header.Split(TEXT(":"), &Key, &Value))
			{
				Result.Headers.Add(Key.TrimStartAndEnd(), Value.TrimStartAndEnd());
			}
		}
	}

	if (InResponse.IsValid() && Result.bIsResponseCodeOk)
	{
		Result.bWasSuccessful = true;
		if (OnCompleted.IsBound())
		{
			OnCompleted.Broadcast(Result);
		}
		FinishLifetime();
		return;
	}

	if (Result.bIsCanceled)
	{
		FailRequest(EGSHttpRequestError::Canceled, LOCTEXT("Canceled", "Request canceled by user."));
	}
	else if (InRequest->GetStatus() == EHttpRequestStatus::Failed && InRequest->GetFailureReason() == EHttpFailureReason::TimedOut)
	{
		Result.bIsTimedOut = true;
		FailRequest(EGSHttpRequestError::TimedOut, LOCTEXT("TimedOut", "Request timed out."));
	}
	else if (InRequest->GetStatus() == EHttpRequestStatus::Failed && InRequest->GetFailureReason() == EHttpFailureReason::ConnectionError)
	{
		FailRequest(EGSHttpRequestError::Connection, LOCTEXT("Connection", "Request failed due to network connection."));
	}
	else if (!InResponse.IsValid())
	{
		FailRequest(EGSHttpRequestError::InvalidResponse, LOCTEXT("InvalidResponse", "Invalid HTTP response."));
	}
	else if (!bInSuccess)
	{
		FailRequest(EGSHttpRequestError::FailedRequest, LOCTEXT("FailedRequest", "Request failed but returned an HTTP response."));
	}
	else
	{
		FailRequest(EGSHttpRequestError::FailedRequest, LOCTEXT("FailedRequest", "Request completed with a failed status."));
	}
}

void UGSHttpRequestHandler::FailRequest(EGSHttpRequestError InReason, const FText& InError)
{
	Result.bWasSuccessful = false;
	Result.bIsFinished = true;
	Result.ErrorReason = InReason;
	Result.Error = InError;

	if (OnFailed.IsBound())
	{
		OnFailed.Broadcast(Result);
	}
	FinishLifetime();
}

void UGSHttpRequestHandler::FinishLifetime()
{
	if (IsRooted())
	{
		RemoveFromRoot();
	}
}

FString UGSHttpRequestHandler::MethodToString(EGSHttpMethod Method)
{
	switch (Method)
	{
	case EGSHttpMethod::Post:
		return TEXT("POST");
	case EGSHttpMethod::Put:
		return TEXT("PUT");
	case EGSHttpMethod::Delete:
		return TEXT("DELETE");
	case EGSHttpMethod::Head:
		return TEXT("HEAD");
	case EGSHttpMethod::Patch:
		return TEXT("PATCH");
	case EGSHttpMethod::Get:
	default:
		return TEXT("GET");
	}
}

FString UGSHttpRequestHandler::ContentTypeToString(const FGSHttpRequestOptions& InOptions)
{
	if (!InOptions.CustomContentType.IsEmpty())
	{
		return InOptions.CustomContentType;
	}

	switch (InOptions.ContentType)
	{
	case EGSHttpContentType::ApplicationJson:
		return TEXT("application/json");
	case EGSHttpContentType::TextPlain:
		return TEXT("text/plain");
	case EGSHttpContentType::FormUrlEncoded:
		return TEXT("application/x-www-form-urlencoded");
	case EGSHttpContentType::MultipartFormData:
		return TEXT("multipart/form-data");
	case EGSHttpContentType::OctetStream:
		return TEXT("application/octet-stream");
	case EGSHttpContentType::Custom:
	default:
		return FString();
	}
}

#undef LOCTEXT_NAMESPACE
