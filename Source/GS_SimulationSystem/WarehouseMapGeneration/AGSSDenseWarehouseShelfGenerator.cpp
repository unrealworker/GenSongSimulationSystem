#include "AGSSDenseWarehouseShelfGenerator.h"

#include "AGVMapManager.h"
#include "AGVMapActorBase.h"
#include "Components/BoxComponent.h"
#include "UObject/UnrealType.h"

AGSSDenseWarehouseShelfGenerator::AGSSDenseWarehouseShelfGenerator()
{
}

bool AGSSDenseWarehouseShelfGenerator::AnalyzeDenseMap(FText& OutError)
{
	return AnalyzeSelectedMap(OutError);
}

bool AGSSDenseWarehouseShelfGenerator::ConfirmBaseMapAsFirstLayer(FText& OutError)
{
	OutError = FText::GetEmpty();
	const int32 BaseMapCode = GenerationParams.MapCode;
	if (BaseMapCode <= 0)
	{
		OutError = FText::FromString(TEXT("请先设置 MapCode，或先调用 AnalyzeDenseMap 自动选择底图。"));
		return false;
	}

	if (EnsureWarehouseLayerGroupForBaseMap(BaseMapCode) == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("确认底图失败，MapCode 必须大于 0。"));
		return false;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::SetWarehouseMapLayers(const TArray<int32>& MapCodes, FText& OutError)
{
	OutError = FText::GetEmpty();
	if (MapCodes.IsEmpty())
	{
		OutError = FText::FromString(TEXT("地图层级数组不能为空，第一项必须是最低层底图。"));
		return false;
	}

	TSet<int32> UsedMapCodes;
	for (const int32 MapCode : MapCodes)
	{
		if (MapCode <= 0)
		{
			OutError = FText::FromString(TEXT("地图层级数组中存在无效 MapCode，MapCode 必须大于 0。"));
			return false;
		}
		if (UsedMapCodes.Contains(MapCode))
		{
			OutError = FText::FromString(FString::Printf(TEXT("地图层级数组中存在重复 MapCode：%d。"), MapCode));
			return false;
		}
		UsedMapCodes.Add(MapCode);
	}

	GenerationParams.MapCode = MapCodes[0];
	const int32 GroupIndex = EnsureWarehouseLayerGroupForBaseMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("设置地图层级失败，底图 MapCode 无效。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	Group.Layers.Reset(MapCodes.Num());
	for (const int32 MapCode : MapCodes)
	{
		FGSS_AGVMapLayerMatch Layer;
		Layer.MapCode = MapCode;
		Group.Layers.Add(Layer);
	}

	const int32 LevelCount = FMath::Max(1, Group.Layers.Num());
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

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::AddWarehouseMapLayer(int32 MapCode, FText& OutError)
{
	OutError = FText::GetEmpty();
	if (MapCode <= 0)
	{
		OutError = FText::FromString(TEXT("追加地图层级失败，MapCode 必须大于 0。"));
		return false;
	}

	if (!ConfirmBaseMapAsFirstLayer(OutError))
	{
		return false;
	}

	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("追加地图层级失败，未找到当前底图所在仓库组。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	for (const FGSS_AGVMapLayerMatch& Layer : Group.Layers)
	{
		if (Layer.MapCode == MapCode)
		{
			return true;
		}
	}

	FGSS_AGVMapLayerMatch NewLayer;
	NewLayer.MapCode = MapCode;
	Group.Layers.Add(NewLayer);

	const int32 LevelCount = FMath::Max(1, Group.Layers.Num());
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

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::RemoveWarehouseMapLayer(int32 MapCode, FText& OutError)
{
	OutError = FText::GetEmpty();
	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("移除地图层级失败，未找到当前底图所在仓库组。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	if (!Group.Layers.IsValidIndex(0) || Group.Layers[0].MapCode == MapCode)
	{
		OutError = FText::FromString(TEXT("不能移除最低层底图；如需更换底图，请使用 SetWarehouseMapLayers。"));
		return false;
	}

	const int32 RemovedCount = Group.Layers.RemoveAll([MapCode](const FGSS_AGVMapLayerMatch& Layer)
	{
		return Layer.MapCode == MapCode;
	});
	if (RemovedCount <= 0)
	{
		return true;
	}

	const int32 LevelCount = FMath::Max(1, Group.Layers.Num());
	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.LevelCount = LevelCount;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.LevelCount = LevelCount;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

bool AGSSDenseWarehouseShelfGenerator::ClearWarehouseMapLayers(FText& OutError)
{
	OutError = FText::GetEmpty();
	if (!ConfirmBaseMapAsFirstLayer(OutError))
	{
		return false;
	}

	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	if (GroupIndex == INDEX_NONE)
	{
		OutError = FText::FromString(TEXT("清空地图层级失败，未找到当前底图所在仓库组。"));
		return false;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	FGSS_AGVMapLayerMatch BaseLayer = Group.Layers.Num() > 0 ? Group.Layers[0] : FGSS_AGVMapLayerMatch();
	BaseLayer.MapCode = GenerationParams.MapCode;
	Group.Layers.Reset(1);
	Group.Layers.Add(BaseLayer);

	for (FGSS_AGVMapShelfRow& Row : AnalysisResult.Rows)
	{
		Row.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		Row.LevelCount = 1;
	}
	for (FGSS_AGVMapMappedNode& MappedNode : AnalysisResult.MappedNodes)
	{
		MappedNode.StartLevel = FMath::Max(1, GenerationParams.StartLevel);
		MappedNode.LevelCount = 1;
	}

	MarkLayerConfigDirty();
	RefreshWarehouseLayerDisplayFields();
	return true;
}

TArray<int32> AGSSDenseWarehouseShelfGenerator::GetWarehouseMapLayers() const
{
	TArray<int32> MapCodes;
	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	const FGSS_AGVMapWarehouseLayerGroup* Group = GroupIndex != INDEX_NONE
		? &GenerationParams.WarehouseLayerGroups[GroupIndex]
		: (GenerationParams.WarehouseLayerGroups.Num() > 0 ? &GenerationParams.WarehouseLayerGroups[0] : nullptr);
	if (!Group)
	{
		return MapCodes;
	}

	MapCodes.Reserve(Group->Layers.Num());
	for (const FGSS_AGVMapLayerMatch& Layer : Group->Layers)
	{
		if (Layer.MapCode > 0)
		{
			MapCodes.Add(Layer.MapCode);
		}
	}
	return MapCodes;
}

void AGSSDenseWarehouseShelfGenerator::AnalyzeDenseMapInEditor()
{
	FText Error;
	AnalyzeDenseMap(Error);
}

void AGSSDenseWarehouseShelfGenerator::ConfirmBaseMapAsFirstLayerInEditor()
{
	FText Error;
	ConfirmBaseMapAsFirstLayer(Error);
}

void AGSSDenseWarehouseShelfGenerator::AddPendingWarehouseMapLayerInEditor()
{
	FText Error;
	AddWarehouseMapLayer(PendingLayerMapCode, Error);
}

void AGSSDenseWarehouseShelfGenerator::RemovePendingWarehouseMapLayerInEditor()
{
	FText Error;
	RemoveWarehouseMapLayer(PendingLayerMapCode, Error);
}

void AGSSDenseWarehouseShelfGenerator::ClearWarehouseMapLayersInEditor()
{
	FText Error;
	ClearWarehouseMapLayers(Error);
}

#if WITH_EDITOR
void AGSSDenseWarehouseShelfGenerator::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	RefreshWarehouseLayerDisplayFields();
}
#endif

int32 AGSSDenseWarehouseShelfGenerator::ResolveAnalysisMapCode(AAGVMapManager* Manager, FText& OutError)
{
	OutError = FText::GetEmpty();
	if (!Manager || !SelectionVolume)
	{
		OutError = FText::FromString(TEXT("密集货架生成器缺少 AGVMapManager 或 SelectionVolume。"));
		return 0;
	}

	FCompleteMapData CompleteMapData;
	FString LoadError;
	if (!Manager->GetLoadedMapData(CompleteMapData, LoadError))
	{
		OutError = FText::FromString(LoadError.IsEmpty() ? TEXT("AGVMapManager 没有可用的已加载地图数据。") : LoadError);
		return 0;
	}

	const FTransform VolumeTransform = SelectionVolume->GetComponentTransform();
	const FVector Extent = SelectionVolume->GetUnscaledBoxExtent();
	auto IsInside = [&VolumeTransform, Extent](const FVector& WorldPoint)
	{
		const FVector LocalPoint = VolumeTransform.InverseTransformPosition(WorldPoint);
		return FMath::Abs(LocalPoint.X) <= Extent.X + KINDA_SMALL_NUMBER
			&& FMath::Abs(LocalPoint.Y) <= Extent.Y + KINDA_SMALL_NUMBER
			&& FMath::Abs(LocalPoint.Z) <= Extent.Z + KINDA_SMALL_NUMBER;
	};

	int32 SelectedMapCode = 0;
	for (const FMapData& MapData : CompleteMapData.maps)
	{
		if (MapData.code == 0)
		{
			continue;
		}

		bool bMapActorSuccess = false;
		FText MapActorError;
		AGVMapActorBase* MapActor = Manager->GetGeneratedMapActorByCode(MapData.code, bMapActorSuccess, MapActorError);
		if (!bMapActorSuccess || !MapActor)
		{
			continue;
		}

		const FBox WorldBounds = MapActor->GetComponentsBoundingBox(true);
		if (!WorldBounds.IsValid)
		{
			continue;
		}

		bool bFullyCovered = true;
		for (int32 CornerIndex = 0; CornerIndex < 8; ++CornerIndex)
		{
			const FVector Corner(
				(CornerIndex & 1) != 0 ? WorldBounds.Max.X : WorldBounds.Min.X,
				(CornerIndex & 2) != 0 ? WorldBounds.Max.Y : WorldBounds.Min.Y,
				(CornerIndex & 4) != 0 ? WorldBounds.Max.Z : WorldBounds.Min.Z);
			if (!IsInside(Corner))
			{
				bFullyCovered = false;
				break;
			}
		}

		if (bFullyCovered && (SelectedMapCode == 0 || MapData.code < SelectedMapCode))
		{
			SelectedMapCode = MapData.code;
		}
	}

	if (SelectedMapCode == 0)
	{
		OutError = FText::FromString(TEXT("SelectionVolume 没有完整罩住任何一张有启用节点的地图。"));
		return 0;
	}

	GenerationParams.MapCode = SelectedMapCode;
	return SelectedMapCode;
}

void AGSSDenseWarehouseShelfGenerator::CustomizeAnalysisResult()
{
	const int32 GroupIndex = EnsureWarehouseLayerGroupForBaseMap(GenerationParams.MapCode);
	const int32 LevelCount = FMath::Max(1, GenerationParams.WarehouseLayerGroups[GroupIndex].Layers.Num());

#if WITH_EDITOR
	if (GetWorld() && GetWorld()->IsEditorWorld())
	{
		Modify();
		MarkPackageDirty();
	}
#endif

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
	RefreshWarehouseLayerDisplayFields();
}

bool AGSSDenseWarehouseShelfGenerator::UsesDenseGeometryTopology() const
{
	return true;
}

void AGSSDenseWarehouseShelfGenerator::RefreshWarehouseLayerDisplayFields()
{
	CurrentWarehouseLayerCodes.Reset();
	CurrentWarehouseLayerSummary.Reset();

	const int32 GroupIndex = FindWarehouseLayerGroupForMap(GenerationParams.MapCode);
	const FGSS_AGVMapWarehouseLayerGroup* Group = GroupIndex != INDEX_NONE
		? &GenerationParams.WarehouseLayerGroups[GroupIndex]
		: (GenerationParams.WarehouseLayerGroups.Num() > 0 ? &GenerationParams.WarehouseLayerGroups[0] : nullptr);
	if (!Group)
	{
		CurrentWarehouseLayerSummary = TEXT("未配置地图层级");
		return;
	}

	for (const FGSS_AGVMapLayerMatch& Layer : Group->Layers)
	{
		if (Layer.MapCode <= 0)
		{
			continue;
		}

		CurrentWarehouseLayerCodes.Add(Layer.MapCode);
		if (!CurrentWarehouseLayerSummary.IsEmpty())
		{
			CurrentWarehouseLayerSummary += TEXT(" -> ");
		}
		CurrentWarehouseLayerSummary += FString::Printf(TEXT("%d"), Layer.MapCode);
	}

	if (CurrentWarehouseLayerSummary.IsEmpty())
	{
		CurrentWarehouseLayerSummary = TEXT("未配置地图层级");
	}
}

int32 AGSSDenseWarehouseShelfGenerator::EnsureWarehouseLayerGroupForBaseMap(int32 BaseMapCode)
{
	if (BaseMapCode <= 0)
	{
		return INDEX_NONE;
	}

	int32 GroupIndex = FindWarehouseLayerGroupForMap(BaseMapCode);
	if (GroupIndex == INDEX_NONE)
	{
		FGSS_AGVMapWarehouseLayerGroup NewGroup;
		NewGroup.WarehouseName = FString::Printf(TEXT("密集仓库_%d"), BaseMapCode);
		FGSS_AGVMapLayerMatch BaseLayer;
		BaseLayer.MapCode = BaseMapCode;
		NewGroup.Layers.Add(BaseLayer);
		GenerationParams.WarehouseLayerGroups.Insert(MoveTemp(NewGroup), 0);
		return 0;
	}

	FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[GroupIndex];
	FGSS_AGVMapLayerMatch BaseLayer;
	for (int32 LayerIndex = Group.Layers.Num() - 1; LayerIndex >= 0; --LayerIndex)
	{
		if (Group.Layers[LayerIndex].MapCode == BaseMapCode)
		{
			BaseLayer = Group.Layers[LayerIndex];
			Group.Layers.RemoveAt(LayerIndex);
		}
	}
	BaseLayer.MapCode = BaseMapCode;
	Group.Layers.Insert(BaseLayer, 0);
	return GroupIndex;
}

int32 AGSSDenseWarehouseShelfGenerator::FindWarehouseLayerGroupForMap(int32 MapCode) const
{
	if (MapCode <= 0)
	{
		return INDEX_NONE;
	}

	for (int32 Index = 0; Index < GenerationParams.WarehouseLayerGroups.Num(); ++Index)
	{
		const FGSS_AGVMapWarehouseLayerGroup& Group = GenerationParams.WarehouseLayerGroups[Index];
		for (const FGSS_AGVMapLayerMatch& Layer : Group.Layers)
		{
			if (Layer.MapCode == MapCode)
			{
				return Index;
			}
		}
	}
	return INDEX_NONE;
}

void AGSSDenseWarehouseShelfGenerator::MarkLayerConfigDirty()
{
#if WITH_EDITOR
	if (GetWorld() && GetWorld()->IsEditorWorld())
	{
		Modify();
		MarkPackageDirty();
	}
#endif
	RefreshWarehouseLayerDisplayFields();
}
