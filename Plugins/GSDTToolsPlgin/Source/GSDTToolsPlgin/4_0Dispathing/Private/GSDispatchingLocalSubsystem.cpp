#include "GSDispatchingLocalSubsystem.h"

#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/IPluginManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	constexpr int32 MaxWorkerMessageBytes = 64 * 1024 * 1024;

	bool ReadLocalDispatchRequiredInteger(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, int32& OutValue, FString& OutError)
	{
		if (!JsonObject.IsValid() || !JsonObject->HasTypedField<EJson::Number>(FieldName))
		{
			OutError = FString::Printf(TEXT("Missing or invalid integer field: %s"), FieldName);
			return false;
		}

		OutValue = JsonObject->GetIntegerField(FieldName);
		return true;
	}

	bool ReadBoolField(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, bool& OutValue, FString& OutError)
	{
		if (!JsonObject.IsValid() || !JsonObject->HasTypedField<EJson::Boolean>(FieldName))
		{
			OutError = FString::Printf(TEXT("Missing or invalid bool field: %s"), FieldName);
			return false;
		}

		OutValue = JsonObject->GetBoolField(FieldName);
		return true;
	}

	bool ReadIntegerField(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, int32& OutValue, FString& OutError)
	{
		if (!JsonObject.IsValid() || !JsonObject->HasTypedField<EJson::Number>(FieldName))
		{
			OutError = FString::Printf(TEXT("Missing or invalid integer field: %s"), FieldName);
			return false;
		}

		OutValue = JsonObject->GetIntegerField(FieldName);
		return true;
	}

	bool ReadNumberField(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, double& OutValue, FString& OutError)
	{
		if (!JsonObject.IsValid() || !JsonObject->HasTypedField<EJson::Number>(FieldName))
		{
			OutError = FString::Printf(TEXT("Missing or invalid number field: %s"), FieldName);
			return false;
		}

		OutValue = JsonObject->GetNumberField(FieldName);
		return true;
	}

	bool ReadIntegerArrayField(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, TArray<int32>& OutValues, FString& OutError)
	{
		if (!JsonObject.IsValid())
		{
			OutError = FString::Printf(TEXT("Missing or invalid array field: %s"), FieldName);
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* JsonValues = nullptr;
		if (!JsonObject->TryGetArrayField(FieldName, JsonValues) || !JsonValues)
		{
			OutError = FString::Printf(TEXT("Missing or invalid array field: %s"), FieldName);
			return false;
		}

		OutValues.Reset();
		for (const TSharedPtr<FJsonValue>& JsonValue : *JsonValues)
		{
			if (!JsonValue.IsValid() || JsonValue->Type != EJson::Number)
			{
				OutError = FString::Printf(TEXT("Invalid integer value in array field: %s"), FieldName);
				return false;
			}

			OutValues.Add(static_cast<int32>(JsonValue->AsNumber()));
		}

		return true;
	}

	FString ConvertDiagnosticReasonToChinese(const FString& DiagnosticReason)
	{
		if (DiagnosticReason == TEXT("NoTask"))
		{
			return TEXT("无任务");
		}
		if (DiagnosticReason == TEXT("WaitingTaskAssignment"))
		{
			return TEXT("等待任务分配");
		}
		if (DiagnosticReason == TEXT("Moving"))
		{
			return TEXT("正常移动");
		}
		if (DiagnosticReason == TEXT("WaitingRoute"))
		{
			return TEXT("等待路线");
		}
		return DiagnosticReason.IsEmpty() ? TEXT("未知") : DiagnosticReason;
	}

	FString WriteJsonObject(const TSharedRef<FJsonObject>& JsonObject)
	{
		FString TextBody;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&TextBody);
		FJsonSerializer::Serialize(JsonObject, Writer);
		return TextBody;
	}

#if PLATFORM_WINDOWS
	bool WriteAllToPipe(HANDLE PipeHandle, const uint8* Data, int32 Length)
	{
		int32 Offset = 0;
		while (Offset < Length)
		{
			DWORD BytesWritten = 0;
			const DWORD BytesToWrite = static_cast<DWORD>(Length - Offset);
			if (!WriteFile(PipeHandle, Data + Offset, BytesToWrite, &BytesWritten, nullptr) || BytesWritten == 0)
			{
				return false;
			}
			Offset += static_cast<int32>(BytesWritten);
		}

		return true;
	}

	uint32 ReadLittleEndianUInt32(const uint8* Bytes)
	{
		return static_cast<uint32>(Bytes[0])
			| (static_cast<uint32>(Bytes[1]) << 8)
			| (static_cast<uint32>(Bytes[2]) << 16)
			| (static_cast<uint32>(Bytes[3]) << 24);
	}

	bool ReadExactFromPipe(HANDLE PipeHandle, uint8* Buffer, uint32 Length)
	{
		uint32 Offset = 0;
		while (Offset < Length)
		{
			DWORD BytesRead = 0;
			const DWORD BytesToRead = static_cast<DWORD>(Length - Offset);
			if (!ReadFile(PipeHandle, Buffer + Offset, BytesToRead, &BytesRead, nullptr) || BytesRead == 0)
			{
				return false;
			}
			Offset += static_cast<uint32>(BytesRead);
		}

		return true;
	}
#endif
}

bool UGSDispatchingLocalSubsystem::InitializeLocalDispatch(FString& Error)
{
	if (!EnsureLoaded(Error))
	{
		UE_LOG(LogTemp, Error, TEXT("GSDT local dispatch initialize failed: %s"), *Error);
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("GSDT local dispatch initialize succeeded."));
	return true;
}

void UGSDispatchingLocalSubsystem::SetMapManager(AAGVMapManager* InMapManager)
{
	MapManager = InMapManager;
}

bool UGSDispatchingLocalSubsystem::UpdateMapFileAsync(const FString& FilePath, TFunction<void(bool bSuccess, const FString& ResultContentAsString, const FString& Error)> Completion, FString& Error)
{
	if (FilePath.IsEmpty())
	{
		Error = TEXT("Map file path is empty.");
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	FString FullPath = FPaths::ConvertRelativePathToFull(FilePath);
	FPaths::NormalizeFilename(FullPath);
	if (!FPaths::FileExists(FullPath))
	{
		Error = FString::Printf(TEXT("Map file does not exist: %s"), *FullPath);
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!EnsureLoaded(Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	return InvokeWorkerCommandAsync(TEXT("updateMapFile"), FullPath, [this, Completion = MoveTemp(Completion)](const FWorkerResponse& Response) mutable
	{
		FString LocalError;
		if (!Response.bSuccess)
		{
			LocalError = Response.Error.IsEmpty() ? TEXT("Dispatch worker command failed.") : Response.Error;
			OnDispatchingError.Broadcast(LocalError);
			Completion(false, FString(), LocalError);
			return;
		}

		TSharedPtr<FJsonObject> ResponseObject;
		if (!TryReadJsonObject(Response.Payload, ResponseObject, LocalError))
		{
			OnDispatchingError.Broadcast(LocalError);
			Completion(false, Response.Payload, LocalError);
			return;
		}

		bool bResult = false;
		if (!ReadBoolField(ResponseObject, TEXT("result"), bResult, LocalError))
		{
			OnDispatchingError.Broadcast(LocalError);
			Completion(false, Response.Payload, LocalError);
			return;
		}

		if (!bResult)
		{
			ResponseObject->TryGetStringField(TEXT("msg"), LocalError);
			if (LocalError.IsEmpty())
			{
				LocalError = TEXT("UpdateMapFile returned result=false.");
			}
			OnDispatchingError.Broadcast(LocalError);
		}

		Completion(bResult, Response.Payload, LocalError);
	}, Error);
}

bool UGSDispatchingLocalSubsystem::AddSimVehicleLocalAsync(const FGSAddSimVehicleBody& Body, TFunction<void(bool bSuccess, const FGSAddSimVehicleData& Data, const FString& Error)> Completion, FString& Error)
{
	if (!EnsureLoaded(Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	return InvokeWorkerCommandAsync(TEXT("addVehicle"), BuildAddSimVehicleJson(Body), [this, Completion = MoveTemp(Completion)](const FWorkerResponse& Response) mutable
	{
		FGSAddSimVehicleData Data;
		FString LocalError;
		if (!Response.bSuccess)
		{
			LocalError = Response.Error.IsEmpty() ? TEXT("Dispatch worker command failed.") : Response.Error;
			OnDispatchingError.Broadcast(LocalError);
			Completion(false, Data, LocalError);
			return;
		}

		if (!TryReadAddSimVehicleData(Response.Payload, Data, LocalError))
		{
			OnDispatchingError.Broadcast(LocalError);
			Completion(false, Data, LocalError);
			return;
		}

		if (!Data.bSuccess && !Data.Message.IsEmpty())
		{
			LocalError = Data.Message;
			OnDispatchingError.Broadcast(LocalError);
		}

		Completion(Data.bSuccess, Data, LocalError);
	}, Error);
}

bool UGSDispatchingLocalSubsystem::AddSimTaskLocalAsync(const FGSAddSimTaskBody& Body, TFunction<void(bool bSuccess, const FGSAddSimTaskData& Data, const FString& Error)> Completion, FString& Error)
{
	if (!EnsureLoaded(Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	return InvokeWorkerCommandAsync(TEXT("addTask"), BuildAddSimTaskJson(Body), [this, Completion = MoveTemp(Completion)](const FWorkerResponse& Response) mutable
	{
		FGSAddSimTaskData Data;
		FString LocalError;
		if (!Response.bSuccess)
		{
			LocalError = Response.Error.IsEmpty() ? TEXT("Dispatch worker command failed.") : Response.Error;
			OnDispatchingError.Broadcast(LocalError);
			Completion(false, Data, LocalError);
			return;
		}

		if (!TryReadAddSimTaskData(Response.Payload, Data, LocalError))
		{
			OnDispatchingError.Broadcast(LocalError);
			Completion(false, Data, LocalError);
			return;
		}

		if (!Data.bSuccess && !Data.Message.IsEmpty())
		{
			LocalError = Data.Message;
			OnDispatchingError.Broadcast(LocalError);
		}

		Completion(Data.bSuccess, Data, LocalError);
	}, Error);
}

bool UGSDispatchingLocalSubsystem::AddSimVehicleLocal(const FGSAddSimVehicleBody& Body, FGSAddSimVehicleData& Data, FString& ResultContentAsString, FString& Error)
{
	Data = FGSAddSimVehicleData();
	if (!EnsureLoaded(Error) || !InvokeWorkerCommand(TEXT("addVehicle"), BuildAddSimVehicleJson(Body), ResultContentAsString, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!TryReadAddSimVehicleData(ResultContentAsString, Data, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!Data.bSuccess && !Data.Message.IsEmpty())
	{
		Error = Data.Message;
		OnDispatchingError.Broadcast(Error);
	}

	return Data.bSuccess;
}

bool UGSDispatchingLocalSubsystem::AddSimTaskLocal(const FGSAddSimTaskBody& Body, FGSAddSimTaskData& Data, FString& ResultContentAsString, FString& Error)
{
	Data = FGSAddSimTaskData();
	if (!EnsureLoaded(Error) || !InvokeWorkerCommand(TEXT("addTask"), BuildAddSimTaskJson(Body), ResultContentAsString, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!TryReadAddSimTaskData(ResultContentAsString, Data, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!Data.bSuccess && !Data.Message.IsEmpty())
	{
		Error = Data.Message;
		OnDispatchingError.Broadcast(Error);
	}

	return Data.bSuccess;
}

bool UGSDispatchingLocalSubsystem::RemoveSimTaskLocal(const FGSRemoveSimTaskBody& Body, FGSRemoveSimTaskData& Data, FString& ResultContentAsString, FString& Error)
{
	Data = FGSRemoveSimTaskData();
	if (!EnsureLoaded(Error) || !InvokeWorkerCommand(TEXT("removeTask"), BuildRemoveSimTaskJson(Body), ResultContentAsString, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!TryReadRemoveSimTaskData(ResultContentAsString, Data, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!Data.bSuccess && !Data.Message.IsEmpty())
	{
		Error = Data.Message;
		OnDispatchingError.Broadcast(Error);
	}

	return Data.bSuccess;
}

bool UGSDispatchingLocalSubsystem::RemoveSimVehicleLocal(const FGSRemoveSimVehicleBody& Body, FGSRemoveSimVehicleData& Data, FString& ResultContentAsString, FString& Error)
{
	Data = FGSRemoveSimVehicleData();
	if (!EnsureLoaded(Error) || !InvokeWorkerCommand(TEXT("removeVehicle"), BuildRemoveSimVehicleJson(Body), ResultContentAsString, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!TryReadRemoveSimVehicleData(ResultContentAsString, Data, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!Data.bSuccess && !Data.Message.IsEmpty())
	{
		Error = Data.Message;
		OnDispatchingError.Broadcast(Error);
	}

	return Data.bSuccess;
}

bool UGSDispatchingLocalSubsystem::ResetSimLocal(FGSResetSimData& Data, FString& ResultContentAsString, FString& Error)
{
	Data = FGSResetSimData();
	if (!EnsureLoaded(Error) || !InvokeWorkerCommand(TEXT("resetSim"), TEXT("{}"), ResultContentAsString, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!TryReadResetSimData(ResultContentAsString, Data, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!Data.bSuccess && !Data.Message.IsEmpty())
	{
		Error = Data.Message;
		OnDispatchingError.Broadcast(Error);
	}

	return Data.bSuccess;
}

bool UGSDispatchingLocalSubsystem::StartSimLocal(const FGSStartSimBody& Body, FGSStartSimData& Data, FString& ResultContentAsString, FString& Error)
{
	Data = FGSStartSimData();
	if (!EnsureLoaded(Error) || !InvokeWorkerCommand(TEXT("start"), BuildStartSimJson(Body), ResultContentAsString, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!TryReadStartSimData(ResultContentAsString, Data, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!Data.bSuccess && !Data.Message.IsEmpty())
	{
		Error = Data.Message;
		OnDispatchingError.Broadcast(Error);
	}

	return Data.bSuccess;
}

bool UGSDispatchingLocalSubsystem::StopSimLocal(FGSStopSimData& Data, FString& ResultContentAsString, FString& Error)
{
	Data = FGSStopSimData();
	if (!EnsureLoaded(Error) || !InvokeWorkerCommand(TEXT("stop"), TEXT("{}"), ResultContentAsString, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!TryReadStopSimData(ResultContentAsString, Data, Error))
	{
		OnDispatchingError.Broadcast(Error);
		return false;
	}

	if (!Data.bSuccess && !Data.Message.IsEmpty())
	{
		Error = Data.Message;
		OnDispatchingError.Broadcast(Error);
	}

	return Data.bSuccess;
}

void UGSDispatchingLocalSubsystem::Deinitialize()
{
	StopWorker();
	bLoaded = false;

	Super::Deinitialize();
}

bool UGSDispatchingLocalSubsystem::EnsureLoaded(FString& Error)
{
	if (bLoaded)
	{
		return true;
	}

#if PLATFORM_WINDOWS
	if (!StartWorker(Error))
	{
		return false;
	}

	bLoaded = true;
	return true;
#else
	Error = TEXT("Local dispatching bridge currently supports Windows only.");
	return false;
#endif
}

bool UGSDispatchingLocalSubsystem::StartWorker(FString& Error)
{
#if PLATFORM_WINDOWS
	if (WorkerProcess.IsValid() && FPlatformProcess::IsProcRunning(WorkerProcess))
	{
		if (WorkerInputPipeHandle && WorkerOutputPipeHandle)
		{
			return true;
		}
		StopWorker();
	}

	const FString WorkerPath = GetWorkerExecutablePath();
	if (!FPaths::FileExists(WorkerPath))
	{
		Error = FString::Printf(TEXT("DispatchLocalWorker.exe not found: %s"), *WorkerPath);
		return false;
	}

	const FString PipeSuffix = FString::Printf(TEXT("%u_%s"), FPlatformProcess::GetCurrentProcessId(), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	const FString InputPipeName = FString::Printf(TEXT("GSDTDispatch_In_%s"), *PipeSuffix);
	const FString OutputPipeName = FString::Printf(TEXT("GSDTDispatch_Out_%s"), *PipeSuffix);
	const FString WorkerDirectory = FPaths::GetPath(WorkerPath);
	const FString Args = FString::Printf(TEXT("--inputPipe \"%s\" --outputPipe \"%s\""), *InputPipeName, *OutputPipeName);
	uint32 ProcessId = 0;
	WorkerProcess = FPlatformProcess::CreateProc(*WorkerPath, *Args, false, true, true, &ProcessId, 0, *WorkerDirectory, nullptr, nullptr);
	if (!WorkerProcess.IsValid())
	{
		Error = FString::Printf(TEXT("Failed to start DispatchLocalWorker.exe: %s"), *WorkerPath);
		StopWorker();
		return false;
	}

	if (!ConnectWorkerPipes(InputPipeName, OutputPipeName, Error))
	{
		StopWorker();
		return false;
	}

	StartWorkerReader();
	WorkerPollTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UGSDispatchingLocalSubsystem::PollWorker), 0.03f);
	return true;
#else
	Error = TEXT("Local dispatching worker currently supports Windows only.");
	return false;
#endif
}

bool UGSDispatchingLocalSubsystem::ConnectWorkerPipes(const FString& InputPipeName, const FString& OutputPipeName, FString& Error)
{
#if PLATFORM_WINDOWS
	if (WorkerInputPipeHandle && WorkerOutputPipeHandle)
	{
		return true;
	}

	if (InputPipeName.IsEmpty() || OutputPipeName.IsEmpty())
	{
		Error = TEXT("Dispatch worker pipe name is empty.");
		return false;
	}

	const FString InputPipePath = FString::Printf(TEXT("\\\\.\\pipe\\%s"), *InputPipeName);
	const FString OutputPipePath = FString::Printf(TEXT("\\\\.\\pipe\\%s"), *OutputPipeName);
	const double DeadlineSeconds = FPlatformTime::Seconds() + 10.0;
	auto TryOpenPipe = [this, &DeadlineSeconds, &Error](const FString& PipePath, DWORD Access, void*& OutHandle) -> bool
	{
		while (FPlatformTime::Seconds() < DeadlineSeconds)
		{
			HANDLE PipeHandle = CreateFileW(
				*PipePath,
				Access,
				0,
				nullptr,
				OPEN_EXISTING,
				0,
				nullptr);

			if (PipeHandle != INVALID_HANDLE_VALUE)
			{
				OutHandle = PipeHandle;
				return true;
			}

			const DWORD LastError = GetLastError();
			if (LastError == ERROR_PIPE_BUSY)
			{
				WaitNamedPipeW(*PipePath, 100);
			}
			else
			{
				FPlatformProcess::Sleep(0.05f);
			}

			if (WorkerProcess.IsValid() && !FPlatformProcess::IsProcRunning(WorkerProcess))
			{
				Error = TEXT("Dispatch worker exited before pipe connection.");
				return false;
			}
		}

		Error = FString::Printf(TEXT("Timed out connecting dispatch worker pipe: %s"), *PipePath);
		return false;
	};

	return TryOpenPipe(InputPipePath, GENERIC_WRITE, WorkerInputPipeHandle)
		&& TryOpenPipe(OutputPipePath, GENERIC_READ, WorkerOutputPipeHandle);
#else
	Error = TEXT("Local dispatching worker currently supports Windows only.");
	return false;
#endif
}

void UGSDispatchingLocalSubsystem::StopWorker()
{
	bWorkerSendStopping = true;
	bWorkerReaderStopping = true;

	if (WorkerPollTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(WorkerPollTickerHandle);
		WorkerPollTickerHandle.Reset();
	}

	{
		FScopeLock Lock(&WorkerSendStateMutex);
		FQueuedWorkerCommand DiscardedCommand;
		while (WorkerSendQueue.Dequeue(DiscardedCommand))
		{
		}
	}

#if PLATFORM_WINDOWS
	if (WorkerInputPipeHandle)
	{
		CloseHandle(static_cast<HANDLE>(WorkerInputPipeHandle));
		WorkerInputPipeHandle = nullptr;
	}
#endif

	StopWorkerSendTask();

	if (WorkerProcess.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(WorkerProcess))
		{
			FPlatformProcess::TerminateProc(WorkerProcess, true);
		}
		FPlatformProcess::CloseProc(WorkerProcess);
		WorkerProcess.Reset();
	}

	FailPendingAsyncResponses(TEXT("Dispatch worker stopped before responding."));
	StopWorkerReader();

	{
		FScopeLock Lock(&WorkerResponseMutex);
		PendingResponses.Reset();
	}
}

void UGSDispatchingLocalSubsystem::StartWorkerReader()
{
#if PLATFORM_WINDOWS
	if (!WorkerOutputPipeHandle || WorkerReaderTask.IsValid())
	{
		return;
	}

	bWorkerReaderStopping = false;
	void* PipeHandle = WorkerOutputPipeHandle;
	TWeakObjectPtr<UGSDispatchingLocalSubsystem> WeakThis(this);
	WorkerReaderTask = Async(EAsyncExecution::Thread, [WeakThis, PipeHandle]()
	{
		if (UGSDispatchingLocalSubsystem* Subsystem = WeakThis.Get())
		{
			Subsystem->WorkerReaderLoop(PipeHandle);
		}
	});
	UE_LOG(LogTemp, Log, TEXT("GSDT local dispatch worker reader started."));
#endif
}

void UGSDispatchingLocalSubsystem::StopWorkerReader()
{
	bWorkerReaderStopping = true;

#if PLATFORM_WINDOWS
	if (WorkerOutputPipeHandle)
	{
		CancelIoEx(static_cast<HANDLE>(WorkerOutputPipeHandle), nullptr);
		CloseHandle(static_cast<HANDLE>(WorkerOutputPipeHandle));
		WorkerOutputPipeHandle = nullptr;
	}
#endif

	if (WorkerReaderTask.IsValid())
	{
		WorkerReaderTask.Wait();
		WorkerReaderTask = TFuture<void>();
	}
}

void UGSDispatchingLocalSubsystem::WorkerReaderLoop(void* PipeHandle)
{
	while (!bWorkerReaderStopping)
	{
		FString Message;
		FString Error;
		if (!ReadWorkerMessageBlocking(PipeHandle, Message, Error))
		{
			if (!bWorkerReaderStopping)
			{
				UE_LOG(LogTemp, Error, TEXT("GSDT local dispatch worker reader stopped: %s"), *Error);
				TWeakObjectPtr<UGSDispatchingLocalSubsystem> WeakThis(this);
				AsyncTask(ENamedThreads::GameThread, [WeakThis, Error]()
				{
					if (UGSDispatchingLocalSubsystem* Subsystem = WeakThis.Get())
					{
						Subsystem->FailPendingAsyncResponses(Error);
					}
				});
			}
			break;
		}

		HandleWorkerProtocolMessage(Message);
	}
}

bool UGSDispatchingLocalSubsystem::ReadWorkerMessageBlocking(void* PipeHandle, FString& OutMessage, FString& OutError) const
{
#if PLATFORM_WINDOWS
	if (!PipeHandle)
	{
		OutError = TEXT("Dispatch worker output pipe is not available.");
		return false;
	}

	HANDLE Handle = static_cast<HANDLE>(PipeHandle);
	uint8 LengthBytes[4] = {};
	if (!ReadExactFromPipe(Handle, LengthBytes, UE_ARRAY_COUNT(LengthBytes)))
	{
		OutError = TEXT("Failed to read dispatch worker message length.");
		return false;
	}

	const uint32 PayloadLength = ReadLittleEndianUInt32(LengthBytes);
	if (PayloadLength == 0 || PayloadLength > MaxWorkerMessageBytes)
	{
		OutError = FString::Printf(TEXT("Invalid dispatch worker message length: %u"), PayloadLength);
		return false;
	}

	TArray<uint8> PayloadBytes;
	PayloadBytes.SetNumUninitialized(static_cast<int32>(PayloadLength) + 1);
	if (!ReadExactFromPipe(Handle, PayloadBytes.GetData(), PayloadLength))
	{
		OutError = FString::Printf(TEXT("Failed to read dispatch worker message payload. Expected=%u"), PayloadLength);
		return false;
	}

	PayloadBytes[PayloadLength] = 0;
	OutMessage = FString(UTF8_TO_TCHAR(reinterpret_cast<const ANSICHAR*>(PayloadBytes.GetData())));
	return true;
#else
	OutError = TEXT("Local dispatching worker currently supports Windows only.");
	return false;
#endif
}

bool UGSDispatchingLocalSubsystem::InvokeWorkerCommand(const FString& Command, const FString& RequestJson, FString& ResultContentAsString, FString& Error)
{
	const int32 RequestId = NextRequestId++;
	{
		FScopeLock SendLock(&WorkerSendMutex);
		if (!SendWorkerCommand(RequestId, Command, RequestJson, Error))
		{
			return false;
		}
	}

	const double DeadlineSeconds = FPlatformTime::Seconds() + 30.0;
	while (FPlatformTime::Seconds() < DeadlineSeconds)
	{
		PumpWorkerOutput();

		FWorkerResponse CompletedResponse;
		bool bHasResponse = false;
		{
			FScopeLock Lock(&WorkerResponseMutex);
			if (FWorkerResponse* Response = PendingResponses.Find(RequestId))
			{
				CompletedResponse = *Response;
				PendingResponses.Remove(RequestId);
				bHasResponse = true;
			}
		}

		if (bHasResponse)
		{
			if (!CompletedResponse.bSuccess)
			{
				Error = CompletedResponse.Error.IsEmpty() ? TEXT("Dispatch worker command failed.") : CompletedResponse.Error;
				return false;
			}
			ResultContentAsString = CompletedResponse.Payload;
			return true;
		}

		if (!WorkerProcess.IsValid() || !FPlatformProcess::IsProcRunning(WorkerProcess))
		{
			Error = TEXT("Dispatch worker exited before responding.");
			return false;
		}

		FPlatformProcess::Sleep(0.01f);
	}

	Error = FString::Printf(TEXT("Dispatch worker command timed out: %s"), *Command);
	return false;
}

bool UGSDispatchingLocalSubsystem::InvokeWorkerCommandAsync(const FString& Command, const FString& RequestJson, TFunction<void(const FWorkerResponse&)> Completion, FString& Error)
{
	const int32 RequestId = NextRequestId++;

	FPendingAsyncWorkerResponse PendingResponse;
	PendingResponse.Completion = MoveTemp(Completion);
	PendingResponse.DeadlineSeconds = FPlatformTime::Seconds() + 60.0;
	PendingResponse.Command = Command;
	{
		FScopeLock Lock(&WorkerResponseMutex);
		PendingAsyncResponses.Add(RequestId, MoveTemp(PendingResponse));
	}

	QueueWorkerCommandForSend(RequestId, Command, RequestJson);

	int32 PendingCount = 0;
	{
		FScopeLock Lock(&WorkerResponseMutex);
		PendingCount = PendingAsyncResponses.Num();
	}
	UE_LOG(LogTemp, Log, TEXT("GSDT local dispatch async command sent. Id=%d Command=%s Pending=%d"), RequestId, *Command, PendingCount);
	return true;
}

void UGSDispatchingLocalSubsystem::QueueWorkerCommandForSend(int32 RequestId, const FString& Command, const FString& RequestJson)
{
	FQueuedWorkerCommand QueuedCommand;
	QueuedCommand.RequestId = RequestId;
	QueuedCommand.Command = Command;
	QueuedCommand.RequestJson = RequestJson;

	bool bStartSendTask = false;
	{
		FScopeLock Lock(&WorkerSendStateMutex);
		WorkerSendQueue.Enqueue(MoveTemp(QueuedCommand));
		if (!bWorkerSendTaskActive)
		{
			bWorkerSendTaskActive = true;
			bWorkerSendStopping = false;
			bStartSendTask = true;
		}
	}

	if (bStartSendTask)
	{
		TWeakObjectPtr<UGSDispatchingLocalSubsystem> WeakThis(this);
		WorkerSendTask = Async(EAsyncExecution::Thread, [WeakThis]()
		{
			if (UGSDispatchingLocalSubsystem* Subsystem = WeakThis.Get())
			{
				Subsystem->WorkerSendLoop();
			}
		});
	}
}

void UGSDispatchingLocalSubsystem::WorkerSendLoop()
{
	while (!bWorkerSendStopping)
	{
		FQueuedWorkerCommand QueuedCommand;
		if (!WorkerSendQueue.Dequeue(QueuedCommand))
		{
			FScopeLock Lock(&WorkerSendStateMutex);
			if (!WorkerSendQueue.Peek(QueuedCommand))
			{
				bWorkerSendTaskActive = false;
				return;
			}
			continue;
		}

		FString SendError;
		bool bSent = false;
		{
			FScopeLock SendLock(&WorkerSendMutex);
			bSent = SendWorkerCommand(QueuedCommand.RequestId, QueuedCommand.Command, QueuedCommand.RequestJson, SendError);
		}

		if (!bSent)
		{
			FailPendingAsyncResponse(QueuedCommand.RequestId, SendError);
		}
	}

	FScopeLock Lock(&WorkerSendStateMutex);
	bWorkerSendTaskActive = false;
}

void UGSDispatchingLocalSubsystem::StopWorkerSendTask()
{
	bWorkerSendStopping = true;
	if (WorkerSendTask.IsValid())
	{
		WorkerSendTask.Wait();
		WorkerSendTask = TFuture<void>();
	}

	FScopeLock Lock(&WorkerSendStateMutex);
	bWorkerSendTaskActive = false;
}

bool UGSDispatchingLocalSubsystem::SendWorkerCommand(int32 RequestId, const FString& Command, const FString& RequestJson, FString& Error)
{
#if PLATFORM_WINDOWS
	if (!WorkerInputPipeHandle)
	{
		Error = TEXT("Dispatch worker input pipe is not available.");
		return false;
	}

	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetNumberField(TEXT("id"), RequestId);
	JsonObject->SetStringField(TEXT("command"), Command);
	JsonObject->SetStringField(TEXT("body"), RequestJson);
	const FString Message = WriteJsonObject(JsonObject);
	FTCHARToUTF8 MessageUtf8(*Message);
	const int32 PayloadLength = MessageUtf8.Length();
	if (PayloadLength <= 0 || PayloadLength > MaxWorkerMessageBytes)
	{
		Error = FString::Printf(TEXT("Invalid dispatch worker command size: %d"), PayloadLength);
		return false;
	}

	uint8 LengthBytes[4];
	LengthBytes[0] = static_cast<uint8>(PayloadLength & 0xFF);
	LengthBytes[1] = static_cast<uint8>((PayloadLength >> 8) & 0xFF);
	LengthBytes[2] = static_cast<uint8>((PayloadLength >> 16) & 0xFF);
	LengthBytes[3] = static_cast<uint8>((PayloadLength >> 24) & 0xFF);

	HANDLE PipeHandle = static_cast<HANDLE>(WorkerInputPipeHandle);
	if (!WriteAllToPipe(PipeHandle, LengthBytes, UE_ARRAY_COUNT(LengthBytes))
		|| !WriteAllToPipe(PipeHandle, reinterpret_cast<const uint8*>(MessageUtf8.Get()), PayloadLength))
	{
		Error = FString::Printf(TEXT("Failed to write dispatch worker command: %s"), *Command);
		return false;
	}

	return true;
#else
	Error = TEXT("Local dispatching worker currently supports Windows only.");
	return false;
#endif
}

bool UGSDispatchingLocalSubsystem::PumpWorkerOutput()
{
#if PLATFORM_WINDOWS
	if (WorkerReaderTask.IsValid())
	{
		return false;
	}

	if (!WorkerOutputPipeHandle)
	{
		return false;
	}

	HANDLE PipeHandle = static_cast<HANDLE>(WorkerOutputPipeHandle);
	bool bHandled = false;
	for (int32 MessageIndex = 0; MessageIndex < 64; ++MessageIndex)
	{
		uint8 LengthBytes[4] = {};
		DWORD BytesPeeked = 0;
		DWORD BytesAvailable = 0;
		if (!PeekNamedPipe(PipeHandle, LengthBytes, UE_ARRAY_COUNT(LengthBytes), &BytesPeeked, &BytesAvailable, nullptr))
		{
			FailPendingAsyncResponses(TEXT("Dispatch worker output pipe disconnected before responding."));
			return bHandled;
		}

		if (BytesAvailable < UE_ARRAY_COUNT(LengthBytes) || BytesPeeked < UE_ARRAY_COUNT(LengthBytes))
		{
			break;
		}

		const uint32 PayloadLength = ReadLittleEndianUInt32(LengthBytes);
		if (PayloadLength == 0 || PayloadLength > MaxWorkerMessageBytes)
		{
			UE_LOG(LogTemp, Error, TEXT("Invalid dispatch worker message length: %u"), PayloadLength);
			StopWorker();
			return bHandled;
		}

		if (BytesAvailable < UE_ARRAY_COUNT(LengthBytes) + PayloadLength)
		{
			break;
		}

		DWORD BytesRead = 0;
		if (!ReadFile(PipeHandle, LengthBytes, UE_ARRAY_COUNT(LengthBytes), &BytesRead, nullptr) || BytesRead != UE_ARRAY_COUNT(LengthBytes))
		{
			return bHandled;
		}

		TArray<uint8> PayloadBytes;
		PayloadBytes.SetNumUninitialized(static_cast<int32>(PayloadLength) + 1);
		if (!ReadFile(PipeHandle, PayloadBytes.GetData(), PayloadLength, &BytesRead, nullptr) || BytesRead != PayloadLength)
		{
			return bHandled;
		}

		PayloadBytes[PayloadLength] = 0;
		const FString Message = FString(UTF8_TO_TCHAR(reinterpret_cast<const ANSICHAR*>(PayloadBytes.GetData())));
		bHandled |= HandleWorkerProtocolMessage(Message);
	}

	return bHandled;
#else
	return false;
#endif
}

bool UGSDispatchingLocalSubsystem::HandleWorkerProtocolMessage(const FString& Json)
{
	TSharedPtr<FJsonObject> JsonObject;
	FString Error;
	if (!TryReadJsonObject(Json, JsonObject, Error))
	{
		UE_LOG(LogTemp, Warning, TEXT("Invalid dispatch worker protocol message: %s"), *Json);
		return false;
	}

	const FString Kind = JsonObject->GetStringField(TEXT("kind"));
	if (Kind == TEXT("response"))
	{
		FWorkerResponse Response;
		Response.bSuccess = JsonObject->GetBoolField(TEXT("success"));
		JsonObject->TryGetStringField(TEXT("payload"), Response.Payload);
		JsonObject->TryGetStringField(TEXT("error"), Response.Error);
		const int32 RequestId = JsonObject->GetIntegerField(TEXT("id"));
		TFunction<void(const FWorkerResponse&)> Completion;
		FString Command;
		{
			FScopeLock Lock(&WorkerResponseMutex);
			if (FPendingAsyncWorkerResponse* PendingAsyncResponse = PendingAsyncResponses.Find(RequestId))
			{
				Completion = MoveTemp(PendingAsyncResponse->Completion);
				Command = PendingAsyncResponse->Command;
				PendingAsyncResponses.Remove(RequestId);
			}
			else
			{
				PendingResponses.Add(RequestId, Response);
			}
		}

		if (Completion)
		{
			UE_LOG(LogTemp, Log, TEXT("GSDT local dispatch async response received. Id=%d Command=%s Success=%s Error=%s"), RequestId, *Command, Response.bSuccess ? TEXT("true") : TEXT("false"), *Response.Error);
			AsyncTask(ENamedThreads::GameThread, [Completion = MoveTemp(Completion), Response = MoveTemp(Response)]() mutable
			{
				Completion(Response);
			});
			return true;
		}

		return true;
	}

	if (Kind == TEXT("event"))
	{
		FString EventName;
		JsonObject->TryGetStringField(TEXT("name"), EventName);
		if (EventName == TEXT("agvStatus"))
		{
			FString Payload;
			JsonObject->TryGetStringField(TEXT("payload"), Payload);
			TWeakObjectPtr<UGSDispatchingLocalSubsystem> WeakThis(this);
			AsyncTask(ENamedThreads::GameThread, [WeakThis, Payload = MoveTemp(Payload)]()
			{
				if (UGSDispatchingLocalSubsystem* Subsystem = WeakThis.Get())
				{
					Subsystem->BroadcastAgvStatusPayload(Payload);
				}
			});
			return true;
		}
	}

	return false;
}

bool UGSDispatchingLocalSubsystem::PollWorker(float DeltaTime)
{
	if (!WorkerReaderTask.IsValid())
	{
		PumpWorkerOutput();
	}

	const double NowSeconds = FPlatformTime::Seconds();
	TArray<int32> ExpiredRequestIds;
	{
		FScopeLock Lock(&WorkerResponseMutex);
		for (const TPair<int32, FPendingAsyncWorkerResponse>& Pair : PendingAsyncResponses)
		{
			if (NowSeconds >= Pair.Value.DeadlineSeconds)
			{
				ExpiredRequestIds.Add(Pair.Key);
			}
		}
	}

	for (const int32 RequestId : ExpiredRequestIds)
	{
		FPendingAsyncWorkerResponse PendingResponse;
		{
			FScopeLock Lock(&WorkerResponseMutex);
			PendingAsyncResponses.RemoveAndCopyValue(RequestId, PendingResponse);
		}
		if (PendingResponse.Completion)
		{
			UE_LOG(LogTemp, Error, TEXT("GSDT local dispatch async command timed out. Id=%d Command=%s"), RequestId, *PendingResponse.Command);
			FWorkerResponse TimeoutResponse;
			TimeoutResponse.bSuccess = false;
			TimeoutResponse.Error = FString::Printf(TEXT("Dispatch worker command timed out: %s"), *PendingResponse.Command);
			PendingResponse.Completion(TimeoutResponse);
		}
	}

	const bool bWorkerRunning = WorkerProcess.IsValid() && FPlatformProcess::IsProcRunning(WorkerProcess);
	if (!bWorkerRunning)
	{
		FailPendingAsyncResponses(TEXT("Dispatch worker exited before responding."));
	}

	return bWorkerRunning;
}

void UGSDispatchingLocalSubsystem::FailPendingAsyncResponse(int32 RequestId, const FString& Error)
{
	FPendingAsyncWorkerResponse PendingResponse;
	{
		FScopeLock Lock(&WorkerResponseMutex);
		if (!PendingAsyncResponses.RemoveAndCopyValue(RequestId, PendingResponse))
		{
			return;
		}
	}

	if (!PendingResponse.Completion)
	{
		return;
	}

	FWorkerResponse FailedResponse;
	FailedResponse.bSuccess = false;
	FailedResponse.Error = Error;
	AsyncTask(ENamedThreads::GameThread, [Completion = MoveTemp(PendingResponse.Completion), FailedResponse = MoveTemp(FailedResponse)]() mutable
	{
		Completion(FailedResponse);
	});
}

void UGSDispatchingLocalSubsystem::FailPendingAsyncResponses(const FString& Error)
{
	TArray<FPendingAsyncWorkerResponse> PendingResponsesToFail;
	{
		FScopeLock Lock(&WorkerResponseMutex);
		if (PendingAsyncResponses.IsEmpty())
		{
			return;
		}

		PendingResponsesToFail.Reserve(PendingAsyncResponses.Num());
		for (TPair<int32, FPendingAsyncWorkerResponse>& Pair : PendingAsyncResponses)
		{
			PendingResponsesToFail.Add(MoveTemp(Pair.Value));
		}
		PendingAsyncResponses.Reset();
	}

	FWorkerResponse FailedResponse;
	FailedResponse.bSuccess = false;
	FailedResponse.Error = Error;
	for (FPendingAsyncWorkerResponse& PendingResponse : PendingResponsesToFail)
	{
		UE_LOG(LogTemp, Error, TEXT("GSDT local dispatch async command failed pending. Command=%s Error=%s"), *PendingResponse.Command, *Error);
		if (PendingResponse.Completion)
		{
			PendingResponse.Completion(FailedResponse);
		}
	}
}

bool UGSDispatchingLocalSubsystem::TryParseAgvSimulateDataPayload(const FString& PayloadString, TArray<FAgvSimulateData>& OutDataList, FString& OutError) const
{
	OutDataList.Reset();

	TArray<TSharedPtr<FJsonValue>> JsonArray;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(PayloadString);
	if (!FJsonSerializer::Deserialize(Reader, JsonArray))
	{
		OutError = TEXT("Payload is not a valid JSON array.");
		return false;
	}

	for (int32 Index = 0; Index < JsonArray.Num(); ++Index)
	{
		const TSharedPtr<FJsonObject> JsonObject = JsonArray[Index].IsValid() ? JsonArray[Index]->AsObject() : nullptr;
		FAgvSimulateData Data;
		FString ItemError;
		if (!TryReadAgvSimulateDataObject(JsonObject, Data, ItemError))
		{
			UE_LOG(LogTemp, Warning, TEXT("GSDT local dispatch skipped AGV item %d: %s"), Index, *ItemError);
			continue;
		}

		ApplyWorldTransform(Data);
		OutDataList.Add(MoveTemp(Data));
	}

	return true;
}

bool UGSDispatchingLocalSubsystem::TryReadAgvSimulateDataObject(const TSharedPtr<FJsonObject>& JsonObject, FAgvSimulateData& OutData, FString& OutError) const
{
	if (!JsonObject.IsValid())
	{
		OutError = TEXT("AGV item is not a JSON object.");
		return false;
	}

	if (!ReadLocalDispatchRequiredInteger(JsonObject, TEXT("id"), OutData.Id, OutError)
		|| !ReadLocalDispatchRequiredInteger(JsonObject, TEXT("x"), OutData.X, OutError)
		|| !ReadLocalDispatchRequiredInteger(JsonObject, TEXT("y"), OutData.Y, OutError)
		|| !ReadLocalDispatchRequiredInteger(JsonObject, TEXT("th"), OutData.Th, OutError)
		|| !ReadLocalDispatchRequiredInteger(JsonObject, TEXT("status"), OutData.Status, OutError)
		|| !ReadLocalDispatchRequiredInteger(JsonObject, TEXT("mapid"), OutData.MapId, OutError)
		|| !ReadLocalDispatchRequiredInteger(JsonObject, TEXT("typeid"), OutData.TypeId, OutError))
	{
		return false;
	}
	JsonObject->TryGetNumberField(TEXT("taskId"), OutData.TaskId);
	JsonObject->TryGetNumberField(TEXT("routeCount"), OutData.RouteCount);
	JsonObject->TryGetNumberField(TEXT("plannedRouteCount"), OutData.PlannedRouteCount);
	JsonObject->TryGetNumberField(TEXT("samePositionTicks"), OutData.SamePositionTicks);
	JsonObject->TryGetNumberField(TEXT("stoppedMilliseconds"), OutData.StoppedMilliseconds);
	JsonObject->TryGetBoolField(TEXT("bWaitingRoute"), OutData.bWaitingRoute);
	JsonObject->TryGetBoolField(TEXT("bTemporaryTask"), OutData.bTemporaryTask);
	JsonObject->TryGetStringField(TEXT("diagnosticReason"), OutData.DiagnosticReason);
	JsonObject->TryGetStringField(TEXT("waitReason"), OutData.WaitReason);
	OutData.DiagnosticReasonChinese = ConvertDiagnosticReasonToChinese(OutData.DiagnosticReason);

	const TArray<TSharedPtr<FJsonValue>>* RouteValues = nullptr;
	if (JsonObject->TryGetArrayField(TEXT("route"), RouteValues) && RouteValues)
	{
		OutData.Route.Reserve(RouteValues->Num());
		for (const TSharedPtr<FJsonValue>& RouteValue : *RouteValues)
		{
			if (RouteValue.IsValid() && RouteValue->Type == EJson::Number)
			{
				OutData.Route.Add(static_cast<int32>(RouteValue->AsNumber()));
			}
		}
	}
	if (OutData.RouteCount <= 0)
	{
		OutData.RouteCount = OutData.Route.Num();
	}

	return true;
}

void UGSDispatchingLocalSubsystem::ApplyWorldTransform(FAgvSimulateData& Data) const
{
	AAGVMapManager* ResolvedMapManager = MapManager.Get();
	if (!ResolvedMapManager)
	{
		ResolvedMapManager = Cast<AAGVMapManager>(UGameplayStatics::GetActorOfClass(this, AAGVMapManager::StaticClass()));
	}

	if (!ResolvedMapManager)
	{
		return;
	}

	FVector WorldLocation;
	FRotator WorldRotation;
	FText Error;
	if (ResolvedMapManager->ConvertMapPoseToWorldTransform(Data.MapId, Data.X, Data.Y, Data.Th, WorldLocation, WorldRotation, Error))
	{
		Data.WorldLocation = WorldLocation;
		Data.WorldRotation = WorldRotation;
		Data.bHasWorldTransform = true;
	}
}

void UGSDispatchingLocalSubsystem::BroadcastAgvStatusPayload(const FString& Payload)
{
	TArray<FAgvSimulateData> DataList;
	FString Error;
	if (!TryParseAgvSimulateDataPayload(Payload, DataList, Error))
	{
		UE_LOG(LogTemp, Error, TEXT("GSDT local dispatch failed to parse AGV payload: %s Payload=%s"), *Error, *Payload);
		OnDispatchingError.Broadcast(Error);
		return;
	}

	OnAgvSimulateDataReceived.Broadcast(DataList);
}

FString UGSDispatchingLocalSubsystem::BuildAddSimVehicleJson(const FGSAddSimVehicleBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetNumberField(TEXT("typeId"), Body.TypeId);
	JsonObject->SetNumberField(TEXT("count"), Body.Count);
	JsonObject->SetNumberField(TEXT("codeNode"), Body.CodeNode);
	JsonObject->SetNumberField(TEXT("pickTime"), Body.PickTime);
	JsonObject->SetNumberField(TEXT("putTime"), Body.PutTime);
	JsonObject->SetNumberField(TEXT("spinTime"), Body.SpinTime);
	JsonObject->SetNumberField(TEXT("velocity"), Body.Velocity);

	TArray<TSharedPtr<FJsonValue>> PalletValues;
	PalletValues.Reserve(Body.Pallets.Num());
	for (const int32 Pallet : Body.Pallets)
	{
		PalletValues.Add(MakeShared<FJsonValueNumber>(Pallet));
	}
	JsonObject->SetArrayField(TEXT("pallets"), PalletValues);

	return WriteJsonObject(JsonObject);
}

FString UGSDispatchingLocalSubsystem::BuildAddSimTaskJson(const FGSAddSimTaskBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetNumberField(TEXT("id"), Body.Id);
	JsonObject->SetNumberField(TEXT("taskType"), Body.TaskType);
	JsonObject->SetNumberField(TEXT("endMapId"), Body.EndMapId);
	JsonObject->SetNumberField(TEXT("endCode"), Body.EndCode);
	JsonObject->SetNumberField(TEXT("nextMapId"), Body.NextMapId);
	JsonObject->SetNumberField(TEXT("nextCode"), Body.NextCode);
	JsonObject->SetNumberField(TEXT("endLevel"), Body.EndLevel);
	JsonObject->SetNumberField(TEXT("nextLevel"), Body.NextLevel);
	JsonObject->SetNumberField(TEXT("agvType"), Body.AgvType);
	JsonObject->SetNumberField(TEXT("priority"), Body.Priority);

	return WriteJsonObject(JsonObject);
}

FString UGSDispatchingLocalSubsystem::BuildRemoveSimTaskJson(const FGSRemoveSimTaskBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetBoolField(TEXT("removeAll"), Body.bRemoveAll);

	TArray<TSharedPtr<FJsonValue>> TaskIdValues;
	TaskIdValues.Reserve(Body.TaskIds.Num());
	for (const int32 TaskId : Body.TaskIds)
	{
		TaskIdValues.Add(MakeShared<FJsonValueNumber>(TaskId));
	}
	JsonObject->SetArrayField(TEXT("taskIds"), TaskIdValues);

	return WriteJsonObject(JsonObject);
}

FString UGSDispatchingLocalSubsystem::BuildRemoveSimVehicleJson(const FGSRemoveSimVehicleBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetBoolField(TEXT("removeAll"), Body.bRemoveAll);

	TArray<TSharedPtr<FJsonValue>> VehicleIdValues;
	VehicleIdValues.Reserve(Body.VehicleIds.Num());
	for (const int32 VehicleId : Body.VehicleIds)
	{
		VehicleIdValues.Add(MakeShared<FJsonValueNumber>(VehicleId));
	}
	JsonObject->SetArrayField(TEXT("vehicleIds"), VehicleIdValues);

	return WriteJsonObject(JsonObject);
}

FString UGSDispatchingLocalSubsystem::BuildStartSimJson(const FGSStartSimBody& Body)
{
	TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
	JsonObject->SetNumberField(TEXT("rate"), Body.Rate);
	JsonObject->SetNumberField(TEXT("intervalMs"), Body.IntervalMs);
	JsonObject->SetNumberField(TEXT("durationMinutes"), Body.DurationMinutes);
	JsonObject->SetBoolField(TEXT("publishMonitor"), false);

	return WriteJsonObject(JsonObject);
}

bool UGSDispatchingLocalSubsystem::TryReadCommonResponse(const FString& ResultContent, bool& bOutSuccess, FString& OutMessage, FString& OutError)
{
	TSharedPtr<FJsonObject> JsonObject;
	if (!TryReadJsonObject(ResultContent, JsonObject, OutError))
	{
		return false;
	}

	JsonObject->TryGetStringField(TEXT("message"), OutMessage);
	return ReadBoolField(JsonObject, TEXT("success"), bOutSuccess, OutError);
}

bool UGSDispatchingLocalSubsystem::TryReadAddSimVehicleData(const FString& ResultContent, FGSAddSimVehicleData& OutData, FString& OutError)
{
	bool bSuccess = false;
	FString Message;
	if (!TryReadCommonResponse(ResultContent, bSuccess, Message, OutError))
	{
		return false;
	}

	OutData.bSuccess = bSuccess;
	OutData.Message = Message;
	if (!bSuccess)
	{
		return true;
	}

	TSharedPtr<FJsonObject> JsonObject;
	TryReadJsonObject(ResultContent, JsonObject, OutError);
	const TSharedPtr<FJsonObject> DataObject = JsonObject->GetObjectField(TEXT("data"));

	const TArray<TSharedPtr<FJsonValue>>* VehicleIdValues = nullptr;
	if (DataObject->TryGetArrayField(TEXT("vehicleIds"), VehicleIdValues) && VehicleIdValues)
	{
		for (const TSharedPtr<FJsonValue>& Value : *VehicleIdValues)
		{
			if (Value.IsValid() && Value->Type == EJson::Number)
			{
				OutData.VehicleIds.Add(static_cast<int32>(Value->AsNumber()));
			}
		}
	}

	return ReadBoolField(DataObject, TEXT("running"), OutData.bRunning, OutError)
		&& ReadIntegerField(DataObject, TEXT("vehicleCount"), OutData.VehicleCount, OutError);
}

bool UGSDispatchingLocalSubsystem::TryReadAddSimTaskData(const FString& ResultContent, FGSAddSimTaskData& OutData, FString& OutError)
{
	bool bSuccess = false;
	FString Message;
	if (!TryReadCommonResponse(ResultContent, bSuccess, Message, OutError))
	{
		return false;
	}

	OutData.bSuccess = bSuccess;
	OutData.Message = Message;
	if (!bSuccess)
	{
		return true;
	}

	TSharedPtr<FJsonObject> JsonObject;
	TryReadJsonObject(ResultContent, JsonObject, OutError);
	const TSharedPtr<FJsonObject> DataObject = JsonObject->GetObjectField(TEXT("data"));
	return ReadIntegerField(DataObject, TEXT("taskId"), OutData.TaskId, OutError)
		&& ReadBoolField(DataObject, TEXT("running"), OutData.bRunning, OutError)
		&& ReadIntegerField(DataObject, TEXT("taskCount"), OutData.TaskCount, OutError);
}

bool UGSDispatchingLocalSubsystem::TryReadRemoveSimTaskData(const FString& ResultContent, FGSRemoveSimTaskData& OutData, FString& OutError)
{
	bool bSuccess = false;
	FString Message;
	if (!TryReadCommonResponse(ResultContent, bSuccess, Message, OutError))
	{
		return false;
	}

	OutData.bSuccess = bSuccess;
	OutData.Message = Message;
	if (!bSuccess)
	{
		return true;
	}

	TSharedPtr<FJsonObject> JsonObject;
	if (!TryReadJsonObject(ResultContent, JsonObject, OutError))
	{
		return false;
	}

	const TSharedPtr<FJsonObject> DataObject = JsonObject->GetObjectField(TEXT("data"));
	return ReadIntegerArrayField(DataObject, TEXT("removedIds"), OutData.RemovedIds, OutError)
		&& ReadIntegerArrayField(DataObject, TEXT("notFoundIds"), OutData.NotFoundIds, OutError)
		&& ReadBoolField(DataObject, TEXT("running"), OutData.bRunning, OutError)
		&& ReadIntegerField(DataObject, TEXT("vehicleCount"), OutData.VehicleCount, OutError)
		&& ReadIntegerField(DataObject, TEXT("taskCount"), OutData.TaskCount, OutError);
}

bool UGSDispatchingLocalSubsystem::TryReadRemoveSimVehicleData(const FString& ResultContent, FGSRemoveSimVehicleData& OutData, FString& OutError)
{
	bool bSuccess = false;
	FString Message;
	if (!TryReadCommonResponse(ResultContent, bSuccess, Message, OutError))
	{
		return false;
	}

	OutData.bSuccess = bSuccess;
	OutData.Message = Message;
	if (!bSuccess)
	{
		return true;
	}

	TSharedPtr<FJsonObject> JsonObject;
	if (!TryReadJsonObject(ResultContent, JsonObject, OutError))
	{
		return false;
	}

	const TSharedPtr<FJsonObject> DataObject = JsonObject->GetObjectField(TEXT("data"));
	return ReadIntegerArrayField(DataObject, TEXT("removedIds"), OutData.RemovedIds, OutError)
		&& ReadIntegerArrayField(DataObject, TEXT("notFoundIds"), OutData.NotFoundIds, OutError)
		&& ReadBoolField(DataObject, TEXT("running"), OutData.bRunning, OutError)
		&& ReadIntegerField(DataObject, TEXT("vehicleCount"), OutData.VehicleCount, OutError)
		&& ReadIntegerField(DataObject, TEXT("taskCount"), OutData.TaskCount, OutError);
}

bool UGSDispatchingLocalSubsystem::TryReadResetSimData(const FString& ResultContent, FGSResetSimData& OutData, FString& OutError)
{
	bool bSuccess = false;
	FString Message;
	if (!TryReadCommonResponse(ResultContent, bSuccess, Message, OutError))
	{
		return false;
	}

	OutData.bSuccess = bSuccess;
	OutData.Message = Message;
	if (!bSuccess)
	{
		return true;
	}

	TSharedPtr<FJsonObject> JsonObject;
	if (!TryReadJsonObject(ResultContent, JsonObject, OutError))
	{
		return false;
	}

	const TSharedPtr<FJsonObject> DataObject = JsonObject->GetObjectField(TEXT("data"));
	return ReadBoolField(DataObject, TEXT("wasRunning"), OutData.bWasRunning, OutError)
		&& ReadIntegerField(DataObject, TEXT("vehicleCount"), OutData.VehicleCount, OutError)
		&& ReadIntegerField(DataObject, TEXT("taskCount"), OutData.TaskCount, OutError);
}

bool UGSDispatchingLocalSubsystem::TryReadStartSimData(const FString& ResultContent, FGSStartSimData& OutData, FString& OutError)
{
	bool bSuccess = false;
	FString Message;
	if (!TryReadCommonResponse(ResultContent, bSuccess, Message, OutError))
	{
		return false;
	}

	OutData.bSuccess = bSuccess;
	OutData.Message = Message;
	if (!bSuccess)
	{
		return true;
	}

	TSharedPtr<FJsonObject> JsonObject;
	TryReadJsonObject(ResultContent, JsonObject, OutError);
	const TSharedPtr<FJsonObject> DataObject = JsonObject->GetObjectField(TEXT("data"));
	return ReadIntegerField(DataObject, TEXT("vehicleCount"), OutData.VehicleCount, OutError)
		&& ReadIntegerField(DataObject, TEXT("taskCount"), OutData.TaskCount, OutError)
		&& ReadNumberField(DataObject, TEXT("rate"), OutData.Rate, OutError)
		&& ReadIntegerField(DataObject, TEXT("intervalMs"), OutData.IntervalMs, OutError);
}

bool UGSDispatchingLocalSubsystem::TryReadStopSimData(const FString& ResultContent, FGSStopSimData& OutData, FString& OutError)
{
	bool bSuccess = false;
	FString Message;
	if (!TryReadCommonResponse(ResultContent, bSuccess, Message, OutError))
	{
		return false;
	}

	OutData.bSuccess = bSuccess;
	OutData.Message = Message;
	return true;
}

bool UGSDispatchingLocalSubsystem::TryReadJsonObject(const FString& Json, TSharedPtr<FJsonObject>& OutObject, FString& OutError)
{
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, OutObject) || !OutObject.IsValid())
	{
		OutError = TEXT("Response is not a valid JSON object.");
		return false;
	}

	return true;
}

FString UGSDispatchingLocalSubsystem::GetWorkerExecutablePath()
{
	TArray<FString> CandidatePaths;

	if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("GSDTToolsPlgin")))
	{
		const FString PluginSourceDirectory = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Source"), TEXT("GSDTToolsPlgin"));
		CandidatePaths.Add(FPaths::Combine(PluginSourceDirectory, TEXT("4_0Dispathing"), TEXT("Runtime"), TEXT("DispatchLocalWorker"), TEXT("DispatchLocalWorker.exe")));
		CandidatePaths.Add(FPaths::Combine(PluginSourceDirectory, TEXT("4_0Dispathing"), TEXT("Managed"), TEXT("DispatchLocalWorker"), TEXT("bin"), TEXT("Release"), TEXT("net8.0"), TEXT("win-x64"), TEXT("publish"), TEXT("DispatchLocalWorker.exe")));
		CandidatePaths.Add(FPaths::Combine(PluginSourceDirectory, TEXT("4_0Dispathing"), TEXT("Managed"), TEXT("DispatchLocalWorker"), TEXT("bin"), TEXT("Release"), TEXT("net8.0"), TEXT("DispatchLocalWorker.exe")));
		CandidatePaths.Add(FPaths::Combine(PluginSourceDirectory, TEXT("4_0Dispathing"), TEXT("Managed"), TEXT("DispatchLocalWorker"), TEXT("bin"), TEXT("Debug"), TEXT("net8.0"), TEXT("DispatchLocalWorker.exe")));
	}

	FString PrivateDirectory = FPaths::GetPath(FString(ANSI_TO_TCHAR(__FILE__)));
	CandidatePaths.Add(FPaths::Combine(PrivateDirectory, TEXT(".."), TEXT("Runtime"), TEXT("DispatchLocalWorker"), TEXT("DispatchLocalWorker.exe")));
	CandidatePaths.Add(FPaths::Combine(PrivateDirectory, TEXT(".."), TEXT("Managed"), TEXT("DispatchLocalWorker"), TEXT("bin"), TEXT("Release"), TEXT("net8.0"), TEXT("win-x64"), TEXT("publish"), TEXT("DispatchLocalWorker.exe")));
	CandidatePaths.Add(FPaths::Combine(PrivateDirectory, TEXT(".."), TEXT("Managed"), TEXT("DispatchLocalWorker"), TEXT("bin"), TEXT("Release"), TEXT("net8.0"), TEXT("DispatchLocalWorker.exe")));
	CandidatePaths.Add(FPaths::Combine(PrivateDirectory, TEXT(".."), TEXT("Managed"), TEXT("DispatchLocalWorker"), TEXT("bin"), TEXT("Debug"), TEXT("net8.0"), TEXT("DispatchLocalWorker.exe")));

	for (FString CandidatePath : CandidatePaths)
	{
		FPaths::NormalizeFilename(CandidatePath);
		CandidatePath = FPaths::ConvertRelativePathToFull(CandidatePath);
		if (FPaths::FileExists(CandidatePath))
		{
			return CandidatePath;
		}
	}

	FString ExpectedPath = CandidatePaths.Num() > 0 ? CandidatePaths[0] : FString();
	FPaths::NormalizeFilename(ExpectedPath);
	return FPaths::ConvertRelativePathToFull(ExpectedPath);
}

UGSUpdateDispatchMapFromFileAsync* UGSUpdateDispatchMapFromFileAsync::UpdateMapFromFileAsync(UObject* WorldContextObject, UGSDispatchingLocalSubsystem* Target, const FString& FilePath)
{
	UGSUpdateDispatchMapFromFileAsync* Node = NewObject<UGSUpdateDispatchMapFromFileAsync>();
	Node->WorldContextObject = WorldContextObject;
	Node->TargetSubsystem = Target;
	Node->SourceFilePath = FilePath;
	Node->AddToRoot();
	Node->RegisterWithGameInstance(WorldContextObject);
	UE_LOG(LogTemp, Log, TEXT("GSDT update map async node created. FilePath=%s Target=%s WorldContext=%s"), *FilePath, Target ? TEXT("valid") : TEXT("null"), WorldContextObject ? TEXT("valid") : TEXT("null"));
	return Node;
}

void UGSUpdateDispatchMapFromFileAsync::Activate()
{
	UE_LOG(LogTemp, Log, TEXT("GSDT update map async activate. FilePath=%s"), *SourceFilePath);
	TimeoutTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UGSUpdateDispatchMapFromFileAsync::HandleTimeout), 15.0f);

	UGSDispatchingLocalSubsystem* Target = ResolveTarget();
	if (!Target)
	{
		Finish(false, FString(), TEXT("GSDT local dispatch subsystem is not available."));
		return;
	}

	FString StartError;
	TWeakObjectPtr<UGSUpdateDispatchMapFromFileAsync> WeakThis(this);
	if (!Target->UpdateMapFileAsync(SourceFilePath, [WeakThis](bool bSuccess, const FString& ResultContentAsString, const FString& ErrorMessage)
	{
		if (UGSUpdateDispatchMapFromFileAsync* Node = WeakThis.Get())
		{
			UE_LOG(LogTemp, Log, TEXT("GSDT update map async worker completion. Success=%s Error=%s"), bSuccess ? TEXT("true") : TEXT("false"), *ErrorMessage);
			Node->Finish(bSuccess, ResultContentAsString, ErrorMessage);
		}
	}, StartError))
	{
		Finish(false, FString(), StartError);
	}
}

void UGSUpdateDispatchMapFromFileAsync::Finish(bool bSuccess, const FString& ResultContentAsString, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (TimeoutTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TimeoutTickerHandle);
		TimeoutTickerHandle.Reset();
	}

	UE_LOG(LogTemp, Log, TEXT("GSDT update map async finish. Success=%s Error=%s"), bSuccess ? TEXT("true") : TEXT("false"), *Error);
	if (bSuccess)
	{
		Completed.Broadcast(true, ResultContentAsString, Error);
	}
	else
	{
		Failed.Broadcast(false, ResultContentAsString, Error);
	}

	if (IsRooted())
	{
		RemoveFromRoot();
	}
	SetReadyToDestroy();
}

bool UGSUpdateDispatchMapFromFileAsync::HandleTimeout(float DeltaTime)
{
	Finish(false, FString(), TEXT("Update map async timed out before dispatch worker responded within 15 seconds."));
	return false;
}

UGSDispatchingLocalSubsystem* UGSUpdateDispatchMapFromFileAsync::ResolveTarget() const
{
	if (TargetSubsystem)
	{
		return TargetSubsystem;
	}

	if (!WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UGSDispatchingLocalSubsystem>() : nullptr;
}

UGSAddSimVehicleLocalAsync* UGSAddSimVehicleLocalAsync::AddSimVehicleLocalAsync(UObject* WorldContextObject, UGSDispatchingLocalSubsystem* Target, const FGSAddSimVehicleBody& Body)
{
	UGSAddSimVehicleLocalAsync* Node = NewObject<UGSAddSimVehicleLocalAsync>();
	Node->WorldContextObject = WorldContextObject;
	Node->TargetSubsystem = Target;
	Node->Body = Body;
	Node->AddToRoot();
	Node->RegisterWithGameInstance(WorldContextObject);
	return Node;
}

void UGSAddSimVehicleLocalAsync::Activate()
{
	TimeoutTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UGSAddSimVehicleLocalAsync::HandleTimeout), 15.0f);

	UGSDispatchingLocalSubsystem* Target = ResolveTarget();
	if (!Target)
	{
		Finish(false, FGSAddSimVehicleData(), TEXT("GSDT local dispatch subsystem is not available."));
		return;
	}

	FString StartError;
	TWeakObjectPtr<UGSAddSimVehicleLocalAsync> WeakThis(this);
	if (!Target->AddSimVehicleLocalAsync(Body, [WeakThis](bool bSuccess, const FGSAddSimVehicleData& Data, const FString& ErrorMessage)
	{
		if (UGSAddSimVehicleLocalAsync* Node = WeakThis.Get())
		{
			Node->Finish(bSuccess, Data, ErrorMessage);
		}
	}, StartError))
	{
		Finish(false, FGSAddSimVehicleData(), StartError);
	}
}

void UGSAddSimVehicleLocalAsync::Finish(bool bSuccess, const FGSAddSimVehicleData& Data, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (TimeoutTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TimeoutTickerHandle);
		TimeoutTickerHandle.Reset();
	}

	if (bSuccess)
	{
		Completed.Broadcast(Data, Error);
	}
	else
	{
		Failed.Broadcast(Data, Error);
	}

	if (IsRooted())
	{
		RemoveFromRoot();
	}
	SetReadyToDestroy();
}

bool UGSAddSimVehicleLocalAsync::HandleTimeout(float DeltaTime)
{
	Finish(false, FGSAddSimVehicleData(), TEXT("Add Sim Vehicle Local Async timed out before dispatch worker responded within 15 seconds."));
	return false;
}

UGSDispatchingLocalSubsystem* UGSAddSimVehicleLocalAsync::ResolveTarget() const
{
	if (TargetSubsystem)
	{
		return TargetSubsystem;
	}

	if (!WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UGSDispatchingLocalSubsystem>() : nullptr;
}

UGSAddSimTaskLocalAsync* UGSAddSimTaskLocalAsync::AddSimTaskLocalAsync(UObject* WorldContextObject, UGSDispatchingLocalSubsystem* Target, const FGSAddSimTaskBody& Body)
{
	UGSAddSimTaskLocalAsync* Node = NewObject<UGSAddSimTaskLocalAsync>();
	Node->WorldContextObject = WorldContextObject;
	Node->TargetSubsystem = Target;
	Node->Body = Body;
	Node->AddToRoot();
	Node->RegisterWithGameInstance(WorldContextObject);
	return Node;
}

void UGSAddSimTaskLocalAsync::Activate()
{
	TimeoutTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UGSAddSimTaskLocalAsync::HandleTimeout), 15.0f);

	UGSDispatchingLocalSubsystem* Target = ResolveTarget();
	if (!Target)
	{
		Finish(false, FGSAddSimTaskData(), TEXT("GSDT local dispatch subsystem is not available."));
		return;
	}

	FString StartError;
	TWeakObjectPtr<UGSAddSimTaskLocalAsync> WeakThis(this);
	if (!Target->AddSimTaskLocalAsync(Body, [WeakThis](bool bSuccess, const FGSAddSimTaskData& Data, const FString& ErrorMessage)
	{
		if (UGSAddSimTaskLocalAsync* Node = WeakThis.Get())
		{
			Node->Finish(bSuccess, Data, ErrorMessage);
		}
	}, StartError))
	{
		Finish(false, FGSAddSimTaskData(), StartError);
	}
}

void UGSAddSimTaskLocalAsync::Finish(bool bSuccess, const FGSAddSimTaskData& Data, const FString& Error)
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	if (TimeoutTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TimeoutTickerHandle);
		TimeoutTickerHandle.Reset();
	}

	if (bSuccess)
	{
		Completed.Broadcast(Data, Error);
	}
	else
	{
		Failed.Broadcast(Data, Error);
	}

	if (IsRooted())
	{
		RemoveFromRoot();
	}
	SetReadyToDestroy();
}

bool UGSAddSimTaskLocalAsync::HandleTimeout(float DeltaTime)
{
	Finish(false, FGSAddSimTaskData(), TEXT("Add Sim Task Local Async timed out before dispatch worker responded within 15 seconds."));
	return false;
}

UGSDispatchingLocalSubsystem* UGSAddSimTaskLocalAsync::ResolveTarget() const
{
	if (TargetSubsystem)
	{
		return TargetSubsystem;
	}

	if (!WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UGSDispatchingLocalSubsystem>() : nullptr;
}
