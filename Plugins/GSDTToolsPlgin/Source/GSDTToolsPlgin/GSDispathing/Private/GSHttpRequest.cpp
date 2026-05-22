#include "GSHttpRequest.h"

UGSHttpRequest* UGSHttpRequest::AsyncHttpRequest(UObject* WorldContextObject, const FGSHttpRequestOptions& Options, UGSHttpRequestHandler*& OutHandler)
{
	UGSHttpRequest* Node = NewObject<UGSHttpRequest>();
	Node->Options = Options;
	Node->HttpRequest = UGSHttpRequestHandler::CreateHttpRequest(WorldContextObject);
	Node->HttpRequest->AddToRoot();
	OutHandler = Node->HttpRequest;
	Node->AddToRoot();
	return Node;
}

void UGSHttpRequest::Activate()
{
	if (!HttpRequest)
	{
		RemoveFromRoot();
		return;
	}

	if (bActive)
	{
		HttpRequest->CancelRequest();
		bActive = false;
	}

	HttpRequest->OnFailed.AddUniqueDynamic(this, &UGSHttpRequest::OnRequestFailed);
	HttpRequest->OnCompleted.AddUniqueDynamic(this, &UGSHttpRequest::OnRequestCompleted);
	HttpRequest->OnProgress.AddUniqueDynamic(this, &UGSHttpRequest::OnRequestProgress);

	bActive = HttpRequest->ProcessRequest(Options);
	if (!bActive)
	{
		RemoveFromRoot();
	}
}

void UGSHttpRequest::OnRequestCompleted(const FGSHttpResponse& InResult)
{
	bActive = false;
	if (Completed.IsBound())
	{
		Completed.Broadcast(InResult);
	}
	RemoveFromRoot();
}

void UGSHttpRequest::OnRequestFailed(const FGSHttpResponse& InResult)
{
	bActive = false;
	if (Failed.IsBound())
	{
		Failed.Broadcast(InResult);
	}
	RemoveFromRoot();
}

void UGSHttpRequest::OnRequestProgress(const FGSHttpResponse& InResult)
{
	if (Progress.IsBound())
	{
		Progress.Broadcast(InResult);
	}
}
