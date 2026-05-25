#pragma once

#include "Protocols/FrameGrabberProtocol.h"
#include "GSDTMp4CaptureProtocol.generated.h"

UCLASS(meta = (DisplayName = "GSDT MP4 Video"))
class UGSDTMp4CaptureProtocol : public UFrameGrabberProtocol
{
	GENERATED_BODY()

public:
	UGSDTMp4CaptureProtocol(const FObjectInitializer& ObjectInitializer);

protected:
	virtual bool SetupImpl() override;
	virtual bool HasFinishedProcessingImpl() const override;
	virtual void FinalizeImpl() override;
	virtual FFramePayloadPtr GetFramePayload(const FFrameMetrics& FrameMetrics) override;
	virtual void ProcessFrame(FCapturedFrameData Frame) override;
	virtual bool CanWriteToFileImpl(const TCHAR* InFilename, bool bOverwriteExisting) const override;

private:
	class FGSDTMp4Encoder;

	TSharedPtr<FGSDTMp4Encoder, ESPMode::ThreadSafe> Encoder;
	FString OutputFilename;
};
