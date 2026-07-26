# 构建与验收

> 类型：How-to。本机引擎路径 `E:\UE_5.8`；路径不存在时先探测本机安装，不要硬编码假路径。

## 编译 Editor（Development）

```powershell
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemoEditor Win64 Development "<repo>\ActionDemo.uproject" -WaitMutex
```

或打开 `ActionDemo.sln` 从 Rider 构建。编辑器占用 RiderLink 导致冲突时追加 `-NoHotReloadFromIDE -DisablePlugin=RiderLink`。

## 全量蓝图编译（无头）

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -run=CompileAllBlueprints -ProjectOnly -Unattended -NullRHI -NoSound -NoSplash -NoLogTimes
```

通过标准：0 errors、0 blueprints failed to load、无新增 ensure / Invalid GameplayAttribute。已知遗留警告清单见 [reference/gameplay-tags.md](../reference/gameplay-tags.md) 尾部与 [plans/r2-editor-asset-checklist.md](../plans/r2-editor-asset-checklist.md) §8-§9。

## 自动化测试（无头）

```powershell
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -ExecCmds="Automation RunTests ActionDemo; Quit" -Unattended -NullRHI -NoSound -NoSplash -NoLogTimes
```

- 跑单个测试：把 `ActionDemo` 换成完整路径，如 `Automation RunTests ActionDemo.Combat.CancelRuleMatrix`。
- 结果在 `Saved/Logs/ActionDemo.log` 搜 `Test Completed. Result=`；编辑器内用 Session Frontend → Automation。

## 阶段验收清单（每个功能/重构阶段合入前）

1. Editor 编译通过。
2. `CompileAllBlueprints` 达到通过标准。
3. 自动化测试全绿；资产校验器无 Error。
4. `DevelopMap_1` PIE 手动回归：三段轻攻击连段、连段预输入、闪避取消、完美闪避、锁敌与切换、敌人追击/攻击、受击硬直、死亡清理。
5. 同一提交内更新受影响的 docs 文件（见 [conventions.md](conventions.md) 文档维护规则）。

## 资产操作红线

- 资产移动/改名只在编辑器或 AssetTools 内做，完成后 Fix Up Redirectors；**禁止文件系统直接挪 `.uasset`**。
- 资产移动与运行逻辑修改不混在同一提交。
