# 密集库作用范围 Cube 颜色同步设计

## 目标

让密集库生成器的 `ScopeVolumeCube` 使用材质参数 `Color` 显示与作用范围边框线一致的状态颜色，同时保持材质为空时隐藏 Cube 的现有行为。

## 范围

- 仅修改 `AGSSDenseWarehouseShelfGenerator` 的作用范围 Cube 可视化逻辑。
- 不改变真实货架、预览货架、排列层覆盖图或逻辑库位的位置和计算。
- 不增加新的蓝图配置项；颜色直接复用已有边框线颜色配置。

## 设计

`ScopeVolumeCube` 使用运行时创建的 `UMaterialInstanceDynamic`，父材质为用户配置的 `ScopeVolumeMaterial`。动态材质实例由生成器缓存，避免每次同步体积时重复创建，并通过材质参数名 `Color` 设置颜色。

颜色状态与 `SelectionVolume` 边框线保持同一判断：

- 未完成有效密集库底图分析时使用 `DenseWarehouseDefaultOutlineColor`。
- 完成有效密集库底图分析后使用 `DenseWarehouseAnalyzedOutlineColor`。

`SyncScopeVolumeCube` 在现有体积、材质和边框状态同步流程中同时更新动态材质。材质为空或 Cube 没有静态网格时继续隐藏 Cube；材质不包含 `Color` 参数时不报错，保留材质原有输出。

## 生命周期与刷新

- `ScopeVolumeMaterial` 改变时丢弃旧动态实例并从新材质创建。
- 生成器初始化、属性变化、底图分析状态变化和体积同步时调用同一同步函数。
- 动态材质实例设置为生成器的瞬态对象，随生成器生命周期释放，不写回材质资产。

## 验证

1. 编译 `SmartAGVPlatform` 和项目编辑器目标。
2. 批量编译蓝图，确认密集库生成器蓝图无新增错误。
3. 检查材质为空时 Cube 仍隐藏。
4. 使用带 `Color` 参数的材质实例验证未分析/已分析两种颜色与边框线一致。
5. 使用不带 `Color` 参数的材质验证不崩溃且保持原材质效果。
