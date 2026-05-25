#pragma once

#include "CoreMinimal.h"

class GSDTTOOLSPLGIN_API FAGVMapLoader
{
public:
	/**
	 * 将本地文件完整读取为字符串。
	 * @param FilePath 文件路径。
	 * @param OutText 输出文件文本内容。
	 * @param OutError 输出失败原因。
	 * @return 文件读取成功时返回 true。
	 */
	static bool ReadFileToString(const FString& FilePath, FString& OutText, FString& OutError);
};
