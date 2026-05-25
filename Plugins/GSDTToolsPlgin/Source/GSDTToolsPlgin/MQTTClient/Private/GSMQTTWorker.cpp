#include "GSMQTTWorker.h"

#include "IPAddress.h"
#include "Misc/ScopeLock.h"
#include "SocketSubsystem.h"

namespace
{
	constexpr double SocketWaitSeconds = 0.1;
	constexpr double ConnectRetryYieldSeconds = 0.05;
	constexpr int32 ReceiveScratchSize = 4096;

	FString PayloadToString(const TArray<uint8>& Payload)
	{
		if (Payload.IsEmpty())
		{
			return FString();
		}

		FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Payload.GetData()), Payload.Num());
		return FString(Converter.Length(), Converter.Get());
	}
}

FGSMQTTWorker::FGSMQTTWorker(const FGSMQTTConnectionOptions& InOptions, const TMap<FString, EGSMQTTQoS>& InSubscriptions)
	: Options(InOptions)
	, Subscriptions(InSubscriptions)
{
}

FGSMQTTWorker::~FGSMQTTWorker()
{
	CloseSocket();
}

bool FGSMQTTWorker::Init()
{
	return true;
}

uint32 FGSMQTTWorker::Run()
{
	int32 Attempt = 0;
	while (!ShouldStop())
	{
		FString Error;
		if (ConnectOnce(Error))
		{
			Attempt = 0;
			SendEvent({ EGSMQTTWorkerEventType::Connected });
			ConnectionLoop();
		}
		else if (!Error.IsEmpty())
		{
			SendError(Error);
		}

		CloseSocket();
		if (ShouldStop() || bManualDisconnect)
		{
			break;
		}

		++Attempt;
		FGSMQTTWorkerEvent ReconnectEvent;
		ReconnectEvent.Type = EGSMQTTWorkerEventType::Reconnecting;
		ReconnectEvent.Attempt = Attempt;
		ReconnectEvent.Text = Error.IsEmpty() ? TEXT("MQTT connection closed.") : Error;
		SendEvent(ReconnectEvent);

		const double WaitUntil = FPlatformTime::Seconds() + FMath::Max(0.1f, Options.ReconnectIntervalSeconds);
		while (!ShouldStop() && FPlatformTime::Seconds() < WaitUntil)
		{
			FPlatformProcess::Sleep(ConnectRetryYieldSeconds);
		}
	}

	SendEvent({ EGSMQTTWorkerEventType::Disconnected, bManualDisconnect ? TEXT("Disconnected by user.") : TEXT("MQTT worker stopped.") });
	return 0;
}

void FGSMQTTWorker::Stop()
{
	bStopRequested = true;
	CloseSocketForStop();
}

void FGSMQTTWorker::Exit()
{
	CloseSocket();
}

void FGSMQTTWorker::EnqueueSubscribe(const FString& TopicFilter, EGSMQTTQoS QoS)
{
	{
		FScopeLock Lock(&SubscriptionCriticalSection);
		Subscriptions.FindOrAdd(TopicFilter) = QoS;
	}

	FGSMQTTWorkerCommand Command;
	Command.Type = EGSMQTTWorkerCommandType::Subscribe;
	Command.TopicFilter = TopicFilter;
	Command.QoS = QoS;
	CommandQueue.Enqueue(Command);
}

void FGSMQTTWorker::EnqueueUnsubscribe(const FString& TopicFilter)
{
	{
		FScopeLock Lock(&SubscriptionCriticalSection);
		Subscriptions.Remove(TopicFilter);
	}

	FGSMQTTWorkerCommand Command;
	Command.Type = EGSMQTTWorkerCommandType::Unsubscribe;
	Command.TopicFilter = TopicFilter;
	CommandQueue.Enqueue(Command);
}

void FGSMQTTWorker::RequestDisconnect()
{
	bManualDisconnect = true;
	FGSMQTTWorkerCommand Command;
	Command.Type = EGSMQTTWorkerCommandType::Disconnect;
	CommandQueue.Enqueue(Command);
	bStopRequested = true;
	CloseSocketForStop();
}

bool FGSMQTTWorker::DequeueEvent(FGSMQTTWorkerEvent& OutEvent)
{
	return EventQueue.Dequeue(OutEvent);
}

bool FGSMQTTWorker::ConnectOnce(FString& OutError)
{
	ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SocketSubsystem)
	{
		OutError = TEXT("Socket subsystem is unavailable.");
		return false;
	}

	FAddressInfoResult AddressInfo = SocketSubsystem->GetAddressInfo(*Options.Host, *FString::FromInt(Options.Port), EAddressInfoFlags::Default, NAME_None, SOCKTYPE_Streaming);
	if (AddressInfo.Results.Num() == 0)
	{
		OutError = FString::Printf(TEXT("Failed to resolve MQTT host: %s"), *Options.Host);
		return false;
	}

	Socket = SocketSubsystem->CreateSocket(NAME_Stream, TEXT("GSDT MQTT Client"), false);
	if (!Socket)
	{
		OutError = TEXT("Failed to create MQTT socket.");
		return false;
	}

	Socket->SetNonBlocking(false);
	Socket->SetNoDelay(true);

	TSharedRef<FInternetAddr> Address = AddressInfo.Results[0].Address;
	Address->SetPort(Options.Port);
	if (!Socket->Connect(*Address))
	{
		OutError = FString::Printf(TEXT("Failed to connect MQTT broker: %s"), *Address->ToString(true));
		return false;
	}

	TArray<uint8> ConnectPacket;
	if (!FGSMQTTPacket::BuildConnect(Options, ConnectPacket, OutError) || !SendPacket(ConnectPacket, OutError))
	{
		return false;
	}

	EGSMQTTPacketType Type;
	uint8 Flags = 0;
	TArray<uint8> Body;
	if (!ReadPacket(Type, Flags, Body, OutError))
	{
		return false;
	}

	if (Type != EGSMQTTPacketType::ConnAck)
	{
		OutError = TEXT("MQTT broker did not return CONNACK.");
		return false;
	}

	bool bAccepted = false;
	if (!FGSMQTTPacket::DecodeConnAck(Body, bAccepted, OutError) || !bAccepted)
	{
		return false;
	}

	LastSendSeconds = FPlatformTime::Seconds();
	LastReceiveSeconds = LastSendSeconds;
	return RestoreSubscriptions(OutError);
}

void FGSMQTTWorker::ConnectionLoop()
{
	FString Error;
	while (!ShouldStop())
	{
		if (!ProcessCommands(Error))
		{
			SendError(Error);
			break;
		}

		const double Now = FPlatformTime::Seconds();
		if (Options.KeepAliveSeconds > 0 && Now - LastSendSeconds >= Options.KeepAliveSeconds)
		{
			TArray<uint8> PingPacket;
			FGSMQTTPacket::BuildPingReq(PingPacket);
			if (!SendPacket(PingPacket, Error))
			{
				SendError(Error);
				break;
			}
		}

		if (Options.KeepAliveSeconds > 0 && Now - LastReceiveSeconds > Options.KeepAliveSeconds * 2.0)
		{
			SendError(TEXT("MQTT keep-alive timeout."));
			break;
		}

		if (!Socket || !Socket->Wait(ESocketWaitConditions::WaitForRead, FTimespan::FromSeconds(SocketWaitSeconds)))
		{
			continue;
		}

		EGSMQTTPacketType Type;
		uint8 Flags = 0;
		TArray<uint8> Body;
		if (!ReadPacket(Type, Flags, Body, Error) || !HandlePacket(Type, Flags, Body, Error))
		{
			SendError(Error);
			break;
		}
	}
}

bool FGSMQTTWorker::ReadPacket(EGSMQTTPacketType& OutType, uint8& OutFlags, TArray<uint8>& OutBody, FString& OutError)
{
	uint8 Header = 0;
	if (!ReceiveExact(&Header, 1, OutError) || !FGSMQTTPacket::DecodeFixedHeaderByte(Header, OutType, OutFlags))
	{
		if (OutError.IsEmpty())
		{
			OutError = TEXT("Malformed MQTT fixed header.");
		}
		return false;
	}

	int32 Multiplier = 1;
	int32 RemainingLength = 0;
	bool bComplete = false;
	for (int32 Index = 0; Index < 4 && !bComplete; ++Index)
	{
		uint8 EncodedByte = 0;
		if (!ReceiveExact(&EncodedByte, 1, OutError) || !FGSMQTTPacket::DecodeRemainingLengthByte(EncodedByte, Multiplier, RemainingLength, bComplete))
		{
			if (OutError.IsEmpty())
			{
				OutError = TEXT("Malformed MQTT remaining length.");
			}
			return false;
		}
	}

	if (!bComplete)
	{
		OutError = TEXT("MQTT remaining length is too long.");
		return false;
	}

	OutBody.Reset();
	if (RemainingLength == 0)
	{
		LastReceiveSeconds = FPlatformTime::Seconds();
		return true;
	}

	OutBody.SetNumUninitialized(RemainingLength);
	if (!ReceiveExact(OutBody.GetData(), RemainingLength, OutError))
	{
		return false;
	}

	LastReceiveSeconds = FPlatformTime::Seconds();
	return true;
}

bool FGSMQTTWorker::SendPacket(const TArray<uint8>& Packet, FString& OutError)
{
	if (!Socket)
	{
		OutError = TEXT("MQTT socket is not connected.");
		return false;
	}

	int32 TotalSent = 0;
	while (TotalSent < Packet.Num())
	{
		int32 Sent = 0;
		if (!Socket->Send(Packet.GetData() + TotalSent, Packet.Num() - TotalSent, Sent) || Sent <= 0)
		{
			OutError = TEXT("Failed to send MQTT packet.");
			return false;
		}
		TotalSent += Sent;
	}

	LastSendSeconds = FPlatformTime::Seconds();
	return true;
}

bool FGSMQTTWorker::ReceiveExact(uint8* Buffer, int32 Count, FString& OutError)
{
	int32 ReceivedTotal = 0;
	while (!ShouldStop() && ReceivedTotal < Count)
	{
		if (!Socket)
		{
			OutError = TEXT("MQTT socket closed.");
			return false;
		}

		int32 BytesRead = 0;
		const int32 Remaining = FMath::Min(Count - ReceivedTotal, ReceiveScratchSize);
		if (!Socket->Recv(Buffer + ReceivedTotal, Remaining, BytesRead))
		{
			OutError = TEXT("Failed to receive MQTT packet.");
			return false;
		}

		if (BytesRead <= 0)
		{
			if (!Socket->Wait(ESocketWaitConditions::WaitForRead, FTimespan::FromSeconds(SocketWaitSeconds)))
			{
				continue;
			}
			continue;
		}

		ReceivedTotal += BytesRead;
	}

	if (ReceivedTotal != Count)
	{
		OutError = TEXT("MQTT receive was interrupted.");
		return false;
	}

	return true;
}

bool FGSMQTTWorker::HandlePacket(EGSMQTTPacketType Type, uint8 Flags, const TArray<uint8>& Body, FString& OutError)
{
	switch (Type)
	{
	case EGSMQTTPacketType::Publish:
		return HandlePublish(Flags, Body, OutError);
	case EGSMQTTPacketType::PingResp:
		return true;
	case EGSMQTTPacketType::SubAck:
	case EGSMQTTPacketType::UnsubAck:
	case EGSMQTTPacketType::PubAck:
	case EGSMQTTPacketType::PubRec:
	case EGSMQTTPacketType::PubComp:
		return true;
	case EGSMQTTPacketType::PubRel:
	{
		uint16 PacketId = 0;
		if (!FGSMQTTPacket::DecodePacketId(Body, PacketId, OutError))
		{
			return false;
		}
		TArray<uint8> Ack;
		return FGSMQTTPacket::BuildAck(EGSMQTTPacketType::PubComp, PacketId, Ack) && SendPacket(Ack, OutError) && DeliverPendingQoS2Publish(PacketId, OutError);
	}
	default:
		OutError = TEXT("Unsupported MQTT packet received.");
		return false;
	}
}

bool FGSMQTTWorker::HandlePublish(uint8 Flags, const TArray<uint8>& Body, FString& OutError)
{
	FGSMQTTPublishPacket Publish;
	if (!FGSMQTTPacket::DecodePublish(Flags, Body, Publish, OutError))
	{
		return false;
	}

	if (Publish.QoS == EGSMQTTQoS::AtLeastOnce)
	{
		TArray<uint8> Ack;
		if (!FGSMQTTPacket::BuildAck(EGSMQTTPacketType::PubAck, Publish.PacketId, Ack) || !SendPacket(Ack, OutError))
		{
			return false;
		}
	}
	else if (Publish.QoS == EGSMQTTQoS::ExactlyOnce)
	{
		TArray<uint8> Ack;
		if (!FGSMQTTPacket::BuildAck(EGSMQTTPacketType::PubRec, Publish.PacketId, Ack) || !SendPacket(Ack, OutError))
		{
			return false;
		}
		PendingQoS2Publishes.FindOrAdd(Publish.PacketId) = MoveTemp(Publish);
		return true;
	}

	FGSMQTTWorkerEvent Event;
	Event.Type = EGSMQTTWorkerEventType::Message;
	Event.Message.Topic = Publish.Topic;
	Event.Message.PayloadString = PayloadToString(Publish.Payload);
	Event.Message.PayloadBytes = MoveTemp(Publish.Payload);
	Event.Message.QoS = Publish.QoS;
	Event.Message.bRetain = Publish.bRetain;
	Event.Message.PacketId = Publish.PacketId;
	SendEvent(Event);
	return true;
}

bool FGSMQTTWorker::DeliverPendingQoS2Publish(uint16 PacketId, FString& OutError)
{
	FGSMQTTPublishPacket Publish;
	if (!PendingQoS2Publishes.RemoveAndCopyValue(PacketId, Publish))
	{
		OutError = FString::Printf(TEXT("MQTT QoS 2 PUBREL has no pending PUBLISH. PacketId: %d"), PacketId);
		return false;
	}

	FGSMQTTWorkerEvent Event;
	Event.Type = EGSMQTTWorkerEventType::Message;
	Event.Message.Topic = Publish.Topic;
	Event.Message.PayloadString = PayloadToString(Publish.Payload);
	Event.Message.PayloadBytes = MoveTemp(Publish.Payload);
	Event.Message.QoS = Publish.QoS;
	Event.Message.bRetain = Publish.bRetain;
	Event.Message.PacketId = Publish.PacketId;
	SendEvent(Event);
	return true;
}

bool FGSMQTTWorker::ProcessCommands(FString& OutError)
{
	FGSMQTTWorkerCommand Command;
	while (CommandQueue.Dequeue(Command))
	{
		if (Command.Type == EGSMQTTWorkerCommandType::Disconnect)
		{
			TArray<uint8> DisconnectPacket;
			FGSMQTTPacket::BuildDisconnect(DisconnectPacket);
			SendPacket(DisconnectPacket, OutError);
			bManualDisconnect = true;
			return false;
		}

		if (Command.Type == EGSMQTTWorkerCommandType::Subscribe)
		{
			if (!SendSubscribe(Command.TopicFilter, Command.QoS, OutError))
			{
				return false;
			}
		}
		else if (Command.Type == EGSMQTTWorkerCommandType::Unsubscribe)
		{
			if (!SendUnsubscribe(Command.TopicFilter, OutError))
			{
				return false;
			}
		}
	}

	return true;
}

bool FGSMQTTWorker::RestoreSubscriptions(FString& OutError)
{
	TMap<FString, EGSMQTTQoS> Snapshot;
	{
		FScopeLock Lock(&SubscriptionCriticalSection);
		Snapshot = Subscriptions;
	}

	for (const TPair<FString, EGSMQTTQoS>& Pair : Snapshot)
	{
		if (!SendSubscribe(Pair.Key, Pair.Value, OutError))
		{
			return false;
		}
	}

	return true;
}

bool FGSMQTTWorker::SendSubscribe(const FString& TopicFilter, EGSMQTTQoS QoS, FString& OutError)
{
	TArray<uint8> Packet;
	if (!FGSMQTTPacket::BuildSubscribe(NextPacketId(), TopicFilter, QoS, Packet, OutError))
	{
		return false;
	}

	return SendPacket(Packet, OutError);
}

bool FGSMQTTWorker::SendUnsubscribe(const FString& TopicFilter, FString& OutError)
{
	TArray<uint8> Packet;
	if (!FGSMQTTPacket::BuildUnsubscribe(NextPacketId(), TopicFilter, Packet, OutError))
	{
		return false;
	}

	return SendPacket(Packet, OutError);
}

void FGSMQTTWorker::SendEvent(const FGSMQTTWorkerEvent& Event)
{
	EventQueue.Enqueue(Event);
}

void FGSMQTTWorker::SendError(const FString& Error)
{
	if (!Error.IsEmpty())
	{
		SendEvent({ EGSMQTTWorkerEventType::Error, Error });
	}
}

void FGSMQTTWorker::CloseSocket()
{
	if (Socket)
	{
		Socket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);
		Socket = nullptr;
	}
}

void FGSMQTTWorker::CloseSocketForStop()
{
	if (Socket)
	{
		Socket->Close();
	}
}

uint16 FGSMQTTWorker::NextPacketId()
{
	const uint16 PacketId = PacketIdCounter++;
	if (PacketIdCounter == 0)
	{
		PacketIdCounter = 1;
	}
	return PacketId == 0 ? NextPacketId() : PacketId;
}

bool FGSMQTTWorker::ShouldStop() const
{
	return bStopRequested;
}
