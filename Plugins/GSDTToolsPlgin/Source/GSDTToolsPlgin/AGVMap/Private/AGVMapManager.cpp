#include "AGVMapManager.h"

#include "AGVMapMapCacheService.h"
#include "AGVMapTransformCacheService.h"

#include "Async/Async.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float RunningProgressMax = 99.9f;

	float GetBoundsDiagonalLength2D(const FBox& Bounds)
	{
		if (Bounds.IsValid == 0)
		{
			return 0.0f;
		}

		return FVector2D(Bounds.Max.X - Bounds.Min.X, Bounds.Max.Y - Bounds.Min.Y).Size();
	}
}

AAGVMapManager::AAGVMapManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	DefaultSceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DefaultSceneRoot"));
	SetRootComponent(DefaultSceneRoot);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PointMaterialFinder(TEXT("/Script/Engine.Material'/GSDTToolsPlgin/Material/Mat_Point.Mat_Point'"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RoadMaterialFinder(TEXT("/Script/Engine.Material'/GSDTToolsPlgin/Material/Mat_Point.Mat_Point'"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RouteHighlightMaterialFinder(TEXT("/Script/Engine.Material'/GSDTToolsPlgin/Material/Mat_RoutRoad.Mat_RoutRoad'"));
	if (PointMaterialFinder.Succeeded())
	{
		Config.GenerateConfig.Mat_Point = PointMaterialFinder.Object;
	}
	if (RoadMaterialFinder.Succeeded())
	{
		Config.GenerateConfig.Mat_Road = RoadMaterialFinder.Object;
	}
	if (RouteHighlightMaterialFinder.Succeeded())
	{
		Config.GenerateConfig.Mat_RouteHighlight = RouteHighlightMaterialFinder.Object;
	}
}

void AAGVMapManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TickAsyncMapLoad();
	TickSpawnCompletion();

	const bool bNeedsTick = bSpawnTaskActive || bAsyncMapLoadActive;
	SetActorTickEnabled(bNeedsTick);
}

void AAGVMapManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearGeneratedMaps();
	Super::EndPlay(EndPlayReason);
}

bool AAGVMapManager::SpawnAGVMap(const FString& MapJsonPath, int32 HISMInstanceBatchSize, int32 PointCodeLabelBatchSize, FAGVMapSpawnResult& OutResult, FText& OutError)
{
	OutResult = FAGVMapSpawnResult();
	const int32 SafeHISMInstanceBatchSize = HISMInstanceBatchSize > 0 ? HISMInstanceBatchSize : 5000;
	const int32 SafePointCodeLabelBatchSize = PointCodeLabelBatchSize > 0 ? PointCodeLabelBatchSize : 1000;

	const FString NormalizedPath = FAGVMapMapCacheService::NormalizeMapPath(MapJsonPath);
	if (NormalizedPath.IsEmpty())
	{
		OutError = FText::FromString(TEXT("Map json path is empty."));
		OutResult.Error = OutError;
		LastSpawnResult = OutResult;
		LastSpawnError = OutError;
		return false;
	}

	if (bSpawnTaskActive || bAsyncMapLoadActive)
	{
		OutError = FText::FromString(TEXT("AGV map spawn task is already running."));
		OutResult.Error = OutError;
		return false;
	}

	if (!Config.MapActorClass)
	{
		OutError = FText::FromString(TEXT("未配置生成蓝图类"));
		OutResult.Error = OutError;
		LastSpawnResult = OutResult;
		LastSpawnError = OutError;
		return false;
	}

	if (!GetWorld())
	{
		OutError = FText::FromString(TEXT("Manager world is invalid."));
		OutResult.Error = OutError;
		LastSpawnResult = OutResult;
		LastSpawnError = OutError;
		return false;
	}

	ClearGeneratedMaps();
	LoadedMapPath = NormalizedPath;
	LoadedMapData = FCompleteMapData();
	PendingHISMInstanceBatchSize = SafeHISMInstanceBatchSize;
	PendingPointCodeLabelBatchSize = SafePointCodeLabelBatchSize;
	LastSpawnResult = FAGVMapSpawnResult();
	LastSpawnError = FText::GetEmpty();
	bSpawnTaskActive = true;
	bAsyncMapLoadActive = true;
	bGeneratedMapBuildStarted = false;
	bSpawnTaskFailed = false;

	PendingMapLoadFuture = Async(EAsyncExecution::ThreadPool, [NormalizedPath]()
	{
		FAGVMapAsyncLoadResult LoadResult;
		FString LoadError;
		if (FAGVMapMapCacheService::LoadMapJson(NormalizedPath, LoadResult.NormalizedPath, LoadResult.MapData, LoadError))
		{
			LoadResult.bSuccess = true;
		}
		else
		{
			LoadResult.Error = LoadError;
		}
		return LoadResult;
	});

	OutResult.ProgressPercent = GetAGVMapSpawnProgressPercent();
	OutError = FText::GetEmpty();
	SetActorTickEnabled(true);
	UE_LOG(LogTemp, Log, TEXT("AGVMapManager started async map json load: Path=%s"), *LoadedMapPath);
	return true;
}

bool AAGVMapManager::StartGeneratedMapsFromLoadedData(int32 HISMInstanceBatchSize, int32 PointCodeLabelBatchSize, FAGVMapSpawnResult& OutResult, FText& OutError)
{
	if (!ValidateUniqueMapCodes(OutError))
	{
		return false;
	}

	TSubclassOf<AGVMapActorBase> SpawnMapActorClass = Config.MapActorClass;
	if (!SpawnMapActorClass)
	{
		OutError = FText::FromString(TEXT("未配置生成蓝图类"));
		OutResult.Error = OutError;
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		OutError = FText::FromString(TEXT("Manager world is invalid."));
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("AGVMapManager spawning maps after async json load: Path=%s MapCount=%d"), *LoadedMapPath, LoadedMapData.maps.Num());
	FBox CombinedBounds(ForceInit);
	int32 TotalSpawnedCount = 0;
	for (const FMapData& Map : LoadedMapData.maps)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		const FTransform SpawnTransform(GetActorRotation(), GetActorLocation(), FVector::OneVector);
		AGVMapActorBase* MapActor = World->SpawnActor<AGVMapActorBase>(SpawnMapActorClass, SpawnTransform, SpawnParameters);
		if (!MapActor)
		{
			ClearGeneratedMaps();
			OutError = FText::FromString(FString::Printf(TEXT("Failed to spawn map actor for map code %d."), Map.code));
			UE_LOG(LogTemp, Error, TEXT("AGVMapManager failed to spawn map actor: MapCode=%d"), Map.code);
			return false;
		}

		MapActor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		MapActor->GenerateConfig = Config.GenerateConfig;

		int32 SpawnedCount = 0;
		FBox MapBounds(ForceInit);
		FText BuildError;
		if (!MapActor->BuildGeneratedMapFromLoadedData(LoadedMapPath, LoadedMapData, Map.code, SpawnedCount, MapBounds, BuildError, HISMInstanceBatchSize, PointCodeLabelBatchSize))
		{
			MapActor->Destroy();
			ClearGeneratedMaps();
			OutError = BuildError;
			UE_LOG(LogTemp, Error, TEXT("AGVMapManager failed to build map actor: MapCode=%d Error=%s"), Map.code, *BuildError.ToString());
			return false;
		}

		GeneratedMapActorsByCode.Add(Map.code, MapActor);
		UE_LOG(LogTemp, Log, TEXT("AGVMapManager spawned map actor: MapCode=%d Actor=%s SpawnedCount=%d"), Map.code, *MapActor->GetName(), SpawnedCount);
		TotalSpawnedCount += SpawnedCount;
		if (MapBounds.IsValid != 0)
		{
			CombinedBounds += MapBounds;
		}
	}

	BuildResultFromLoadedData(OutResult);
	OutResult.SpawnedCount = TotalSpawnedCount;
	OutResult.BoundsCenter = CombinedBounds.IsValid != 0 ? CombinedBounds.GetCenter() : FVector::ZeroVector;
	OutResult.BoundsDiagonalLength = GetBoundsDiagonalLength2D(CombinedBounds);
	OutResult.Error = FText::GetEmpty();
	OutResult.ProgressPercent = GetAGVMapSpawnProgressPercent();
	OutError = FText::GetEmpty();
	return true;
}

bool AAGVMapManager::LoadMapJson(const FString& MapJsonPath, FCompleteMapData& OutMapData, FString& OutError)
{
	const bool bLoaded = FAGVMapMapCacheService::LoadMapJson(MapJsonPath, LoadedMapPath, OutMapData, OutError);
	if (bLoaded)
	{
		LoadedMapData = OutMapData;
	}
	return bLoaded;
}

bool AAGVMapManager::RefreshMapCache(FCompleteMapData& OutMapData, FString& OutError)
{
	const bool bRefreshed = FAGVMapMapCacheService::RefreshMapCache(LoadedMapPath, OutMapData, OutError);
	if (bRefreshed)
	{
		LoadedMapData = OutMapData;
	}
	return bRefreshed;
}

void AAGVMapManager::ClearMapCache(bool bClearAllCache)
{
	FAGVMapMapCacheService::ClearMapCache(LoadedMapPath, bClearAllCache);
	if (bClearAllCache)
	{
		FAGVMapTransformCacheService::ClearTransformCache();
	}
	LoadedMapPath.Reset();
	LoadedMapData = FCompleteMapData();
	ClearGeneratedMaps();
}

void AAGVMapManager::ClearGeneratedMaps()
{
	for (TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		if (AGVMapActorBase* MapActor = MapPair.Value.Get())
		{
			MapActor->Destroy();
		}
	}

	GeneratedMapActorsByCode.Reset();
	HiddenMapCodes.Reset();
}

bool AAGVMapManager::GetLoadedMapData(FCompleteMapData& OutMapData, FString& OutError) const
{
	return FAGVMapMapCacheService::GetLoadedMapData(LoadedMapPath, LoadedMapData, OutMapData, OutError);
}

bool AAGVMapManager::GetMapDataByCode(int32 MapCode, FMapData& OutMapData, FText& OutError) const
{
	bool bFoundMapActor = false;
	AGVMapActorBase* MapActor = GetGeneratedMapActorByCode(MapCode, bFoundMapActor, OutError);
	if (!bFoundMapActor || !MapActor)
	{
		OutMapData = FMapData();
		return false;
	}

	return MapActor->GetGeneratedMapData(OutMapData, OutError);
}

AGVMapActorBase* AAGVMapManager::GetGeneratedMapActorByCode(int32 MapCode, bool& bSuccess, FText& OutError) const
{
	bSuccess = false;
	if (const TObjectPtr<AGVMapActorBase>* FoundActor = GeneratedMapActorsByCode.Find(MapCode))
	{
		if (FoundActor->Get())
		{
			bSuccess = true;
			OutError = FText::GetEmpty();
			return FoundActor->Get();
		}
	}

	OutError = FText::FromString(FString::Printf(TEXT("Generated map actor for map code %d was not found."), MapCode));
	return nullptr;
}

bool AAGVMapManager::EnsureGeneratedMapIndex(FText& OutError)
{
	if (!GeneratedMapActorsByCode.IsEmpty())
	{
		OutError = FText::GetEmpty();
		return true;
	}

	OutError = FText::FromString(TEXT("当前没有可用的 AGV 地图索引，请先加载或生成地图。"));
	return false;
}

TMap<int32, AGVMapActorBase*> AAGVMapManager::GetGeneratedMapActorMap() const
{
	TMap<int32, AGVMapActorBase*> Result;
	Result.Reserve(GeneratedMapActorsByCode.Num());

	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		if (AGVMapActorBase* MapActor = MapPair.Value.Get())
		{
			Result.Add(MapPair.Key, MapActor);
		}
	}

	return Result;
}

bool AAGVMapManager::IsAGVMapSpawnComplete() const
{
	if (bSpawnTaskFailed)
	{
		return true;
	}

	if (bSpawnTaskActive || bAsyncMapLoadActive)
	{
		return false;
	}

	if (GeneratedMapActorsByCode.IsEmpty())
	{
		return true;
	}

	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		const AGVMapActorBase* MapActor = MapPair.Value.Get();
		if (MapActor && !MapActor->IsGeneratedMapBuildComplete())
		{
			return false;
		}
	}

	return true;
}

float AAGVMapManager::GetAGVMapSpawnProgressPercent() const
{
	if (bSpawnTaskFailed)
	{
		return LastSpawnResult.ProgressPercent;
	}

	if (bAsyncMapLoadActive)
	{
		return 10.0f;
	}

	if (GeneratedMapActorsByCode.IsEmpty())
	{
		return bGeneratedMapBuildStarted ? 30.0f : 0.0f;
	}

	float TotalProgress = 0.0f;
	int32 ValidActorCount = 0;
	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		if (const AGVMapActorBase* MapActor = MapPair.Value.Get())
		{
			TotalProgress += MapActor->GetGeneratedMapBuildProgressPercent();
			++ValidActorCount;
		}
	}

	if (ValidActorCount <= 0)
	{
		return 0.0f;
	}

	const float ActorProgress = FMath::Clamp(TotalProgress / static_cast<float>(ValidActorCount), 0.0f, 100.0f);
	const float Progress = FMath::Clamp(20.0f + ActorProgress * 0.8f, 0.0f, 100.0f);
	return bSpawnTaskActive ? FMath::Min(Progress, RunningProgressMax) : Progress;
}

void AAGVMapManager::FinishAGVMapSpawnFailure(const FText& Error)
{
	LastSpawnError = Error;
	LastSpawnResult.Error = Error;
	LastSpawnResult.ProgressPercent = GetAGVMapSpawnProgressPercent();
	bSpawnTaskFailed = true;
	bSpawnTaskActive = false;
	bAsyncMapLoadActive = false;
	bGeneratedMapBuildStarted = false;
	SetActorTickEnabled(false);
}

void AAGVMapManager::TickAsyncMapLoad()
{
	if (!bAsyncMapLoadActive || !PendingMapLoadFuture.IsValid() || !PendingMapLoadFuture.IsReady())
	{
		return;
	}

	const FAGVMapAsyncLoadResult LoadResult = PendingMapLoadFuture.Get();
	bAsyncMapLoadActive = false;

	if (!LoadResult.bSuccess)
	{
		FinishAGVMapSpawnFailure(FText::FromString(LoadResult.Error.IsEmpty() ? TEXT("Failed to load map json.") : LoadResult.Error));
		return;
	}

	LoadedMapPath = LoadResult.NormalizedPath;
	LoadedMapData = LoadResult.MapData;

	FAGVMapSpawnResult StartResult;
	FText StartError;
	if (!StartGeneratedMapsFromLoadedData(PendingHISMInstanceBatchSize, PendingPointCodeLabelBatchSize, StartResult, StartError))
	{
		FinishAGVMapSpawnFailure(StartError);
		return;
	}

	LastSpawnResult = StartResult;
	LastSpawnError = FText::GetEmpty();
	bGeneratedMapBuildStarted = true;
	UE_LOG(LogTemp, Log, TEXT("AGVMapManager async map json load complete: Path=%s MapCount=%d"), *LoadedMapPath, LoadedMapData.maps.Num());
}

void AAGVMapManager::TickSpawnCompletion()
{
	if (!bSpawnTaskActive || bAsyncMapLoadActive || bSpawnTaskFailed || !bGeneratedMapBuildStarted)
	{
		return;
	}

	LastSpawnResult.ProgressPercent = GetAGVMapSpawnProgressPercent();
	bool bAllGeneratedActorsComplete = !GeneratedMapActorsByCode.IsEmpty();
	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		const AGVMapActorBase* MapActor = MapPair.Value.Get();
		if (!MapActor || !MapActor->IsGeneratedMapBuildComplete())
		{
			bAllGeneratedActorsComplete = false;
			break;
		}
	}

	if (bAllGeneratedActorsComplete)
	{
		LastSpawnResult.ProgressPercent = 100.0f;
		LastSpawnError = FText::GetEmpty();
		bSpawnTaskActive = false;
		SetActorTickEnabled(false);
	}
}

bool AAGVMapManager::GetFieldAsString(const FString& FieldPath, FString& OutValue, FString& OutError) const
{
	return FAGVMapMapCacheService::GetFieldAsString(LoadedMapPath, FieldPath, OutValue, OutError);
}

bool AAGVMapManager::GetFieldAsInt(const FString& FieldPath, int32& OutValue, FString& OutError) const
{
	return FAGVMapMapCacheService::GetFieldAsInt(LoadedMapPath, FieldPath, OutValue, OutError);
}

bool AAGVMapManager::GetFieldAsFloat(const FString& FieldPath, float& OutValue, FString& OutError) const
{
	return FAGVMapMapCacheService::GetFieldAsFloat(LoadedMapPath, FieldPath, OutValue, OutError);
}

bool AAGVMapManager::GetFieldAsBool(const FString& FieldPath, bool& OutValue, FString& OutError) const
{
	return FAGVMapMapCacheService::GetFieldAsBool(LoadedMapPath, FieldPath, OutValue, OutError);
}

FString AAGVMapManager::GetLoadedMapPath() const
{
	return LoadedMapPath;
}

bool AAGVMapManager::GetGeneratedNodeWorldLocationByCode(int64 NodeCode, FVector& OutWorldLocation, FAGVMapInfo& OutMapInfo, FText& OutError) const
{
	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		if (AGVMapActorBase* MapActor = MapPair.Value.Get())
		{
			if (MapActor->GetGeneratedNodeWorldLocationByCode(NodeCode, OutWorldLocation, OutMapInfo, OutError))
			{
				return true;
			}
		}
	}

	OutWorldLocation = FVector::ZeroVector;
	OutMapInfo = FAGVMapInfo();
	OutError = FText::FromString(TEXT("Node code was not found in generated maps."));
	return false;
}

bool AAGVMapManager::ConvertMapCoordinateToWorldLocation(int32 MapCode, int32 MapX, int32 MapY, FVector& OutWorldLocation, FText& OutError) const
{
	AGVMapActorBase* MapActor = nullptr;
	bool bFoundMapActor = false;
	MapActor = GetGeneratedMapActorByCode(MapCode, bFoundMapActor, OutError);
	if (!bFoundMapActor || !MapActor)
	{
		OutWorldLocation = FVector::ZeroVector;
		return false;
	}

	return MapActor->ConvertMapCoordinateToWorldLocation(MapX, MapY, OutWorldLocation, OutError);
}

bool AAGVMapManager::ConvertMapPoseToWorldTransform(int32 MapCode, int32 MapX, int32 MapY, int32 MapYawDegrees, FVector& OutWorldLocation, FRotator& OutWorldRotation, FText& OutError) const
{
	AGVMapActorBase* MapActor = nullptr;
	bool bFoundMapActor = false;
	MapActor = GetGeneratedMapActorByCode(MapCode, bFoundMapActor, OutError);
	if (!bFoundMapActor || !MapActor)
	{
		OutWorldLocation = FVector::ZeroVector;
		OutWorldRotation = FRotator::ZeroRotator;
		return false;
	}

	return MapActor->ConvertMapPoseToWorldTransform(MapX, MapY, MapYawDegrees, OutWorldLocation, OutWorldRotation, OutError);
}

bool AAGVMapManager::GetGeneratedPointCodeByHitItem(UPrimitiveComponent* HitComponent, int32 HitItem, int32& OutMapCode, int64& OutNodeCode, FText& OutError) const
{
	OutMapCode = 0;
	OutNodeCode = 0;

	if (!HitComponent)
	{
		OutError = FText::FromString(TEXT("Hit component is invalid."));
		return false;
	}

	const UHierarchicalInstancedStaticMeshComponent* HitHISMComponent = Cast<UHierarchicalInstancedStaticMeshComponent>(HitComponent);
	if (!HitHISMComponent)
	{
		OutError = FText::FromString(TEXT("Hit component is not a HISM component."));
		return false;
	}

	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		AGVMapActorBase* MapActor = MapPair.Value.Get();
		if (!MapActor || !MapActor->IsOwnedPointHISM(HitHISMComponent))
		{
			continue;
		}

		if (!MapActor->GetGeneratedPointCodeByHitItem(HitComponent, HitItem, OutNodeCode, OutError))
		{
			OutNodeCode = 0;
			return false;
		}

		OutMapCode = MapPair.Key;
		OutError = FText::GetEmpty();
		return true;
	}

	OutError = FText::FromString(TEXT("Hit component does not match any generated point HISM component."));
	return false;
}

bool AAGVMapManager::SetVisibleMapsByCodes(const TArray<int32>& MapCodes, FText& OutError)
{
	if (GeneratedMapActorsByCode.IsEmpty())
	{
		OutError = FText::FromString(TEXT("No generated map actors are available."));
		return false;
	}

	// 先校验输入 MapID，避免部分地图已切换后才发现参数错误。
	TSet<int32> VisibleMapCodes;
	VisibleMapCodes.Reserve(MapCodes.Num());
	for (const int32 MapCode : MapCodes)
	{
		if (!GeneratedMapActorsByCode.Contains(MapCode))
		{
			OutError = FText::FromString(FString::Printf(TEXT("Generated map actor for map code %d was not found."), MapCode));
			return false;
		}

		VisibleMapCodes.Add(MapCode);
	}

	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		AGVMapActorBase* MapActor = MapPair.Value.Get();
		if (!MapActor)
		{
			OutError = FText::FromString(FString::Printf(TEXT("Generated map actor for map code %d is invalid."), MapPair.Key));
			return false;
		}

		const bool bShouldShowMap = VisibleMapCodes.Contains(MapPair.Key);
		MapActor->SetActorHiddenInGame(!bShouldShowMap);
		MapActor->SetActorEnableCollision(bShouldShowMap);
		if (bShouldShowMap)
		{
			HiddenMapCodes.Remove(MapPair.Key);
		}
		else
		{
			HiddenMapCodes.Add(MapPair.Key);
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

bool AAGVMapManager::IsMapHiddenByCode(int32 MapCode, bool& bIsHidden, FText& OutError) const
{
	bIsHidden = false;

	const TObjectPtr<AGVMapActorBase>* MapActorPtr = GeneratedMapActorsByCode.Find(MapCode);
	if (!MapActorPtr || !MapActorPtr->Get())
	{
		OutError = FText::FromString(FString::Printf(TEXT("Generated map actor for map code %d was not found."), MapCode));
		return false;
	}

	bIsHidden = HiddenMapCodes.Contains(MapCode) || MapActorPtr->Get()->IsHidden();
	OutError = FText::GetEmpty();
	return true;
}

bool AAGVMapManager::DrawRouteByNodeCodesArr(int32 AGVId, const TArray<int32>& NodeCodes, TArray<FMapRoad>& OutRoads, FText& OutError)
{
	OutRoads.Reset();

	if (GeneratedMapActorsByCode.IsEmpty())
	{
		OutError = FText::FromString(TEXT("No generated map actors are available."));
		return false;
	}

	if (NodeCodes.IsEmpty())
	{
		bool bClearedAnyRoute = false;
		FText LastClearError;
		for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
		{
			if (AGVMapActorBase* MapActor = MapPair.Value.Get())
			{
				TArray<FMapRoad> IgnoredRoads;
				FText ClearError;
				if (MapActor->DrawRouteByNodeCodesArr(AGVId, NodeCodes, IgnoredRoads, ClearError))
				{
					bClearedAnyRoute = true;
				}
				else
				{
					LastClearError = ClearError;
				}
			}
		}

		if (bClearedAnyRoute)
		{
			OutError = FText::GetEmpty();
			return true;
		}

		OutError = LastClearError.IsEmpty()
			? FText::FromString(TEXT("No valid generated map actor was found for clearing route."))
			: LastClearError;
		return false;
	}

	bool bDrewAnyRouteSegment = false;
	FText LastRouteError;
	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		AGVMapActorBase* MapActor = MapPair.Value.Get();
		if (!MapActor)
		{
			continue;
		}

		TArray<FMapRoad> CandidateRoads;
		FText CandidateError;
		if (MapActor->DrawRouteByNodeCodesArr(AGVId, NodeCodes, CandidateRoads, CandidateError))
		{
			OutRoads.Append(CandidateRoads);
			bDrewAnyRouteSegment = true;
		}
		else
		{
			LastRouteError = CandidateError;
		}
	}

	if (bDrewAnyRouteSegment)
	{
		OutError = FText::GetEmpty();
		return true;
	}

	OutError = LastRouteError.IsEmpty()
		? FText::FromString(TEXT("No generated map actor contains a matching route segment for the provided node codes."))
		: LastRouteError;
	return false;
}

bool AAGVMapManager::SetAGVMapPointMaterial(UMaterialInterface* NewMaterial, FText& OutError)
{
	Config.GenerateConfig.Mat_Point = NewMaterial;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapRoadMaterial(UMaterialInterface* NewMaterial, FText& OutError)
{
	Config.GenerateConfig.Mat_Road = NewMaterial;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapRouteHighlightMaterial(UMaterialInterface* NewMaterial, FText& OutError)
{
	Config.GenerateConfig.Mat_RouteHighlight = NewMaterial;
	SyncConfigToGeneratedActors();
	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		if (AGVMapActorBase* MapActor = MapPair.Value.Get())
		{
			MapActor->RefreshRouteHighlightMaterial();
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

bool AAGVMapManager::SetAGVMapScaleX(float NewScaleX, FText& OutError)
{
	Config.GenerateConfig.ScaleX = NewScaleX;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapScaleY(float NewScaleY, FText& OutError)
{
	Config.GenerateConfig.ScaleY = NewScaleY;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapPointScale(float NewPointScale, FText& OutError)
{
	Config.GenerateConfig.PointScale = NewPointScale;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapEnablePointCollision(bool bNewEnablePointCollision, FText& OutError)
{
	Config.GenerateConfig.bEnablePointCollision = bNewEnablePointCollision;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapRoadScale(float NewRoadScale, FText& OutError)
{
	Config.GenerateConfig.RoadScale = NewRoadScale;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapRouteHighlightScale(float NewRouteHighlightScale, FText& OutError)
{
	if (NewRouteHighlightScale <= KINDA_SMALL_NUMBER)
	{
		OutError = FText::FromString(TEXT("Route highlight scale must be greater than zero."));
		return false;
	}

	Config.GenerateConfig.RouteHighlightScale = NewRouteHighlightScale;
	SyncConfigToGeneratedActors();

	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		if (AGVMapActorBase* MapActor = MapPair.Value.Get())
		{
			if (!MapActor->RebuildActiveRoutes(OutError))
			{
				return false;
			}
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

bool AAGVMapManager::SetAGVMapShowPointCode(bool bNewShowPointCode, FText& OutError)
{
	Config.GenerateConfig.bShowPointCode = bNewShowPointCode;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapPointCodeScale(float NewPointCodeScale, FText& OutError)
{
	Config.GenerateConfig.PointCodeScale = NewPointCodeScale;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapPointCodeHeightOffset(float NewPointCodeHeightOffset, FText& OutError)
{
	Config.GenerateConfig.PointCodeHeightOffset = NewPointCodeHeightOffset;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::SetAGVMapPointCodeColor(FColor NewPointCodeColor, FText& OutError)
{
	Config.GenerateConfig.PointCodeColor = NewPointCodeColor;
	return RebuildAllGeneratedMaps(OutError);
}

bool AAGVMapManager::RebuildAllGeneratedMaps(FText& OutError)
{
	SyncConfigToGeneratedActors();

	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		AGVMapActorBase* MapActor = MapPair.Value.Get();
		if (!MapActor)
		{
			OutError = FText::FromString(FString::Printf(TEXT("Generated map actor for map code %d is invalid."), MapPair.Key));
			return false;
		}

		if (!MapActor->RebuildGeneratedMapFromCurrentState(OutError))
		{
			return false;
		}
	}

	OutError = FText::GetEmpty();
	return true;
}

void AAGVMapManager::SyncConfigToGeneratedActors()
{
	for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
	{
		if (AGVMapActorBase* MapActor = MapPair.Value.Get())
		{
			MapActor->GenerateConfig = Config.GenerateConfig;
		}
	}
}

bool AAGVMapManager::ValidateUniqueMapCodes(FText& OutError) const
{
	TSet<int32> SeenCodes;
	for (const FMapData& Map : LoadedMapData.maps)
	{
		if (SeenCodes.Contains(Map.code))
		{
			OutError = FText::FromString(FString::Printf(TEXT("Duplicate map code %d was found."), Map.code));
			return false;
		}

		SeenCodes.Add(Map.code);
	}

	if (SeenCodes.IsEmpty())
	{
		OutError = FText::FromString(TEXT("Map data does not contain any maps."));
		return false;
	}

	OutError = FText::GetEmpty();
	return true;
}

void AAGVMapManager::BuildResultFromLoadedData(FAGVMapSpawnResult& OutResult) const
{
	OutResult.MapInfos.Reset();
	OutResult.MapInfos.Reserve(LoadedMapData.maps.Num());
	for (const FMapData& Map : LoadedMapData.maps)
	{
		FAGVMapInfo MapInfo;
		MapInfo.Code = Map.code;
		MapInfo.Name = Map.name;
		MapInfo.Floor = Map.floor;
		OutResult.MapInfos.Add(MoveTemp(MapInfo));
	}

	OutResult.TypeAGVInfos = LoadedMapData.typeagv;
	OutResult.TypePalletInfos = LoadedMapData.typepallets;
}
