# Git Source Control 蓝图版本对比使用说明

本文说明本项目在 Unreal Engine 5.4 中使用内置 Git Source Control 插件查看蓝图历史和进行原生蓝图 Diff 的方法。

## 使用前检查

1. 安装 Git for Windows，并确认命令行可以运行：

   ```powershell
   git --version
   ```

2. 项目目录必须位于 Git 仓库内。本项目的仓库根目录是：

   ```text
   E:\UEProjects\gensongsimulationsystem
   ```

3. 蓝图文件必须已经提交过。Git 只能显示已经存在于提交记录中的版本；新建但从未提交的蓝图没有历史版本可供 Diff。

## 启用插件

项目已经在 `GS_SimulationSystem.uproject` 中显式启用 `GitSourceControl`，并限制为 Editor 目标。

如果编辑器已经打开，请先关闭并重新打开项目。也可以在编辑器中打开：

`Edit → Plugins → Source Control → Git`

确认插件处于 Enabled 状态。插件来自 UE 5.4 自带的 `Engine/Plugins/Developer/GitSourceControl`，不需要另外下载第三方插件。

## 连接 Git 仓库

1. 在 Unreal Editor 顶部菜单打开 `Source Control`。
2. 选择连接/登录 Git 的入口（不同 UE 5.4 安装界面可能显示为 `Connect to Source Control` 或 `Change Source Control Settings`）。
3. Provider 选择 `Git`。
4. 如果插件没有自动找到 Git，在设置中的 `Git Path` 填写 `git.exe` 的完整路径，例如：

   ```text
   C:\Program Files\Git\cmd\git.exe
   ```

5. 确认仓库根目录显示为：

   ```text
   E:\UEProjects\gensongsimulationsystem
   ```

6. 连接成功后，内容浏览器中的资产会显示源代码管理状态图标。若看不到状态，执行一次 `Refresh` 或重启编辑器。

## 查看蓝图历史并进行 Diff

内置插件的原生流程是“历史版本与当前工作区版本比较”。操作步骤如下：

1. 在内容浏览器中双击打开一个蓝图，例如 `BP_TransformGizmo_GSS`。
2. 在蓝图编辑器顶部工具栏找到 `Diff` 按钮。它的提示文字通常是 `Diff against previous revisions`。
3. 点击 `Diff`，等待菜单中的 `Updating history...` 完成。
4. 菜单顶部的 `Local` 表示当前磁盘中的工作区版本；下面的 `Revision 1`、`Revision 2` 等是 Git 历史版本。
5. 选择某个历史 Revision。Unreal 会自动从 Git 导出该 `.uasset` 的临时副本，并打开原生蓝图 Diff 窗口。
6. Diff 窗口左右两侧分别是历史版本和当前工作区版本，可查看：
   - 节点新增、删除和移动；
   - 连线和引脚变化；
   - 变量、函数、宏和事件图变化；
   - 组件树和默认值变化；
   - 蓝图类设置等资产数据变化。

关闭 Diff 窗口即可返回编辑器。历史版本导出的临时文件由 Unreal 放在 Diff 临时目录，不会覆盖当前 Content 目录中的蓝图。

## 当前插件的限制

UE 5.4 内置 Git 插件和蓝图 Diff 菜单目前直接支持：

```text
历史版本  vs  当前工作区版本
```

它没有提供直接选择两个历史提交进行比较的界面，例如：

```text
commit A  vs  commit B
```

如果必须比较两个历史提交，需要先将其中一个版本临时恢复到独立工作区，再与另一个版本比较；不要直接在当前项目目录执行 checkout，以免覆盖未提交的工作。

## 常见问题

### Diff 菜单显示“Revision control is disabled”

- 确认 `GitSourceControl` 已启用；
- 重启 Unreal Editor；
- 确认已经连接 Git Provider；
- 检查 Git Path 是否指向实际存在的 `git.exe`。

### 历史列表为空

- 当前资产可能从未提交；
- 当前项目目录可能不在 Git 仓库内；
- Git 仓库路径或分支状态可能未被插件刷新；
- 点击 Source Control 的刷新操作后重新打开蓝图 Diff 菜单。

### “Unable to load assets to diff”

通常表示历史提交中的包无法被当前 UE 版本加载，或者该提交中的资产路径已经不存在。确认提交中的文件仍是有效 `.uasset`，并且使用与提交资产兼容的 Unreal Engine 版本。

### 工作区有未保存修改

Diff 使用磁盘上已保存的当前蓝图，不包含蓝图编辑器中尚未保存的改动。比较前先保存蓝图，或明确记录当前未保存内容。

### 蓝图文件使用 Git LFS

如果仓库用 Git LFS 管理 `.uasset`，必须安装 Git LFS 并确保目标历史版本已经下载到本地。否则 Git 可能只导出 LFS 指针文本，Unreal 无法将其作为蓝图包加载。

## 推荐工作习惯

- 修改蓝图后尽量提交清晰、粒度适中的 commit，方便后续定位差异；
- 提交前保存并编译蓝图，避免把未编译状态误认为有效版本；
- 比较前先确认当前工作区状态，避免把未提交改动与历史差异混在一起；
- 不要用 Git checkout 覆盖当前项目来查看旧版本，优先使用蓝图编辑器的 `Diff` 菜单；
- 大型蓝图建议按功能拆分提交，减少 Diff 时的噪音。
