# AGVMap 节点类型可视化区分 — 设计文档

**日期**: 2025-06-25  
**状态**: 已批准  

## 目标

根据 `FMapNode.category` 字段（1-路线节点 / 4-电梯 / 5-货位点 / 6-缓存位 / 7-充电桩），为每种类型提供独立的 Blueprint 可视化配置（Mesh / Material / Scale / Collision），每种类型使用独立 HISM 组件渲染。

## 不改动的功能（17项）

道路渲染、动态路线、坐标转换、节点查询、文件监控/解析/加载/缓存、BlueprintLibrary、地图可见性、配置同步、异步 Action、生成进度检查、JSON 字段查询、数据查询、路线查找缓存、点 Code 文本标签、Tick 调度。

## 数据结构

### 新增 `FAGVMapCategoryPointConfig`（AGVMapActorBase.h）

```cpp
USTRUCT(BlueprintType)
struct FAGVMapCategoryPointConfig
{
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TObjectPtr<UStaticMesh> Mesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TObjectPtr<UMaterialInterface> Material = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float Scale = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bEnableCollision = false;
};
```

### `FAGVMapGenerateConfig` 追加 4 个字段

- `ElevatorPoint` (category 4)
- `CargoPoint` (category 5)
- `CachePoint` (category 6)
- `ChargerPoint` (category 7)

每个字段为空时回退到路线节点默认值（Mesh→默认Mesh, Material→Mat_Point, Scale→PointScale, Collision→bEnablePointCollision）。

## 组件层

### 新增 4 个 HISM（AGVMapActorBase）

| 组件 | category | 用途 |
|------|----------|------|
| `HISM_Point`（不变） | 1 | 路线节点 |
| `HISM_Point_Elevator` | 4 | 电梯 |
| `HISM_Point_Cargo` | 5 | 货位点 |
| `HISM_Point_Cache` | 6 | 缓存位 |
| `HISM_Point_Charger` | 7 | 充电桩 |

### 辅助函数

- `GetPointHISMByCategory(int32)` — category → HISM 指针
- `IsOwnedPointHISM(HISMComponent*)` — Manager 用于匹配命中组件

### 内部状态改为 per-category

- `PendingPointTransformsByCategory` (TMap<int32, TArray<FTransform>>)
- `NextPointInstanceIndexByCategory` (TMap<int32, int32>)
- `PointCodeIndexByHISM` (TMap<HISM*, TArray<int64>>)

## 构建层（Rebuilder）

`BuildPointTransforms` 输出从单一数组改为 `TMap<int32, TArray<FTransform>>`。遍历节点时按 `Node.category` 分桶，Scale 从对应 `CategoryPointConfig` 读取（回退到 `PointScale`）。

`BuildNodeLocationMap` 不变。

## 缓存层

`FAGVMapBuiltMapTransforms` 中 `PointTransforms` / `PointCodesByInstanceIndex` 改为 per-category Map。`BuildCacheKey` 追加 category 配置摘要确保换配置后缓存失效。

## 渲染层（Renderer）

`PreparePointInstances` / `ApplyPointInstances` 增加 `TargetHISM` 参数，不再硬编码 `HISM_Point`。

## Actor 构建管线

`BuildGeneratedMapFromLoadedData` 和 `RebuildGeneratedMapFromCurrentState` 中对每个 category 独立 Prepare → 入队 → Tick 分帧写入。

`TickIncrementalInstanceBuild` 遍历所有 category 的 pending 队列按 batch 写入各自 HISM。

## HitItem → NodeCode

- Actor `GetGeneratedPointCodeByHitItem` 增加 `UPrimitiveComponent* HitComponent` 参数，通过 `PointCodeIndexByHISM` 查对应数组
- Manager 第552行比对从 `HISM_Point` 改为 `IsOwnedPointHISM()`

## 涉及文件

1. `AGVMapActorBase.h` — 结构体 + 组件声明 + 接口签名
2. `AGVMapActorBase.cpp` — 构造函数 + 管线函数实现
3. `AGVMapRebuilder.h/.cpp` — BuildPointTransforms
4. `AGVMapTransformCacheService.h/.cpp` — 缓存结构 + 缓存键
5. `AGVMapRenderer.h/.cpp` — PreparePointInstances / ApplyPointInstances
6. `AGVMapManager.cpp` — GetGeneratedPointCodeByHitItem
