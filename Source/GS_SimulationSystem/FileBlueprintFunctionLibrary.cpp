// Fill out your copyright notice in the Description page of Project Settings.


#include "FileBlueprintFunctionLibrary.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include <ShObjIdl.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

bool UFileBlueprintFunctionLibrary::OpenFileDialog(const FString& DialogTitle, const FString& DefaultPath, const FString& FileType, FString& OutFilePath)
{
	OutFilePath.Reset();

	FString CleanExt = FileType;
	CleanExt.TrimStartAndEndInline();
	if (CleanExt.StartsWith(TEXT(".")))
	{
		CleanExt.RightChopInline(1);
	}

	if (CleanExt.IsEmpty())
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
	FileDialog->SetDefaultExtension(*CleanExt);

	const FString FilterName = FString::Printf(TEXT("%s Files"), *CleanExt.ToUpper());
	const FString FilterPattern = FString::Printf(TEXT("*.%s"), *CleanExt);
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
