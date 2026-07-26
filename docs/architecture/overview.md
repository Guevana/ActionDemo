# 架构总览

> 类型：Explanation（解释性文档）。描述系统为什么长成这样；具体类职责查 [reference/modules.md](../reference/modules.md)，运行链路查 [combat-runtime.md](combat-runtime.md)。
> 最后核对：2026-07-26（refactor 分支 R0-R5 完成后）

## 一句话定义

以 GAS 负责动作执行、StateTree 负责宏观决策、ActorComponent 保存运行时事实、动画通知提供动作时机的组件化单体架构（单一 Runtime 模块 `ActionDemo` + Editor 模块 `ActionDemoEditor`）。

## 分层与数据流

```mermaid
flowchart LR
    subgraph Intent["意图来源"]
        INPUT["玩家输入<br/>EnhancedInput + InputConfig"]
        AI["敌人 AI<br/>感知 + AIController"]
    end
    subgraph Decision["决策层"]
        ST["StateTree<br/>只回答『现在想做什么』"]
    end
    subgraph Execution["执行层"]
        ASC["ADAbilitySystemComponent<br/>取消规则判定 + 激活"]
        GA["GameplayAbility<br/>动作如何执行"]
        DATA["CombatActionData<br/>动作参数唯一数据源"]
    end
    subgraph Facts["事实组件"]
        COMBAT["CombatComponent<br/>动作上下文/窗口"]
        TARGET["TargetingComponent<br/>锁定目标"]
        QUEUE["AbilityQueueComponent<br/>输入缓冲"]
    end
    subgraph Resolution["结算"]
        HIT["HitDetection Sweep"]
        DMG["伤害 GE + 执行计算"]
        REACT["受击/死亡"]
    end
    INPUT --> ASC
    INPUT --> QUEUE --> ST
    AI --> ST
    ST -->|ActionTag| ASC
    ASC --> GA
    DATA --> GA
    GA --> COMBAT
    GA -->|Montage 通知| HIT --> DMG --> REACT
```

核心原则：

1. **单向数据流**：意图 → 决策 → 解析 → 执行 → 结算 → 表现。表现层（动画/特效/UI）只消费事件和标签，不得持有业务状态。
2. **事实只有一个所有者**：当前动作与窗口归 `CombatComponent`，锁定目标归 `TargetingComponent`，输入缓冲归 `AbilityQueueComponent`，数值归 `AttributeSet`，武器归 `WeaponManagerComponent`。任何系统需要事实时向所有者查询，不自行复制。
3. **数据驱动**：动作的 Montage、时长、伤害、Motion Warping、取消规则全部配置在 `UADCombatActionData`；连段跳转配置在 StateTree 资产；C++ 不硬编码动作关系（[ADR-0004](../decisions/0004-cancel-rules-in-action-data.md)）。
4. **迟到回调防护**：所有异步回调（通知、Task、Delay）用动作实例 Serial 或来源动画校验后才允许生效（[ADR-0002](../decisions/0002-action-serial-context.md)）。

## 关键机制速览

| 机制 | 实现 | 决策记录 |
|---|---|---|
| 动作时机 | `AD Combo Window` / `AD Action Cancel Window` / `AD Hit Detection` / `AD Attack Finished` 四种动画通知 | [ADR-0003](../decisions/0003-notify-driven-timing.md) |
| 取消与连段 | 当前动作的 `ActionData.CancelRules` 声明谁能取消它；连段跳转由 StateTree 选择下一段 ActionTag | [ADR-0004](../decisions/0004-cancel-rules-in-action-data.md) |
| StateTree→Ability | 任务只发 ActionTag，ASC 在已授予 Ability 中按 `AbilityTag` 解析 | [ADR-0007](../decisions/0007-statetree-activates-by-actiontag.md) |
| 伤害 | `AttackPower * DamageScale - Defense`，最低 1 点；实际伤害按 Health 前后差值回传攻击方 | [ADR-0005](../decisions/0005-attribute-split-and-damage-formula.md) |
| 双角色内容 | BaseMan（Mannequin 验证用）与 Feixue（主验证角色）各一套蓝图/GAS/StateTree 资产 | [ADR-0008](../decisions/0008-dual-character-content.md) |

## 演进方向（重构 R6-R9，未实施）

架构收敛目标见 [plans/refactoring-plan.md](../plans/refactoring-plan.md) §2：统一角色装配（CharacterDefinition + AbilitySet）、取消规则解析抽为无状态可测函数、StateTree 全面走快照读、伤害与受击反应分离（DamageRequest/Result + Reaction 选择）、最后按依赖方向拆物理模块。在此之前，新代码应"靠近而不是远离"这些方向。
