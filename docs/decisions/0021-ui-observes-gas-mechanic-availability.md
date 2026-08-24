# ADR-0021: UI 只读观察 GAS 机制资格

- 状态：已接受（2026-08-24）
- 背景：Feixue HUD 需要显示角色专属资源与 GA 是否满足基础机制，但若 Widget 直接读取 AttributeSet、活动 GE 或复制 GA 条件，会形成第二套机制事实和不一致的资格判定。
- 决策：UI 通过 PlayerController 持有的观察配置与 `UADCombatUIViewModel` 只读订阅 ASC；GA 资格统一由 `UADAbilitySystemComponent::QueryAbilityAvailabilityByActionTag` 评估已授予、`CanActivateAbility` 与 `CanCommitAbility`。该状态明确不包含取消规则、StateTree 路由、空战入口和输入缓冲，因此命名为 `bMechanicallyAvailable`。
- 后果：Widget 不接触或修改 GAS 事实，角色资源与关键 GA 可通过配置扩展；代价是“基础机制满足”不承诺当前输入一定能执行，限时状态使用事件加 0.1 秒定时刷新，完整即时执行资格仍以真实 ASC 执行边界为准。
