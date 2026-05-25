#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "GSMQTTPacket.h"
#include "HAL/CriticalSection.h"
#include "HAL/Runnable.h"
#include "HAL/ThreadSafeBool.h"
#include "Sockets.h"

enum class EGSMQTTWorkerEventType : uint8
{
	Connected,
	Disconnected,
	Reconnecting,
	Message,
	Error
};

struct FGSMQTTWorkerEvent
{
	EGSMQTTWorkerEventType Type = EGSMQTTWorkerEventType::Error;
	FString Text;
	FGSMQTTMessage Message;
	int32 Attempt = 0;
};

enum class EGSMQTTWorkerCommandType : uint8
{
	Subscribe,
	Unsubscribe,
	Disconnect
};

struct FGSMQTTWorkerCommand
{
	EGSMQTTWorkerCommandType Type = EGSMQTTWorkerCommandType::Subscribe;
	FString TopicFilter;
	EGSMQTTQoS QoS = EGSMQTTQoS::AtMostOnce;
};

class FGSMQTTWorker : public FRunnable
{
public:
	FGSMQTTWorker(const FGSMQTTConnectionOptions& InOptions, const TMap<FString, EGSMQTTQoS>& InSubscriptions);
	virtual ~FGSMQTTWorker() override;

	virtual bool Init() override;
	virtual uint32 Run() override;
	virtual void Stop() override;
	virtual void Exit() override;

	void EnqueueSubscribe(const FString& TopicFilter, EGSMQTTQoS QoS);
	void EnqueueUnsubscribe(const FString& TopicFilter);
	void RequestDisconnect();
	bool DequeueEvent(FGSMQTTWorkerEvent& OutEvent);

private:
	bool ConnectOnce(FString& OutError);
	void ConnectionLoop();
	bool ReadPacket(EGSMQTTPacketType& OutType, uint8& OutFlags, TArray<uint8>& OutBody, FString& OutError);
	bool SendPacket(const TArray<uint8>& Packet, FString& OutError);
	bool ReceiveExact(uint8* Buffer, int32 Count, FString& OutError);
	bool HandlePacket(EGSMQTTPacketType Type, uint8 Flags, const TArray<uint8>& Body, FString& OutError);
	bool HandlePublish(uint8 Flags, const TArray<uint8>& Body, FString& OutError);
	bool DeliverPendingQoS2Publish(uint16 PacketId, FString& OutError);
	bool ProcessCommands(FString& OutError);
	bool RestoreSubscriptions(FString& OutError);
	bool SendSubscribe(const FString& TopicFilter, EGSMQTTQoS QoS, FString& OutError);
	bool SendUnsubscribe(const FString& TopicFilter, FString& OutError);
	void SendEvent(const FGSMQTTWorkerEvent& Event);
	void SendError(const FString& Error);
	void CloseSocket();
	void CloseSocketForStop();
	uint16 NextPacketId();
	bool ShouldStop() const;

	FGSMQTTConnectionOptions Options;
	TMap<FString, EGSMQTTQoS> Subscriptions;
	FCriticalSection SubscriptionCriticalSection;
	TQueue<FGSMQTTWorkerCommand, EQueueMode::Mpsc> CommandQueue;
	TQueue<FGSMQTTWorkerEvent, EQueueMode::Mpsc> EventQueue;
	TMap<uint16, FGSMQTTPublishPacket> PendingQoS2Publishes;
	FThreadSafeBool bStopRequested = false;
	FThreadSafeBool bManualDisconnect = false;
	FSocket* Socket = nullptr;
	uint16 PacketIdCounter = 1;
	double LastSendSeconds = 0.0;
	double LastReceiveSeconds = 0.0;
};
