#include "AGVMapEditorManager.h"

#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"

bool AAGVMapEditorManager::GeneratePersistentAGVMapsInEditor(FText& OutError)
{
	return GeneratePersistentAGVMapsInEditorInternal(false, false, OutError);
}

void AAGVMapEditorManager::GeneratePersistentAGVMapsInEditorButton()
{
	FText Error;
	if (GeneratePersistentAGVMapsInEditor(Error))
	{
		LastEditorMapOperationResult = FText::FromString(TEXT("AGV 地图已生成或已恢复，可保存 Level 后继续配置密集库。"));
	}
	else
	{
		LastEditorMapOperationResult = Error.IsEmpty() ? FText::FromString(TEXT("生成或恢复 AGV 地图失败。")) : Error;
		UE_LOG(LogTemp, Warning, TEXT("生成或恢复并保存 AGV 地图失败：%s"), *LastEditorMapOperationResult.ToString());
	}
}

bool AAGVMapEditorManager::ForceRegeneratePersistentAGVMapsInEditor(FText& OutError)
{
	return GeneratePersistentAGVMapsInEditorInternal(true, false, OutError);
}

void AAGVMapEditorManager::ForceRegeneratePersistentAGVMapsInEditorButton()
{
	FText Error;
	if (ForceRegeneratePersistentAGVMapsInEditor(Error))
	{
		LastEditorMapOperationResult = FText::FromString(TEXT("AGV 地图已强制重新生成；密集库货架未被修改。"));
	}
	else
	{
		LastEditorMapOperationResult = Error.IsEmpty() ? FText::FromString(TEXT("强制重新生成 AGV 地图失败。")) : Error;
		UE_LOG(LogTemp, Warning, TEXT("强制重新生成 AGV 地图失败：%s"), *LastEditorMapOperationResult.ToString());
	}
}

bool AAGVMapEditorManager::ForceRegeneratePersistentAGVMapsKeepTransformInEditor(FText& OutError)
{
	return GeneratePersistentAGVMapsInEditorInternal(true, true, OutError);
}

void AAGVMapEditorManager::ForceRegeneratePersistentAGVMapsKeepTransformInEditorButton()
{
	FText Error;
	if (ForceRegeneratePersistentAGVMapsKeepTransformInEditor(Error))
	{
		LastEditorMapOperationResult = FText::FromString(TEXT("AGV 地图已强制重新生成，并保留原有地图位置、旋转和缩放。"));
	}
	else
	{
		LastEditorMapOperationResult = Error.IsEmpty() ? FText::FromString(TEXT("保留地图变换的强制重新生成失败。")) : Error;
		UE_LOG(LogTemp, Warning, TEXT("保留地图变换并强制重新生成失败：%s"), *LastEditorMapOperationResult.ToString());
	}
}

bool AAGVMapEditorManager::GeneratePersistentAGVMapsInEditorInternal(
	bool bForceRegenerate,
	bool bPreserveExistingTransforms,
	FText& OutError)
{
#if WITH_EDITOR
	const FString MapFileName = FPaths::GetCleanFilename(EditorMapFileName);
	if (MapFileName.IsEmpty())
	{
		OutError = FText::FromString(TEXT("请先设置 EditorMapFileName，例如 FSGTMap.json。"));
		return false;
	}
	if (MapFileName != EditorMapFileName || FPaths::IsRelative(EditorMapFileName) == false
		|| !FPaths::GetPath(EditorMapFileName).IsEmpty())
	{
		OutError = FText::FromString(TEXT("EditorMapFileName 只能填写文件名，不能包含目录或绝对路径。"));
		return false;
	}
	if (!MapFileName.EndsWith(TEXT(".json"), ESearchCase::IgnoreCase))
	{
		OutError = FText::FromString(TEXT("EditorMapFileName 必须是 .json 文件。"));
		return false;
	}
	const FString MapJsonPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("AGVJsonMap"), MapFileName);
	if (!FPaths::FileExists(MapJsonPath))
	{
		OutError = FText::FromString(FString::Printf(TEXT("未找到地图文件：Content/AGVJsonMap/%s。"), *MapFileName));
		return false;
	}
	if (!Config.MapActorClass)
	{
		OutError = FText::FromString(TEXT("请先配置 Config.MapActorClass。"));
		return false;
	}
	UWorld* World = GetWorld();
	if (!World || !World->IsEditorWorld())
	{
		OutError = FText::FromString(TEXT("生成并保存 AGV 地图只能在编辑器关卡中调用。"));
		return false;
	}

	FCompleteMapData MapData;
	FString LoadError;
	if (!LoadMapJson(MapJsonPath, MapData, LoadError))
	{
		OutError = FText::FromString(LoadError.IsEmpty() ? TEXT("AGV 地图 JSON 加载失败。") : LoadError);
		return false;
	}
	if (MapData.maps.IsEmpty())
	{
		OutError = FText::FromString(TEXT("AGV 地图 JSON 中没有可生成的地图。"));
		return false;
	}
	TSet<int32> RequestedMapCodes;
	for (const FMapData& Map : MapData.maps)
	{
		if (Map.code == 0 || RequestedMapCodes.Contains(Map.code))
		{
			OutError = FText::FromString(TEXT("AGV 地图中存在无效或重复的 MapCode。"));
			return false;
		}
		RequestedMapCodes.Add(Map.code);
	}

	FText RestoreError;
	// 普通“生成或恢复”只恢复索引，不能重建并覆盖已存在地图的外观实例。
	const bool bRestored = RestorePersistentAGVMapIndexInternal(false, RestoreError);
	TMap<int32, FTransform> PreviousMapTransforms;
	if (bForceRegenerate && bPreserveExistingTransforms && bRestored)
	{
		for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& Pair : GeneratedMapActorsByCode)
		{
			if (Pair.Value)
			{
				PreviousMapTransforms.Add(Pair.Key, Pair.Value->GetActorTransform());
			}
		}
	}
	TArray<int32> ExistingMapCodes;
	GeneratedMapActorsByCode.GetKeys(ExistingMapCodes);
	bool bAllRequestedMapsExist = true;
	for (const int32 MapCode : ExistingMapCodes)
	{
		if (!RequestedMapCodes.Contains(MapCode))
		{
			bAllRequestedMapsExist = false;
			break;
		}
	}
	const bool bHasMatchingSavedMaps = bRestored
		&& GeneratedMapActorsByCode.Num() == RequestedMapCodes.Num()
		&& bAllRequestedMapsExist;
	if (!bForceRegenerate && bHasMatchingSavedMaps)
	{
		OutError = FText::GetEmpty();
		return true;
	}

	Modify();
	ClearGeneratedMaps();
	GeneratedMapActorsByCode.Reset();
	const FString LoadedPath = GetLoadedMapPath();
	for (const FMapData& Map : MapData.maps)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.OverrideLevel = GetLevel();
		SpawnParameters.ObjectFlags = RF_Transactional;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AGVMapActorBase* MapActor = World->SpawnActor<AGVMapActorBase>(
			Config.MapActorClass,
			FTransform(GetActorRotation(), GetActorLocation(), FVector::OneVector),
			SpawnParameters);
		if (!MapActor)
		{
			OutError = FText::FromString(FString::Printf(TEXT("MapCode %d 的地图 Actor 创建失败。"), Map.code));
			ClearGeneratedMaps();
			return false;
		}

		MapActor->Modify();
		MapActor->SetFlags(RF_Transactional);
		MapActor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		if (const FTransform* PreviousTransform = PreviousMapTransforms.Find(Map.code))
		{
			// 必须在构建前恢复变换，使点位世界坐标缓存、路线与 HISM 实例都使用正确坐标系。
			MapActor->SetActorTransform(*PreviousTransform);
		}
		MapActor->GenerateConfig = Config.GenerateConfig;
		int32 SpawnedCount = 0;
		FBox Bounds(ForceInit);
		FText BuildError;
		if (!MapActor->BuildGeneratedMapFromLoadedData(
				LoadedPath,
				MapData,
				Map.code,
				SpawnedCount,
				Bounds,
				BuildError,
				FMath::Max(1, EditorHISMInstanceBatchSize),
				FMath::Max(1, EditorPointCodeLabelBatchSize))
			|| !MapActor->RebuildGeneratedMapFromCurrentState(BuildError))
		{
			MapActor->Destroy();
			OutError = BuildError.IsEmpty() ? FText::FromString(TEXT("AGV 地图同步构建失败。")) : BuildError;
			ClearGeneratedMaps();
			return false;
		}

		MapActor->SetActorLabel(FString::Printf(TEXT("AGV_Map_%d"), Map.code));
		MapActor->MarkPackageDirty();
		GeneratedMapActorsByCode.Add(Map.code, MapActor);
	}

	MarkPackageDirty();
	if (ULevel* Level = GetLevel())
	{
		Level->MarkPackageDirty();
	}
	OutError = FText::GetEmpty();
	return true;
#else
	OutError = FText::FromString(TEXT("当前构建不包含编辑器功能。"));
	return false;
#endif
}

bool AAGVMapEditorManager::RestorePersistentAGVMapIndex(FText& OutError)
{
	return RestorePersistentAGVMapIndexInternal(true, OutError);
}

bool AAGVMapEditorManager::EnsureGeneratedMapIndex(FText& OutError)
{
	// 重新扫描很轻量，可规避 PostLoad 时地图 Actor 尚未全部完成加载而留下的部分索引。
	if (!RestorePersistentAGVMapIndexInternal(false, OutError))
	{
		return false;
	}

	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& Pair : GeneratedMapActorsByCode)
	{
		if (!Pair.Value || !Pair.Value->IsGeneratedMapRuntimeStateReady())
		{
			return RestorePersistentAGVMapIndexInternal(true, OutError);
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

void AAGVMapEditorManager::RestorePersistentAGVMapIndexButton()
{
	FText Error;
	if (RestorePersistentAGVMapIndex(Error))
	{
		LastEditorMapOperationResult = FText::FromString(TEXT("已恢复已保存 AGV 地图索引。"));
	}
	else
	{
		LastEditorMapOperationResult = Error.IsEmpty() ? FText::FromString(TEXT("恢复已保存 AGV 地图索引失败。")) : Error;
		UE_LOG(LogTemp, Warning, TEXT("恢复已保存 AGV 地图索引失败：%s"), *LastEditorMapOperationResult.ToString());
	}
}

void AAGVMapEditorManager::BeginPlay()
{
	Super::BeginPlay();
	if (GeneratedMapActorsByCode.IsEmpty())
	{
		FText RestoreError;
		RestorePersistentAGVMapIndexInternal(false, RestoreError);
	}
}

void AAGVMapEditorManager::PostLoad()
{
	Super::PostLoad();
	FText RestoreError;
	// 已生成的地图 Actor 与 HISM 视觉由 Level 直接保存；加载阶段只能恢复索引，不能重建视觉。
	RestorePersistentAGVMapIndexInternal(false, RestoreError);
}

bool AAGVMapEditorManager::RestorePersistentAGVMapIndexInternal(bool bRebuildMapState, FText& OutError)
{
	GeneratedMapActorsByCode.Reset();
	UWorld* World = GetWorld();
	if (!World)
	{
		OutError = FText::FromString(TEXT("当前没有有效 World，无法恢复 AGV 地图索引。"));
		return false;
	}

	for (TActorIterator<AGVMapActorBase> It(World); It; ++It)
	{
		AGVMapActorBase* MapActor = *It;
		if (!MapActor || MapActor->GetAttachParentActor() != this)
		{
			continue;
		}

		FMapData MapData;
		FText MapDataError;
		if (!MapActor->GetGeneratedMapData(MapData, MapDataError) || MapData.code == 0)
		{
			continue;
		}
		if (GeneratedMapActorsByCode.Contains(MapData.code))
		{
			OutError = FText::FromString(FString::Printf(TEXT("Level 中存在重复的持久化 AGV 地图 MapCode：%d。"), MapData.code));
			GeneratedMapActorsByCode.Reset();
			return false;
		}
		if (bRebuildMapState)
		{
			FText RebuildError;
			if (!MapActor->RestoreGeneratedMapRuntimeState(RebuildError))
			{
				OutError = RebuildError.IsEmpty()
					? FText::FromString(FString::Printf(TEXT("MapCode %d 的持久化地图查询缓存恢复失败。"), MapData.code))
					: RebuildError;
				GeneratedMapActorsByCode.Reset();
				return false;
			}
		}
		GeneratedMapActorsByCode.Add(MapData.code, MapActor);
	}

	if (GeneratedMapActorsByCode.IsEmpty())
	{
		OutError = FText::FromString(TEXT("当前 Level 没有附着到本管理器的已保存 AGV 地图。"));
		return false;
	}

	OutError = FText::GetEmpty();
	return true;
}
