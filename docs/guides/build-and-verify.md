# 构建与验收

示例引擎路径为 `E:\UE_5.8`。路径不存在时先探测本机 UE 5.8 安装，不要硬编码不存在的路径。

## 按改动选择验证

| 改动范围 | 所需检查 |
|---|---|
| 仅文档 | Fast；新增或修改文档检查逻辑时补充检查器回归验证 |
| C++ 实现 | Fast、Editor 编译及受影响的自动化测试；涉及反射或蓝图接口时增加蓝图编译 |
| UE 资产或战斗链路 | Fast、相关蓝图编译、DataValidation 与受影响链路的测试和 PIE；涉及 C++ 时先编译 Editor |
| 完整功能合入验收、跨系统重构 | 下方完整清单 |

按变更的实际影响选择，纯文档合入不触发整套 UE 检查。报告执行范围、结果和未覆盖项；环境受限时保留验证缺口，不将其写成已验收。

## 编译 Editor

```powershell
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemoEditor Win64 Development "<repo>\ActionDemo.uproject" -WaitMutex
```

编辑器占用 RiderLink 导致冲突时追加 `-NoHotReloadFromIDE -DisablePlugin=RiderLink`。

## 核对游戏目标

修改运行时模块的测试宏、模块依赖或编辑器条件编译时，另行构建不包含开发测试的游戏目标。此命令独立于 Full，只验证编译与链接，不含 Cook、打包和实机运行。

```powershell
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemo Win64 Shipping "<repo>\ActionDemo.uproject" -WaitMutex
```

## 独立游戏启动检查

修改插件依赖、资产扫描配置或地图收录时，用最新的 Win64 Development 包独立启动。默认地图不传地图参数，其他地图将长包名作为首个参数。每次运行单独记录日志并检查进程退出码。以下示例在仓库根目录执行，`$game` 指向已打包的游戏可执行文件。

```powershell
$run = Join-Path $PWD "Saved\PackagedChecks\$([guid]::NewGuid())"
$null = New-Item -ItemType Directory -Path $run
$log = Join-Path $run 'Game.log'
$proc = Start-Process -FilePath $game -PassThru -Wait -WindowStyle Hidden -ArgumentList @(
    '-Unattended', '-RenderOffscreen', '-NoSound', '-Windowed', '-NoLogTimes',
    '-seconds=15', "-abslog=`"$log`"", "-userdir=`"$run`""
)
python Tools/Docs/verify_docs.py --group packaged --game-log "$log" --game-exit-code $proc.ExitCode --expected-map /Game/ActionDemo/Maps/DevlopMap_2
if ($LASTEXITCODE -ne 0) { throw "Packaged launch check failed" }
```

检查器要求退出码为 0、挂载 `ActionDemo-Windows.pak`、仅进入指定地图、引擎初始化和正常退出，拒绝错误、ensure 及未匹配的警告。必须记录当前项目支持的 D3D12 SM6 或 D3D11 SM5，允许重复报告同一选择，不接受缺失或冲突的选择。已处理的断言可能返回 0，日志关闭后的异常也可能留下 `LogExit: Exiting.`。须传入该次进程的真实退出码。此项不包含在 Full 中，离屏启动也不验证操作手感和听感。

若要采集独立包战斗帧耗时，在上述参数数组中使用 `'-ExecCmds="t.MaxFPS 120,CsvProfile Frames=3601"'`、`'-csvCompression=0'`、`'-ExitAfterCsvProfiling'` 和足够长的兜底时限（如 `'-seconds=165'`，替换 15 秒时限）。核对采集帧数、实际分辨率、退出原因为 `CsvProfiler.ExitAfterCsvProfiling`，并单独统计起始帧与稳定阶段。UE 5.8.3 在本机使用 `-csvCaptureFrames` 提前初始化采集线程时会在退出清理中崩溃。稳定阶段使用上述进入游戏后才执行的 `CsvProfile` 采集，保留进程与日志双重检查。

确需记录引擎初始化时，移除启动后执行的 `CsvProfile` 命令，单独传入 `'-csvCaptureFrames=301'` 和 `'-csvNoProcessingThread'`，保留 `'-csvCompression=0'`、`'-ExitAfterCsvProfiling'`、兜底时限和退出检查。本机验证了 301 和 1,501 帧两种长度。这种方式让游戏线程处理采样数据，首个样本会包含初始化耗时。仅用于启动诊断，不将它与后台采集的稳态帧耗时合并。

## Windows 管线缓存

`Config/Windows/WindowsEngine.ini` 让 Cook 为 Windows 输出稳定着色器标识，用项目记录的管线代替启动时批量预编译全部全局着色器，保留组件预缓存。D3D12 SM6 的稳定描述为 `Build/Windows/PipelineCaches/ActionDemo_PCD3D_SM6.spc`。更新引擎、渲染配置、主要材质或地图后复测首次启动与再次启动，按覆盖缺口刷新。

1. 用同一份 Win64 Cook 的 Development 包和 `Metadata/PipelineCaches` 下的两个 `*_SM6.shk`。每次使用独立 `-userdir`，在启动检查的参数数组加入 `'-ini:Engine:[SystemSettings]:r.ShaderPipelineCache.LogPSO=1,[SystemSettings]:r.ShaderPipelineCache.SaveBoundPSOLog=1'`。分别运行五张地图，覆盖实际的攻击、特效和目标画质。汇集各自 `Saved/CollectedPSOs` 下的 `*.rec.upipelinecache`。不要清空系统驱动缓存。
2. 在仓库根目录执行以下命令。`$captureDir` 指向本轮独立用户目录的公共父目录，`$keyDir` 指向本轮 Cook 的标识目录。先在 `Saved` 生成候选，检查扩展结果与日志后，再用候选替换 `Build/Windows/PipelineCaches/ActionDemo_PCD3D_SM6.spc`。只保留这一份输入。

    ```powershell
    $editor = "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $project = (Resolve-Path .\ActionDemo.uproject).Path
    $samples = @(Get-ChildItem -LiteralPath $captureDir -Recurse -File -Filter '*_SM6_*.rec.upipelinecache' | ForEach-Object FullName)
    $keys = @(Get-ChildItem -LiteralPath $keyDir -File -Filter '*_SM6.shk' | ForEach-Object FullName)
    if (!$samples.Count -or $keys.Count -ne 2) { throw "Missing SM6 records or keys" }
    $out = Join-Path $PWD "Saved\$([guid]::NewGuid())-ActionDemo_PCD3D_SM6.spc"
    & $editor $project -run=ShaderPipelineCacheTools expand @samples @keys $out -SCCProvider=None -Unattended -NullRHI -NoSound -DisablePlugins=ModelContextProtocol
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $out)) { throw "PSO expansion failed" }
    ```

3. 重新 Cook、打包并检查启动日志。SM6 必须打开非空缓存，不能缺失着色器。D3D11 SM5 可以不启用缓存。只要记录了项目缓存的打开或预编译，就必须有与所选渲染后端对应的一次打开、一批入队及一次完成。UE 5.8.3 使用 `LogRHI: Warning` 报告 `FShaderPipelineCache ActionDemo completed`。检查器核对打开时的总数、符合条件的任务数、入队数和完成数。符合条件的任务不能超过总数，必须全部入队并完成，其他警告仍会使检查失败。完整 Cook 将按硬件兼容性过滤部分管线，包括 `FTSRRejectShadingCS`。保留过滤和原有 TSR 精度，首轮驱动编译仍可能带来长帧，不能用预编译任务完成数推断首帧不卡顿。

## 全量蓝图编译

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -run=CompileAllBlueprints -ProjectOnly -Unattended -NoP4 -NoWrite -SCCProvider=None -NullRHI -NoSound -NoSplash -NoLogTimes -DisablePlugins=ModelContextProtocol
```

蓝图编译结果须为 0 errors、0 warnings、0 blueprints failed to load。Full 依次核对编译结果、进程汇总和退出标记。整份日志中出现加载失败、ensure、Invalid GameplayAttribute、Error 或 Warning 均会使检查失败。

## 自动化测试

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -Unattended -NoP4 -NoSplash -NullRHI -culture=en -NoWrite -SCCProvider=None "-EditorLayoutINI=<repo>\Saved\Config\ActionDemoAutomationLayout.ini" -DisablePlugins=ModelContextProtocol -ExecCmds="Automation RunTests ActionDemo; Quit" -TestExit="Automation Test Queue Empty" -NoLogTimes
```

单个测试把 `ActionDemo` 换成完整测试路径。结果在 `Saved/Logs/ActionDemo.log` 搜索 `Test Completed. Result=`；每个测试必须为 Success。

Full 逐项核对当前通道应执行的用例，每项成功且只报告一次。全部结果之后应有唯一的 `TEST COMPLETE. EXIT CODE: 0`，进程退出码也必须为 0。自动化进程直接请求退出，不依赖 Commandlet 的 `LogExit`。仅自动化允许 `ActionBinding` Warning，其他 Warning、所有 Error 和命中采样截断均使检查失败。

## DataValidation

以下参数来自本仓库成功执行过的 DataValidation 日志：

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -run=DataValidation -ProjectOnly -Unattended -NoP4 -NoWrite -SCCProvider=None -NoSplash -NullRHI -NoLogTimes -DisablePlugins=ModelContextProtocol
```

Commandlet 应返回 0，实际检查至少一个资产，包含完整成功汇总与退出记录。检查整份日志，包括汇总后出现的加载警告。只允许契约中同时匹配资产和原因的 `AssetCheck` 警告。汇总中的重复文本去重，无法对应到允许项的警告数也会使检查失败。

## 文档检查

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Fast
```

Fast 对 `Content` 和 `Build/Windows/PipelineCaches` 下已纳入索引的 `.uasset`、`.umap` 和 `.spc` 核对 LFS 清单，并对这些文件及未被忽略的新文件检查 `filter: lfs`。新增资产仍需确认没有被忽略，可用 `git check-ignore -v -- <文件>` 查找生效的忽略规则。

## 完整功能合入验收清单

1. Editor 编译通过。
2. CompileAllBlueprints 达到通过标准。
3. 自动化测试全部成功。
4. DataValidation 无 Error。
5. `DevelopMap_1` PIE 回归：三段轻攻击、预输入、闪避取消、完美闪避、锁敌与切换、敌人追击/攻击、受击硬直和死亡清理。
6. 文档 Fast 检查通过。
7. 同一提交更新受影响的权威文档。

自动化部分统一执行入口：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Full
```

默认 Full 使用 NullRHI。具备图形设备时执行 `.\Scripts\Docs\Verify-Docs.ps1 -Mode Full -RealRHI`，同次检查追加独立的离屏真实 RHI 全套测试，日志写入 `Saved/Logs/DocsFull-RealRHI.log`。真实 RHI 自动化使用 `-NoSound`，不会验证实际听感。两种模式都保留手动 PIE 验收，具体范围见[测试与校验](../reference/testing.md)。

自动化进程单独指定 `-culture=en`。UE 5.8 的 UnifiedError 与 StructuredLogFormat 部分启动自测比较英文文本，中文环境会在项目用例开始前产生 `Condition failed`。脚本检查整个进程的错误和退出结果，逐项核对当前构建应执行的用例。编辑器、蓝图编译和资产校验仍沿用本机语言。

Full 的蓝图编译、资产校验及两套自动化统一使用 `-NoWrite` 禁止 UE 配置系统写回本地设置，使用 `-SCCProvider=None` 停用源代码管理。两套自动化额外指定独立的 `-EditorLayoutINI`，避免加载个人窗口布局。验证日志和显式请求的截图仍写入 `Saved`。

## 设备调试与版本库

`Config/DefaultEngine.ini` 中 Android File Server 默认停用，禁用网络连接，`SecurityToken` 显式留空。省略键会触发插件的自动生成流程。Fast 检查 `Config` 和 `Platforms/<平台>/Config` 下的 Engine 配置，包括平台覆盖。上述开关、Shipping 启动选项和令牌使用普通标量赋值，禁止用 UE 数组命令或打包前缀覆盖。错误输出不显示令牌。旧构建应停用或卸载，确需使用 AFS 时由部署方在受控环境生成独立令牌并更新设备与工具。工作树检查不证明历史安装已失效。

## 资产操作红线

- 资产移动和改名只在编辑器或 AssetTools 内执行，完成后 Fix Up Redirectors。
- 禁止通过文件系统直接移动 `.uasset`。
- 大规模纯移动与行为修改优先拆开；迁移所需的引用和配置修复随迁移一起提交。
