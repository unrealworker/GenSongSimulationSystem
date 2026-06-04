// Fill out your copyright notice in the Description page of Project Settings.


#include "FileBlueprintFunctionLibrary.h"
#include "Saved/GSSavedMessageSaveGame.h"
#include "Containers/StringConv.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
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

namespace
{
	static uint32 ReadCodePointAndAdvance(const FString& InString, int32& InOutIndex)
	{
		uint32 CodePoint = static_cast<uint32>(InString[InOutIndex]);
		if (StringConv::IsHighSurrogate(CodePoint) && InOutIndex + 1 < InString.Len())
		{
			const uint32 LowSurrogate = static_cast<uint32>(InString[InOutIndex + 1]);
			if (StringConv::IsLowSurrogate(LowSurrogate))
			{
				CodePoint = StringConv::EncodeSurrogate(static_cast<uint16>(CodePoint), static_cast<uint16>(LowSurrogate));
				++InOutIndex;
			}
		}

		return CodePoint;
	}

	static bool IsWideCodePoint(const uint32 CodePoint)
	{
		return
			(CodePoint >= 0x1100 && CodePoint <= 0x11FF) ||
			(CodePoint >= 0x2E80 && CodePoint <= 0x2EFF) ||
			(CodePoint >= 0x2F00 && CodePoint <= 0x2FDF) ||
			(CodePoint >= 0x2FF0 && CodePoint <= 0x2FFF) ||
			(CodePoint >= 0x3000 && CodePoint <= 0x303F) ||
			(CodePoint >= 0x3040 && CodePoint <= 0x309F) ||
			(CodePoint >= 0x30A0 && CodePoint <= 0x30FF) ||
			(CodePoint >= 0x3100 && CodePoint <= 0x312F) ||
			(CodePoint >= 0x3130 && CodePoint <= 0x318F) ||
			(CodePoint >= 0x3190 && CodePoint <= 0x319F) ||
			(CodePoint >= 0x31A0 && CodePoint <= 0x31BF) ||
			(CodePoint >= 0x31C0 && CodePoint <= 0x31EF) ||
			(CodePoint >= 0x31F0 && CodePoint <= 0x31FF) ||
			(CodePoint >= 0x3200 && CodePoint <= 0x32FF) ||
			(CodePoint >= 0x3300 && CodePoint <= 0x33FF) ||
			(CodePoint >= 0x3400 && CodePoint <= 0x4DBF) ||
			(CodePoint >= 0x4E00 && CodePoint <= 0x9FFF) ||
			(CodePoint >= 0xA960 && CodePoint <= 0xA97F) ||
			(CodePoint >= 0xAC00 && CodePoint <= 0xD7AF) ||
			(CodePoint >= 0xD7B0 && CodePoint <= 0xD7FF) ||
			(CodePoint >= 0xF900 && CodePoint <= 0xFAFF) ||
			(CodePoint >= 0xFE10 && CodePoint <= 0xFE1F) ||
			(CodePoint >= 0xFE30 && CodePoint <= 0xFE6F) ||
			(CodePoint >= 0xFF01 && CodePoint <= 0xFF60) ||
			(CodePoint >= 0xFFE0 && CodePoint <= 0xFFE6) ||
			(CodePoint >= 0x1B000 && CodePoint <= 0x1B16F) ||
			(CodePoint >= 0x1F200 && CodePoint <= 0x1F2FF) ||
			(CodePoint >= 0x20000 && CodePoint <= 0x2FFFD) ||
			(CodePoint >= 0x30000 && CodePoint <= 0x3FFFD);
	}

	static FString GetMapJsonFilePath(const FString& FileName)
	{
		FString CleanFileName = FPaths::GetCleanFilename(FileName);
		if (CleanFileName.IsEmpty())
		{
			return FString();
		}

		if (FPaths::GetExtension(CleanFileName).IsEmpty())
		{
			CleanFileName += TEXT(".json");
		}

		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("MapJson"), CleanFileName);
	}

	static FString GetSavedMessageListDirectory()
	{
		FString ContentDirectory = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir());
		FPaths::NormalizeDirectoryName(ContentDirectory);

		const FString ProjectRootDirectory = FPaths::GetPath(ContentDirectory);
		return FPaths::Combine(ProjectRootDirectory, TEXT("Saved"), TEXT("SaveGames"));
	}

	static FString GetSavedMessageListFilePath(const FString& SlotName)
	{
		FString CleanSlotName = FPaths::GetCleanFilename(SlotName);
		if (CleanSlotName.IsEmpty())
		{
			return FString();
		}

		if (!CleanSlotName.EndsWith(TEXT(".sav"), ESearchCase::IgnoreCase))
		{
			CleanSlotName += TEXT(".sav");
		}

		return FPaths::Combine(GetSavedMessageListDirectory(), CleanSlotName);
	}

	static FString GetSavedMessageListJsonFilePath(const FString& SlotName)
	{
		FString SaveFilePath = GetSavedMessageListFilePath(SlotName);
		if (SaveFilePath.IsEmpty())
		{
			return FString();
		}

		return FPaths::SetExtension(SaveFilePath, TEXT("json"));
	}
}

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

bool UFileBlueprintFunctionLibrary::CopyFile(const FString& SourceFilePath, const FString& TargetFilePath, bool bOverwrite)
{
	if (SourceFilePath.IsEmpty() || TargetFilePath.IsEmpty() || !FPaths::FileExists(SourceFilePath))
	{
		return false;
	}

	FString DestinationFilePath = TargetFilePath;
	if (FPaths::DirectoryExists(TargetFilePath) || FPaths::GetExtension(TargetFilePath).IsEmpty())
	{
		DestinationFilePath = FPaths::Combine(TargetFilePath, FPaths::GetCleanFilename(SourceFilePath));
	}

	if (FPaths::FileExists(DestinationFilePath))
	{
		if (!bOverwrite)
		{
			return false;
		}
	}

	const FString DestinationDirectory = FPaths::GetPath(DestinationFilePath);
	if (DestinationDirectory.IsEmpty())
	{
		return false;
	}

	IFileManager::Get().MakeDirectory(*DestinationDirectory, true);
	return IFileManager::Get().Copy(*DestinationFilePath, *SourceFilePath, bOverwrite, true) == COPY_OK;
}

int32 UFileBlueprintFunctionLibrary::GetStringLength(const FString& InString, int32 ChineseCharLen)
{
	if (InString.IsEmpty())
	{
		return 0;
	}

	const int32 ChineseLength = FMath::Max(1, ChineseCharLen);
	int32 TotalLength = 0;

	for (int32 Index = 0; Index < InString.Len(); ++Index)
	{
		const uint32 CodePoint = ReadCodePointAndAdvance(InString, Index);
		TotalLength += IsWideCodePoint(CodePoint) ? ChineseLength : 1;
	}

	return TotalLength;
}

FString UFileBlueprintFunctionLibrary::GetStringByLength(const FString& InString, int32 Length, int32 ChineseCharLen)
{
	if (InString.IsEmpty() || Length <= 0)
	{
		return FString();
	}

	const int32 ChineseLength = FMath::Max(1, ChineseCharLen);
	int32 TotalLength = 0;
	int32 EndIndex = 0;

	for (int32 Index = 0; Index < InString.Len(); ++Index)
	{
		const int32 CharStartIndex = Index;
		const uint32 CodePoint = ReadCodePointAndAdvance(InString, Index);
		const int32 CharLength = IsWideCodePoint(CodePoint) ? ChineseLength : 1;
		if (TotalLength + CharLength > Length)
		{
			break;
		}

		TotalLength += CharLength;
		EndIndex = Index + 1;
		if (Index > CharStartIndex)
		{
			EndIndex = Index + 1;
		}
	}

	return InString.Left(EndIndex);
}

FGSS_SavedImageData UFileBlueprintFunctionLibrary::CreateSavedImageDataFromTexture(UTexture2D* Texture, const FString& Format)
{
	FGSS_SavedImageData SavedImageData;

	if (!Texture)
	{
		return SavedImageData;
	}

	const FString NormalizedFormat = Format.IsEmpty() ? TEXT("PNG") : Format.ToUpper();
	if (NormalizedFormat != TEXT("PNG") && NormalizedFormat != TEXT("JPEG") && NormalizedFormat != TEXT("JPG"))
	{
		return SavedImageData;
	}

	FImage SourceImage;
	bool bHasImageData = FImageUtils::GetTexture2DSourceImage(Texture, SourceImage);
	if (!bHasImageData)
	{
		const FSharedImageConstRef CpuCopy = Texture->GetCPUCopy();
		if (CpuCopy)
		{
			CpuCopy->CopyTo(SourceImage);
			bHasImageData = true;
		}
	}

	if (!bHasImageData && Texture->GetPlatformData() && !Texture->GetPlatformData()->Mips.IsEmpty())
	{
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

		if (SourceRgbFormat != ERGBFormat::Invalid) 
		{
			FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
			const void* TextureData = Mip.BulkData.LockReadOnly();
			if (TextureData)
			{
				const int32 Width = Texture->GetSizeX();
				const int32 Height = Texture->GetSizeY();
				const int64 RawDataSize = static_cast<int64>(Width) * static_cast<int64>(Height) * 4;

				IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
				TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
				if (ImageWrapper.IsValid() && ImageWrapper->SetRaw(TextureData, RawDataSize, Width, Height, SourceRgbFormat, 8))
				{
					TArray64<uint8> PngBytes = ImageWrapper->GetCompressed();
					if (!PngBytes.IsEmpty() && FImageUtils::DecompressImage(PngBytes.GetData(), PngBytes.Num(), SourceImage))
					{
						if (PixelFormat == PF_R8G8B8A8 && SourceImage.Format == ERawImageFormat::BGRA8)
						{
							FImage RgbaImage;
							SourceImage.CopyTo(RgbaImage);
							FImageCore::CopyImageRGBABGRA(RgbaImage, SourceImage);
						}
						bHasImageData = true;
					}
				}
			}
			Mip.BulkData.Unlock();
		}
	}

	if (!bHasImageData)
	{
		return SavedImageData;
	}

	const int32 CompressionQuality = NormalizedFormat == TEXT("PNG") ? 0 : 90;
	TArray64<uint8> CompressedBytes;
	if (!FImageUtils::CompressImage(CompressedBytes, *NormalizedFormat, SourceImage, CompressionQuality) || CompressedBytes.IsEmpty())
	{
		return SavedImageData;
	}

	SavedImageData.Format = NormalizedFormat == TEXT("JPG") ? TEXT("JPEG") : NormalizedFormat;
	SavedImageData.ImageBytes.SetNumUninitialized(CompressedBytes.Num());
	if (CompressedBytes.Num() > 0)
	{
		FMemory::Memcpy(SavedImageData.ImageBytes.GetData(), CompressedBytes.GetData(), CompressedBytes.Num());
	}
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
	const FString FilePath = GetSavedMessageListFilePath(SlotName);
	if (FilePath.IsEmpty())
	{
		return false;
	}

	UGSSavedMessageSaveGame* SaveGameObject = Cast<UGSSavedMessageSaveGame>(UGameplayStatics::CreateSaveGameObject(UGSSavedMessageSaveGame::StaticClass()));
	if (!SaveGameObject)
	{
		return false;
	}

	SaveGameObject->SavedMessageList = SavedMessageList;

	TArray<uint8> SaveData;
	if (!UGameplayStatics::SaveGameToMemory(SaveGameObject, SaveData) || SaveData.IsEmpty())
	{
		return false;
	}

	IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath), true);
	return FFileHelper::SaveArrayToFile(SaveData, *FilePath);
}

bool UFileBlueprintFunctionLibrary::LoadSavedMessageList(const FString& SlotName, int32 UserIndex, FGSS_SavedMessageList& OutSavedMessageList)
{
	OutSavedMessageList = FGSS_SavedMessageList();

	const FString FilePath = GetSavedMessageListFilePath(SlotName);
	if (FilePath.IsEmpty() || !FPaths::FileExists(FilePath))
	{
		return false;
	}

	TArray<uint8> SaveData;
	if (!FFileHelper::LoadFileToArray(SaveData, *FilePath) || SaveData.IsEmpty())
	{
		return false;
	}

	USaveGame* LoadedSaveGame = UGameplayStatics::LoadGameFromMemory(SaveData);
	UGSSavedMessageSaveGame* SavedMessageSaveGame = Cast<UGSSavedMessageSaveGame>(LoadedSaveGame);
	if (!SavedMessageSaveGame)
	{
		return false;
	}

	OutSavedMessageList = SavedMessageSaveGame->SavedMessageList;
	return true;
}

bool UFileBlueprintFunctionLibrary::DestroySaved(const FString& SlotName)
{
	const FString FilePath = GetSavedMessageListFilePath(SlotName);
	if (FilePath.IsEmpty() || !FPaths::FileExists(FilePath))
	{
		return false;
	}

	const bool bDeletedSaveFile = IFileManager::Get().Delete(*FilePath, true, true);
	if (bDeletedSaveFile)
	{
		const FString JsonFilePath = GetSavedMessageListJsonFilePath(SlotName);
		if (!JsonFilePath.IsEmpty() && FPaths::FileExists(JsonFilePath))
		{
			IFileManager::Get().Delete(*JsonFilePath, false, true);
		}
	}

	return bDeletedSaveFile;
}

FString UFileBlueprintFunctionLibrary::GetSavedMessageListPath(const FString& SlotName)
{
	return GetSavedMessageListFilePath(SlotName);
}

TArray<FString> UFileBlueprintFunctionLibrary::GetAllSavedMessageListFiles()
{
	TArray<FString> SaveFileNames;
	TArray<FString> SaveFilePaths;

	const FString SaveDirectory = GetSavedMessageListDirectory();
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

bool UFileBlueprintFunctionLibrary::SaveMapJson(const FString& FileName, const FString& JsonString, FString& OutFilePath)
{
	OutFilePath.Reset();

	const FString FilePath = GetMapJsonFilePath(FileName);
	if (FilePath.IsEmpty())
	{
		return false;
	}

	OutFilePath = FilePath;
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath), true);
	return FFileHelper::SaveStringToFile(JsonString, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

bool UFileBlueprintFunctionLibrary::LoadMapJson(const FString& FileName, FString& OutJsonString, FString& OutFilePath)
{
	OutJsonString.Reset();
	OutFilePath.Reset();

	const FString FilePath = GetMapJsonFilePath(FileName);
	if (FilePath.IsEmpty())
	{
		return false;
	}

	OutFilePath = FilePath;
	return FFileHelper::LoadFileToString(OutJsonString, *FilePath);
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
