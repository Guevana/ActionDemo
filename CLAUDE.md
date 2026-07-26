# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

ActionDemo：UE 5.8 高机动 ARPG 战斗系统 Demo（GAS + StateTree + 组件化战斗框架）。AI 协作的权威规范在 `AGENTS.md`；文档地图在 `README.md`。与本文件冲突时以 `AGENTS.md` 和 `docs/` 为准。

## 常用命令

本机引擎路径 `E:\UE_5.8`；不存在时先探测本机 UE 5.8 安装，不要臆造路径。

```powershell
# 编译 Editor（Development）
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemoEditor Win64 Development "<repo>\ActionDemo.uproject" -WaitMutex

# 全量蓝图编译（无头；通过标准：0 errors、0 failed loads、无新增 ensure）
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -run=CompileAllBlueprints -ProjectOnly -Unattended -NullRHI -NoSound -NoSplash -NoLogTimes

# 自动化测试（全部）；跑单个测试把 ActionDemo 换成完整路径，如 ActionDemo.Combat.CancelRuleMatrix
& "E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\ActionDemo.uproject" -ExecCmds="Automation RunTests ActionDemo; Quit" -Unattended -NullRHI -NoSound -NoSplash -NoLogTimes
# 结果在 Saved/Logs/ActionDemo.log 搜 "Test Completed. Result="
```

主 IDE 是 Rider（打开 `ActionDemo.sln`）；RiderLink 冲突时加 `-NoHotReloadFromIDE -DisablePlugin=RiderLink`。

## 大图架构

单向数据流：**意图（输入/AI）→ 决策（StateTree，只发 ActionTag）→ 执行（ASC 取消判定 + GameplayAbility）→ 结算（命中 Sweep → 伤害 GE → 受击/死亡）→ 表现（只消费事件与标签）**。细节见 `docs/architecture/`。

跨文件才能看懂的关键机制：

- **动作数据单源**：Montage/时长/伤害/Motion Warping/取消规则全在 `UADCombatActionData`；攻击 Ability（`ADGameplayAbility_AttackBase`）只有生命周期。连段跳转配在 StateTree 资产，不在 ActionData。
- **取消判定**：激活声明了 `bRequiresActionCancelRule` 的 Ability 前，ASC 把请求交给 `CombatComponent::EvaluateCancelRequest()`，按**当前动作**的 `CancelRules` 匹配（输入/目标 → 时间范围 → 窗口或高优先级绕过）。不配规则 = 不可取消。
- **迟到回调防护**：动作有递增 Serial（`CombatComponent`），结束通知必须带 (ActionTag, Serial)；窗口计数按"标签+来源动画"隔离；Ability 内部 Delay/Montage 任务重激活时先终止旧任务。新增任何异步回调都必须遵守这一约束。
- **动画通知是时机唯一来源**：`AD Attack Finished`（漏配 = 动作永久占用，校验器拦截）、`AD Combo Window`、`AD Action Cancel Window`、`AD Hit Detection`。
- **事实所有者**：动作上下文/窗口=CombatComponent，锁定目标=TargetingComponent，输入缓冲=AbilityQueueComponent，武器=WeaponManagerComponent，稳定状态标签=CharacterStateTagComponent；输入分发与缓冲重发全部在 `AADPlayerController`。
- **标签**：全部 Native 声明于 `Core/Tags/ADGameplayTags.*`（ini 无标签无重定向）；动作标签是平铺方案 `Ability.CommonAttack.1/2/3` + `Ability.Burst*` 占位。
- **双角色内容**：BaseMan（测试替身）与 Feixue（主验证角色）各一套蓝图/GAS/StateTree；角色间不得互相引用具体资产。

## 硬约束

- 不得虚构类/函数/标签/资产路径；动手前对照源码或 `docs/reference/`。
- 关键逻辑用中文注释；UObject 成员用 `TObjectPtr<T>`；日志只用 `LogActionDemo`（`Core/ADLog.h`）。
- 资产移动/改名只能在编辑器内做并 Fix Up Redirectors；禁止文件系统直接挪 `.uasset`。
- 文档随代码同一提交更新（改哪块更新 `docs/` 里对应的小文件；新决策补一个 ADR）；不写手工变更日志。
