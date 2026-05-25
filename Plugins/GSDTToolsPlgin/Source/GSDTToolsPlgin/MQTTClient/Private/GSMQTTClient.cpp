#include "GSMQTTClient.h"

FGSMQTTClient::~FGSMQTTClient()
{
	Disconnect();
}

bool FGSMQTTClient::Connect(const FGSMQTTConnectionOptions& Options, const TMap<FString, EGSMQTTQoS>& Subscriptions, FString& OutError)
{
	Disconnect();

	Worker = MakeUnique<FGSMQTTWorker>(Options, Subscriptions);
	Thread.Reset(FRunnableThread::Create(Worker.Get(), TEXT("GSDT MQTT Worker")));
	if (!Thread.IsValid())
	{
		Worker.Reset();
		OutError = TEXT("Failed to start MQTT worker thread.");
		return false;
	}

	return true;
}

void FGSMQTTClient::Disconnect()
{
	if (Worker.IsValid())
	{
		Worker->RequestDisconnect();
	}

	if (Thread.IsValid())
	{
		Thread->WaitForCompletion();
		Thread.Reset();
	}

	Worker.Reset();
}

void FGSMQTTClient::Subscribe(const FString& TopicFilter, EGSMQTTQoS QoS)
{
	if (Worker.IsValid())
	{
		Worker->EnqueueSubscribe(TopicFilter, QoS);
	}
}

void FGSMQTTClient::Unsubscribe(const FString& TopicFilter)
{
	if (Worker.IsValid())
	{
		Worker->EnqueueUnsubscribe(TopicFilter);
	}
}

void FGSMQTTClient::TickEvents()
{
	if (!Worker.IsValid())
	{
		return;
	}

	FGSMQTTWorkerEvent Event;
	while (Worker->DequeueEvent(Event))
	{
		switch (Event.Type)
		{
		case EGSMQTTWorkerEventType::Connected:
			if (OnConnected)
			{
				OnConnected();
			}
			break;
		case EGSMQTTWorkerEventType::Disconnected:
			if (OnDisconnected)
			{
				OnDisconnected(Event.Text);
			}
			break;
		case EGSMQTTWorkerEventType::Reconnecting:
			if (OnReconnecting)
			{
				OnReconnecting(Event.Attempt, Event.Text);
			}
			break;
		case EGSMQTTWorkerEventType::Message:
			if (OnMessage)
			{
				OnMessage(Event.Message);
			}
			break;
		case EGSMQTTWorkerEventType::Error:
			if (OnError)
			{
				OnError(Event.Text);
			}
			break;
		}
	}
}

bool FGSMQTTClient::IsRunning() const
{
	return Worker.IsValid() && Thread.IsValid();
}
