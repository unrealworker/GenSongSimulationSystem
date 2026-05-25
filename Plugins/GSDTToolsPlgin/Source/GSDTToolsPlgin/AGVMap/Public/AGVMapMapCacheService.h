#pragma once

#include "CoreMinimal.h"
#include "AGVMapMapCacheEntry.h"

class FJsonValue;

class GSDTTOOLSPLGIN_API FAGVMapMapCacheService
{
public:
	/**
	 * 标准化地图文件路径，用于缓存键和重复加载判断。
	 * @param InPath 输入地图路径。
	 * @return 标准化后的地图路径。
	 */
	static FString NormalizeMapPath(const FString& InPath);

	/**
	 * 加载地图 JSON，并优先复用未过期的解析缓存。
	 * @param MapJsonPath 地图 JSON 路径。
	 * @param OutNormalizedPath 输出标准化路径。
	 * @param OutMapData 输出解析后的完整地图数据。
	 * @param OutError 输出失败原因。
	 * @return 加载和解析成功时返回 true。
	 */
	static bool LoadMapJson(const FString& MapJsonPath, FString& OutNormalizedPath, FCompleteMapData& OutMapData, FString& OutError);

	/**
	 * 强制刷新当前已加载地图的解析缓存。
	 * @param LoadedMapPath 当前已加载地图路径。
	 * @param OutMapData 输出刷新后的完整地图数据。
	 * @param OutError 输出失败原因。
	 * @return 刷新成功时返回 true。
	 */
	static bool RefreshMapCache(const FString& LoadedMapPath, FCompleteMapData& OutMapData, FString& OutError);

	/**
	 * 清除地图解析缓存。
	 * @param LoadedMapPath 当前已加载地图路径。
	 * @param bClearAllCache 是否清除全部地图缓存。
	 */
	static void ClearMapCache(const FString& LoadedMapPath, bool bClearAllCache);

	/**
	 * 获取当前 Actor 已加载的地图数据。
	 * @param LoadedMapPath 当前已加载地图路径。
	 * @param LoadedMapData 当前 Actor 持有的地图数据。
	 * @param OutMapData 输出地图数据副本。
	 * @param OutError 输出失败原因。
	 * @return 已存在有效地图数据时返回 true。
	 */
	static bool GetLoadedMapData(const FString& LoadedMapPath, const FCompleteMapData& LoadedMapData, FCompleteMapData& OutMapData, FString& OutError);

	/** 按字段路径读取字符串值。LoadedMapPath 为当前地图路径，FieldPath 为字段路径，OutValue 输出读取结果，OutError 输出失败原因。 */
	static bool GetFieldAsString(const FString& LoadedMapPath, const FString& FieldPath, FString& OutValue, FString& OutError);

	/** 按字段路径读取整数值。LoadedMapPath 为当前地图路径，FieldPath 为字段路径，OutValue 输出读取结果，OutError 输出失败原因。 */
	static bool GetFieldAsInt(const FString& LoadedMapPath, const FString& FieldPath, int32& OutValue, FString& OutError);

	/** 按字段路径读取浮点值。LoadedMapPath 为当前地图路径，FieldPath 为字段路径，OutValue 输出读取结果，OutError 输出失败原因。 */
	static bool GetFieldAsFloat(const FString& LoadedMapPath, const FString& FieldPath, float& OutValue, FString& OutError);

	/** 按字段路径读取布尔值。LoadedMapPath 为当前地图路径，FieldPath 为字段路径，OutValue 输出读取结果，OutError 输出失败原因。 */
	static bool GetFieldAsBool(const FString& LoadedMapPath, const FString& FieldPath, bool& OutValue, FString& OutError);

private:
	/** 查找或加载缓存条目。NormalizedPath 为标准化路径，bForceRefresh 表示是否强制重读文件，OutError 输出失败原因。 */
	static TSharedPtr<FAGVMapCacheEntry> FindOrLoadCacheEntry(const FString& NormalizedPath, bool bForceRefresh, FString& OutError);

	/** 存储解析缓存条目。NormalizedPath 为标准化路径，Entry 为待缓存数据。 */
	static void StoreCacheEntry(const FString& NormalizedPath, const TSharedPtr<FAGVMapCacheEntry>& Entry);

	/** 移除指定标准化路径对应的缓存条目。 */
	static void RemoveCacheEntry(const FString& NormalizedPath);

	/** 清除全部解析缓存。 */
	static void ClearAllCache();

	/** 读取并解析地图文件。NormalizedPath 为标准化路径，OutEntry 输出缓存条目，OutError 输出失败原因。 */
	static bool ParseMapFile(const FString& NormalizedPath, TSharedPtr<FAGVMapCacheEntry>& OutEntry, FString& OutError);

	/** 判断缓存条目是否因为文件变更而过期。 */
	static bool IsCacheEntryStale(const TSharedPtr<FAGVMapCacheEntry>& Entry);

	/** 从已加载地图的 JSON 根对象中解析字段路径。 */
	static bool TryGetResolvedJsonValue(const FString& LoadedMapPath, const FString& FieldPath, TSharedPtr<FJsonValue>& OutValue, FString& OutError);
};
