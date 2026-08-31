# 密集库分帧直接生成设计

## 目标

新增一个参考 `StartDenseWarehousePreview` 的蓝图函数：完成底图选择、分析、层级对齐和逐层货位剔除后，直接生成最终货架，不创建预览货架、预览脚、预览排号或排列层覆盖图。

## API 与回调

- 新增 `StartDenseWarehouseGeneration(FText& OutError)`，蓝图可调用，运行时和编辑器均可使用。
- 新增 `StartDenseWarehouseGenerationInEditor()` 作为详情面板按钮。
- 保留现有 `OnDensePreviewStarted`、`OnDensePreviewProgress`、`OnDensePreviewFinished` 委托签名，避免已有蓝图断线。
- 新增 `EDenseWarehouseOperationMode`：`Idle`、`Preview`、`Generation`。
- 新增 `GetDenseWarehouseOperationMode()` 蓝图纯函数。回调触发期间可读取该值区分预览和正式生成；任务结束后恢复 `Idle`。

## 分帧流程

复用现有密集库任务的底图收集、底图分析缓存、地图锁定、层级对齐和逐层剔除阶段。正式生成任务在准备阶段直接进入正式货架生成阶段：

1. 清理本生成器管理的旧正式货架和旧预览。
2. 将分析结果中的有效货架行和映射节点加入现有待生成队列。
3. 每帧按现有生成预算推进正式货架生成，使用 `ConfirmGenerateShelves` 兼容已有货架类、Title、货架脚、电梯映射和剔除规则。
4. 生成完成后不调用预览装饰和排列层覆盖图刷新；清除或隐藏已有预览可视化。

正式生成期间复用地图占用锁，其他密集库生成器访问同一地图时立即失败。取消或失败时释放锁；地图变换恢复策略与预览流程保持一致。

## 状态与错误

正式生成任务与预览任务不能并行。再次启动任一任务会先取消旧的分帧任务。回调模式在 `Started`、`Progress` 和 `Finished` 事件期间保持为对应操作，`Finished` 广播后恢复空闲。

## 生成器销毁清理

生成器 Actor 因删除或运行时销毁进入 `EndPlay(Destroyed)` 时，统一取消当前任务并清理该生成器拥有的正式货架、映射设备、预览组件、排列层覆盖图和地图占用锁。清理过程只使用生成器自己的对象集合，不删除 AGV 地图 Actor，也不触碰其他生成器创建的对象。

## 验证

1. 编译 `GS_SimulationSystemEditor`。
2. 批量编译蓝图，确认已有事件节点不需要改签名。
3. 自动化测试验证操作模式切换、正式生成不创建预览装饰，以及任务锁定/释放。
4. 验证正式货架的层级剔除、Title、脚和电梯类配置沿用现有流程。
