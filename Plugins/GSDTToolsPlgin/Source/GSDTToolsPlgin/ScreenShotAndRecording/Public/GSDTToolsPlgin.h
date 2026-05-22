#pragma once

#include "Modules/ModuleManager.h"

class FSceneViewport;
class UMovieSceneCapture;

class FGSDTToolsPlginModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	bool TakeScreenshot(const FString& SaveDirectory, const FString& FileName, bool bShowUI, bool bAddTimestamp, FString& OutFilePath, FString& OutError) const;
	bool BuildScreenshotFilePath(const FString& SaveDirectory, const FString& FileName, bool bAddTimestamp, FString& OutFilePath, FString& OutError) const;
	bool StartRecording(TSharedPtr<FSceneViewport> SceneViewport, const FString& SaveDirectory, const FString& FileNamePrefix, bool bOverwriteExisting, FString& OutDirectory, FString& OutError);
	bool StopRecording(FString& OutError);
	bool IsRecording() const;
	FString GetDefaultSaveDirectory() const;
	bool SetDefaultSaveDirectory(const FString& SaveDirectory, FString& OutDirectory, FString& OutError);

private:
	FString ResolveSaveDirectory(const FString& SaveDirectory) const;
	static FString SanitizeFileStem(const FString& FileStem, const FString& Fallback);
	static bool EnsureDirectory(const FString& Directory, FString& OutError);
	void StopRecordingImmediately();
	void ClearActiveCapture();

#if WITH_EDITOR
	void HandlePrePIEEnded(bool bIsSimulating);
#endif

	TWeakObjectPtr<UMovieSceneCapture> ActiveCapture;
	FString DefaultSaveDirectory;
};
