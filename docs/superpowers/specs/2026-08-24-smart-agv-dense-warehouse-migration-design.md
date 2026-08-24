# SmartAGVPlatform 密集库迁移设计

## 目标

将 AGV 地图驱动的密集库货架生成能力从游戏主模块迁移到现有的
`SmartAGVPlatform` 插件，避免 `SmartWarehousePlatform` 依赖
`GSDTToolsPlgin`，同时保持现有蓝图和关卡资产可加载。

## 模块边界

```text
SmartWarehousePlatform <- SmartAGVPlatform -> GSDTToolsPlgin
```

- `SmartWarehousePlatform` 只保留货架、货架控制器及通用仓储能力。
- `GSDTToolsPlgin` 继续拥有 AGV 地图加载、地图 Actor 和编辑器地图管理能力。
- `SmartAGVPlatform` 同时依赖二者，拥有 AGV 地图货架分析、密集库与自定义区域生成器、
  映射点显示 Actor 及其自动化测试。

## 迁移范围

从 `Source/GS_SimulationSystem/WarehouseMapGeneration` 移动以下类到
`Plugins/SmartAGVPlatform/Source/SmartAGVPlatform/WarehouseMapGeneration`：

- `AGSSMapShelfGeneratorBase`
- `AGSSDenseWarehouseShelfGenerator`
- `AGSSCustomRegionShelfGenerator`
- `AGSSAGVMapPointActorBase`
- `AGSSAGVMapElevatorActor`
- `GSS_MapShelfGeneratorTests`
- 仅供以上生成器使用的 AGV 货架结构与枚举

这些类型的导出宏统一变为 `SMARTAGVPLATFORM_API`。生成器的公开属性依赖的
`FGSS_AGVMap...` 结构与三项 `EGSS_AGV...` 枚举也必须迁入同一模块；否则插件将
反向依赖游戏主模块并形成循环依赖。新生成参数结构保留 `PropertyNameMap` 字段，
保持已有序列化属性兼容。

## 依赖与开关

`SmartAGVPlatform.uplugin` 声明 `GSDTToolsPlgin` 和
`SmartWarehousePlatform` 为启用依赖；其模块 Build.cs 将二者设为公开依赖，
因为生成器公开头文件暴露了对应的类型。项目不启用 `SmartAGVPlatform` 时，
SWP 不会被迫加载或编译 AGV 地图货架生成功能。

## 资产兼容

在项目 `DefaultEngine.ini` 添加类、结构体和枚举的 Core Redirect：旧路径
`/Script/GS_SimulationSystem.*` 指向新路径 `/Script/SmartAGVPlatform.*`。
这样已有蓝图、关卡内放置的生成器和默认电梯/点位映射 Actor，以及其配置结构和
枚举值都会在首次加载时迁移。C++ 类名和蓝图资产名保持不变。

## 验证

1. 编译 `GS_SimulationSystemEditor`。
2. 加载包含 `BP_GSSDenseWarehouseShelfGenerator` 的关卡，确认不出现类缺失。
3. 调用密集库预览、生成和地图对齐，确认生成器可访问 GSDT 地图和 SWP 货架。
4. 禁用 SmartAGVPlatform 后编译 SWP 模块，确认 SWP 没有 GSDT 依赖。
