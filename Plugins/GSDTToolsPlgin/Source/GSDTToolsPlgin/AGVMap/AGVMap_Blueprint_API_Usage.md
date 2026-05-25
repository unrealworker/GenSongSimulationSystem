# AGVMap Blueprint API Usage

This module now uses `AAGVMapManager` as the Blueprint-facing actor. `AGVMapActorBase` is generated and owned by the manager, one actor per `MapData.code`.

## Basic Flow

1. Create a Blueprint class based on `AGVMapActorBase`, for example `BP_AGVMapActor`.
2. In `BP_AGVMapActor`, configure `Arrow` as the JSON X direction and `Arrow1` as the JSON Y direction.
3. Place an `AAGVMapManager` in the level.
4. On the manager, set `Config.MapActorClass` to `BP_AGVMapActor`.
5. Configure `Config.GenerateConfig` on the manager.
6. Call `SpawnAGVMap` on the manager, or use the async Blueprint node `SpawnAGVMap(Manager, MapJsonPath)`.
7. The manager parses the JSON and spawns one configured map actor for each `MapData.code` at the manager transform.
8. Use manager query/config functions for all runtime access.

Each generated `AGVMapActorBase` can be moved or rotated to move or rotate that single map. Actor scale is intentionally ignored by map rendering and coordinate queries; use the manager `Config.GenerateConfig` scale fields to resize maps.

## Manager Config

Configure `AAGVMapManager.Config`.

- `Config.MapActorClass`: the class used when the manager spawns each generated map. Set this to your `AGVMapActorBase` Blueprint subclass before calling `SpawnAGVMap`. If this is empty, `SpawnAGVMap` fails with `未配置生成蓝图类`.
- `Config.GenerateConfig`: the shared drawing config copied to every generated map actor. Runtime config setter functions also update this config.

The generated map coordinate system comes from each spawned map actor:

- `Arrow` forward vector is the JSON X axis.
- `Arrow1` forward vector is the JSON Y axis.
- Actor location is the generated map origin height and placement.
- Actor rotation affects the axes through the arrow components.
- Actor scale is ignored.

## SpawnAGVMap

Async Blueprint node:

```cpp
UAGVMapSpawnAGVMapAsyncAction* SpawnAGVMap(AAGVMapManager* Manager, const FString& MapJsonPath)
```

Direct manager call:

```cpp
bool SpawnAGVMap(const FString& MapJsonPath, FAGVMapSpawnResult& OutResult, FText& OutError)
```

`FAGVMapSpawnResult` includes:

- `SpawnedCount`: total generated point and road instances across all maps.
- `Error`: failure reason.
- `ProgressPercent`: generation progress.
- `MapInfos`: parsed map code/name/floor entries.
- `TypeAGVInfos`: parsed AGV type data.
- `TypePalletInfos`: parsed pallet type data.
- `BoundsCenter`: combined generated map bounds center.
- `BoundsDiagonalLength`: combined 2D bounds diagonal length.

## GenerateConfig

Configure `AAGVMapManager.Config.GenerateConfig`. The manager copies this config to every generated map actor.

Runtime config setters are also on the manager:

```cpp
bool SetAGVMapPointMaterial(UMaterialInterface* NewMaterial, FText& OutError)
bool SetAGVMapRoadMaterial(UMaterialInterface* NewMaterial, FText& OutError)
bool SetAGVMapScaleX(float NewScaleX, FText& OutError)
bool SetAGVMapScaleY(float NewScaleY, FText& OutError)
bool SetAGVMapPointScale(float NewPointScale, FText& OutError)
bool SetAGVMapEnablePointCollision(bool bNewEnablePointCollision, FText& OutError)
bool SetAGVMapRoadScale(float NewRoadScale, FText& OutError)
bool SetAGVMapShowPointCode(bool bNewShowPointCode, FText& OutError)
bool SetAGVMapPointCodeScale(float NewPointCodeScale, FText& OutError)
bool SetAGVMapPointCodeHeightOffset(float NewPointCodeHeightOffset, FText& OutError)
bool SetAGVMapPointCodeColor(FColor NewPointCodeColor, FText& OutError)
```

There is no map-height config. Generated height comes from each generated map actor transform. Generated map actors ignore Actor scale; resize maps through `Config.GenerateConfig` only.

## Load And Cache

```cpp
bool LoadMapJson(const FString& MapJsonPath, FCompleteMapData& OutMapData, FString& OutError)
bool RefreshMapCache(FCompleteMapData& OutMapData, FString& OutError)
void ClearMapCache(bool bClearAllCache = false)
void ClearGeneratedMaps()
```

`LoadMapJson` loads and parses JSON without spawning actors. `SpawnAGVMap` loads, parses, clears old generated map actors, and spawns new map actors from `Config.MapActorClass` at the manager transform.

## Map Queries

```cpp
bool GetLoadedMapData(FCompleteMapData& OutMapData, FString& OutError) const
bool GetMapDataByCode(int32 MapCode, FMapData& OutMapData, FText& OutError) const
AGVMapActorBase* GetGeneratedMapActorByCode(int32 MapCode, bool& bSuccess, FText& OutError) const
FString GetLoadedMapPath() const
```

Use `GetGeneratedMapActorByCode` only when a Blueprint needs direct access to the generated actor. Normal gameplay code should use the manager functions below.

## Coordinate And Point Queries

```cpp
bool GetGeneratedNodeWorldLocationByCode(
    int64 NodeCode,
    FVector& OutWorldLocation,
    FAGVMapInfo& OutMapInfo,
    FText& OutError) const

bool ConvertMapCoordinateToWorldLocation(
    int32 MapCode,
    int32 MapX,
    int32 MapY,
    FVector& OutWorldLocation,
    FText& OutError) const

bool GetGeneratedPointCodeByHitItem(
    int32 MapCode,
    int32 HitItem,
    int64& OutNodeCode,
    FText& OutError) const
```

`ConvertMapCoordinateToWorldLocation` and `GetGeneratedPointCodeByHitItem` require `MapCode` so the manager can select the matching generated map actor.

## Route Drawing

```cpp
bool DrawRouteByNodeCodesArr(
    int32 AGVId,
    const TArray<int32>& NodeCodes,
    TArray<FMapRoad>& OutRoads,
    FText& OutError)
```

Behavior:

- The manager checks generated map actors and uses the actor whose map contains the matching route.
- `AGVId` creates or reuses one route HISM component on the selected map actor.
- Empty `NodeCodes` clears that AGV route from all generated map actors.
- Repeated node arrays are ignored to avoid rebuilding the same route.
- Route segments are matched in both directions.

## JSON Field Queries

```cpp
bool GetFieldAsString(const FString& FieldPath, FString& OutValue, FString& OutError) const
bool GetFieldAsInt(const FString& FieldPath, int32& OutValue, FString& OutError) const
bool GetFieldAsFloat(const FString& FieldPath, float& OutValue, FString& OutError) const
bool GetFieldAsBool(const FString& FieldPath, bool& OutValue, FString& OutError) const
```

These read fields from the currently loaded JSON cache.

## Dispatching Integration

`AGSDispatchingActor` now references `AAGVMapManager`.

```cpp
void SetMapManager(AAGVMapManager* InMapManager)
```

When MQTT AGV data arrives, `MapId` is passed to `ConvertMapCoordinateToWorldLocation(MapId, X, Y, ...)`.
