#pragma once

#include "CoreMinimal.h"
#include "GS_AGVMapTypes.h"

struct FAGVMapCoordinateSystem
{
	/** 地图生成的世界坐标原点，通常为 Actor 的世界位置。 */
	FVector Origin = FVector::ZeroVector;

	/** JSON X 坐标对应的世界方向。 */
	FVector XAxis = FVector::ForwardVector;

	/** JSON Y 坐标对应的世界方向。 */
	FVector YAxis = FVector::RightVector;

	/** 地图高度方向。 */
	FVector ZAxis = FVector::UpVector;

	/** 用于平移对齐的 JSON 原始 X 坐标基准。 */
	float MapOriginX = 0.0f;

	/** 用于平移对齐的 JSON 原始 Y 坐标基准。 */
	float MapOriginY = 0.0f;
};

class GSDTTOOLSPLGIN_API FAGVMapRebuilder
{
public:
	/** Build point instance transforms for the selected map codes, grouped by node category. */
	static bool BuildPointTransforms(
		const FCompleteMapData& MapData,
		const TArray<int32>& AllowedMapCodes,
		float ScaleX,
		float ScaleY,
		const struct FAGVMapGenerateConfig& GenerateConfig,
		const FAGVMapCoordinateSystem& CoordinateSystem,
		TMap<int32, TArray<FTransform>>& OutTransformsByCategory,
		TMap<int32, TArray<int64>>& OutPointCodesByCategory,
		FString& OutError);

	/** Build the generated node-code to world-location index. */
	static bool BuildNodeLocationMap(
		const FCompleteMapData& MapData,
		const TArray<int32>& AllowedMapCodes,
		float ScaleX,
		float ScaleY,
		const FAGVMapCoordinateSystem& CoordinateSystem,
		TMap<int64, FVector>& OutPointLocationByCode,
		FString& OutError);

	/** Build road instance transforms for the selected map codes. */
	static bool BuildRoadTransforms(
		const FCompleteMapData& MapData,
		const TArray<int32>& AllowedMapCodes,
		float ScaleX,
		float ScaleY,
		float RoadScale,
		const FAGVMapCoordinateSystem& CoordinateSystem,
		const TMap<int64, FVector>& PointLocationByCode,
		TArray<FTransform>& OutTransforms,
		FString& OutError);
};
