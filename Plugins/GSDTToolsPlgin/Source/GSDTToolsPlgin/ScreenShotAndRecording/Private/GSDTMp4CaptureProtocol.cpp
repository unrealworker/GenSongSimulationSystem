#include "GSDTMp4CaptureProtocol.h"

#include "Async/Async.h"
#include "HAL/Event.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Paths.h"
#include "Containers/Queue.h"
#include "Templates/RefCounting.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSDTMp4CaptureProtocol)

DEFINE_LOG_CATEGORY_STATIC(LogGSDTMp4Capture, Log, All);

namespace
{
	constexpr int64 HundredNanosecondsPerSecond = 10000000;
	constexpr int32 MinH264CaptureResolution = 16;

	struct FGSDTMp4FramePayload : IFramePayload
	{
		FFrameMetrics Metrics;
	};

	uint32 CalculateBitrate(int32 Width, int32 Height, int32 FramesPerSecond)
	{
		const double BitsPerPixelPerFrame = 0.12;
		const double TargetBitrate = static_cast<double>(Width) * static_cast<double>(Height) * static_cast<double>(FramesPerSecond) * BitsPerPixelPerFrame;
		return static_cast<uint32>(FMath::Clamp(TargetBitrate, 12000000.0, 120000000.0));
	}

	FIntPoint GetH264CompatibleSize(FIntPoint Size)
	{
		Size.X = FMath::Max(MinH264CaptureResolution, Size.X & ~1);
		Size.Y = FMath::Max(MinH264CaptureResolution, Size.Y & ~1);
		return Size;
	}

#if PLATFORM_WINDOWS
	bool SucceededOrLog(HRESULT Result, const TCHAR* Operation)
	{
		if (SUCCEEDED(Result))
		{
			return true;
		}

		UE_LOG(LogGSDTMp4Capture, Error, TEXT("%s failed: 0x%08x"), Operation, static_cast<uint32>(Result));
		return false;
	}
#endif
}

class UGSDTMp4CaptureProtocol::FGSDTMp4Encoder : public TSharedFromThis<FGSDTMp4Encoder, ESPMode::ThreadSafe>
{
public:
	FGSDTMp4Encoder(const FString& InOutputFilename, FIntPoint InSize, FFrameRate InFrameRate)
		: OutputFilename(InOutputFilename)
		, Size(InSize)
		, FrameRate(InFrameRate)
	{
	}

	~FGSDTMp4Encoder()
	{
		StopAndWait();
	}

	bool Start()
	{
#if PLATFORM_WINDOWS
		if (!InitializeWriter())
		{
			FinalizeWriter();
			return false;
		}

		bAcceptFrames = true;
		Worker = Async(EAsyncExecution::Thread, [Self = AsShared()]()
		{
			Self->Run();
		});
		return true;
#else
		UE_LOG(LogGSDTMp4Capture, Error, TEXT("MP4 recording is only supported on Windows."));
		return false;
#endif
	}

	void EnqueueFrame(TArray<FColor>&& ColorBuffer, const FFrameMetrics& Metrics)
	{
		if (!bAcceptFrames || ColorBuffer.IsEmpty())
		{
			return;
		}

		QueuedFrames.Enqueue(FQueuedFrame(MoveTemp(ColorBuffer), Metrics));
		PendingFrameCount.Increment();

		WorkEvent->Trigger();
	}

	void StopAndWait()
	{
		bAcceptFrames = false;
		bStopRequested = true;
		WorkEvent->Trigger();

		if (Worker.IsValid())
		{
			Worker.Wait();
		}
	}

	bool HasPendingFrames() const
	{
		return PendingFrameCount.GetValue() > 0;
	}

private:
	struct FQueuedFrame
	{
		FQueuedFrame() = default;

		FQueuedFrame(TArray<FColor>&& InColorBuffer, const FFrameMetrics& InMetrics)
			: ColorBuffer(MoveTemp(InColorBuffer))
			, Metrics(InMetrics)
		{
		}

		TArray<FColor> ColorBuffer;
		FFrameMetrics Metrics;
	};

	void Run()
	{
#if PLATFORM_WINDOWS
		while (!bStopRequested || HasPendingFrames())
		{
			FQueuedFrame Frame;
			if (!PopFrame(Frame))
			{
				WorkEvent->Wait(10);
				continue;
			}

			WriteFrame(MoveTemp(Frame));
		}

		FinalizeWriter();
#endif
	}

	bool PopFrame(FQueuedFrame& OutFrame)
	{
		if (QueuedFrames.Dequeue(OutFrame))
		{
			PendingFrameCount.Decrement();
			return true;
		}

		return false;
	}

#if PLATFORM_WINDOWS
	bool InitializeWriter()
	{
		HRESULT Result = MFStartup(MF_VERSION, MFSTARTUP_LITE);
		if (!SucceededOrLog(Result, TEXT("MFStartup")))
		{
			return false;
		}

		bMediaFoundationStarted = true;

		Result = MFCreateSinkWriterFromURL(*OutputFilename, nullptr, nullptr, SinkWriter.GetInitReference());
		if (!SucceededOrLog(Result, TEXT("MFCreateSinkWriterFromURL")))
		{
			return false;
		}

		const uint32 FramesPerSecond = FMath::Max(1, FrameRate.AsDecimal() > 0.0 ? FMath::RoundToInt(FrameRate.AsDecimal()) : 60);
		const uint32 Bitrate = CalculateBitrate(Size.X, Size.Y, FramesPerSecond);

		TRefCountPtr<IMFMediaType> OutputType;
		Result = MFCreateMediaType(OutputType.GetInitReference());
		if (!SucceededOrLog(Result, TEXT("MFCreateMediaType output")))
		{
			return false;
		}

		OutputType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
		OutputType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
		OutputType->SetUINT32(MF_MT_AVG_BITRATE, Bitrate);
		MFSetAttributeRatio(OutputType, MF_MT_FRAME_RATE, FramesPerSecond, 1);
		MFSetAttributeSize(OutputType, MF_MT_FRAME_SIZE, Size.X, Size.Y);
		MFSetAttributeRatio(OutputType, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
		OutputType->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);

		Result = SinkWriter->AddStream(OutputType, &StreamIndex);
		if (!SucceededOrLog(Result, TEXT("IMFSinkWriter::AddStream")))
		{
			return false;
		}

		TRefCountPtr<IMFMediaType> InputType;
		Result = MFCreateMediaType(InputType.GetInitReference());
		if (!SucceededOrLog(Result, TEXT("MFCreateMediaType input")))
		{
			return false;
		}

		InputType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
		InputType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
		MFSetAttributeRatio(InputType, MF_MT_FRAME_RATE, FramesPerSecond, 1);
		MFSetAttributeSize(InputType, MF_MT_FRAME_SIZE, Size.X, Size.Y);
		MFSetAttributeRatio(InputType, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
		InputType->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);

		Result = SinkWriter->SetInputMediaType(StreamIndex, InputType, nullptr);
		if (!SucceededOrLog(Result, TEXT("IMFSinkWriter::SetInputMediaType")))
		{
			return false;
		}

		Result = SinkWriter->BeginWriting();
		return SucceededOrLog(Result, TEXT("IMFSinkWriter::BeginWriting"));
	}

	void WriteFrame(FQueuedFrame&& Frame)
	{
		if (!SinkWriter.IsValid())
		{
			return;
		}

		const int32 ExpectedPixelCount = Size.X * Size.Y;
		if (Frame.ColorBuffer.Num() != ExpectedPixelCount)
		{
			UE_LOG(LogGSDTMp4Capture, Warning, TEXT("Skipping frame with unexpected size: %d pixels, expected %d."), Frame.ColorBuffer.Num(), ExpectedPixelCount);
			return;
		}

		TRefCountPtr<IMFMediaBuffer> Buffer;
		const DWORD BufferSize = static_cast<DWORD>(Frame.ColorBuffer.Num() * sizeof(FColor));
		HRESULT Result = MFCreateMemoryBuffer(BufferSize, Buffer.GetInitReference());
		if (!SucceededOrLog(Result, TEXT("MFCreateMemoryBuffer")))
		{
			return;
		}

		uint8* Destination = nullptr;
		Result = Buffer->Lock(&Destination, nullptr, nullptr);
		if (!SucceededOrLog(Result, TEXT("IMFMediaBuffer::Lock")))
		{
			return;
		}

		const int32 RowStride = Size.X * sizeof(FColor);
		const uint8* Source = reinterpret_cast<const uint8*>(Frame.ColorBuffer.GetData());
		for (int32 DestinationY = 0; DestinationY < Size.Y; ++DestinationY)
		{
			const int32 SourceY = Size.Y - 1 - DestinationY;
			FMemory::Memcpy(Destination + DestinationY * RowStride, Source + SourceY * RowStride, RowStride);
		}

		Buffer->Unlock();
		Buffer->SetCurrentLength(BufferSize);

		TRefCountPtr<IMFSample> Sample;
		Result = MFCreateSample(Sample.GetInitReference());
		if (!SucceededOrLog(Result, TEXT("MFCreateSample")))
		{
			return;
		}

		Sample->AddBuffer(Buffer);

		const int64 SampleDuration = FMath::Max<int64>(1, FMath::DivideAndRoundNearest(HundredNanosecondsPerSecond * static_cast<int64>(FrameRate.Denominator), static_cast<int64>(FrameRate.Numerator)));
		Sample->SetSampleTime(EncodedFrameCount * SampleDuration);
		Sample->SetSampleDuration(SampleDuration);

		Result = SinkWriter->WriteSample(StreamIndex, Sample);
		if (SucceededOrLog(Result, TEXT("IMFSinkWriter::WriteSample")))
		{
			++EncodedFrameCount;
		}
	}

	void FinalizeWriter()
	{
		if (SinkWriter.IsValid())
		{
			SucceededOrLog(SinkWriter->Finalize(), TEXT("IMFSinkWriter::Finalize"));
			SinkWriter.SafeRelease();
		}

		if (bMediaFoundationStarted)
		{
			MFShutdown();
			bMediaFoundationStarted = false;
		}
	}

	TRefCountPtr<IMFSinkWriter> SinkWriter;
	DWORD StreamIndex = 0;
	bool bMediaFoundationStarted = false;
#endif

	FString OutputFilename;
	FIntPoint Size;
	FFrameRate FrameRate;
	int64 EncodedFrameCount = 0;
	TQueue<FQueuedFrame, EQueueMode::Spsc> QueuedFrames;
	FThreadSafeCounter PendingFrameCount;
	TFuture<void> Worker;
	FEventRef WorkEvent;
	FThreadSafeBool bAcceptFrames = false;
	FThreadSafeBool bStopRequested = false;
};

UGSDTMp4CaptureProtocol::UGSDTMp4CaptureProtocol(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RingBufferSize = 4;
}

bool UGSDTMp4CaptureProtocol::SetupImpl()
{
	InitSettings->DesiredSize = GetH264CompatibleSize(InitSettings->DesiredSize);
	OutputFilename = GenerateFilenameImpl(FFrameMetrics(), TEXT(".mp4"));
	EnsureFileWritableImpl(OutputFilename);

	Encoder = MakeShared<FGSDTMp4Encoder, ESPMode::ThreadSafe>(OutputFilename, InitSettings->DesiredSize, CaptureHost->GetCaptureFrameRate());
	if (!Encoder->Start())
	{
		Encoder.Reset();
		return false;
	}

	return Super::SetupImpl();
}

bool UGSDTMp4CaptureProtocol::HasFinishedProcessingImpl() const
{
	return Super::HasFinishedProcessingImpl() && (!Encoder.IsValid() || !Encoder->HasPendingFrames());
}

void UGSDTMp4CaptureProtocol::FinalizeImpl()
{
	if (Encoder.IsValid())
	{
		Encoder->StopAndWait();
		Encoder.Reset();
	}

	Super::FinalizeImpl();
}

FFramePayloadPtr UGSDTMp4CaptureProtocol::GetFramePayload(const FFrameMetrics& FrameMetrics)
{
	TSharedRef<FGSDTMp4FramePayload, ESPMode::ThreadSafe> Payload = MakeShareable(new FGSDTMp4FramePayload);
	Payload->Metrics = FrameMetrics;
	return Payload;
}

void UGSDTMp4CaptureProtocol::ProcessFrame(FCapturedFrameData Frame)
{
	FGSDTMp4FramePayload* Payload = Frame.GetPayload<FGSDTMp4FramePayload>();
	if (!Payload || !Encoder.IsValid())
	{
		return;
	}

	Encoder->EnqueueFrame(MoveTemp(Frame.ColorBuffer), Payload->Metrics);
}

bool UGSDTMp4CaptureProtocol::CanWriteToFileImpl(const TCHAR* InFilename, bool bOverwriteExisting) const
{
	if (!bOverwriteExisting && OutputFilename == InFilename)
	{
		return true;
	}

	return bOverwriteExisting || IFileManager::Get().FileSize(InFilename) == -1;
}
