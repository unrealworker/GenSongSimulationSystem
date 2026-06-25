#pragma once

#include "CoreMinimal.h"

#include "AGVMapActorBase.h"
#include "AGVMapRebuilder.h"

struct FCompleteMapData;

struct FAGVMapBuiltMapTransforms
{
	/** 已构建的点实例 Transform 缓存，按 category 分桶。 */
	TMap<int32, TArray<FTransform>> PointTransformsByCategory;

	/** 已构建的道路实例 Transform 缓存。 */
	TArray<FTransform> RoadTransforms;

	/** 已生成地图的世界包围盒。 */
	FBox Bounds = FBox(ForceInit);

	/** 点 code 到世界坐标的查询表。 */
	TMap<int64, FVector> NodeWorldLocationByCode;

	/** 按 category 分桶的点实例索引到点 code 的查询表。 */
	TMap<int32, TArray<int64>> PointCodesByCategory;

	/** 构建 Transform 时使用的坐标系。 */
	FAGVMapCoordinateSystem CoordinateSystem;

	/** 本次构建包含的地图 code 数组。 */
	TArray<int32> MapCodes;
};

class GSDTTOOLSPLGIN_API FAGVMapTransformCacheService
{
public:
	/**
	 * 获取或构建地图实例 Transform 缓存。
	 * @param NormalizedMapPath 标准化地图路径。
	 * @param MapData 完整地图数据。
	 * @param GenerateConfig 地图生成配置。
	 * @param MapCodes 指定地图 code 数组；为空时生成全部地图。
	 * @param CoordinateSystem 坐标系配置。
	 * @param OutBuiltTransforms 输出构建好的 Transform 缓存。
	 * @param bOutCacheHit 输出是否命中缓存。
	 * @param OutError 输出失败原因。
	 * @return 获取或构建成功时返回 true。
	 */
	static bool GetOrBuildTransforms(
		const FString& NormalizedMapPath,
		const FCompleteMapData& MapData,
		const FAGVMapGenerateConfig& GenerateConfig,
		const TArray<int32>& MapCodes,
		const FAGVMapCoordinateSystem& CoordinateSystem,
		TSharedPtr<FAGVMapBuiltMapTransforms>& OutBuiltTransforms,
		bool& bOutCacheHit,
		FString& OutError);

	/** 清除全部 Transform 缓存。 */
	static void ClearTransformCache();

private:
	/**
	 * 根据地图文件、时间戳、生成配置、地图 code 和坐标系创建 Transform 缓存键。
	 */
	static FString BuildCacheKey(
		const FString& NormalizedMapPath,
		const FDateTime& FileTimestamp,
		const FAGVMapGenerateConfig& GenerateConfig,
		const TArray<int32>& MapCodes,
		const FAGVMapCoordinateSystem& CoordinateSystem);
};
