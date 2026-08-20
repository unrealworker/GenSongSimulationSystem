#include "AGSSCustomRegionShelfGenerator.h"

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
