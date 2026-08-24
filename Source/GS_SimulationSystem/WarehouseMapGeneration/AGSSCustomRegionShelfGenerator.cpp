#include "AGSSCustomRegionShelfGenerator.h"

#include "AGVMapManager.h"
#include "Components/BoxComponent.h"

AGSSCustomRegionShelfGenerator::AGSSCustomRegionShelfGenerator()
{
	GenerationParams.WarehouseLayerGroups.Reset();
}

bool AGSSCustomRegionShelfGenerator::AnalyzeCustomRegion(FText& OutError)
{
	return AnalyzeSelectedMap(OutError);
}

void AGSSCustomRegionShelfGenerator::AnalyzeCustomRegionInEditor()
{
	FText Error;
	AnalyzeCustomRegion(Error);
}

int32 AGSSCustomRegionShelfGenerator::ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError)
{
	OutError = FText::GetEmpty();
	if (!Manager || !SelectionVolume)
	{
		OutError = FText::FromString(!Manager
			? TEXT("自定义区域无法获取 AGVMapManager。")
			: TEXT("自定义区域未初始化作用体积。"));
		return 0;
	}

	FCompleteMapData CompleteMapData;
	FString MapDataError;
	if (!Manager->GetLoadedMapData(CompleteMapData, MapDataError))
	{
		OutError = MapDataError.IsEmpty()
			? FText::FromString(TEXT("无法获取 AGVMapManager 已加载的地图数据。"))
			: FText::FromString(MapDataError);
		return 0;
	}
	const FTransform VolumeTransform = SelectionVolume->GetComponentTransform();
	const FVector VolumeExtent = SelectionVolume->GetUnscaledBoxExtent();
	auto IsInsideVolume = [&VolumeTransform, VolumeExtent](const FVector& WorldPoint)
	{
		const FVector LocalPoint = VolumeTransform.InverseTransformPosition(WorldPoint);
		return FMath::Abs(LocalPoint.X) <= VolumeExtent.X + KINDA_SMALL_NUMBER
			&& FMath::Abs(LocalPoint.Y) <= VolumeExtent.Y + KINDA_SMALL_NUMBER
			&& FMath::Abs(LocalPoint.Z) <= VolumeExtent.Z + KINDA_SMALL_NUMBER;
	};

	int32 BestMapCode = 0;
	int32 BestInsideCount = 0;
	float BestInsideRatio = -1.0f;
	for (const FMapData& MapData : CompleteMapData.maps)
	{
		if (MapData.code == 0)
		{
			continue;
		}
		bool bMapActorSuccess = false;
		FText MapActorError;
		if (!Manager->GetGeneratedMapActorByCode(MapData.code, bMapActorSuccess, MapActorError) || !bMapActorSuccess)
		{
			continue;
		}

		int32 EnabledCount = 0;
		int32 InsideCount = 0;
		for (const FMapNode& Node : MapData.nodes)
		{
			if (!Node.enable)
			{
				continue;
			}
			++EnabledCount;
			FVector WorldLocation = FVector::ZeroVector;
			FText LocationError;
			if (Manager->ConvertMapCoordinateToWorldLocation(MapData.code, Node.x, Node.y, WorldLocation, LocationError)
				&& IsInsideVolume(WorldLocation))
			{
				++InsideCount;
			}
		}

		if (EnabledCount <= 0 || InsideCount <= 0)
		{
			continue;
		}
		const float InsideRatio = static_cast<float>(InsideCount) / static_cast<float>(EnabledCount);
		const bool bBetter = InsideRatio > BestInsideRatio + KINDA_SMALL_NUMBER
			|| (FMath::IsNearlyEqual(InsideRatio, BestInsideRatio) && InsideCount > BestInsideCount)
			|| (FMath::IsNearlyEqual(InsideRatio, BestInsideRatio) && InsideCount == BestInsideCount
				&& (BestMapCode == 0 || MapData.code < BestMapCode));
		if (bBetter)
		{
			BestMapCode = MapData.code;
			BestInsideCount = InsideCount;
			BestInsideRatio = InsideRatio;
		}
	}

	if (BestMapCode == 0)
	{
		OutError = FText::FromString(TEXT("作用体积内没有找到包含启用点位的已生成地图。"));
		return 0;
	}

	GenerationParams.MapCode = BestMapCode;
	return BestMapCode;
}

void AGSSCustomRegionShelfGenerator::CustomizeAnalysisResult()
{
	const int32 LevelCount = FMath::Max(1, GenerationParams.ManualLevelCount);
	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		Row.LevelCount = LevelCount;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		MappedNode.LevelCount = LevelCount;
	}
}
