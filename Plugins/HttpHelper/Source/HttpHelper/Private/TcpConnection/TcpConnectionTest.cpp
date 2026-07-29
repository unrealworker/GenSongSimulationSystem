// Copyright 2024 RLoris

#include "TcpConnection/TcpConnectionTest.h"

#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

namespace
{
	constexpr int32 MinTcpPort = 1;
	constexpr int32 MaxTcpPort = 65535;
	constexpr float MinTimeoutSeconds = 0.01f;

	void SetElapsedTime(FTcpConnectionTestResult& Result, double StartTimeSeconds)
	{
		Result.ElapsedTime = static_cast<float>(FPlatformTime::Seconds() - StartTimeSeconds);
	}

	FTcpConnectionTestResult MakeBaseResult(const FString& HostOrIp, int32 Port)
	{
		FTcpConnectionTestResult Result;
		Result.HostOrIp = HostOrIp;
		Result.Port = Port;
		return Result;
	}

	FTcpConnectionTestResult MakeTimeoutResult(const FString& HostOrIp, int32 Port, double StartTimeSeconds)
	{
		FTcpConnectionTestResult Result = MakeBaseResult(HostOrIp, Port);
		Result.bTimedOut = true;
		Result.Status = ETcpConnectionTestStatus::TimedOut;
		Result.Error = TEXT("Connection timed out.");
		SetElapsedTime(Result, StartTimeSeconds);
		return Result;
	}

	FTcpConnectionTestResult TestTcpConnectionOnWorker(FString HostOrIp, int32 Port, float TimeoutSeconds)
	{
		HostOrIp.TrimStartAndEndInline();

		const double StartTimeSeconds = FPlatformTime::Seconds();
		FTcpConnectionTestResult Result = MakeBaseResult(HostOrIp, Port);

		if (HostOrIp.IsEmpty())
		{
			Result.Error = TEXT("Host or IP is empty.");
			SetElapsedTime(Result, StartTimeSeconds);
			return Result;
		}

		if (Port < MinTcpPort || Port > MaxTcpPort)
		{
			Result.Error = FString::Printf(TEXT("Port must be between %d and %d."), MinTcpPort, MaxTcpPort);
			SetElapsedTime(Result, StartTimeSeconds);
			return Result;
		}

		ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (SocketSubsystem == nullptr)
		{
			Result.Error = TEXT("Socket subsystem is unavailable.");
			SetElapsedTime(Result, StartTimeSeconds);
			return Result;
		}

		const float EffectiveTimeoutSeconds = FMath::Max(TimeoutSeconds, MinTimeoutSeconds);
		const double DeadlineSeconds = StartTimeSeconds + EffectiveTimeoutSeconds;
		const FString ServiceName = FString::FromInt(Port);
		FAddressInfoResult AddressInfo = SocketSubsystem->GetAddressInfo(
			*HostOrIp,
			*ServiceName,
			EAddressInfoFlags::Default,
			NAME_None,
			SOCKTYPE_Streaming);

		if (AddressInfo.ReturnCode != SE_NO_ERROR || AddressInfo.Results.Num() == 0)
		{
			Result.Error = FString::Printf(TEXT("Unable to resolve host. Socket error: %s"), SocketSubsystem->GetSocketError(AddressInfo.ReturnCode));
			SetElapsedTime(Result, StartTimeSeconds);
			return Result;
		}

		FString LastError = TEXT("Connection failed.");
		for (const FAddressInfoResultData& AddressData : AddressInfo.Results)
		{
			const double RemainingSeconds = DeadlineSeconds - FPlatformTime::Seconds();
			if (RemainingSeconds <= 0.0)
			{
				Result.bTimedOut = true;
				Result.Status = ETcpConnectionTestStatus::TimedOut;
				Result.Error = TEXT("Connection timed out.");
				SetElapsedTime(Result, StartTimeSeconds);
				return Result;
			}

			TSharedRef<FInternetAddr> Address = AddressData.Address->Clone();
			Address->SetPort(Port);
			Result.ResolvedAddress = Address->ToString(true);

			FSocket* Socket = SocketSubsystem->CreateSocket(NAME_Stream, TEXT("TcpConnectionTest"), AddressData.AddressProtocolName);
			if (Socket == nullptr)
			{
				LastError = TEXT("Failed to create socket.");
				continue;
			}

			Socket->SetNonBlocking(true);

			bool bConnected = false;
			const bool bConnectStarted = Socket->Connect(*Address);
			if (bConnectStarted)
			{
				const double WaitSeconds = FMath::Max(DeadlineSeconds - FPlatformTime::Seconds(), 0.0);
				if (WaitSeconds > 0.0)
				{
					const bool bSocketReady = Socket->Wait(ESocketWaitConditions::WaitForWrite, FTimespan::FromSeconds(WaitSeconds));
					if (bSocketReady)
					{
						// GetConnectionState() reports recently active sockets as connected; verify the peer instead.
						TSharedRef<FInternetAddr> PeerAddress = Address->Clone();
						bConnected = Socket->GetPeerAddress(*PeerAddress);
					}
				}
			}

			Socket->Close();
			SocketSubsystem->DestroySocket(Socket);

			if (bConnected)
			{
				Result.bConnected = true;
				Result.Status = ETcpConnectionTestStatus::Connected;
				Result.Error.Reset();
				SetElapsedTime(Result, StartTimeSeconds);
				return Result;
			}

			LastError = FString::Printf(TEXT("Unable to connect to %s. Socket error: %s"), *Result.ResolvedAddress, SocketSubsystem->GetSocketError());
		}

		if (FPlatformTime::Seconds() >= DeadlineSeconds)
		{
			Result.bTimedOut = true;
			Result.Status = ETcpConnectionTestStatus::TimedOut;
			Result.Error = TEXT("Connection timed out.");
		}
		else
		{
			Result.Error = LastError;
		}

		SetElapsedTime(Result, StartTimeSeconds);
		return Result;
	}
}

UTcpConnectionTest* UTcpConnectionTest::AsyncTcpConnectionTest(UObject* WorldContextObject, const FString& HostOrIp, int32 Port, float TimeoutSeconds)
{
	UTcpConnectionTest* Node = NewObject<UTcpConnectionTest>();
	Node->HostOrIp = HostOrIp;
	Node->Port = Port;
	Node->TimeoutSeconds = TimeoutSeconds;
	Node->RegisterWithGameInstance(WorldContextObject);
	Node->AddToRoot();
	return Node;
}

void UTcpConnectionTest::Activate()
{
	if (bActive)
	{
		FFrame::KismetExecutionMessage(TEXT("TcpConnectionTest is already running"), ELogVerbosity::Warning);
		return;
	}

	bActive = true;
	bFinished = false;

	const FString HostOrIpCopy = HostOrIp;
	const int32 PortCopy = Port;
	const float TimeoutSecondsCopy = FMath::Max(TimeoutSeconds, MinTimeoutSeconds);
	StartTimeSeconds = FPlatformTime::Seconds();
	const TWeakObjectPtr<UTcpConnectionTest> WeakThis(this);

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [WeakThis, HostOrIpCopy, PortCopy, TimeoutSecondsCopy]()
	{
		const FTcpConnectionTestResult Result = TestTcpConnectionOnWorker(HostOrIpCopy, PortCopy, TimeoutSecondsCopy);

		AsyncTask(ENamedThreads::GameThread, [WeakThis, Result]()
		{
			if (UTcpConnectionTest* Node = WeakThis.Get())
			{
				Node->Finish(Result);
			}
		});
	});
}

void UTcpConnectionTest::Tick(float DeltaTime)
{
	const float EffectiveTimeoutSeconds = FMath::Max(TimeoutSeconds, MinTimeoutSeconds);
	if (FPlatformTime::Seconds() - StartTimeSeconds >= EffectiveTimeoutSeconds)
	{
		Finish(MakeTimeoutResult(HostOrIp, Port, StartTimeSeconds));
	}
}

void UTcpConnectionTest::Finish(const FTcpConnectionTestResult& Result)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	bActive = false;

	switch (Result.Status)
	{
	case ETcpConnectionTestStatus::Connected:
		if (Connected.IsBound())
		{
			Connected.Broadcast(Result);
		}
		break;
	case ETcpConnectionTestStatus::TimedOut:
		if (TimedOut.IsBound())
		{
			TimedOut.Broadcast(Result);
		}
		break;
	case ETcpConnectionTestStatus::Failed:
	default:
		if (Failed.IsBound())
		{
			Failed.Broadcast(Result);
		}
		break;
	}

	SetReadyToDestroy();
	if (IsRooted())
	{
		RemoveFromRoot();
	}
}
