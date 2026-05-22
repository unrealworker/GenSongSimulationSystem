#include "GSDTToolsBlueprintLibrary.h"

#include "Engine/Engine.h"
#include "Engine/GameEngine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "GSDTToolsPlgin.h"
#include "Modules/ModuleManager.h"
#include "Slate/SceneViewport.h"
#include "Widgets/SWidget.h"
#include "Widgets/SViewport.h"

#if WITH_EDITOR
#include "Editor/EditorEngine.h"
#include "IAssetViewport.h"
#include "PlayInEditorDataTypes.h"
#endif

namespace
{
	FGSDTToolsPlginModule& GetGSDTToolsModule()
	{
		return FModuleManager::LoadModuleChecked<FGSDTToolsPlginModule>(TEXT("GSDTToolsPlgin"));
	}

	TSharedPtr<FSceneViewport> GetSceneViewport(const UObject* WorldContextObject, FString& OutError)
	{
		if (!GEngine)
		{
			OutError = TEXT("Engine is not available.");
			return nullptr;
		}

		if (UGameEngine* GameEngine = Cast<UGameEngine>(GEngine))
		{
			if (GameEngine->SceneViewport.IsValid())
			{
				return GameEngine->SceneViewport;
			}
		}

		UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
#if WITH_EDITOR
		if (World && World->WorldType == EWorldType::PIE)
		{
			if (UEditorEngine* EditorEngine = Cast<UEditorEngine>(GEngine))
			{
				if (const FWorldContext* WorldContext = GEngine->GetWorldContextFromWorld(World))
				{
					if (const FSlatePlayInEditorInfo* SlateInfo = EditorEngine->SlatePlayInEditorMap.Find(WorldContext->ContextHandle))
					{
						if (SlateInfo->SlatePlayInEditorWindowViewport.IsValid())
						{
							return SlateInfo->SlatePlayInEditorWindowViewport;
						}

						if (SlateInfo->DestinationSlateViewport.IsValid())
						{
							OutError = TEXT("Recording from embedded Play-In-Viewport is not supported. Use New Editor Window (PIE), Standalone Game, or a packaged build.");
							return nullptr;
						}
					}
				}
			}
		}
#endif

		UGameViewportClient* GameViewportClient = World && World->GetGameViewport() ? World->GetGameViewport() : GEngine->GameViewport.Get();
		if (!GameViewportClient || !GameViewportClient->GetGameViewport())
		{
			OutError = TEXT("Game viewport client is not available.");
			return nullptr;
		}

		OutError = TEXT("Unable to resolve a shared scene viewport for recording.");
		return nullptr;
	}

	UTexture2D* CreateEmptyScreenshotTexture(int32 Width, int32 Height)
	{
		if (Width <= 0 || Height <= 0)
		{
			return nullptr;
		}

		TArray<uint8> ZeroData;
		ZeroData.SetNumZeroed(Width * Height * sizeof(FColor));
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, MakeArrayView(ZeroData));
		if (Texture)
		{
			Texture->bNotOfflineProcessed = true;
		}

		return Texture;
	}

	bool WriteBitmapToTexture(UTexture2D* Texture, const TArray<FColor>& Bitmap, int32 Width, int32 Height)
	{
		if (!Texture || Bitmap.Num() != Width * Height || Width <= 0 || Height <= 0 || Texture->GetSizeX() != Width || Texture->GetSizeY() != Height)
		{
			return false;
		}

		FTexturePlatformData* PlatformData = Texture->GetPlatformData();
		if (!PlatformData || PlatformData->Mips.IsEmpty())
		{
			return false;
		}

		if (Texture->GetResource())
		{
			const int32 DataSize = Bitmap.Num() * sizeof(FColor);
			uint8* PixelData = static_cast<uint8*>(FMemory::Malloc(DataSize));
			FMemory::Memcpy(PixelData, Bitmap.GetData(), DataSize);

			FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Width, Height);
			Texture->UpdateTextureRegions(0, 1, Region, Width * sizeof(FColor), sizeof(FColor), PixelData, [](uint8* SrcData, const FUpdateTextureRegion2D* Regions)
			{
				FMemory::Free(SrcData);
				delete Regions;
			});
			return true;
		}

		FTexture2DMipMap& Mip = PlatformData->Mips[0];
		void* TextureData = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(TextureData, Bitmap.GetData(), Bitmap.Num() * sizeof(FColor));
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		return true;
	}

	UTexture2D* CreateScreenshotTexture(const TArray<FColor>& Bitmap, int32 Width, int32 Height)
	{
		UTexture2D* Texture = CreateEmptyScreenshotTexture(Width, Height);
		return WriteBitmapToTexture(Texture, Bitmap, Width, Height) ? Texture : nullptr;
	}

	bool SaveScreenshotPng(const FString& FilePath, const TArray<FColor>& Bitmap, int32 Width, int32 Height)
	{
		TArray64<uint8> CompressedPng;
		FImageUtils::PNGCompressImageArray(Width, Height, Bitmap, CompressedPng);
		return !CompressedPng.IsEmpty() && FFileHelper::SaveArrayToFile(CompressedPng, *FilePath);
	}

#if !WITH_EDITOR
	struct FPendingScreenshotImage
	{
		TWeakObjectPtr<UTexture2D> Texture;
		FString FilePath;
		FDelegateHandle DelegateHandle;
	};

	TArray<TSharedPtr<FPendingScreenshotImage>> PendingScreenshotImages;

	void QueueScreenshotImageUpdate(UTexture2D* Texture, const FString& FilePath)
	{
		TSharedPtr<FPendingScreenshotImage> Pending = MakeShared<FPendingScreenshotImage>();
		Pending->Texture = Texture;
		Pending->FilePath = FilePath;

		Pending->DelegateHandle = UGameViewportClient::OnScreenshotCaptured().AddLambda([Pending](int32 Width, int32 Height, const TArray<FColor>& Colors)
		{
			TArray<FColor> Bitmap = Colors;
			for (FColor& Color : Bitmap)
			{
				Color.A = 255;
			}

			if (UTexture2D* CapturedTexture = Pending->Texture.Get())
			{
				if (!WriteBitmapToTexture(CapturedTexture, Bitmap, Width, Height))
				{
					UE_LOG(LogTemp, Warning, TEXT("Failed to write captured screenshot pixels to output texture. Captured size: %dx%d, texture size: %dx%d."),
						Width,
						Height,
						CapturedTexture->GetSizeX(),
						CapturedTexture->GetSizeY());
				}

				if (CapturedTexture->IsRooted())
				{
					CapturedTexture->RemoveFromRoot();
				}
			}

			SaveScreenshotPng(Pending->FilePath, Bitmap, Width, Height);
			UGameViewportClient::OnScreenshotCaptured().Remove(Pending->DelegateHandle);
			PendingScreenshotImages.Remove(Pending);
		});

		PendingScreenshotImages.Add(Pending);
	}
#endif

	bool CaptureViewportPixels(const TSharedPtr<FSceneViewport>& SceneViewport, bool bShowUI, TArray<FColor>& OutBitmap, FIntPoint& OutSize, FString& OutError)
	{
		OutBitmap.Reset();
		OutSize = FIntPoint::ZeroValue;

		if (!SceneViewport.IsValid())
		{
			OutError = TEXT("Scene viewport is not available.");
			return false;
		}

		if (bShowUI && FSlateApplication::IsInitialized())
		{
			if (TSharedPtr<SWidget> ScreenshotWidget = SceneViewport->GetViewportWidget().Pin())
			{
				FIntVector SlateSize;
				if (FSlateApplication::Get().TakeScreenshot(ScreenshotWidget.ToSharedRef(), OutBitmap, SlateSize))
				{
					OutSize = FIntPoint(SlateSize.X, SlateSize.Y);
					return true;
				}
			}
		}

		OutSize = SceneViewport->GetRenderTargetTextureSizeXY();
		if (OutSize.X <= 0 || OutSize.Y <= 0)
		{
			OutError = TEXT("Viewport size is invalid.");
			return false;
		}

		if (!GetViewportScreenShot(SceneViewport.Get(), OutBitmap, FIntRect(0, 0, OutSize.X, OutSize.Y)) || OutBitmap.Num() != OutSize.X * OutSize.Y)
		{
			OutError = TEXT("Failed to read pixels from viewport.");
			return false;
		}

		return true;
	}
}

bool UGSDTToolsBlueprintLibrary::TakeScreenshot(const UObject* WorldContextObject, const FString& SaveDirectory, const FString& FileName, bool bShowUI, bool bAddTimestamp, FString& OutFilePath, UTexture2D*& OutImage, FString& OutError)
{
	OutFilePath.Reset();
	OutImage = nullptr;
	OutError.Reset();

	if (!WorldContextObject)
	{
		OutError = TEXT("World context object is not valid.");
		return false;
	}

	TSharedPtr<FSceneViewport> SceneViewport = GetSceneViewport(WorldContextObject, OutError);
	if (!SceneViewport.IsValid())
	{
		return false;
	}

	if (!GetGSDTToolsModule().BuildScreenshotFilePath(SaveDirectory, FileName, bAddTimestamp, OutFilePath, OutError))
	{
		return false;
	}

#if !WITH_EDITOR
	const FIntPoint RenderTargetSize = SceneViewport->GetRenderTargetTextureSizeXY();
	OutImage = CreateEmptyScreenshotTexture(RenderTargetSize.X, RenderTargetSize.Y);
	if (!OutImage)
	{
		OutFilePath.Reset();
		OutError = TEXT("Failed to create screenshot image texture.");
		return false;
	}

	OutImage->AddToRoot();
	QueueScreenshotImageUpdate(OutImage, OutFilePath);
	FScreenshotRequest::RequestScreenshot(OutFilePath, bShowUI, false);
	return true;
#else
	TArray<FColor> Bitmap;
	FIntPoint Size;
	if (!CaptureViewportPixels(SceneViewport, bShowUI, Bitmap, Size, OutError))
	{
		OutFilePath.Reset();
		return false;
	}

	for (FColor& Color : Bitmap)
	{
		Color.A = 255;
	}

	OutImage = CreateScreenshotTexture(Bitmap, Size.X, Size.Y);
	if (!OutImage)
	{
		OutFilePath.Reset();
		OutError = TEXT("Failed to create screenshot image texture.");
		return false;
	}

	if (!SaveScreenshotPng(OutFilePath, Bitmap, Size.X, Size.Y))
	{
		OutFilePath.Reset();
		OutImage = nullptr;
		OutError = TEXT("Failed to save screenshot image file.");
		return false;
	}

	return true;
#endif
}

bool UGSDTToolsBlueprintLibrary::StartRecording(const UObject* WorldContextObject, const FString& SaveDirectory, const FString& FileNamePrefix, bool bOverwriteExisting, FString& OutDirectory, FString& OutError)
{
	OutDirectory.Reset();
	OutError.Reset();

	TSharedPtr<FSceneViewport> SceneViewport = GetSceneViewport(WorldContextObject, OutError);
	if (!SceneViewport.IsValid())
	{
		return false;
	}

	return GetGSDTToolsModule().StartRecording(SceneViewport, SaveDirectory, FileNamePrefix, bOverwriteExisting, OutDirectory, OutError);
}

bool UGSDTToolsBlueprintLibrary::StopRecording(FString& OutError)
{
	OutError.Reset();
	return GetGSDTToolsModule().StopRecording(OutError);
}

bool UGSDTToolsBlueprintLibrary::IsRecording()
{
	return GetGSDTToolsModule().IsRecording();
}

bool UGSDTToolsBlueprintLibrary::SetDefaultSaveDirectory(const FString& SaveDirectory, FString& OutDirectory, FString& OutError)
{
	OutDirectory.Reset();
	OutError.Reset();
	return GetGSDTToolsModule().SetDefaultSaveDirectory(SaveDirectory, OutDirectory, OutError);
}

FString UGSDTToolsBlueprintLibrary::GetDefaultSaveDirectory()
{
	return GetGSDTToolsModule().GetDefaultSaveDirectory();
}
