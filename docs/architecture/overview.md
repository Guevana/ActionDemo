# 架构总览

> 描述系统为什么长成这样；具体类职责查 [reference/modules.md](../reference/modules.md)，运行链路查 [combat-runtime.md](combat-runtime.md)。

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
        HIT["HitDetection Profile<br/>连续 Sweep / 窗口投射物"]
        DMG["伤害 GE + 执行计算"]
        REACT["受击/死亡"]
    end
    INPUT --> ASC
    INPUT --> QUEUE --> ST
    AI --> ST
    ST -->|ActionTag| ASC
    ASC --> GA
    DATA --> GA
    DATA -.伤害上下文.-> HIT
    GA --> COMBAT
    GA -->|Montage 通知| HIT --> DMG --> REACT
```

核心原则：

1. **单向数据流**：意图 → 决策 → 解析 → 执行 → 结算 → 表现。表现层（动画/特效/UI）只消费事件和标签，不得持有业务状态。
2. **事实只有一个所有者**：当前动作、动作冻结的攻击目标与窗口归 `CombatComponent`；镜头锁定目标归 `TargetingComponent`；输入缓冲归 `AbilityQueueComponent`；数值归 `AttributeSet`。其他系统通过所有者查询或消费有明确生命周期的只读快照，不维护第二份可独立修改的权威状态。
3. **数据驱动**：动作的 Montage、时长、伤害、攻击目标选择和取消规则配置在 `UADCombatActionData`；每个 Motion Warping 窗口的 Target 名与落点偏移配置在 `AD MotionWarping` 通知；连段跳转配置在 StateTree 资产；C++ 不硬编码动作关系（[ADR-0004](../decisions/0004-cancel-rules-in-action-data.md)）。
4. **迟到回调防护**：动作生命周期内的通知、Task、Delay 回调须证明所属动作仍有效，按对应协议校验动作实例 Serial、来源动画或清理旧任务（[ADR-0002](../decisions/0002-action-serial-context.md)）。非动作异步逻辑使用其自身的对象或请求生命周期。

## 关键机制速览

| 机制 | 实现 | 决策记录 |
|---|---|---|
| 动作时机 | `AD Combo Window` / `AD Action Cancel Window` / `AD Hit Detection` / `AD Attack Finished` 四种动画通知 | [ADR-0003](../decisions/0003-notify-driven-timing.md) |
| 命中检测 | `AD Hit Detection` 引用 Profile；多体积连续 Sweep 与窗口投射物共享冻结的 Action Serial 上下文 | [ADR-0019](../decisions/0019-profile-driven-continuous-hit-detection.md) |
| 取消与连段 | 当前动作的 `ActionData.CancelRules` 声明谁能取消它；连段跳转由 StateTree 选择下一段 ActionTag | [ADR-0004](../decisions/0004-cancel-rules-in-action-data.md) |
| StateTree→Ability | 任务发送 `ActionTag`，输入驱动任务同时声明 `ConsumedInputTag`；CombatComponent 按输入 Revision 事务化消费，ASC 在已授予 Ability 中按 `AbilityTag` 解析 | [ADR-0007](../decisions/0007-statetree-activates-by-actiontag.md)、[ADR-0035](../decisions/0035-transactional-player-input-buffer.md) |
| 伤害 | `FADDamageRequest` 冻结攻防与倍率，统一公式产出 `FADDamageResult`；GE 消费明确数值，`OnDamageResolved` 回传攻击方 | [ADR-0005](../decisions/0005-attribute-split-and-damage-formula.md) |
| 双角色内容 | BaseMan（Mannequin 验证用）与 Feixue（主验证角色）各一套蓝图/GAS/StateTree 资产 | [ADR-0008](../decisions/0008-dual-character-content.md) |

## 演进方向

R6–R9 架构收敛已完成：角色统一由 CharacterDefinition + AbilitySet 装配，StateTree 只消费快照并提出意图，伤害与受击反应分离。R9 的源码依赖审计确认当前仍有双向 include，因此保持组件化单体；约束见 [ADR-0012](../decisions/0012-retain-componentized-monolith.md)。未完成工作只在 [roadmap](../plans/roadmap.md) 维护。
