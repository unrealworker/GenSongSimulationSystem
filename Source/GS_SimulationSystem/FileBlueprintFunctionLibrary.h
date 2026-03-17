// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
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
	UFUNCTION(BlueprintCallable, Category = "File Dialog")
	static bool OpenFileDialog(const FString& DialogTitle, const FString& DefaultPath, const FString& FileType, FString& OutFilePath);

	// 获取文件大小，Gets file size. Returns false if file does not exist.
	UFUNCTION(BlueprintCallable, Category = "File")
	static bool GetFileSizeInfo(const FString& FilePath, int32& OutSizeKB, FString& OutSizeText);

	UFUNCTION(BlueprintCallable, Category = "File")
	static void FStringToBytes(const FString& InString, TArray<uint8>& OutBytes);
	
	//Http 构建表单类型请求
	UFUNCTION(BlueprintCallable, Category = "HTTP")
	static bool CreateMultipartFileRequest(const FString& FilePath,const FString& ProjectName,TArray<uint8>& OutBytes,FString& OutContentType);
};
