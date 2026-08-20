# AGV 地图货架生成设计

## 背景与目标

根据 `GSDTToolsPlgin` 的 `AAGVMapManager` 已加载地图，在选定一个 `MapCode` 后分析地图节点分布，生成 `SmartWarehousePlatform` 的货架 Actor，并让 `USWP_ShelfController` 能够索引这些货架。

目标同时覆盖编辑器和运行时，但不在运行时新增 UI。编辑器通过生成器 Actor 的详情面板和 `CallInEditor` 函数操作；运行时由现有 UI 调用同一套 Blueprint API。`GSDTToolsPlgin` 与 `SmartWarehousePlatform` 不增加相互依赖，桥接代码放在工程 `GS_SimulationSystem` 模块中。

## 模块边界

在 `Source/GS_SimulationSystem/WarehouseMapGeneration/` 增加桥接功能：

- `AGSSDenseWarehouseShelfGenerator`：面向四向车密集库的可放置、可创建 Blueprint 子类 Actor，持有地图管理器引用、底图选择体积、多层配置、分析结果和生成货架列表。
- `AGSSCustomRegionShelfGenerator`：面向普通 AGV 的可放置、可创建 Blueprint 子类 Actor，持有地图管理器引用、区域选择体积、单层手动层数和生成货架列表。
- `FGSS_AGVMapShelfGenerationParamInfo`：放入 `GS_Struct_ActorEditorParam.h`，保存地图选择、节点筛选、方向、容差、尺寸和生成策略。
- `FGSS_AGVMapShelfRow`、`FGSS_AGVMapShelfAnalysisResult`：放入同一参数头文件，保存可人工修改的候选货架行、统计信息和告警。
- 桥接算法只依赖 `GS_AGVMapTypes.h`、`AAGVMapManager` 的公开查询函数和 SmartWarehousePlatform 的通用货架 API。SmartWarehousePlatform 新增的数据驱动列布局货架不包含 AGV 地图类型或 MapCode，两个插件仍不互相依赖。

工程模块 Build.cs 增加 `GSDTToolsPlgin` 和 `SmartWarehousePlatform` 依赖。两个插件本身不依赖工程模块或对方插件。

## Blueprint API

两个生成器提供各自的 BlueprintCallable API；编辑器操作函数同时标记 `CallInEditor`。两者共享清除、预览、分帧生成和控制器刷新核心，但详情面板只显示各自模式的参数和按钮：

- 密集模式的 `AnalyzeDenseMap`：从完全位于 SelectionVolume 内的地图中选择最小 MapCode 底图并生成分析结果。
- 自定义模式的 `AnalyzeCustomRegion`：读取单张 MapCode，在 SelectionVolume 内应用可选类别筛选并生成分析结果。
- `PreviewAnalysis` / `ClearPreview`：创建或清理临时预览组件。
- `ConfirmGenerateShelves`：使用当前可编辑的 `AnalysisRows` 创建正式货架。
- `ClearGeneratedShelves`：只删除本生成器创建的货架。
- `GetLastAnalysisResult`、`GetLastError`、`GetGeneratedShelves`：供现有运行时 UI 查询。
- `SetAnalysisRows` / `GetAnalysisRows`：允许运行时 UI 或蓝图覆盖分析结果。
- `IsGenerating`、`GetGenerationProgress`：查询分帧生成状态。

生成器包含一个 `USWP_ShelfController` 组件。生成完成后显式调用 `RefreshShelves`，避免控制器在生成器 BeginPlay 之前初始化而漏索引新货架。

## 参数与筛选

`FGSS_AGVMapShelfGenerationParamInfo` 的关键字段：

- 密集模式通过完整地图体积选择底图，不要求手填 MapCode；自定义模式使用单张 `MapCode`。
- `NodeCategoryFilter`：`TArray<int32>`，默认空数组；空数组表示不按 `FMapNode::category` 过滤。该参数只用于自定义区域模式；密集模式始终分析全部启用节点，避免轨道点因类别不同而丢失排列占位。
- 自定义模式的体积筛选始终开启；密集模式的体积只负责选底图，不参与节点筛选。
- `bRequireMesNode`：自定义区域模式是否只接受存在 `mesNodes` 的节点，默认 `false`；无元数据点会计入告警。密集模式忽略该参数，因为四向车轨道点即使没有可信 MES 行列信息也必须占用排列层。
- `ShelfDirectionMode`：`Auto`、`MapX`、`MapY`、`CustomYaw`。`MapX` 使用地图 Actor 本地 X 正方向，即 `MapActor->GetActorForwardVector()`；`MapY` 使用地图 Actor 本地 Y 的反方向，即 `MapActor->GetActorRightVector() * -1`，用于适配地图 JSON 与 UE5 坐标系手性差异。地图 Actor 旋转后，两种方向同步旋转。密集模式的 `Auto` 比较全部启用节点在 MapX、MapY 下形成的几何排质量；自定义区域模式可使用可信 MES 排列信息辅助判断。JSON 字段名不直接决定 MapX/MapY。
- `CustomYawDegrees`：自定义货架长度方向，单位为世界角度。
- `RowTolerance`：世界单位的排聚类容差。
- `ColumnGapTolerance`：手动物理中断距离；大于零时，相邻货位中心距离超过该值便中断层板和支柱。等于零时使用全图典型列间距与固定倍数自动判断。
- `SlotLength`：货位长度；小于等于零时从点间距中位数推断。
- `ShelfDepth`、`LevelHeight`、`BaseHeight`：货架深度、层高和底部高度，单位为 Unreal 世界单位，由用户提供。
- `DefaultLevelCount`：缺失 `mesNodes.Level` 时使用的层数。
- `bFillMissingColumns`、`bFillMissingLevels`：仅保留为旧 Blueprint 兼容字段；显式列布局始终保留排列层的完整列范围，多层密集库始终由地图层组决定层范围，这两个字段不再改变新算法。
- `ShelfClass`：`TSubclassOf<ASWP_ShelfBase>`，由用户选择现有货架 Blueprint 类。
- `GenerateBatchSize`：每帧生成的货架数量。
- `NodeCategoryActorClassMap`：`TMap<int32, TSubclassOf<AGSSAGVMapPointActorBase>>`，表示点类型到生成 Actor 类的映射；未映射类型仍按货架点处理。默认包含 `4 -> AGSSAGVMapElevatorActor`。

自定义模式包含一个可见的 `UBoxComponent SelectionVolume`。点先通过 `AAGVMapManager::ConvertMapCoordinateToWorldLocation` 转换到世界坐标，再判断是否在 Box 内；类别条件和体积条件取交集。密集模式的 `SelectionVolume` 检查地图完整世界包围盒，包围盒 8 个角点必须全部在体积内；选定底图后，候选集固定为该地图全部 `enable=true` 节点，不再应用体积、类别或 MES 完整性筛选。

`category == 5` 不作为硬编码规则。该字段在 `GS_AGVMapTypes.h` 中只是 `int32`；`AGVMapActorBase.cpp` 的 `GetPointHISMByCategory` 将 5 映射为货位点 HISM，样例 JSON 也使用 5 表示货位点。自定义区域模式默认不筛选类别，用户可将数组设置为 `[5]` 获得仅货位点行为；密集模式始终忽略该筛选数组。

## 分析算法

1. 从 `FMapData.nodes` 展开节点记录，保留 `NodeCode`、`category`、原始坐标、世界坐标以及每个 `mesNode` 的 `Row/Column/Level`。
2. 自定义区域模式应用类别数组和选择 Box。密集模式忽略 `NodeCategoryFilter`、`bRequireMesNode` 和节点体积筛选，保留选定底图的全部启用节点；没有候选点时返回错误，不创建 Actor。
3. 密集模式的自动方向以全点几何为准。分别使用 MapX（地图 Actor Forward）和 MapY（地图 Actor Right 反方向）投影全部启用节点，聚类垂直于候选轴的物理直线。方向评分依次比较有效直线覆盖率、每条有效直线的中位点数和中位跨度，选择能形成更少但更长、更密集货架排的轴；单点附件线不得压过覆盖主要节点的长排。地图 JSON 字段名和任一 category 的 MES Column 都不能直接决定方向。`MapX`、`MapY` 和 `CustomYaw` 人工选择始终覆盖 Auto，地图 Actor 旋转后候选轴同步旋转。
4. 密集模式按全部启用点的几何投影建立排列层。垂直长度轴方向每出现一条新的物理坐标线，只要线上至少有一个点，就必须占用一个排索引；沿长度轴方向每出现一条新的坐标线，只要全图任一排存在点，就必须占用一个列索引。任何类别和默认 `1/1/1` 元数据都不得把新线吸附覆盖到 category 5 已有行列。非标准网格中的错位物理段只有在沿长度方向前后连续且横向偏移处于允许范围时才合并为同一逻辑排，否则建立新排。MES Row/Column 只用于诊断、错位段辅助校验和层信息，不得覆盖几何拓扑。自定义区域模式继续允许可信 MES 网格辅助行列分析。
5. 沿货架长度方向对整张底图建立全局排列线索引。密集模式的索引输入是全部启用节点，MapX/MapY 使用解析出的地图 Actor 世界方向投影，自定义方向使用其 Along 投影；自定义区域模式可优先使用可信排列列元数据。每条逻辑排都使用同一套完整列索引，因此某排没有实际节点的列仍能从全局列线与该排物理线的交点取得理论坐标，后续列号不会压缩。实际节点始终保留其精确坐标；偏移排中需要补出的理论位置使用最近物理线段，并产生可人工复核的告警。
6. 同一逻辑排内的实际点即使落在两条或三条平行偏移线上，仍归入一个 `FGSS_AGVMapShelfRow`，并由一个数据驱动货架 Actor 表达。每列保存完整局部 XY 坐标，而不是使用 `SlotLength * ColumnOffset` 反推位置。
7. 排列层中的每列区分“理论位置”和“有效货位”。缺少实际货架点、映射为电梯等独立 Actor、或被显式排除的列仍保留编号和理论坐标，但标记为排除。排除行为与 `ASWP_ShelfSlotExclusionTool` 一致，不创建货位数据、货物、层板或支柱。
8. 物理结构按有效货位划分连续段。连续段内以相邻货位中心的中点作为层板边界，使非等间距货位仍连接为完整货架；遇到排除列，或相邻中心距离超过手动/自动中断阈值时结束当前物理段，不跨越空白区域拉伸层板。物理段中断只影响一个 Actor 内部的可视化结构，不拆分逻辑排或 Actor。
9. 点间距的鲁棒中位数推断 `SlotLength` 和自动中断基准；深度、层高和底部高度只使用参数值，因为地图没有这些信息。
10. 生成 `FGSS_AGVMapShelfRow`，其中包含启用状态、Actor 原点、方向、行列层参数、完整列布局、节点代码列表、警告和是否为推断值。该数组是人工确认的唯一输入，编辑器和运行时都可修改。

## 数据驱动列布局货架

SmartWarehousePlatform 新增通用 `ASWP_ShelfByColumnLayout`，派生自 `ASWP_ShelfBase`。它只描述货架列布局，不引用 AGV 地图模块。默认生成器将 `ShelfClass` 设为该类；项目可继续创建其 Blueprint 子类并配置现有层板、支柱、货物和标题资源。

插件内新增 Blueprint 可见的 `FSWP_ShelfColumnLayout`。数组中的每项显式保存列号、货位中心局部 XY、该列物理结构的左右 X 边界，以及静态排除标记。`FGSS_AGVMapShelfRow` 保存与 `StartColumn/ColumnCount` 对应的完整布局数组；数组包括仅用于 Safe 定位的排除列。Actor 原点放在整排理论布局包围盒的局部 X 最小端和 Y 中心，`GetResolvedTotalSize` 返回覆盖全部理论位置的有效包围尺寸，以兼容控制器的体积选择。

`ASWP_ShelfBase` 增加受保护的虚拟布局查询点，使货物、调试文字、孤立显示、排除体积和 Safe 定位共用同一个货位中心计算。普通等间距货架继续返回现有公式，不改变行为。`ASWP_ShelfByColumnLayout` 重写货位中心、总尺寸、静态排除和物理结构生成；静态排除与世界中的 `ASWP_ShelfSlotExclusionTool` 使用逻辑或合并。

货架标题位置增加可重写的边界查询。普通等间距货架继续使用首尾有效货位的物理边界；`ASWP_ShelfByColumnLayout` 使用当前标题层首尾实际显示货位的物理边界。端点的 Y 使用对应显示列的局部 Y，以兼容错位排。

标题牌只在标题指定层内寻找实际显示的货位。左侧从局部 X 最小端向后查找，右侧从局部 X 最大端向前查找；候选货位同时必须通过显式列布局和运行时排除状态。首尾货位被排除时，标题牌移动到最近的显示货位边界；当前层没有可显示货位时隐藏对应侧标题，不跨层借位，避免标题悬空。

排除列不进入 `SlotDataMap`，因此 `FindCargo`、`GetCargoWorldTransform` 和 `AddCargo` 返回失败。`GetCargoWorldTransformSafe` 不依赖 `SlotDataMap`，只校验行列层范围并通过布局数组取得理论坐标，因此对排除列仍能返回正确世界变换。这一行为与现有排除工具保持一致。

`FSWP_ShelfBasicInformation` 增加是否使用显式列布局的标记。控制器对普通货架保留固定间距快速定位；对显式布局货架跳过固定间距候选，遍历有效货位并调用真实 `GetCargoWorldLocation` 比较距离，避免横向错位或非等间距时选错货位。按货位编号查询仍使用现有 `SlotDataMap`，复杂度不变。

布局数组缺列、列号重复、坐标非有限值或物理边界反向时视为无效。生成器在 Spawn 前返回错误，避免产生部分结果；手工编辑的 `ASWP_ShelfByColumnLayout` 在刷新时记录告警并对缺失项使用等间距理论位置，但不会自动把显式排除项恢复为有效货位。

## 生成与生命周期

确认生成前完成所有校验：地图管理器、MapCode、已生成地图 Actor、货架类、候选行和尺寸必须有效。校验失败时返回 `false` 和 `FText`，不产生部分结果。

通过 `SpawnActorDeferred` 创建货架，设置 `RowIndex`、`StartColumn`、`ColumnCount`、`StartLevel`、`LevelCount`、Actor 位置和旋转后完成生成。对于 `ASWP_ShelfByColumnLayout` 设置完整列布局、货架深度和层高；旧 `ASWP_ShelfBySlotSize`、`ASWP_ShelfByTotalSize` 只作为人工覆盖的兼容选项，无法完整表达错位或排除列时记录告警。

货架局部 X 沿长度方向、局部 Y 沿排间方向、局部 Z 沿世界 Up。显式布局货架的 Actor 原点由整排理论包围盒确定，普通货架仍使用第一列货位中心沿长度轴反向半个货位的位置。所有生成 Actor 存入 `GeneratedShelves`，并写入生成器专属标签。重复确认默认先清理旧生成结果，手工货架不受影响。

大地图采用 Tick 分帧生成，广播进度和完成事件；编辑器生成的 Actor 标记事务并标记关卡 Dirty，运行时生成的 Actor 随生成器清理。

预览使用临时实例组件显示候选货架段边界，预览清理不触碰正式货架。预览实例与正式货架共用同一个“货架局部布局乘以 Row Actor 世界变换”的计算入口。`PreviewInstances` 的位置、旋转和缩放使用绝对世界变换，并在写入实例前强制保持单位组件变换；实例通过 `AddInstance(WorldTransform, true)` 写入世界变换。这样地图或生成器旋转、生成器非等比缩放时，世界实例不会在换算到父级局部空间时产生剪切和方向畸变。添加完成后校验组件实际实例数、实例世界包围范围和长度轴，并更新 Bounds 与渲染状态；分析成功但没有实际预览实例时返回明确中文错误，不再静默返回成功。

## 点类型映射与占位

`NodeCategoryActorClassMap` 只改变节点的生成对象，不改变节点是否参与排列层编号。没有映射的节点生成有效货位；存在映射的节点在列布局中标记为排除，并在节点世界坐标逐点生成映射 Actor。

映射值必须继承工程桥接类 `AGSSAGVMapPointActorBase`；该基类继承 `ASWP_ShelfSlotExclusionTool`，统一提供地图 Code、节点 Code、节点类型和货位排除体积。默认 `category=4` 映射到 `AGSSAGVMapElevatorActor`，该类使用可配置尺寸的 Cube 表示电梯。电梯列由显式布局静态排除，其体积仍作为运行时防护覆盖对应货架层；该点继续占用逻辑排中的列号，并可通过 `GetCargoWorldTransformSafe` 取得理论位置。

生成顺序为映射 Actor 优先、货架 Actor 随后，确保货架首次 `SWPRefresh` 时排除体积已经存在。映射 Actor 与货架都由生成器记录、分批生成并统一清理。预览结果分别显示货架物理段和映射节点。

## 错误与告警

错误包括：管理器为空、地图未加载或未生成、密集模式没有完整落入体积的地图、自定义模式 MapCode 不存在或体积没有候选点、货架类为空、尺寸无效、分析结果为空。告警包括：类别未筛选、无 `mesNodes`、行列层元数据冲突、列号缺口按连续范围保留、层数或间距为推断值、货架类不支持尺寸覆盖。

## 测试范围

- 自定义区域模式验证空类别数组、类别数组 `[5]` 和多个类别；密集模式验证这些参数及 `bRequireMesNode` 不会删除任何启用节点。
- 密集模式完整地图包围盒包含、边界和旋转 Box、部分覆盖拒绝。
- 自定义模式旋转 Box、区域内点筛选和手动层数。
- 多地图选择及地图 Actor 坐标转换。
- 同一节点多 `mesNodes` 层位、全图默认 `1/1/1`、行列层缺口和冲突。
- 一排一个显式布局 Actor，验证同一排包含一条、两条或三条平行偏移线段、非等间距以及 MapX/MapY 两种方向的货位世界位置。
- 完整第一排 `1-9` 与物理中断第二排 `1-2、7-9`：第二排仍保留 `ColumnCount=9`，普通查询 `3-6` 失败，`GetCargoWorldTransformSafe` 返回排列层理论位置，物理结构只显示 `1-2` 与 `7-9`。
- 相邻有效点距离超过中断阈值时不拉伸层板；阈值以内的非等间距点使用中点边界连续连接。
- 空映射、默认 `category=4` 电梯映射、映射点位于排首/排中/排尾及跨多层货架排除。
- `ASWP_ShelfBySlotSize` 和 `ASWP_ShelfByTotalSize` 的既有货位、货物、高亮、标题和控制器查询回归。
- 显式布局缺列、重复列、NaN 坐标和反向物理边界校验。
- 密集模式自动方向分别评估全点 MapX/MapY 几何线，异常单点线不得压过覆盖主要节点的长排。使用 `FSGTMap.json` Code=1 的全部 475 个节点回归时必须自动选择 MapX；MapX/MapY/CustomYaw 覆盖后，地图 Actor 旋转时货架同步旋转。
- Code=1 的 category 1/4/5/6/7 全部参与几何排列层。验证全部横向和长度方向占位线均被保留，新线不会吸附到 category 5 的 MES 索引，第 8 和第 12 排列线不得侵入相邻货架。
- 自定义区域模式使用 MES Row/Column 分别沿货架长度方向的两种样例，验证方向切换时可交换排列含义；密集模式验证相同元数据不能覆盖全点几何拓扑。
- 非等比缩放并旋转生成器 Actor 后，MapX/MapY 预览实例与正式货架的世界位置、Yaw、长度方向和世界包围范围仍一致；手动 MapX 使用 Code=1 结构验证预览实例非空且位于地图范围内。组件实际实例数大于零才算预览成功，零预览实例必须返回失败和错误信息。
- 显式布局首尾有效、首尾排除、首尾横向错位和指定层全部排除时，标题牌分别位于当前层最近显示货位的外边界或隐藏；普通货架标题位置保持不变。
- 重复确认、清理标签、手工货架保留。
- 大批量分帧生成进度和控制器刷新。
- 使用 `TestMap.json`、`Map.json`、`TWYWMap.json` 做解析回归。

## 注释约定

新增 USTRUCT、UPROPERTY、UFUNCTION 以及关键聚类/坐标转换分支全部使用中文注释，说明数据来源、单位、默认行为和人工覆盖优先级。

## 多层仓库地图对齐迭代

同一仓库的地图按 `FGSS_AGVMapWarehouseLayerGroup` 显式配置：`Layers[0]` 是最低层底图，后续元素按从低到高排列。密集生成器确认底图后会自动将其插入或移动到对应组的首位，再对组内其它地图 Actor 执行对齐。

默认 XY 对齐不使用整张地图包围盒中心，而是收集所有启用节点做鲁棒点云配准：枚举候选点对的位移、按空间量化投票选择最大内点集，再用内点位移中位数精修。额外通道和道路没有足够重复点时不会主导结果。每层可配置手动 XY 修正或直接覆盖自动偏移；层间 Z 使用统一间距，并允许逐层覆盖。

生成器新增 `AlignConfiguredMapLayers` 运行时/编辑器 API，以及无输出参数的 `CallInEditor` 包装函数。详情面板中的生成器函数和字段使用叶子分类名 `AGV货架生成`，由 Blueprint 的 `GSS` 类别前缀统一显示，避免出现 `GSS|GSS|AGV货架生成`。

## 密集库与自定义区域拆分

货架生成拆分为两个独立 Actor，二者只共享工程模块中的纯 C++ 行线分析、预览实例和分帧生成核心，不让两个插件互相依赖：

- `AGSSDenseWarehouseShelfGenerator`（密集仓库货架生成器）：面向四向车密集库。其 `SelectionVolume` 只负责选择底图，不参与点筛选。生成器检查已生成地图的完整世界包围盒，只有包围盒的 8 个角点全部位于选择 Box 内的地图才是候选，并选择候选中 `MapCode` 最小的一张作为底图。底图再匹配配置的多层仓库组，执行层对齐和整图货架生成。密集模式始终使用底图全部启用节点建立几何拓扑，忽略 `NodeCategoryFilter` 与 `bRequireMesNode`；节点类型映射只决定生成货架货位还是独立 Actor，不影响排列占位。
- `AGSSCustomRegionShelfGenerator`（自定义区域货架生成器）：面向普通 AGV 单层地图。其 `SelectionVolume` 必须覆盖需要生成的区域，节点通过体积和可选 `NodeCategoryFilter` 取交集，层数由用户手动设置，不执行多层地图对齐。

两种模式均区分排列层与物理层：每个逻辑排生成一个显式列布局货架 Actor；同一排出现两条或三条平行偏移线时，通过每列局部 XY 表达，不再拆 Actor。排列层保留完整列号和理论位置，物理层只为有效货位生成结构；缺失点、映射点和排除工具不会压缩后续列号。长度方向的大间隔会在同一 Actor 内切断物理结构。密集模式始终按全点几何投影建立排列线；自定义区域模式在可信元数据不足时使用几何投影并记录告警。

密集库新增 `StartRow`、`StartColumn`、`StartLevel`：行线按稳定的 Across 投影排序，编号为 `StartRow + 行序`；每条行线的第一列使用同一个 `StartColumn`，`ColumnCount` 使用该行列号范围；`LevelCount` 使用仓库层组地图数量，第一层为 `StartLevel`。自定义区域使用同样的行线算法，但 `StartRow`、`StartColumn`、`StartLevel`、`LevelCount` 全部由用户手动配置。

效率约束：地图选择阶段先使用已缓存的地图 Actor 包围盒，避免逐点测试；货位点对齐阶段每张地图只收集一次点云并缓存；行线聚类使用投影排序和线性扫描，不在每个候选点上重复扫描全图；正式货架继续按批次 Tick 生成并复用现有货架控制器刷新机制。

两个新 Actor 的 `.h` 文件提供中文使用说明，描述编辑器按钮顺序、运行时 Blueprint API、体积语义、编号规则、单位和失败条件。
