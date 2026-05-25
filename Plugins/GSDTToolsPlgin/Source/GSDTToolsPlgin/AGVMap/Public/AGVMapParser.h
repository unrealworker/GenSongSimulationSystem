#pragma once

#include "CoreMinimal.h"
#include "GS_AGVMapTypes.h"

class FJsonObject;
class FJsonValue;

class GSDTTOOLSPLGIN_API FAGVMapParser
{
public:
	/**
	 * 将 JSON 文本解析为根对象。
	 * @param JsonText JSON 字符串。
	 * @param OutRootObject 输出解析后的 JSON 根对象。
	 * @param OutError 输出解析失败原因。
	 * @return JSON 文本合法并成功解析时返回 true。
	 */
	static bool ParseJsonTextToRoot(const FString& JsonText, TSharedPtr<FJsonObject>& OutRootObject, FString& OutError);

	/**
	 * 将 JSON 根对象解析为完整地图数据结构。
	 * @param RootObject JSON 根对象。
	 * @param OutMapData 输出完整地图数据。
	 * @param OutError 输出解析失败原因。
	 * @return 解析成功时返回 true。
	 */
	static bool ParseCompleteMapData(const TSharedPtr<FJsonObject>& RootObject, FCompleteMapData& OutMapData, FString& OutError);

	/**
	 * 将 JSON 值序列化为字符串。
	 * @param Value JSON 值。
	 * @param OutValue 输出字符串。
	 * @return 序列化成功时返回 true。
	 */
	static bool SerializeJsonValueToString(const TSharedPtr<FJsonValue>& Value, FString& OutValue);

	/**
	 * 根据字段路径从 JSON 树中查找指定值。
	 * @param Root JSON 根值。
	 * @param Path 字段路径。
	 * @param OutValue 输出匹配到的 JSON 值。
	 * @param OutError 输出查找失败原因。
	 * @return 成功找到字段时返回 true。
	 */
	static bool ResolveJsonPath(const TSharedPtr<FJsonValue>& Root, const FString& Path, TSharedPtr<FJsonValue>& OutValue, FString& OutError);
};
