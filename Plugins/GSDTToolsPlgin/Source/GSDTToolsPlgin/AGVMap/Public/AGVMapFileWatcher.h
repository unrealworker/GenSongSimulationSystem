#pragma once

#include "CoreMinimal.h"

class GSDTTOOLSPLGIN_API FAGVMapFileWatcher
{
public:
	/**
	 * 获取本地文件的最后修改时间。
	 * @param FilePath 文件路径。
	 * @param OutTimestamp 输出文件时间戳。
	 * @return 文件存在并成功获取时间戳时返回 true。
	 */
	static bool GetFileTimestamp(const FString& FilePath, FDateTime& OutTimestamp);

	/**
	 * 判断本地文件是否相对已知时间戳发生变化。
	 * @param FilePath 文件路径。
	 * @param KnownTimestamp 已缓存的文件时间戳。
	 * @return 文件时间戳不同或无法读取当前时间戳时返回 true。
	 */
	static bool HasFileChanged(const FString& FilePath, const FDateTime& KnownTimestamp);
};
