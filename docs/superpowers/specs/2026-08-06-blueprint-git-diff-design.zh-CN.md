# 蓝图 Git 历史与差异比对设计

## 目标

在 Unreal Editor 中提供一个工作流，用于查看某个蓝图资产的 Git 历史，并使用 Unreal 原生的可视化蓝图 Diff 比较任意两个版本。比较结果应包含引擎现有资产差异工具支持的图表节点、引脚、变量、组件/默认值等内容。

## 范围

第一版新增一个仅编辑器使用的插件 `GSSBlueprintGitDiff`，提供：

- 蓝图资产在内容浏览器右键菜单中的入口；
- 列出该资产路径发生变更的 Git 提交的历史窗口；
- 任意两个已提交版本的选择，以及当前工作区版本；
- 点击比较后打开 Unreal 原生资产 Diff；
- 对 Git 不可用、版本不存在、资产无效或临时资产加载失败给出明确提示。

本版本不实现自定义蓝图图表 Diff、提交/推送/重置操作、合并冲突处理和二进制文本差异显示。

## 选定方案

采用 Editor 插件、小型 Slate 界面和 Git 命令行。插件从 Git 读取结构化且以 NUL 分隔的历史数据，并使用 `git show <revision>:<repo-relative-path>` 将选中提交中的 `.uasset` 写到项目外的临时目录。临时包经由 Asset Registry 加载后，交给 `FAssetToolsModule`/`IAssetTools::DiffAssets` 进行比较。当前工作区版本则直接使用项目 Content 目录中已检出的包。

该方案不改动运行时模块，不修改用户工作区，并复用 Unreal 的版本感知蓝图 Diff，而非尝试解析 `.uasset` 序列化格式。

## 用户交互

1. 在内容浏览器中右键蓝图资产，选择 `Git History`。
2. 历史窗口显示提交哈希、短哈希、作者、日期、主题，以及该版本是否存在此路径。
3. 选择两行进行比较。本地存在资产时会额外显示 `Working Copy`；默认优先选择工作区版本和最新的匹配提交。
4. 点击 `Compare`。插件校验两个版本，将已提交包临时写出并加载，然后打开原生蓝图 Diff。
5. 关闭 Diff 后，插件释放临时加载的包并删除自己创建的临时目录。

历史窗口为非模态窗口，用户可继续查看内容浏览器。Git 或资产加载期间，控件禁用并显示当前状态。

## 源码布局

```text
Plugins/GSSBlueprintGitDiff/
  GSSBlueprintGitDiff.uplugin
  Source/GSSBlueprintGitDiff/
    GSSBlueprintGitDiff.Build.cs
    Public/GSSBlueprintGitDiffModule.h
    Private/GSSBlueprintGitDiffModule.cpp
    Private/GSSBlueprintGitHistoryService.h/.cpp
    Private/GSSBlueprintGitDiffWindow.h/.cpp
    Private/GSSBlueprintGitDiffCommands.h/.cpp
```

模块类型为 `Editor`，依赖 `Core`、`CoreUObject`、`Engine`、`AssetRegistry`、`AssetTools`、`BlueprintGraph`、`ContentBrowser`、`Projects`、`Slate`、`SlateCore` 和 `UnrealEd`。插件仅对 Editor 目标启用。

## Git 服务

`FGSSBlueprintGitHistoryService` 负责进程执行和路径校验。它从选中资产的绝对路径解析 Git 仓库根目录，将资产路径转换为仓库相对的斜杠路径，并拒绝仓库之外的路径。历史查询使用 `git log --follow --format=... -- <path>`；版本内容读取使用 `git show <full-hash>:<path>`。

Git 输出通过 `FMonitoredProcess` 异步捕获，避免卡住编辑器。退出码和 stderr 会保留以生成面向用户的错误信息。哈希和路径作为独立进程参数传递，不把用户输入拼接进 shell 命令。

## 临时资产加载

每次比较都在系统临时目录下创建唯一目录。已提交包以原始文件名写出，再以 `/GSSGitDiff/<GUID>/` 下唯一的长包名加载。服务会在加载前确认文件是有效的 Unreal 包。它绝不写入 `Content/`，不切换 Git 版本，也不覆盖当前包。

清理在成功、取消和窗口销毁时均会执行。若某个文件无法删除，仅报告警告，不会删除生成目录之外的任何文件。

## 原生 Diff 集成

两个 `UObject` 资产加载后，插件调用编辑器 Asset Tools Diff API，并传入资产对象与对应版本标签。蓝图资产会通过 Unreal 已注册的标准蓝图 Diff 提供者打开。插件不比较序列化字节；若资产类型无法使用原生 Diff，会明确报告，而不展示可能误导人的文本差异。

## 失败处理

- Git 可执行文件缺失：显示配置指引和当前检测到的路径。
- 资产不在仓库内：禁用历史功能并说明路径限制。
- 提交版本中没有该路径：行仍可见，但该组合不可比较。
- 工作区存在尚未保存的编辑器改动：提示 Diff 使用磁盘中已保存的包。
- 当前包无效或无法加载：终止本次操作，不修改该包。
- Git 进程、临时写出或加载失败：保留窗口，允许用户重新选择。
- 编辑器在进程运行时关闭：取消进程，并尽力清理对应生成目录。

## 验证

插件必须能在 UE 5.4 下以 `Development Editor` 编译。自动化测试覆盖纯历史/路径解析辅助函数，包括仓库根目录识别、路径转义/拒绝、提交解析、路径缺失处理和进程错误映射。编辑器手动验收包括：

- 可从蓝图内容浏览器右键菜单打开历史；
- 两个提交版本可打开原生蓝图 Diff，并显示图表/数据变化；
- 可在不 checkout 的情况下比较工作区版本和某次提交；
- 不影响无关的用户修改；
- 关闭 Diff 后临时文件被清理。

## 非目标与后续扩展

第一版不支持任意非蓝图资产、Git LFS 自动下载、拉取远端提交、三方合并或把某个版本写回项目。待双版本蓝图比较流程稳定后，再考虑这些能力。
