# ADR-0031: 双 Montage 与组件内受击流程

- 状态：已接受
- 背景：ADR-0030 让统一 Montage Session 跨越多个 StateTree 子状态。Task 退出和 Session 生命周期由不同对象管理，导致旧实例被销毁后后续阶段仍尝试复用，并产生长期残留的 `State.Hit.React`。
- 决策：GAS 仍只提交实际生效且非致死的 `FADResolvedCombatHit`；`UADEnemyHitReactionComponent` 独占 Ground/Air 内部步骤、Reaction Serial、计数、计时、移动模式以及 Montage Section 跳转。StateTree 只观察 `Ground` 与 `Air` 两个宏观模式并等待组件结束。CommonMelee 分别使用 `AM_EnemyHit_Ground` 与 `AM_EnemyHit_Air`；持续 Pose 由各自 Hold Section 自循环保持，不再用动画通知推进流程。初次上挑忽略 HitProfile 水平速度，以定时 Flying 完成恒速竖直上升和原地滞空，再从零速度切 Falling；后续空中命中直接刷新滞空。空中落地必须经过 LandingDown 与 DownHold，不能继续保持 AirHold。
- 后果：Montage Session 不再跨 StateTree Task 交接，Section 缺失、Montage 被外部停止或播放失败时会记录一次 Error 并按逻辑计时降级完成，不能永久持有受击标签。地面累计、空中滞空、落地等待和起身时机由 DataAsset 配置；StateTree 不再表达微观动画阶段。代价是组件 Tick 必须严格处理冻结、死亡和落地事实，并用 Reaction Serial 隔离旧流程。
