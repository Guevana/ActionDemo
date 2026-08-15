# ADR-0013: 空战会话组件与 Flying 根运动

- 状态：已被 ADR-0014 取代（2026-08-15）
- 背景：Feixue 的空中攻击动画以根运动完成升空、定高攻击和下坠；Unreal Engine 在 Falling 时忽略根运动 Z 轴，同时物理 InAir 并不足以表达“一次离地只能打一套空连”和断连锁定。
- 决策：由 `UADAerialCombatComponent` 持有离地周期、连段族、阶段和 Serial；空战 Montage 期间临时使用 Flying 消费三轴根运动，以独立地面锚点校准高度，并由碰撞事实权威落地。GAS 执行动作，StateTree 只选择段落，Notify 只提供时机。
- 后果：空中动作需要额外的 ActionData、根运动、下坠 Notify 与角色级位移配置；换来任意段数/风格复用、迟到回调隔离以及断连、受击、落地的一致恢复。联机预测与移动平台相对锚点留待后续决策。
