# ADR-0007: StateTree 只按 ActionTag 激活 Ability

- 状态：已接受（2026-07-14）
- 背景：StateTree 任务早期直接配置具体 AbilityClass，使决策资产与角色动作表绑死——每个角色都要复制整棵树，换实现要改决策资产。
- 决策：`UADStateTreeTask_PlayCombatAbility` 只保存 ActionTag；ASC 在已授予 Ability 中按 `UADGameplayAbility::AbilityTag` 解析并激活目标实例（复用取消规则判定）。
- 后果：同一棵 StateTree 理论上可驱动动作语义相同、Ability 实现不同的角色；是重构 R7"StateTree 产生意图、解析层映射执行"的第一步。旧资产里的 AbilityClass 绑定字段已移除。
