# ADR-0026: MotionWarping Target 偏移归通知窗口

- 状态：已被 ADR-0027 取代（2026-08-29）
- 背景：一个攻击 Montage 可包含多个 MotionWarping 窗口，例如接近、穿过与回身；将 Target 位置偏移放在 `ActionData` 会强制它们共享同一套参数。
- 决策：`ActionData` 只负责攻击目标选择和冻结。`AD MotionWarping` 在窗口激活时用自身 Root Motion Modifier 的 `WarpTargetName` 以及自身的前、右、上偏移，从当前动作冻结目标生成 Warp Target。
- 后果：不同窗口可配置独立落点；重叠且落点不同的窗口必须使用不同 Target 名。旧 ActionData 偏移由迁移 Commandlet 逐项复制后保留为隐藏的迁移字段，不再参与运行时。
