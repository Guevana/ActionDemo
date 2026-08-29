# ADR-0028: 敌人受击事实归组件，StateTree 编排表现

- 状态：已被 ADR-0029 取代（2026-08-29）
- 背景：原敌人只在 `ReceiveHit` 后触发固定 HitReact Ability 播放 Montage，无法稳定表达连续地面受击、挑飞周期、滞空刷新、落地倒地、起身和动作冻结。若把计数与计时保存在 StateTree 节点中，树切换或暂停会让战斗事实依赖表现生命周期。
- 决策：伤害仍由 GAS 在 `ReceiveHit` 边界结算；只有实际应用且非致死的伤害生成 `FADResolvedCombatHit`。`UADEnemyHitReactionComponent` 持有阶段、Revision、计数、挑飞周期 Serial、计时和冻结恢复数据，并负责 CharacterMovement、AI 停止和攻击取消等副作用。StateTree 只读取组件快照，以 `Dead > HitReaction > NoTarget/Combat` 选择宏观分支，并按阶段或 Revision 同步可空 Montage。冻结通过 `IADActionFreezableInterface` 作为不切换 StateTree 状态的覆盖层处理。
- 后果：反应逻辑不依赖 Montage 长度或 StateTree 节点驻留时间，迟到 Timer/落地/冻结恢复可由 Serial 和死亡闩锁拒绝；新增敌人可复用组件与接口并仅替换配置和 StateTree 表现。代价是反应组件需要显式保存并恢复 Montage、Movement、寻路和 StateTree Tick 状态，资产必须同时接线反应配置与 HitReact 表现任务。
