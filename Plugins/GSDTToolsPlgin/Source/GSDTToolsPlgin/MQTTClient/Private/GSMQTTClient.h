#pragma once

#include "CoreMinimal.h"
#include "GSMQTTWorker.h"
#include "HAL/RunnableThread.h"

class FGSMQTTClient
{
public:
	using FConnectedDelegate = TFunction<void()>;
	using FDisconnectedDelegate = TFunction<void(const FString&)>;
	using FReconnectingDelegate = TFunction<void(int32, const FString&)>;
	using FMessageDelegate = TFunction<void(const FGSMQTTMessage&)>;
	using FErrorDelegate = TFunction<void(const FString&)>;

	~FGSMQTTClient();

	bool Connect(const FGSMQTTConnectionOptions& Options, const TMap<FString, EGSMQTTQoS>& Subscriptions, FString& OutError);
	void Disconnect();
	void Subscribe(const FString& TopicFilter, EGSMQTTQoS QoS);
	void Unsubscribe(const FString& TopicFilter);
	void TickEvents();
	bool IsRunning() const;

	FConnectedDelegate OnConnected;
	FDisconnectedDelegate OnDisconnected;
	FReconnectingDelegate OnReconnecting;
	FMessageDelegate OnMessage;
	FErrorDelegate OnError;

private:
	TUniquePtr<FGSMQTTWorker> Worker;
	TUniquePtr<FRunnableThread> Thread;
};
