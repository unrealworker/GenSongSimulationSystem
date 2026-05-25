# ScreenShotAndRecording 蓝图节点使用文档

本文档说明 `GSDTToolsBlueprintLibrary` 中可供蓝图调用的节点。  
这些节点的分类均为 `GSDT Tools|Capture`。

## 1. TakeScreenshot

**作用**  
截取当前游戏画面，并保存为 `PNG` 文件。  
在蓝图中通常用于一键截图、保存结果图、调试画面导出。

**节点类型**  
`BlueprintCallable`

**参数说明**

- `WorldContextObject`：世界上下文对象，蓝图里通常自动传入。
- `SaveDirectory`：截图保存目录。为空时使用插件默认保存目录。
- `FileName`：截图文件名，不需要写扩展名。
- `bShowUI`：是否把 `UI` 一起截入图片。
- `bAddTimestamp`：是否在文件名后追加时间戳，避免覆盖旧文件。
- `OutFilePath`：输出的最终截图完整路径。
- `OutImage`：输出的截图纹理对象。
- `OutError`：失败原因；成功时为空。

**返回值**

- `true`：截图成功发起或完成。
- `false`：截图失败，并会在 `OutError` 中返回原因。

---

## 2. StartRecording

**作用**  
开始录制当前游戏画面，并输出 `MP4` 视频文件。  
适合做游戏演示录制、操作回放、结果视频导出。

**节点类型**  
`BlueprintCallable`

**参数说明**

- `WorldContextObject`：世界上下文对象，蓝图里通常自动传入。
- `SaveDirectory`：录制文件保存目录。为空时使用插件默认保存目录。
- `FileNamePrefix`：录制文件名前缀。
- `bOverwriteExisting`：是否允许覆盖同名文件。
- `OutDirectory`：输出的最终保存目录。
- `OutError`：失败原因；成功时为空。

**返回值**

- `true`：开始录制成功。
- `false`：开始录制失败，并会在 `OutError` 中返回原因。

**补充说明**

- 这个节点不会要求用户手动配置帧率和分辨率。
- 录制会自动使用当前视口画面大小和当前帧率。
- 输出格式为 `MP4`，不是 `PNG` 图像序列。

---

## 3. StopRecording

**作用**  
停止当前录制，并把视频文件收尾写入完成。

**节点类型**  
`BlueprintCallable`

**参数说明**

- `OutError`：失败原因；成功时为空。

**返回值**

- `true`：停止录制成功。
- `false`：当前没有录制任务，或者停止失败。

---

## 4. IsRecording

**作用**  
查询当前是否正在录制。

**节点类型**  
`BlueprintPure`

**参数说明**

- 无。

**返回值**

- `true`：当前正在录制。
- `false`：当前没有录制。

---

## 5. SetDefaultSaveDirectory

**作用**  
设置截图和录制的默认保存目录。  
后续在 `SaveDirectory` 传空时，会使用这个默认目录。

**节点类型**  
`BlueprintCallable`

**参数说明**

- `SaveDirectory`：要设置的默认保存目录。
- `OutDirectory`：规范化后的最终目录。
- `OutError`：失败原因；成功时为空。

**返回值**

- `true`：设置成功。
- `false`：设置失败。

**补充说明**

- 如果传入的是相对路径，会按项目目录解析。
- 目录不存在时会尝试自动创建。

---

## 6. GetDefaultSaveDirectory

**作用**  
获取当前默认保存目录。

**节点类型**  
`BlueprintPure`

**参数说明**

- 无。

**返回值**

- 当前默认保存目录。
- 如果从未设置过，默认使用 `ProjectSavedDir/GSDTTools`。

---

## 使用建议

- 截图和录制前，先确认保存目录可写。
- 录制开始后，使用 `StopRecording` 正常结束，避免视频尾部不完整。
- 如果希望统一管理文件，建议先调用 `SetDefaultSaveDirectory`。

