# AGVMap 节点类型可视化区分 — 实现计划

> **For Hermes:** 逐个任务执行，每完成一个验证编译。

**目标:** 拆分现有单一 HISM_Point 渲染管线为 5 个 per-category HISM 组件，支持 Blueprint 独立配置。

**涉及文件:** AGVMapActorBase.h/.cpp, AGVMapRebuilder.h/.cpp, AGVMapTransformCacheService.h/.cpp, AGVMapRenderer.h/.cpp, AGVMapManager.cpp

---

### Task 1: 新增 `FAGVMapCategoryPointConfig` + 更新 `FAGVMapGenerateConfig`

**文件:** `Public/AGVMapActorBase.h`

在 `FAGVMapGenerateConfig` 之前插入新结构体，在 `FAGVMapGenerateConfig` 末尾追加 4 个字段。

```cpp
// 在 FAGVMapGenerateConfig 之前插入：
USTRUCT(BlueprintType)
struct FAGVMapCategoryPointConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
    TObjectPtr<UStaticMesh> Mesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
    TObjectPtr<UMaterialInterface> Material = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
    float Scale = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap")
    bool bEnableCollision = false;
};
```

在 `FAGVMapGenerateConfig` 末尾（`PointCodeColor` 之后，`};` 之前）追加：

```cpp
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
    FAGVMapCategoryPointConfig ElevatorPoint;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
    FAGVMapCategoryPointConfig CargoPoint;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
    FAGVMapCategoryPointConfig CachePoint;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GSDT Tools|AGVMap|CategoryPoints")
    FAGVMapCategoryPointConfig ChargerPoint;
```

---

### Task 2: 新增 4 个 HISM 组件声明 + 辅助函数

**文件:** `Public/AGVMapActorBase.h`

在 `HISM_Road` 之后追加 4 个 HISM 声明：

```cpp
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Elevator;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Cargo;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Cache;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "GSDT Tools|AGVMap", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> HISM_Point_Charger;
```

在 public 区域添加：

```cpp
    static UHierarchicalInstancedStaticMeshComponent* GetPointHISMByCategory(AGVMapActorBase* Actor, int32 Category);
    bool IsOwnedPointHISM(const UHierarchicalInstancedStaticMeshComponent* Component) const;
    const FAGVMapCategoryPointConfig& GetCategoryPointConfig(int32 Category) const;
```

修改 `GetGeneratedPointCodeByHitItem` 签名（添加 HitComponent 参数）：

```cpp
    bool GetGeneratedPointCodeByHitItem(UPrimitiveComponent* HitComponent, int32 HitItem, int64& OutNodeCode, FText& OutError) const;
```

---

### Task 3: 更新内部状态变量

**文件:** `Public/AGVMapActorBase.h`

替换：

```cpp
    // 删除：
    // TArray<int64> GeneratedPointCodeByInstanceIndex;
    
    // 新增：
    TMap<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>, TArray<int64>> PointCodeIndexByHISM;
```

替换 pending 队列（private 区域）：

```cpp
    // 删除：
    // TArray<FTransform> PendingPointInstanceTransforms;
    // int32 NextPointInstanceIndex = 0;
    
    // 新增：
    TMap<int32, TArray<FTransform>> PendingPointTransformsByCategory;
    TMap<int32, int32> NextPointInstanceIndexByCategory;
```

---

### Task 4: 实现构造函数

**文件:** `Private/AGVMapActorBase.cpp`

在构造函数中 `HISM_Road` 创建之后，追加 4 个 HISM 的 `CreateDefaultSubobject`：

```cpp
    HISM_Point_Elevator = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Elevator"));
    HISM_Point_Elevator->SetupAttachment(DefaultSceneRoot);
    HISM_Point_Elevator->SetMobility(EComponentMobility::Movable);
    HISM_Point_Elevator->SetUsingAbsoluteScale(true);
    HISM_Point_Elevator->SetVisibility(false);
    if (PointMeshFinder.Succeeded())
    {
        HISM_Point_Elevator->SetStaticMesh(PointMeshFinder.Object);
    }

    HISM_Point_Cargo = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Cargo"));
    HISM_Point_Cargo->SetupAttachment(DefaultSceneRoot);
    HISM_Point_Cargo->SetMobility(EComponentMobility::Movable);
    HISM_Point_Cargo->SetUsingAbsoluteScale(true);
    HISM_Point_Cargo->SetVisibility(false);
    if (PointMeshFinder.Succeeded())
    {
        HISM_Point_Cargo->SetStaticMesh(PointMeshFinder.Object);
    }

    HISM_Point_Cache = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Cache"));
    HISM_Point_Cache->SetupAttachment(DefaultSceneRoot);
    HISM_Point_Cache->SetMobility(EComponentMobility::Movable);
    HISM_Point_Cache->SetUsingAbsoluteScale(true);
    HISM_Point_Cache->SetVisibility(false);
    if (PointMeshFinder.Succeeded())
    {
        HISM_Point_Cache->SetStaticMesh(PointMeshFinder.Object);
    }

    HISM_Point_Charger = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("HISM_Point_Charger"));
    HISM_Point_Charger->SetupAttachment(DefaultSceneRoot);
    HISM_Point_Charger->SetMobility(EComponentMobility::Movable);
    HISM_Point_Charger->SetUsingAbsoluteScale(true);
    HISM_Point_Charger->SetVisibility(false);
    if (PointMeshFinder.Succeeded())
    {
        HISM_Point_Charger->SetStaticMesh(PointMeshFinder.Object);
    }
```

---

### Task 5: 实现辅助函数

**文件:** `Private/AGVMapActorBase.cpp`

在文件末尾追加：

```cpp
UHierarchicalInstancedStaticMeshComponent* AGVMapActorBase::GetPointHISMByCategory(AGVMapActorBase* Actor, int32 Category)
{
    if (!Actor) return nullptr;
    switch (Category)
    {
        case 1:  return Actor->HISM_Point.Get();
        case 4:  return Actor->HISM_Point_Elevator.Get();
        case 5:  return Actor->HISM_Point_Cargo.Get();
        case 6:  return Actor->HISM_Point_Cache.Get();
        case 7:  return Actor->HISM_Point_Charger.Get();
        default: return nullptr;
    }
}

bool AGVMapActorBase::IsOwnedPointHISM(const UHierarchicalInstancedStaticMeshComponent* Component) const
{
    return Component == HISM_Point.Get()
        || Component == HISM_Point_Elevator.Get()
        || Component == HISM_Point_Cargo.Get()
        || Component == HISM_Point_Cache.Get()
        || Component == HISM_Point_Charger.Get();
}

const FAGVMapCategoryPointConfig& AGVMapActorBase::GetCategoryPointConfig(int32 Category) const
{
    switch (Category)
    {
        case 4:  return GenerateConfig.ElevatorPoint;
        case 5:  return GenerateConfig.CargoPoint;
        case 6:  return GenerateConfig.CachePoint;
        case 7:  return GenerateConfig.ChargerPoint;
        default: break;
    }
    // 路线节点没有独立 config，返回一个 static 空配置触发回退
    static const FAGVMapCategoryPointConfig DefaultConfig;
    return DefaultConfig;
}
```

---

### Task 6: 修改 `BuildPointTransforms` 签名和实现

**文件:** `Public/AGVMapRebuilder.h`

将 `BuildPointTransforms` 签名改为：

```cpp
    static bool BuildPointTransforms(
        const FCompleteMapData& MapData,
        const TArray<int32>& AllowedMapCodes,
        float ScaleX,
        float ScaleY,
        const FAGVMapGenerateConfig& GenerateConfig,
        const FAGVMapCoordinateSystem& CoordinateSystem,
        TMap<int32, TArray<FTransform>>& OutTransformsByCategory,
        TMap<int32, TArray<int64>>& OutPointCodesByCategory,
        FString& OutError);
```

**文件:** `Private/AGVMapRebuilder.cpp`

改为按 category 分桶：

```cpp
bool FAGVMapRebuilder::BuildPointTransforms(
    const FCompleteMapData& MapData,
    const TArray<int32>& AllowedMapCodes,
    float ScaleX,
    float ScaleY,
    const FAGVMapGenerateConfig& GenerateConfig,
    const FAGVMapCoordinateSystem& CoordinateSystem,
    TMap<int32, TArray<FTransform>>& OutTransformsByCategory,
    TMap<int32, TArray<int64>>& OutPointCodesByCategory,
    FString& OutError)
{
    OutTransformsByCategory.Reset();
    OutPointCodesByCategory.Reset();

    // 收集选中的 maps，预计算总节点数
    TArray<const FMapData*> SelectedMaps;
    for (const FMapData& Map : MapData.maps)
    {
        if (ShouldBuildMap(Map.code, AllowedMapCodes))
            SelectedMaps.Add(&Map);
    }

    if (SelectedMaps.IsEmpty())
    {
        OutError = TEXT("No maps matched the configured MapCode list.");
        return false;
    }

    int32 TotalNodes = 0;
    for (const FMapData* Map : SelectedMaps)
        TotalNodes += Map->nodes.Num();

    if (TotalNodes <= 0)
    {
        OutError = TEXT("Matched maps do not contain any nodes.");
        return false;
    }

    // 按 category 分桶
    for (const FMapData* Map : SelectedMaps)
    {
        for (const FMapNode& Node : Map->nodes)
        {
            const int32 Category = Node.category;
            const FVector Location = BuildMapLocation(Node.x, Node.y, ScaleX, ScaleY, CoordinateSystem);

            float CategoryScale = GenerateConfig.PointScale;
            switch (Category)
            {
                case 4: CategoryScale = GenerateConfig.ElevatorPoint.Scale > 0.0f ? GenerateConfig.ElevatorPoint.Scale : GenerateConfig.PointScale; break;
                case 5: CategoryScale = GenerateConfig.CargoPoint.Scale    > 0.0f ? GenerateConfig.CargoPoint.Scale    : GenerateConfig.PointScale; break;
                case 6: CategoryScale = GenerateConfig.CachePoint.Scale    > 0.0f ? GenerateConfig.CachePoint.Scale    : GenerateConfig.PointScale; break;
                case 7: CategoryScale = GenerateConfig.ChargerPoint.Scale  > 0.0f ? GenerateConfig.ChargerPoint.Scale  : GenerateConfig.PointScale; break;
                default: break;
            }

            OutTransformsByCategory.FindOrAdd(Category).Add(FTransform(FRotator::ZeroRotator, Location, FVector(CategoryScale)));
            OutPointCodesByCategory.FindOrAdd(Category).Add(Node.code);
        }
    }

    return true;
}
```

---

### Task 7: 更新 `FAGVMapBuiltMapTransforms`

**文件:** `Public/AGVMapTransformCacheService.h`

```cpp
    // 替换：
    // TArray<FTransform> PointTransforms;
    // TArray<int64> PointCodesByInstanceIndex;

    // 为：
    TMap<int32, TArray<FTransform>> PointTransformsByCategory;
    TMap<int32, TArray<int64>> PointCodesByCategory;
```

---

### Task 8: 更新 `GetOrBuildTransforms` + `BuildCacheKey`

**文件:** `Private/AGVMapTransformCacheService.cpp`

修改 `BuildTransformBounds` 聚合所有 category：

```cpp
    FBox BuildTransformBounds(const TMap<int32, TArray<FTransform>>& PointTransformsByCategory, const TArray<FTransform>& RoadTransforms)
    {
        FBox Bounds(ForceInit);
        for (const auto& Pair : PointTransformsByCategory)
        {
            for (const FTransform& Transform : Pair.Value)
                Bounds += Transform.GetLocation();
        }
        for (const FTransform& Transform : RoadTransforms)
            Bounds += Transform.GetLocation();
        return Bounds;
    }
```

修改 `BuildCacheKey`，追加 category 配置摘要：

在 return 语句中追加：
```cpp
    TEXT("|cfg=elv_s%.1f_m%d_c%d_cgo_s%.1f_m%d_c%d_cch_s%.1f_m%d_c%d_chg_s%.1f_m%d_c%d"),
    GenerateConfig.ElevatorPoint.Scale, GenerateConfig.ElevatorPoint.Material != nullptr, GenerateConfig.ElevatorPoint.bEnableCollision,
    GenerateConfig.CargoPoint.Scale, GenerateConfig.CargoPoint.Material != nullptr, GenerateConfig.CargoPoint.bEnableCollision,
    GenerateConfig.CachePoint.Scale, GenerateConfig.CachePoint.Material != nullptr, GenerateConfig.CachePoint.bEnableCollision,
    GenerateConfig.ChargerPoint.Scale, GenerateConfig.ChargerPoint.Material != nullptr, GenerateConfig.ChargerPoint.bEnableCollision
```

修改 `GetOrBuildTransforms` 中的调用：

```cpp
    // 原来：
    // NewTransforms->PointTransforms
    // NewTransforms->PointCodesByInstanceIndex

    // 改为：
    // NewTransforms->PointTransformsByCategory
    // NewTransforms->PointCodesByCategory

    // BuildTransformBounds 调用也更新
    NewTransforms->Bounds = BuildTransformBounds(NewTransforms->PointTransformsByCategory, NewTransforms->RoadTransforms);
```

同时在缓存命中路径中把 `(*CachedTransforms)->PointTransforms` 的引用也更新为 `PointTransformsByCategory`。

---

### Task 9: 更新 Renderer

**文件:** `Public/AGVMapRenderer.h`

```cpp
    static bool ApplyPointInstances(
        UHierarchicalInstancedStaticMeshComponent* TargetHISM,
        const TArray<FTransform>& InstanceTransforms,
        UMaterialInterface* PointMaterial,
        int32& OutSpawnedCount,
        FString& OutError);

    static bool PreparePointInstances(
        UHierarchicalInstancedStaticMeshComponent* TargetHISM,
        UMaterialInterface* PointMaterial,
        bool bEnablePointCollision,
        FString& OutError);
```

**文件:** `Private/AGVMapRenderer.cpp`

```cpp
bool FAGVMapRenderer::ApplyPointInstances(
    UHierarchicalInstancedStaticMeshComponent* TargetHISM,
    const TArray<FTransform>& InstanceTransforms,
    UMaterialInterface* PointMaterial,
    int32& OutSpawnedCount,
    FString& OutError)
{
    if (!PreparePointInstances(TargetHISM, PointMaterial, true, OutError))
        return false;

    TargetHISM->AddInstances(InstanceTransforms, false, true, false);
    OutSpawnedCount = InstanceTransforms.Num();
    return true;
}

bool FAGVMapRenderer::PreparePointInstances(
    UHierarchicalInstancedStaticMeshComponent* TargetHISM,
    UMaterialInterface* PointMaterial,
    bool bEnablePointCollision,
    FString& OutError)
{
    return PrepareHISMComponent(
        TargetHISM,
        PointMaterial,
        TEXT("HISM_Point"),
        bEnablePointCollision ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision,
        OutError);
}
```

---

### Task 10: 更新 `BuildGeneratedMapFromLoadedData`

**文件:** `Private/AGVMapActorBase.cpp`

修改函数中 `BuildPointTransforms` 调用（约第585行开始的段落），传入 `GenerateConfig`:

```cpp
    if (!FAGVMapTransformCacheService::GetOrBuildTransforms(
            LoadedMapPath,
            LoadedMapData,
            GenerateConfig,
            GeneratedMapCodes,
            CoordinateSystem,
            BuiltTransforms,
            bTransformCacheHit,
            BuildError))
    { ... }
```

然后在 ApplyGeneratedMapState 之后、准备 HISM 之前，改为遍历所有 category：

```cpp
    ApplyGeneratedMapState(
        BuiltTransforms->NodeWorldLocationByCode,
        BuiltTransforms->PointCodesByCategory,
        BuiltTransforms->CoordinateSystem,
        BuiltTransforms->MapCodes);

    // 准备道路 HISM (不变)
    if (!FAGVMapRenderer::PrepareRoadInstances(this, GenerateConfig.Mat_Road, BuildError))
    { ... }

    // 遍历所有 category，各自准备 HISM
    const int32 AllCategories[] = {1, 4, 5, 6, 7};
    PendingPointTransformsByCategory.Reset();
    NextPointInstanceIndexByCategory.Reset();
    TotalPendingInstanceCount = 0;
    SpawnedPendingInstanceCount = 0;

    for (int32 Cat : AllCategories)
    {
        UHierarchicalInstancedStaticMeshComponent* TargetHISM = GetPointHISMByCategory(this, Cat);
        if (!TargetHISM) continue;

        TArray<FTransform>* CatTransforms = BuiltTransforms->PointTransformsByCategory.Find(Cat);
        if (!CatTransforms || CatTransforms->IsEmpty())
        {
            TargetHISM->SetVisibility(false);
            continue;
        }

        const FAGVMapCategoryPointConfig& CatConfig = GetCategoryPointConfig(Cat);
        UMaterialInterface* Mat = CatConfig.Material ? CatConfig.Material.Get() : GenerateConfig.Mat_Point;
        bool bCollision = CatConfig.Scale > 0.0f ? CatConfig.bEnableCollision : GenerateConfig.bEnablePointCollision;

        FAGVMapRenderer::PreparePointInstances(TargetHISM, Mat, bCollision, BuildError);
        TargetHISM->SetVisibility(true);

        PendingPointTransformsByCategory.Add(Cat, *CatTransforms);
        NextPointInstanceIndexByCategory.Add(Cat, 0);
        TotalPendingInstanceCount += CatTransforms->Num();
    }

    PendingRoadInstanceTransforms = BuiltTransforms->RoadTransforms;
    TotalPendingInstanceCount += PendingRoadInstanceTransforms.Num();
    NextPointInstanceIndex = 0;
    NextRoadInstanceIndex = 0;
    bIncrementalInstanceBuildActive = TotalPendingInstanceCount > 0;
```

---

### Task 11: 更新 `RebuildGeneratedMapFromCurrentState`

**文件:** `Private/AGVMapActorBase.cpp`

同样的改造模式——调用新的 `BuildPointTransforms` 签名，然后按 category 调用 `ApplyPointInstances`：

```cpp
    TMap<int32, TArray<FTransform>> PointTransformsByCategory;
    TMap<int32, TArray<int64>> PointCodesByCategory;
    if (!FAGVMapRebuilder::BuildPointTransforms(
            LoadedMapData, RebuildMapCodes,
            GenerateConfig.ScaleX, GenerateConfig.ScaleY,
            GenerateConfig,
            CoordinateSystem,
            PointTransformsByCategory, PointCodesByCategory, RebuildError))
    { ... }

    // ... BuildNodeLocationMap 不变 ...
    // ... BuildRoadTransforms 不变 ...

    int32 TotalSpawnedPointCount = 0;
    const int32 AllCategories[] = {1, 4, 5, 6, 7};
    for (int32 Cat : AllCategories)
    {
        UHierarchicalInstancedStaticMeshComponent* TargetHISM = GetPointHISMByCategory(this, Cat);
        if (!TargetHISM) continue;

        TArray<FTransform>* CatTransforms = PointTransformsByCategory.Find(Cat);
        if (!CatTransforms || CatTransforms->IsEmpty())
        {
            TargetHISM->ClearInstances();
            TargetHISM->SetVisibility(false);
            continue;
        }

        const FAGVMapCategoryPointConfig& CatConfig = GetCategoryPointConfig(Cat);
        UMaterialInterface* Mat = CatConfig.Material ? CatConfig.Material.Get() : GenerateConfig.Mat_Point;

        int32 SpawnedCount = 0;
        FAGVMapRenderer::ApplyPointInstances(TargetHISM, *CatTransforms, Mat, SpawnedCount, RebuildError);
        TargetHISM->SetVisibility(true);
        TotalSpawnedPointCount += SpawnedCount;
    }

    // 道路不变
    FAGVMapRenderer::ApplyRoadInstances(this, RoadTransforms, GenerateConfig.Mat_Road, SpawnedRoadCount, RebuildError);

    ApplyGeneratedMapState(PointLocationByCode, PointCodesByCategory, CoordinateSystem, RebuildMapCodes);
```

---

### Task 12: 更新 `TickIncrementalInstanceBuild`

**文件:** `Private/AGVMapActorBase.cpp`

改为遍历 per-category 队列：

```cpp
void AGVMapActorBase::TickIncrementalInstanceBuild()
{
    if (!bIncrementalInstanceBuildActive) return;

    int32 RemainingBatch = CurrentHISMInstanceBatchSize;

    // 遍历所有 category
    const int32 AllCategories[] = {1, 4, 5, 6, 7};
    for (int32 Cat : AllCategories)
    {
        if (RemainingBatch <= 0) break;

        UHierarchicalInstancedStaticMeshComponent* TargetHISM = GetPointHISMByCategory(this, Cat);
        TArray<FTransform>* Pending = PendingPointTransformsByCategory.Find(Cat);
        int32* NextIdx = NextPointInstanceIndexByCategory.Find(Cat);
        if (!TargetHISM || !Pending || !NextIdx) continue;
        if (*NextIdx >= Pending->Num()) continue;

        const int32 AddCount = FMath::Min(RemainingBatch, Pending->Num() - *NextIdx);
        TArray<FTransform> Batch;
        Batch.Reserve(AddCount);
        for (int32 i = 0; i < AddCount; ++i)
            Batch.Add((*Pending)[*NextIdx + i]);

        TargetHISM->AddInstances(Batch, false, true, false);
        *NextIdx += AddCount;
        SpawnedPendingInstanceCount += AddCount;
        RemainingBatch -= AddCount;
    }

    // 道路写入不变
    ...

    // 完成判断
    bool bAllPointsDone = true;
    for (int32 Cat : AllCategories)
    {
        TArray<FTransform>* Pending = PendingPointTransformsByCategory.Find(Cat);
        int32* NextIdx = NextPointInstanceIndexByCategory.Find(Cat);
        if (Pending && NextIdx && *NextIdx < Pending->Num())
        {
            bAllPointsDone = false;
            break;
        }
    }

    if (bAllPointsDone && NextRoadInstanceIndex >= PendingRoadInstanceTransforms.Num())
    {
        bIncrementalInstanceBuildActive = false;
        PendingPointTransformsByCategory.Reset();
        NextPointInstanceIndexByCategory.Reset();
        PendingRoadInstanceTransforms.Reset();
        StartPointCodeLabelBuild();
    }
}
```

---

### Task 13: 更新 `ApplyGeneratedMapState`

**文件:** `Private/AGVMapActorBase.cpp`

```cpp
void AGVMapActorBase::ApplyGeneratedMapState(
    const TMap<int64, FVector>& InNodeWorldLocationByCode,
    const TMap<int32, TArray<int64>>& InPointCodesByCategory,
    const FAGVMapCoordinateSystem& InCoordinateSystem,
    const TArray<int32>& InGeneratedMapCodes)
{
    GeneratedNodeWorldLocationByCode = InNodeWorldLocationByCode;
    GeneratedCoordinateSystem = InCoordinateSystem;
    GeneratedMapCodes = InGeneratedMapCodes;

    // 按 category → HISM 写入 PointCodeIndexByHISM
    PointCodeIndexByHISM.Reset();
    for (const auto& Pair : InPointCodesByCategory)
    {
        if (UHierarchicalInstancedStaticMeshComponent* HISM = GetPointHISMByCategory(this, Pair.Key))
            PointCodeIndexByHISM.Add(HISM, Pair.Value);
    }

    RebuildRouteLookupCaches();
    DestroyAllRouteComponents();
    ClearPointCodeLabels();
}
```

同步修改头文件签名。

---

### Task 14: 更新 `GetGeneratedPointCodeByHitItem`

**文件:** `Private/AGVMapActorBase.cpp`

```cpp
bool AGVMapActorBase::GetGeneratedPointCodeByHitItem(UPrimitiveComponent* HitComponent, int32 HitItem, int64& OutNodeCode, FText& OutError) const
{
    OutNodeCode = 0;

    const UHierarchicalInstancedStaticMeshComponent* HitHISM = Cast<UHierarchicalInstancedStaticMeshComponent>(HitComponent);
    if (!HitHISM)
    {
        OutError = FText::FromString(TEXT("Hit component is not a HISM component."));
        return false;
    }

    const TArray<int64>* CodeArray = PointCodeIndexByHISM.Find(HitHISM);
    if (!CodeArray)
    {
        OutError = FText::FromString(TEXT("Hit HISM component does not have a point code index."));
        return false;
    }

    if (!CodeArray->IsValidIndex(HitItem))
    {
        OutError = FText::FromString(FString::Printf(TEXT("HitItem %d is out of range for this HISM component."), HitItem));
        return false;
    }

    OutNodeCode = (*CodeArray)[HitItem];
    OutError = FText::GetEmpty();
    return true;
}
```

---

### Task 15: 更新 `CreatePointCodeLabelComponent`

**文件:** `Private/AGVMapActorBase.cpp` 第1091行

原来从 `HISM_Point` 读 mesh，改为从第一个有效 HISM 读：

```cpp
    // 原来的第1091行：
    // TextComponent->SetWorldSize(CalculatePointCodeWorldSize(CodeText.Len(), GenerateConfig.PointScale, GenerateConfig.PointCodeScale, HISM_Point ? HISM_Point->GetStaticMesh() : nullptr));

    // 改为：
    UStaticMesh* CodeSizeMesh = nullptr;
    if (HISM_Point && HISM_Point->GetStaticMesh())
        CodeSizeMesh = HISM_Point->GetStaticMesh();
    TextComponent->SetWorldSize(CalculatePointCodeWorldSize(CodeText.Len(), GenerateConfig.PointScale, GenerateConfig.PointCodeScale, CodeSizeMesh));
```

---

### Task 16: 更新 Manager `GetGeneratedPointCodeByHitItem`

**文件:** `Private/AGVMapManager.cpp` 第549-569行

```cpp
    for (const TPair<int32, TObjectPtr<AGVMapActorBase>>& MapPair : GeneratedMapActorsByCode)
    {
        AGVMapActorBase* MapActor = MapPair.Value.Get();
        if (!MapActor || !MapActor->IsOwnedPointHISM(HitHISMComponent))  // 改为 IsOwnedPointHISM
        {
            continue;
        }

        if (!MapActor->GetGeneratedPointCodeByHitItem(HitComponent, HitItem, OutNodeCode, OutError))  // 传入 HitComponent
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
```

---

## 验证

在 UE 编辑器中编译项目，确认无编译错误后：
1. 打开包含 `AAGVMapManager` 的关卡
2. 在 Details 面板展开 `Config → GenerateConfig → CategoryPoints`
3. 为 4 种类型分别设置不同的 Material/Mesh/Scale
4. 调用 `SpawnAGVMap`，确认各类型节点以不同外观渲染
5. 射线点击不同类型的节点，确认 `GetGeneratedPointCodeByHitItem` 正确返回 NodeCode
