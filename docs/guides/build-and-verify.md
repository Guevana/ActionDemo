# 构建与验收

示例引擎路径为 `E:\UE_5.8`。路径不存在时先探测本机 UE 5.8 安装，不要硬编码不存在的路径。

## 编译 Editor

```powershell
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemoEditor Win64 Development "<repo>\ActionDemo.uproject" -WaitMutex
```

编辑器占用 RiderLink 导致冲突时追加 `-NoHotReloadFromIDE -DisablePlugin=RiderLink`。

## 全量蓝图编译

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -run=CompileAllBlueprints -ProjectOnly -Unattended -NullRHI -NoSound -NoSplash -NoLogTimes -DisablePlugins=ModelContextProtocol
```

通过标准：0 errors、0 warnings、0 blueprints failed to load，无新增 ensure 或 Invalid GameplayAttribute。

## 自动化测试

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -Unattended -NoP4 -NoSplash -NullRHI -DisablePlugins=ModelContextProtocol -ExecCmds="Automation RunTests ActionDemo; Quit" -TestExit="Automation Test Queue Empty" -NoLogTimes
```

单个测试把 `ActionDemo` 换成完整测试路径。结果在 `Saved/Logs/ActionDemo.log` 搜索 `Test Completed. Result=`；每个测试必须为 Success。

自动化测试期间出现的 `ActionBinding` Warning 按项目约定忽略；除该类提示外，仍需处理其他 Error/Warning，并以测试结果为准。

## DataValidation

以下参数来自本仓库成功执行过的 DataValidation 日志：

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -run=DataValidation -ProjectOnly -Unattended -NoP4 -NoSplash -NullRHI -NoLogTimes -DisablePlugins=ModelContextProtocol
```

通过标准：Commandlet 返回 0，AssetCheck 没有 Error，项目资产没有加载失败。Warning 需要逐项确认是否为文档明确允许的内容，不能只看退出码。

## 文档检查

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Fast
```

## 合入前清单

1. Editor 编译通过。
2. CompileAllBlueprints 达到通过标准。
3. 自动化测试全部成功。
4. DataValidation 无 Error。
5. `DevelopMap_1` PIE 回归：三段轻攻击、预输入、闪避取消、完美闪避、锁敌与切换、敌人追击/攻击、受击硬直和死亡清理。
6. 文档 Fast 检查通过。
7. 同一提交更新受影响的权威文档。

统一执行入口：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Full
```

## 资产操作红线

- 资产移动和改名只在编辑器或 AssetTools 内执行，完成后 Fix Up Redirectors。
- 禁止通过文件系统直接移动 `.uasset`。
- 资产移动与运行逻辑修改不混提交。
