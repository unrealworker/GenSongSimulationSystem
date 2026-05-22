#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "GSDTToolsBlueprintLibrary.generated.h"

class UTexture2D;

UCLASS()
class GSDTTOOLSPLGIN_API UGSDTToolsBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * 截取当前游戏画面并保存为 PNG 文件。
	 *
	 * @param WorldContextObject 世界上下文对象，蓝图中会自动传入。
	 * @param SaveDirectory 保存目录；为空时使用插件默认保存目录。
	 * @param FileName 文件名，不需要填写扩展名；为空时使用默认名称 Screenshot。
	 * @param bShowUI 是否把 UI 一起截入图片。
	 * @param bAddTimestamp 是否在文件名后追加时间戳，避免覆盖已有截图。
	 * @param OutFilePath 输出最终截图文件完整路径。
	 * @param OutError 输出失败原因；成功时为空。
	 * @return 截图请求是否成功发起。
	 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Capture", meta = (WorldContext = "WorldContextObject"))
	static bool TakeScreenshot(const UObject* WorldContextObject, const FString& SaveDirectory, const FString& FileName, bool bShowUI, bool bAddTimestamp, FString& OutFilePath, UTexture2D*& OutImage, FString& OutError);

	/**
	 * 开始录制当前游戏画面，并保存为 MP4 视频。
	 *
	 * @param WorldContextObject 世界上下文对象，蓝图中会自动传入。
	 * @param SaveDirectory 保存目录；为空时使用插件默认保存目录。
	 * @param FileNamePrefix 视频文件名前缀；为空时使用默认名称 Recording。
	 * @param bOverwriteExisting 是否允许覆盖同名文件；不允许时会自动生成不冲突的文件名。
	 * @param OutDirectory 输出最终使用的保存目录。
	 * @param OutError 输出失败原因；成功时为空。
	 * @return 是否成功开始录制。
	 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Capture", meta = (WorldContext = "WorldContextObject"))
	static bool StartRecording(const UObject* WorldContextObject, const FString& SaveDirectory, const FString& FileNamePrefix, bool bOverwriteExisting, FString& OutDirectory, FString& OutError);

	/**
	 * 结束当前录制并写入视频文件尾部信息。
	 *
	 * @param OutError 输出失败原因；成功时为空。
	 * @return 是否成功发起停止录制。
	 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Capture")
	static bool StopRecording(FString& OutError);

	/**
	 * 查询当前是否正在录制。
	 *
	 * @return 正在录制时返回 true，否则返回 false。
	 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|Capture")
	static bool IsRecording();

	/**
	 * 设置截图和录制默认保存目录。
	 *
	 * @param SaveDirectory 要设置的默认保存目录；支持绝对路径和相对项目目录的路径。
	 * @param OutDirectory 输出规范化后的最终保存目录。
	 * @param OutError 输出失败原因；成功时为空。
	 * @return 是否成功设置默认保存目录。
	 */
	UFUNCTION(BlueprintCallable, Category = "GSDT Tools|Capture")
	static bool SetDefaultSaveDirectory(const FString& SaveDirectory, FString& OutDirectory, FString& OutError);

	/**
	 * 获取当前默认保存目录。
	 *
	 * @return 当前默认保存目录；未设置时返回 ProjectSavedDir/GSDTTools。
	 */
	UFUNCTION(BlueprintPure, Category = "GSDT Tools|Capture")
	static FString GetDefaultSaveDirectory();
};
