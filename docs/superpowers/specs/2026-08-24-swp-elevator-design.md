# SWP 提升机 Actor 设计

## 目标

在 SmartWarehousePlatform 中提供可独立使用的 `AGSSAGVMapElevatorActor`，替换 SmartAGVPlatform 内仅用于地图映射的 Cube 电梯实现。SmartAGVPlatform 继续只负责将 AGV 地图 category=4 映射到该 SWP Actor。

## 结构

Actor 继承 `AWarehouseActorBase`，包含四个可在组件面板直接替换网格和材质的静态网格组件：底部、中间、顶部、移动部分。

中间组件沿本地 Z 轴按层数拉伸；底部保持在原点，顶部位于总高度顶端。移动部分固定显示在底部，不提供本次范围外的运行时升降逻辑。

## 参数与默认值

| 参数 | 默认值 |
| --- | ---: |
| 底部高度 | 320 cm |
| 单层中间高度 | 300 cm |
| 顶部高度 | 300 cm |
| 中间段数量 | 3 |
| 宽度 | 240 cm |
| 深度 | 240 cm |

中间段数量限制为 0 至 997，因此总层数（底部、中间段、顶部）限制为 2 至 999。移动部分高度固定为单层中间高度。四个模型均使用 XY 等比缩放。

默认网格使用 SWP 内容中的 `FZ_ElevatorShelf_01`、`FZ_ElevatorShelf_02`、`FZ_ElevatorShelf_03`、`FZ_Elevator`。

## 兼容与验证

删除 SmartAGVPlatform 的旧类实现，并以 Core Redirect 将旧类路径导向 SWP 新类。更新密集货架生成器的 category=4 默认映射。验证组件默认资源、尺寸刷新、层数边界和既有货架生成测试。
