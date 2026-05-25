#include "GSMQTTSubsystem.h"

#include "GSMQTTClient.h"
#include "GSMQTTTopicFilter.h"

UGSMQTTSubsystem::~UGSMQTTSubsystem() = default;

void FGSMQTTClientDeleter::operator()(FGSMQTTClient* InClient) const
{
	delete InClient;
}

void UGSMQTTSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Client.Reset(new FGSMQTTClient());
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UGSMQTTSubsystem::TickMQTT));
}

void UGSMQTTSubsystem::Deinitialize()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}

	if (Client.IsValid())
	{
		Client->Disconnect();
		Client.Reset();
	}

	Subscriptions.Reset();
	SetConnectionState(EGSMQTTConnectionState::Disconnected);
	Super::Deinitialize();
}

bool UGSMQTTSubsystem::TickMQTT(float DeltaTime)
{
	if (Client.IsValid())
	{
		Client->TickEvents();
	}

	return true;
}

bool UGSMQTTSubsystem::ConnectMQTT(const FGSMQTTConnectionOptions& Options)
{
	FString Error;
	if (!ValidateConnectionOptions(Options, Error))
	{
		HandleError(Error);
		return false;
	}

	if (!Client.IsValid())
	{
		Client.Reset(new FGSMQTTClient());
	}

	Client->OnConnected = [this]()
	{
		HandleConnected();
	};
	Client->OnDisconnected = [this](const FString& Reason)
	{
		HandleDisconnected(Reason);
	};
	Client->OnReconnecting = [this](int32 Attempt, const FString& Reason)
	{
		HandleReconnecting(Attempt, Reason);
	};
	Client->OnMessage = [this](const FGSMQTTMessage& Message)
	{
		HandleMessageReceived(Message);
	};
	Client->OnError = [this](const FString& InError)
	{
		HandleError(InError);
	};

	bManualDisconnect = false;
	SetConnectionState(EGSMQTTConnectionState::Connecting);
	if (!Client->Connect(Options, Subscriptions, Error))
	{
		SetConnectionState(EGSMQTTConnectionState::Disconnected);
		HandleError(Error);
		return false;
	}

	return true;
}

void UGSMQTTSubsystem::DisconnectMQTT()
{
	bManualDisconnect = true;
	if (Client.IsValid())
	{
		Client->Disconnect();
	}

	SetConnectionState(EGSMQTTConnectionState::Disconnected);
	OnMQTTDisconnected.Broadcast(TEXT("Disconnected by user."));
}

bool UGSMQTTSubsystem::SubscribeMQTT(const FString& TopicFilter, EGSMQTTQoS QoS)
{
	if (!FGSMQTTTopicFilter::IsValidFilter(TopicFilter))
	{
		HandleError(FString::Printf(TEXT("Invalid MQTT topic filter: %s"), *TopicFilter));
		return false;
	}

	Subscriptions.FindOrAdd(TopicFilter) = QoS;
	if (Client.IsValid())
	{
		Client->Subscribe(TopicFilter, QoS);
	}

	return true;
}

bool UGSMQTTSubsystem::UnsubscribeMQTT(const FString& TopicFilter)
{
	if (!FGSMQTTTopicFilter::IsValidFilter(TopicFilter))
	{
		HandleError(FString::Printf(TEXT("Invalid MQTT topic filter: %s"), *TopicFilter));
		return false;
	}

	Subscriptions.Remove(TopicFilter);
	if (Client.IsValid())
	{
		Client->Unsubscribe(TopicFilter);
	}

	return true;
}

bool UGSMQTTSubsystem::IsMQTTConnected() const
{
	return ConnectionState == EGSMQTTConnectionState::Connected;
}

EGSMQTTConnectionState UGSMQTTSubsystem::GetMQTTConnectionState() const
{
	return ConnectionState;
}

void UGSMQTTSubsystem::HandleConnected()
{
	SetConnectionState(EGSMQTTConnectionState::Connected);
	OnMQTTConnected.Broadcast();
}

void UGSMQTTSubsystem::HandleDisconnected(const FString& Reason)
{
	SetConnectionState(EGSMQTTConnectionState::Disconnected);
	OnMQTTDisconnected.Broadcast(Reason);
}

void UGSMQTTSubsystem::HandleReconnecting(int32 Attempt, const FString& Reason)
{
	SetConnectionState(EGSMQTTConnectionState::Reconnecting);
	OnMQTTReconnecting.Broadcast(Attempt, Reason);
}

void UGSMQTTSubsystem::HandleMessageReceived(const FGSMQTTMessage& Message)
{
	OnMQTTMessageReceived.Broadcast(Message);
}

void UGSMQTTSubsystem::HandleError(const FString& Error)
{
	if (!Error.IsEmpty())
	{
		OnMQTTError.Broadcast(Error);
	}
}

void UGSMQTTSubsystem::SetConnectionState(EGSMQTTConnectionState NewState)
{
	ConnectionState = NewState;
}

bool UGSMQTTSubsystem::ValidateConnectionOptions(const FGSMQTTConnectionOptions& Options, FString& OutError) const
{
	if (Options.Host.IsEmpty())
	{
		OutError = TEXT("MQTT host is empty.");
		return false;
	}

	if (Options.Port <= 0 || Options.Port > 65535)
	{
		OutError = TEXT("MQTT port must be between 1 and 65535.");
		return false;
	}

	if (Options.ClientId.IsEmpty())
	{
		OutError = TEXT("MQTT ClientId is empty.");
		return false;
	}

	if (Options.KeepAliveSeconds < 0)
	{
		OutError = TEXT("MQTT keep-alive must be zero or greater.");
		return false;
	}

	if (Options.ReconnectIntervalSeconds <= 0.0f)
	{
		OutError = TEXT("MQTT reconnect interval must be greater than zero.");
		return false;
	}

	return true;
}
