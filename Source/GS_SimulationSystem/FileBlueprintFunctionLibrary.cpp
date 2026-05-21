// Fill out your copyright notice in the Description page of Project Settings.


#include "FileBlueprintFunctionLibrary.h"
#include "Saved/GSSavedMessageSaveGame.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Texture2D.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include <ShObjIdl.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

bool UFileBlueprintFunctionLibrary::OpenFileDialog(const FString& DialogTitle, const FString& DefaultPath, const FString& FileTypes, FString& OutFilePath)
{
	OutFilePath.Reset();

	TArray<FString> ParsedExtensions;
	TArray<FString> RawTokens;
	FString NormalizedFileTypes = FileTypes;
	NormalizedFileTypes.ReplaceInline(TEXT("|"), TEXT(";"));
	NormalizedFileTypes.ReplaceInline(TEXT(","), TEXT(";"));
	NormalizedFileTypes.ParseIntoArray(RawTokens, TEXT(";"), true);
	for (FString Token : RawTokens)
	{
		Token.TrimStartAndEndInline();
		if (Token.IsEmpty())
		{
			continue;
		}

		if (Token.StartsWith(TEXT("*.")))
		{
			Token.RightChopInline(2);
		}
		else if (Token.StartsWith(TEXT(".")))
		{
			Token.RightChopInline(1);
		}
		else if (Token.StartsWith(TEXT("*")))
		{
			Token.RightChopInline(1);
		}

		Token.TrimStartAndEndInline();
		if (!Token.IsEmpty())
		{
			ParsedExtensions.AddUnique(Token);
		}
	}

	if (ParsedExtensions.IsEmpty())
	{
		return false;
	}

#if PLATFORM_WINDOWS
	HRESULT HrCo = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	if (FAILED(HrCo))
	{
		// IFileOpenDialog requires STA. If COM is already initialized as MTA, we cannot proceed.
		return false;
	}

	IFileOpenDialog* FileDialog = nullptr;
	HRESULT Hr = ::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&FileDialog));
	if (FAILED(Hr) || !FileDialog)
	{
		::CoUninitialize();
		return false;
	}

	FileDialog->SetTitle(*DialogTitle);
	FileDialog->SetDefaultExtension(*ParsedExtensions[0]);

	TArray<FString> UpperExtensions;
	TArray<FString> FilterPatterns;
	for (const FString& Extension : ParsedExtensions)
	{
		UpperExtensions.Add(Extension.ToUpper());
		FilterPatterns.Add(FString::Printf(TEXT("*.%s"), *Extension));
	}

	const FString FilterName = FString::Printf(TEXT("%s Files"), *FString::Join(UpperExtensions, TEXT(", ")));
	const FString FilterPattern = FString::Join(FilterPatterns, TEXT(";"));
	COMDLG_FILTERSPEC FilterSpec;
	FilterSpec.pszName = *FilterName;
	FilterSpec.pszSpec = *FilterPattern;
	FileDialog->SetFileTypes(1, &FilterSpec);
	FileDialog->SetFileTypeIndex(1);

	FString InitialFolder = DefaultPath;
	if (FPaths::FileExists(InitialFolder))
	{
		InitialFolder = FPaths::GetPath(InitialFolder);
	}
	else if (!FPaths::DirectoryExists(InitialFolder))
	{
		InitialFolder = FPaths::ProjectDir();
	}

	if (!InitialFolder.IsEmpty())
	{
		IShellItem* FolderItem = nullptr;
		if (SUCCEEDED(::SHCreateItemFromParsingName(*InitialFolder, nullptr, IID_PPV_ARGS(&FolderItem))) && FolderItem)
		{
			FileDialog->SetFolder(FolderItem);
			FolderItem->Release();
		}
	}

	HWND OwnerWindow = ::GetActiveWindow();
	Hr = FileDialog->Show(OwnerWindow);
	if (SUCCEEDED(Hr))
	{
		IShellItem* ResultItem = nullptr;
		Hr = FileDialog->GetResult(&ResultItem);
		if (SUCCEEDED(Hr) && ResultItem)
		{
			PWSTR SelectedPath = nullptr;
			if (SUCCEEDED(ResultItem->GetDisplayName(SIGDN_FILESYSPATH, &SelectedPath)) && SelectedPath)
			{
				OutFilePath = SelectedPath;
				::CoTaskMemFree(SelectedPath);
				ResultItem->Release();
				FileDialog->Release();
				::CoUninitialize();
				return true;
			}
			ResultItem->Release();
		}
	}

	FileDialog->Release();
	::CoUninitialize();
	return false;
#else
	return false;
#endif
}

bool UFileBlueprintFunctionLibrary::GetFileSizeInfo(const FString& FilePath, int32& OutSizeKB, FString& OutSizeText)
{
	OutSizeKB = 0;
	OutSizeText = TEXT("");
	IFileManager& FileManager = IFileManager::Get();
	if (!FileManager.FileExists(*FilePath))
	{
		return false;
	}

	const int64 SizeBytes = FileManager.FileSize(*FilePath);
	if (SizeBytes < 0)
	{
		return false;
	}

	const int64 SizeKB = FMath::Max<int64>(1, (SizeBytes + 1023) / 1024);
	OutSizeKB = static_cast<int32>(FMath::Min<int64>(SizeKB, MAX_int32));

	const double SizeKBFloat = static_cast<double>(SizeKB);
	const double SizeMB = SizeKBFloat / 1024.0;
	const double SizeGB = SizeMB / 1024.0;

	if (SizeGB >= 1.0)
	{
		OutSizeText = FString::Printf(TEXT("%.2f GB"), SizeGB);
	}
	else if (SizeMB >= 1.0)
	{
		OutSizeText = FString::Printf(TEXT("%.2f MB"), SizeMB);
	}
	else
	{
		OutSizeText = FString::Printf(TEXT("%d KB"), OutSizeKB);
	}
	return true;
}

void UFileBlueprintFunctionLibrary::FStringToBytes(const FString& InString, TArray<uint8>& OutBytes)
{
	OutBytes.Reset();
	if (InString.IsEmpty())
	{
		return;
	}
	const FTCHARToUTF8 Converter(*InString);
	const int32 ByteLen = Converter.Length();
	if (ByteLen <= 0)
	{
		return;
	}
	OutBytes.SetNumUninitialized(ByteLen);
	FMemory::Memcpy(OutBytes.GetData(), Converter.Get(), ByteLen);
}

FGSS_SavedImageData UFileBlueprintFunctionLibrary::CreateSavedImageDataFromTexture(UTexture2D* Texture, const FString& Format)
{
	FGSS_SavedImageData SavedImageData;

	if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.IsEmpty())
	{
		return SavedImageData;
	}

	const FString NormalizedFormat = Format.IsEmpty() ? TEXT("PNG") : Format.ToUpper();
	EImageFormat ImageFormat = EImageFormat::Invalid;
	if (NormalizedFormat == TEXT("PNG"))
	{
		ImageFormat = EImageFormat::PNG;
	}
	else if (NormalizedFormat == TEXT("JPEG") || NormalizedFormat == TEXT("JPG"))
	{
		ImageFormat = EImageFormat::JPEG;
	}

	if (ImageFormat == EImageFormat::Invalid)
	{
		return SavedImageData;
	}

	const EPixelFormat PixelFormat = Texture->GetPlatformData()->PixelFormat;
	ERGBFormat SourceRgbFormat = ERGBFormat::Invalid;
	if (PixelFormat == PF_B8G8R8A8)
	{
		SourceRgbFormat = ERGBFormat::BGRA;
	}
	else if (PixelFormat == PF_R8G8B8A8)
	{
		SourceRgbFormat = ERGBFormat::RGBA;
	}
	else
	{
		return SavedImageData;
	}

	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	const void* TextureData = Mip.BulkData.LockReadOnly();
	if (!TextureData)
	{
		Mip.BulkData.Unlock();
		return SavedImageData;
	}

	const int32 Width = Texture->GetSizeX();
	const int32 Height = Texture->GetSizeY();
	const int64 RawDataSize = static_cast<int64>(Width) * static_cast<int64>(Height) * 4;

	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(ImageFormat);
	if (!ImageWrapper.IsValid() || !ImageWrapper->SetRaw(TextureData, RawDataSize, Width, Height, SourceRgbFormat, 8))
	{
		Mip.BulkData.Unlock();
		return SavedImageData;
	}

	const int32 CompressionQuality = ImageFormat == EImageFormat::JPEG ? 90 : 0;
	TArray64<uint8> CompressedBytes = ImageWrapper->GetCompressed(CompressionQuality);
	if (CompressedBytes.IsEmpty())
	{
		Mip.BulkData.Unlock();
		return SavedImageData;
	}

	SavedImageData.Format = NormalizedFormat == TEXT("JPG") ? TEXT("JPEG") : NormalizedFormat;
	SavedImageData.ImageBytes.SetNumUninitialized(CompressedBytes.Num());
	if (CompressedBytes.Num() > 0)
	{
		FMemory::Memcpy(SavedImageData.ImageBytes.GetData(), CompressedBytes.GetData(), CompressedBytes.Num());
	}

	Mip.BulkData.Unlock();
	return SavedImageData;
}

UTexture2D* UFileBlueprintFunctionLibrary::TextureFromSavedImageData(const FGSS_SavedImageData& SavedImageData)
{
	if (SavedImageData.ImageBytes.IsEmpty())
	{
		return nullptr;
	}

	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	const EImageFormat ImageFormat = ImageWrapperModule.DetectImageFormat(SavedImageData.ImageBytes.GetData(), SavedImageData.ImageBytes.Num());
	if (ImageFormat == EImageFormat::Invalid)
	{
		return nullptr;
	}

	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(ImageFormat);
	if (!ImageWrapper.IsValid() || !ImageWrapper->SetCompressed(SavedImageData.ImageBytes.GetData(), SavedImageData.ImageBytes.Num()))
	{
		return nullptr;
	}

	TArray64<uint8> RawData;
	if (!ImageWrapper->GetRaw(ERGBFormat::BGRA, 8, RawData))
	{
		return nullptr;
	}

	UTexture2D* Texture = UTexture2D::CreateTransient(ImageWrapper->GetWidth(), ImageWrapper->GetHeight(), PF_B8G8R8A8);
	if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.IsEmpty())
	{
		return nullptr;
	}

	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	void* TextureData = Mip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(TextureData, RawData.GetData(), RawData.Num());
	Mip.BulkData.Unlock();

	Texture->SRGB = true;
	Texture->UpdateResource();
	return Texture;
}

bool UFileBlueprintFunctionLibrary::SaveSavedMessageList(const FGSS_SavedMessageList& SavedMessageList, const FString& SlotName, int32 UserIndex)
{
	if (SlotName.IsEmpty())
	{
		return false;
	}

	IFileManager::Get().MakeDirectory(*FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames")), true);

	UGSSavedMessageSaveGame* SaveGameObject = Cast<UGSSavedMessageSaveGame>(UGameplayStatics::CreateSaveGameObject(UGSSavedMessageSaveGame::StaticClass()));
	if (!SaveGameObject)
	{
		return false;
	}

	SaveGameObject->SavedMessageList = SavedMessageList;
	return UGameplayStatics::SaveGameToSlot(SaveGameObject, SlotName, UserIndex);
}

bool UFileBlueprintFunctionLibrary::LoadSavedMessageList(const FString& SlotName, int32 UserIndex, FGSS_SavedMessageList& OutSavedMessageList)
{
	OutSavedMessageList = FGSS_SavedMessageList();

	if (SlotName.IsEmpty() || !UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
	{
		return false;
	}

	USaveGame* LoadedSaveGame = UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex);
	UGSSavedMessageSaveGame* SavedMessageSaveGame = Cast<UGSSavedMessageSaveGame>(LoadedSaveGame);
	if (!SavedMessageSaveGame)
	{
		return false;
	}

	OutSavedMessageList = SavedMessageSaveGame->SavedMessageList;
	return true;
}

FString UFileBlueprintFunctionLibrary::GetSavedMessageListPath(const FString& SlotName)
{
	if (SlotName.IsEmpty())
	{
		return FString();
	}

	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), FString::Printf(TEXT("%s.sav"), *SlotName));
}

TArray<FString> UFileBlueprintFunctionLibrary::GetAllSavedMessageListFiles()
{
	TArray<FString> SaveFileNames;
	TArray<FString> SaveFilePaths;

	const FString SaveDirectory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"));
	if (!IFileManager::Get().DirectoryExists(*SaveDirectory))
	{
		return SaveFilePaths;
	}

	IFileManager::Get().FindFiles(SaveFileNames, *FPaths::Combine(SaveDirectory, TEXT("*.sav")), true, false);
	for (const FString& SaveFileName : SaveFileNames)
	{
		SaveFilePaths.Add(FPaths::Combine(SaveDirectory, SaveFileName));
	}

	return SaveFilePaths;
}

bool UFileBlueprintFunctionLibrary::CreateMultipartFileRequest(const FString& FilePath, const FString& ProjectName,
	TArray<uint8>& OutBytes, FString& OutContentType)
{
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
		return false;

	const FString Boundary = "UE5FormBoundary";
	const FString Filename = FPaths::GetCleanFilename(FilePath);

	// 1. 构建完整 multipart 表单（先文本字段，再文件字段，和 CURL 一致）
	FString FormData;

	// 2 先加 projectName 文本字段
	FormData += FString::Printf(TEXT("--%s\r\n"), *Boundary);
	FormData += FString::Printf(TEXT("Content-Disposition: form-data; name=\"projectName\"\r\n\r\n%s\r\n"), *ProjectName);

	// 3 再加 mapFile 文件字段
	FormData += FString::Printf(TEXT("--%s\r\n"), *Boundary);
	FormData += FString::Printf(TEXT("Content-Disposition: form-data; name=\"mapFile\"; filename=\"%s\"\r\n"), *Filename);
	FormData += TEXT("Content-Type: application/json\r\n\r\n");

	// 4 结束边界
	const FString EndData = FString::Printf(TEXT("\r\n--%s--\r\n"), *Boundary);

	// 4. 拼接成最终字节流（严格 UTF-8 + \r\n 换行）
	OutBytes.Empty();
	OutBytes.Append(reinterpret_cast<const uint8*>(TCHAR_TO_UTF8(*FormData)), FormData.Len());
	OutBytes.Append(FileData);
	OutBytes.Append(reinterpret_cast<const uint8*>(TCHAR_TO_UTF8(*EndData)), EndData.Len());

	// 5. 输出 Content-Type（带 boundary）
	OutContentType = FString::Printf(TEXT("multipart/form-data; boundary=%s"), *Boundary);
	return true;
}
