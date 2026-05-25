#include "GSDTToolsPlgin.h"

#include "Engine/Engine.h"
#include "GSDTMovieSceneCapture.h"
#include "GSDTMp4CaptureProtocol.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "MovieSceneCapture.h"
#include "Protocols/AudioCaptureProtocol.h"
#include "Slate/SceneViewport.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

#define LOCTEXT_NAMESPACE "FGSDTToolsPlginModule"

namespace
{
	constexpr int32 MinCaptureResolution2 = 16;

	int32 AlignCaptureDimension(int32 Value)
	{
		return FMath::Max(MinCaptureResolution2, Value & ~1);
	}

	FFrameRate GetCurrentRecordingFrameRate()
	{
		constexpr double DefaultFramesPerSecond = 60.0;
		double FramesPerSecond = DefaultFramesPerSecond;

		if (GEngine && GEngine->bUseFixedFrameRate && GEngine->FixedFrameRate > 0.0f)
		{
			FramesPerSecond = GEngine->FixedFrameRate;
		}
		else if (GEngine && GEngine->GetMaxFPS() > 0.0f)
		{
			FramesPerSecond = GEngine->GetMaxFPS();
		}

		const int32 RoundedFrameRate = FMath::Clamp(FMath::RoundToInt(FramesPerSecond), 1, 240);
		return FFrameRate(RoundedFrameRate, 1);
	}
}

void FGSDTToolsPlginModule::StartupModule()
{
#if WITH_EDITOR
	FEditorDelegates::PrePIEEnded.AddRaw(this, &FGSDTToolsPlginModule::HandlePrePIEEnded);
#endif
}

void FGSDTToolsPlginModule::ShutdownModule()
{
#if WITH_EDITOR
	FEditorDelegates::PrePIEEnded.RemoveAll(this);
#endif

	StopRecordingImmediately();
}

bool FGSDTToolsPlginModule::TakeScreenshot(const FString& SaveDirectory, const FString& FileName, bool bShowUI, bool bAddTimestamp, FString& OutFilePath, FString& OutError) const
{
	if (!BuildScreenshotFilePath(SaveDirectory, FileName, bAddTimestamp, OutFilePath, OutError))
	{
		return false;
	}

	FScreenshotRequest::RequestScreenshot(OutFilePath, bShowUI, false);
	return true;
}

bool FGSDTToolsPlginModule::BuildScreenshotFilePath(const FString& SaveDirectory, const FString& FileName, bool bAddTimestamp, FString& OutFilePath, FString& OutError) const
{
	const FString Directory = ResolveSaveDirectory(SaveDirectory);
	if (!EnsureDirectory(Directory, OutError))
	{
		return false;
	}

	FString FileStem = SanitizeFileStem(FileName, TEXT("Screenshot"));
	if (bAddTimestamp)
	{
		FileStem += TEXT("_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
	}

	OutFilePath = FPaths::Combine(Directory, FileStem + TEXT(".png"));
	FPaths::NormalizeFilename(OutFilePath);
	return true;
}

bool FGSDTToolsPlginModule::StartRecording(TSharedPtr<FSceneViewport> SceneViewport, const FString& SaveDirectory, const FString& FileNamePrefix, bool bOverwriteExisting, FString& OutDirectory, FString& OutError)
{
	if (IsRecording())
	{
		OutError = TEXT("Recording is already active.");
		return false;
	}

	if (!SceneViewport.IsValid())
	{
		OutError = TEXT("No valid game viewport is available for recording.");
		return false;
	}

	OutDirectory = ResolveSaveDirectory(SaveDirectory);
	if (!EnsureDirectory(OutDirectory, OutError))
	{
		return false;
	}

	const FIntPoint ViewportSize = SceneViewport->GetSizeXY();
	const int32 CaptureWidth = AlignCaptureDimension(ViewportSize.X);
	const int32 CaptureHeight = AlignCaptureDimension(ViewportSize.Y);
	const FFrameRate CaptureFrameRate = GetCurrentRecordingFrameRate();
	const FString FileStem = SanitizeFileStem(FileNamePrefix, TEXT("Recording"));

	UGSDTMovieSceneCapture* Capture = NewObject<UGSDTMovieSceneCapture>(GetTransientPackage());
	if (!Capture)
	{
		OutError = TEXT("Failed to create movie scene capture object.");
		return false;
	}

	Capture->SetFlags(RF_Standalone);
	Capture->SetImageCaptureProtocolType(UGSDTMp4CaptureProtocol::StaticClass());
	Capture->SetAudioCaptureProtocolType(UNullAudioCaptureProtocol::StaticClass());
	Capture->Settings.OutputDirectory.Path = OutDirectory;
	Capture->Settings.OutputFormat = FileStem + TEXT("_{date}_{time}");
	Capture->Settings.bOverwriteExisting = bOverwriteExisting;
	Capture->Settings.bUseRelativeFrameNumbers = true;
	Capture->Settings.ZeroPadFrameNumbers = 4;
	Capture->Settings.bUseCustomFrameRate = true;
	Capture->Settings.CustomFrameRate = CaptureFrameRate;
	Capture->Settings.FrameRate = CaptureFrameRate;
	Capture->Settings.Resolution.ResX = CaptureWidth;
	Capture->Settings.Resolution.ResY = CaptureHeight;
	Capture->Settings.bEnableTextureStreaming = true;
	Capture->Settings.bCinematicEngineScalability = false;
	Capture->Settings.bCinematicMode = false;

	Capture->OnCaptureFinished().AddRaw(this, &FGSDTToolsPlginModule::ClearActiveCapture);
	Capture->Initialize(SceneViewport);
	Capture->StartCapture();

	ActiveCapture = Capture;
	return true;
}

bool FGSDTToolsPlginModule::StopRecording(FString& OutError)
{
	UMovieSceneCapture* Capture = ActiveCapture.Get();
	if (!Capture)
	{
		OutError = TEXT("No active recording.");
		return false;
	}

	Capture->FinalizeWhenReady();
	return true;
}

bool FGSDTToolsPlginModule::IsRecording() const
{
	return ActiveCapture.IsValid();
}

FString FGSDTToolsPlginModule::GetDefaultSaveDirectory() const
{
	return ResolveSaveDirectory(DefaultSaveDirectory);
}

bool FGSDTToolsPlginModule::SetDefaultSaveDirectory(const FString& SaveDirectory, FString& OutDirectory, FString& OutError)
{
	OutDirectory = ResolveSaveDirectory(SaveDirectory);
	if (!EnsureDirectory(OutDirectory, OutError))
	{
		return false;
	}

	DefaultSaveDirectory = OutDirectory;
	return true;
}

FString FGSDTToolsPlginModule::ResolveSaveDirectory(const FString& SaveDirectory) const
{
	FString Directory = SaveDirectory.IsEmpty() ? DefaultSaveDirectory : SaveDirectory;
	if (Directory.IsEmpty())
	{
		Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("GSDTTools"));
	}

	if (FPaths::IsRelative(Directory))
	{
		Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), Directory);
	}

	FPaths::NormalizeDirectoryName(Directory);
	return Directory;
}

FString FGSDTToolsPlginModule::SanitizeFileStem(const FString& FileStem, const FString& Fallback)
{
	FString Result = FileStem.IsEmpty() ? Fallback : FileStem;
	Result = FPaths::MakeValidFileName(Result);
	return Result.IsEmpty() ? Fallback : Result;
}

bool FGSDTToolsPlginModule::EnsureDirectory(const FString& Directory, FString& OutError)
{
	if (Directory.IsEmpty())
	{
		OutError = TEXT("Save directory is empty.");
		return false;
	}

	if (!IFileManager::Get().MakeDirectory(*Directory, true))
	{
		OutError = FString::Printf(TEXT("Failed to create save directory: %s"), *Directory);
		return false;
	}

	return true;
}

void FGSDTToolsPlginModule::StopRecordingImmediately()
{
	if (UMovieSceneCapture* Capture = ActiveCapture.Get())
	{
		Capture->OnCaptureFinished().RemoveAll(this);
		Capture->Finalize();
		ClearActiveCapture();
	}
}

void FGSDTToolsPlginModule::ClearActiveCapture()
{
	if (UMovieSceneCapture* Capture = ActiveCapture.Get())
	{
		if (UGSDTMovieSceneCapture* GSDTCapture = Cast<UGSDTMovieSceneCapture>(Capture))
		{
			GSDTCapture->ReleaseViewportReference();
		}

		Capture->ClearFlags(RF_Standalone);
	}

	ActiveCapture.Reset();
}

#if WITH_EDITOR
void FGSDTToolsPlginModule::HandlePrePIEEnded(bool bIsSimulating)
{
	StopRecordingImmediately();
}
#endif

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FGSDTToolsPlginModule, GSDTToolsPlgin)
