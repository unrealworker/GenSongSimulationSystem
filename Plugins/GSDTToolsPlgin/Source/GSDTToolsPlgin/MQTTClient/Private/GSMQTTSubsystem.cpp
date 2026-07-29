#include "GSMQTTSubsystem.h"

#include "GSMQTTClient.h"
#include "GSMQTTPacket.h"
#include "GSMQTTTopicFilter.h"
#include "HAL/RunnableThread.h"
#include "IPAddress.h"
#include "Sockets.h"
#include "SocketSubsystem.h"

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

// ====================================================================
// MQTT 连通性检测
// ====================================================================

/** 后台线程 worker：连接 + 发 CONNECT + 读 CONNACK + 断开 */
struct FGSMQTTTestSharedState : public FRunnable
{
	FString Host;
	int32 Port = 0;
	FString Username;
	FString Password;
	float TimeoutSeconds = 5.0f;
	FGSMQTTConnectionTestResult TestResult;
	FThreadSafeBool bCompleted{false};

	virtual uint32 Run() override
	{
		const double StartTime = FPlatformTime::Seconds();

		ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (!SocketSubsystem)
		{
			TestResult.bSuccess = false;
			TestResult.ErrorMessage = TEXT("Socket subsystem unavailable.");
			bCompleted = true;
			return 0;
		}

		FAddressInfoResult AddressInfo = SocketSubsystem->GetAddressInfo(
			*Host, *FString::FromInt(Port),
			EAddressInfoFlags::Default, NAME_None, SOCKTYPE_Streaming);
		if (AddressInfo.Results.Num() == 0)
		{
			TestResult.bSuccess = false;
			TestResult.ErrorMessage = FString::Printf(TEXT("Failed to resolve: %s"), *Host);
			bCompleted = true;
			return 0;
		}

		FSocket* Socket = SocketSubsystem->CreateSocket(NAME_Stream, TEXT("GSDT MQTT Test"), false);
		if (!Socket)
		{
			TestResult.bSuccess = false;
			TestResult.ErrorMessage = TEXT("Failed to create socket.");
			bCompleted = true;
			return 0;
		}

		Socket->SetNonBlocking(true);
		Socket->SetNoDelay(true);

		TSharedRef<FInternetAddr> Address = AddressInfo.Results[0].Address;
		Address->SetPort(Port);
		Socket->Connect(*Address);

		bool bConnected = false;
		while (!bConnected)
		{
			if (FPlatformTime::Seconds() - StartTime > TimeoutSeconds)
			{
				TestResult.bSuccess = false;
				TestResult.ErrorMessage = TEXT("Connection timeout.");
				SocketSubsystem->DestroySocket(Socket);
				bCompleted = true;
				return 0;
			}
			if (Socket->Wait(ESocketWaitConditions::WaitForWrite, FTimespan::FromMilliseconds(100)))
			{
				bConnected = (Socket->GetConnectionState() == SCS_Connected);
			}
		}

		// 切阻塞模式，后面同步收发
		Socket->SetNonBlocking(false);

		FGSMQTTConnectionOptions Options;
		Options.Host = Host;
		Options.Port = Port;
		Options.ClientId = TEXT("GSDTTestClient");
		Options.Username = Username;
		Options.Password = Password;
		Options.KeepAliveSeconds = 30;

		TArray<uint8> ConnectPacket;
		FString Error;
		if (!FGSMQTTPacket::BuildConnect(Options, ConnectPacket, Error))
		{
			TestResult.bSuccess = false;
			TestResult.ErrorMessage = FString::Printf(TEXT("Build CONNECT failed: %s"), *Error);
			Socket->Close();
			SocketSubsystem->DestroySocket(Socket);
			bCompleted = true;
			return 0;
		}

		// 发送 CONNECT
		int32 TotalSent = 0;
		while (TotalSent < ConnectPacket.Num())
		{
			int32 Sent = 0;
			if (!Socket->Send(ConnectPacket.GetData() + TotalSent, ConnectPacket.Num() - TotalSent, Sent) || Sent <= 0)
			{
				TestResult.bSuccess = false;
				TestResult.ErrorMessage = TEXT("Failed to send CONNECT.");
				Socket->Close();
				SocketSubsystem->DestroySocket(Socket);
				bCompleted = true;
				return 0;
			}
			TotalSent += Sent;
		}

		// 读固定头
		uint8 Header = 0;
		{
			int32 Read = 0;
			if (!Socket->Recv(&Header, 1, Read) || Read != 1)
			{
				TestResult.bSuccess = false;
				TestResult.ErrorMessage = TEXT("No response from broker.");
				Socket->Close();
				SocketSubsystem->DestroySocket(Socket);
				bCompleted = true;
				return 0;
			}
		}

		EGSMQTTPacketType PacketType;
		uint8 Flags = 0;
		if (!FGSMQTTPacket::DecodeFixedHeaderByte(Header, PacketType, Flags))
		{
			TestResult.bSuccess = false;
			TestResult.ErrorMessage = TEXT("Malformed response header.");
			Socket->Close();
			SocketSubsystem->DestroySocket(Socket);
			bCompleted = true;
			return 0;
		}

		int32 Multiplier = 1;
		int32 RemainingLength = 0;
		bool bLengthDone = false;
		for (int32 i = 0; i < 4 && !bLengthDone; ++i)
		{
			uint8 Byte = 0;
			int32 Read = 0;
			if (!Socket->Recv(&Byte, 1, Read) || Read != 1)
			{
				TestResult.bSuccess = false;
				TestResult.ErrorMessage = TEXT("Failed to read remaining length.");
				Socket->Close();
				SocketSubsystem->DestroySocket(Socket);
				bCompleted = true;
				return 0;
			}
			if (!FGSMQTTPacket::DecodeRemainingLengthByte(Byte, Multiplier, RemainingLength, bLengthDone))
			{
				TestResult.bSuccess = false;
				TestResult.ErrorMessage = TEXT("Malformed remaining length.");
				Socket->Close();
				SocketSubsystem->DestroySocket(Socket);
				bCompleted = true;
				return 0;
			}
		}

		TArray<uint8> Body;
		if (RemainingLength > 0)
		{
			Body.SetNumUninitialized(RemainingLength);
			int32 TotalRecv = 0;
			while (TotalRecv < RemainingLength)
			{
				int32 Read = 0;
				if (!Socket->Recv(Body.GetData() + TotalRecv, RemainingLength - TotalRecv, Read) || Read <= 0)
				{
					TestResult.bSuccess = false;
					TestResult.ErrorMessage = TEXT("Failed to read CONNACK body.");
					Socket->Close();
					SocketSubsystem->DestroySocket(Socket);
					bCompleted = true;
					return 0;
				}
				TotalRecv += Read;
			}
		}

		if (PacketType != EGSMQTTPacketType::ConnAck)
		{
			TestResult.bSuccess = false;
			TestResult.ErrorMessage = TEXT("Broker did not return CONNACK.");
		}
		else
		{
			bool bAccepted = false;
			FString ConnAckError;
			if (FGSMQTTPacket::DecodeConnAck(Body, bAccepted, ConnAckError) && bAccepted)
			{
				TestResult.bSuccess = true;
			}
			else
			{
				TestResult.bSuccess = false;
				TestResult.ErrorMessage = ConnAckError.IsEmpty()
					? TEXT("MQTT broker rejected connection.")
					: ConnAckError;
			}
		}

		// DISCONNECT + 关闭
		TArray<uint8> DisconnectPacket;
		FGSMQTTPacket::BuildDisconnect(DisconnectPacket);
		Socket->Send(DisconnectPacket.GetData(), DisconnectPacket.Num(), TotalSent);
		Socket->Close();
		SocketSubsystem->DestroySocket(Socket);

		TestResult.LatencyMs = static_cast<int32>((FPlatformTime::Seconds() - StartTime) * 1000.0);
		bCompleted = true;
		return 0;
	}
};

// ---------- Async Action ----------

UGSMQTTTestConnectionAsyncAction* UGSMQTTTestConnectionAsyncAction::TestMQTTConnection(
	UObject* WorldContextObject,
	const FString& InHost,
	int32 InPort,
	const FString& InUsername,
	const FString& InPassword,
	float InTimeoutSeconds)
{
	UGSMQTTTestConnectionAsyncAction* Action = NewObject<UGSMQTTTestConnectionAsyncAction>();
	Action->Host = InHost;
	Action->Port = InPort;
	Action->Username = InUsername;
	Action->Password = InPassword;
	Action->TimeoutSeconds = FMath::Max(1.0f, InTimeoutSeconds);
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UGSMQTTTestConnectionAsyncAction::Activate()
{
	TestState = new FGSMQTTTestSharedState();
	TestState->Host = Host;
	TestState->Port = Port;
	TestState->Username = Username;
	TestState->Password = Password;
	TestState->TimeoutSeconds = TimeoutSeconds;

	TestThread = FRunnableThread::Create(TestState, TEXT("GSDT MQTT Test"));

	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UGSMQTTTestConnectionAsyncAction::PollTest));
}

bool UGSMQTTTestConnectionAsyncAction::PollTest(float DeltaTime)
{
	if (!TestState || !TestState->bCompleted)
	{
		return true;
	}

	const FGSMQTTConnectionTestResult Result = TestState->TestResult;

	if (TestThread)
	{
		TestThread->WaitForCompletion();
		delete TestThread;
		TestThread = nullptr;
	}
	delete TestState;
	TestState = nullptr;

	FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);

	if (Result.bSuccess)
	{
		OnSuccess.Broadcast(Result);
	}
	else
	{
		OnFailed.Broadcast(Result);
	}

	SetReadyToDestroy();
	return false;
}

// ====================================================================
// 原有 MQTT Subsystem 逻辑
// ====================================================================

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
