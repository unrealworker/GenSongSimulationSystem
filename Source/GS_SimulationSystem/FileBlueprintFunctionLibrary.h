// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GS_Struct.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FileBlueprintFunctionLibrary.generated.h"

/**
 * 
 */
UCLASS()
class GS_SIMULATIONSYSTEM_API UFileBlueprintFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// 打开文件选择窗口，Opens a native Windows file picker dialog at runtime.
	// FileTypes 用于过滤文件类型，使用 ';'、'|' 或 ',' 分隔多个格式。
	UFUNCTION(BlueprintCallable, Category = "File Dialog")
	static bool OpenFileDialog(const FString& DialogTitle, const FString& DefaultPath, const FString& FileTypes, FString& OutFilePath);

	// 获取文件大小，Gets file size. Returns false if file does not exist.
	UFUNCTION(BlueprintCallable, Category = "File")
	static bool GetFileSizeInfo(const FString& FilePath, int32& OutSizeKB, FString& OutSizeText);

	UFUNCTION(BlueprintCallable, Category = "File")
	static void FStringToBytes(const FString& InString, TArray<uint8>& OutBytes);
	
	UFUNCTION(BlueprintCallable, Category = "File")
	static bool CopyFile(const FString& SourceFilePath,const FString& TargetFilePath, bool bOverwrite = true);

	// 由图片字节创建可保存的图片数据结构。
	UFUNCTION(BlueprintPure, Category = "File|Image")
	static FGSS_SavedImageData CreateSavedImageDataFromTexture(UTexture2D* Texture, const FString& Format = TEXT("PNG"));

	// 从图片字节数据重建运行时纹理。
	UFUNCTION(BlueprintCallable, Category = "File|Image")
	static UTexture2D* TextureFromSavedImageData(const FGSS_SavedImageData& SavedImageData);

	// 保存编辑对象存储数据到本地 Saved/SaveGames 目录。
	UFUNCTION(BlueprintCallable, Category = "File|Save")
	static bool SaveSavedMessageList(const FGSS_SavedMessageList& SavedMessageList, const FString& SlotName, int32 UserIndex);

	// 从本地 Saved/SaveGames 目录读取编辑对象存储数据。
	UFUNCTION(BlueprintCallable, Category = "File|Save")
	static bool LoadSavedMessageList(const FString& SlotName, int32 UserIndex, FGSS_SavedMessageList& OutSavedMessageList);

	// 获取编辑对象存储数据默认保存路径。
	UFUNCTION(BlueprintPure, Category = "File|Save")
	static FString GetSavedMessageListPath(const FString& SlotName);

	// 获取 Saved/SaveGames 目录下的全部 .sav 文件完整路径。
	UFUNCTION(BlueprintPure, Category = "File|Save")
	static TArray<FString> GetAllSavedMessageListFiles();
	
	// 删除存档
	UFUNCTION(BlueprintCallable, Category = "File|Save")
	static bool DestroySaved(const FString& SlotName);

	UFUNCTION(BlueprintCallable, Category = "File|MapJson")
	static bool SaveMapJson(const FString& FileName, const FString& JsonString, FString& OutFilePath);

	UFUNCTION(BlueprintCallable, Category = "File|MapJson")
	static bool LoadMapJson(const FString& FileName, FString& OutJsonString, FString& OutFilePath);
	
	//自定义获取字符串长度
	UFUNCTION(BlueprintPure, Category = "File|Save")
	static int32 GetStringLength(const FString& InString,const int32 ChineseCharLen = 2);
	//输出特定长度的字符串
	UFUNCTION(BlueprintPure, Category = "File|Save")
	static FString GetStringByLength(const FString& InString, int32 Length, int32 ChineseCharLen = 2);
	//Http 构建表单类型请求
	UFUNCTION(BlueprintCallable, Category = "HTTP")
	static bool CreateMultipartFileRequest(const FString& FilePath, const FString& ProjectName, TArray<uint8>& OutBytes, FString& OutContentType);
};
