# 架构决策记录（ADR）

一事一文，编号递增，保留已接受 ADR 的原始决策与理由；推翻时新建 ADR 并在旧文头部标注取代关系。允许修正错字、失效链接及状态信息，详见 [文档维护](../guides/maintain-docs.md)。日常变更历史由 Git 保存。

模板：

```markdown
# ADR-NNNN: <标题>
- 状态：已接受 | 已被 ADR-XXXX 取代（日期）
- 背景：<当时面对的问题，1-3 句>
- 决策：<定了什么，1-3 句>
- 后果：<代价与收益、对后续的约束>
```

## 索引

| 编号 | 标题 | 状态 |
|---|---|---|
| [0001](0001-gas-statetree-component-architecture.md) | GAS + StateTree + 组件化单体架构 | 已接受 |
| [0002](0002-action-serial-context.md) | 动作实例 Serial 防迟到回调 | 已接受 |
| [0003](0003-notify-driven-timing.md) | 动画通知作为动作时机唯一来源 | 已接受 |
| [0004](0004-cancel-rules-in-action-data.md) | 取消关系由 ActionData.CancelRules 数据驱动 | 已接受 |
| [0005](0005-attribute-split-and-damage-formula.md) | 属性集拆分与伤害公式 | 已接受 |
| [0006](0006-weapon-facts-in-manager-component.md) | 武器运行时事实收口 WeaponManagerComponent | 已被 ADR-0018 取代 |
| [0007](0007-statetree-activates-by-actiontag.md) | StateTree 只按 ActionTag 激活 Ability | 已接受 |
| [0008](0008-dual-character-content.md) | 双角色内容拆分，Feixue 为主验证角色 | 已接受 |
| [0009](0009-refactor-in-copy-and-docs-rebuild.md) | 重构在项目副本执行；文档系统重建 | 已接受（流程约束部分由 ADR-0038 取代） |
| [0010](0010-docs-as-code-contracts.md) | 文档采用仓库内 Docs-as-Code 契约 | 已接受（检查与规则作用域由 ADR-0038 澄清） |
| [0011](0011-definition-driven-character-assembly.md) | Definition 驱动统一角色装配 | 已接受 |
| [0012](0012-retain-componentized-monolith.md) | R9 保留组件化单体 | 已接受 |
| [0013](0013-aerial-combat-root-motion-session.md) | 空战会话组件与 Flying 根运动 | 已被 ADR-0014 取代 |
| [0014](0014-specialized-aerial-abilities-and-gravity-landing.md) | 专用空战 Ability 与重力下落攻击 | 已接受 |
| [0015](0015-gameplay-camera-system-migration.md) | 镜头系统迁移到 Gameplay Camera System | 已接受 |
| [0016](0016-gameplay-camera-final-mechanism.md) | 镜头系统最终机制：通知驱动 rig 与 AimAtActor | 已被 ADR-0017 取代 |
| [0017](0017-parameterized-combat-camera-runtime.md) | 动态参数动作相机运行层 | 已接受（锁敌部分由 ADR-0022、大招部分由 ADR-0032 取代） |
| [0018](0018-remove-equipment-weapon-system.md) | 移除装备武器运行时系统 | 已接受 |
| [0019](0019-profile-driven-continuous-hit-detection.md) | Profile 驱动的连续命中检测 | 已接受 |
| [0020](0020-gas-owned-character-mechanics.md) | GAS 持有角色机制事实，Ability 统一资格与成功结算 | 已接受 |
| [0021](0021-ui-observes-gas-mechanic-availability.md) | UI 只读观察 GAS 机制资格 | 已接受 |
| [0022](0022-lock-on-safe-zone-framing.md) | 锁敌安全区构图与 Pitch 限幅 | 已接受（部分取代 ADR-0017） |
| [0023](0023-camera-relative-lock-on-movement-and-rear-constraint.md) | 相机相对锁敌移动与玩家后方约束 | 已接受（补充 ADR-0022） |
| [0024](0024-ad-motionwarping-collision-and-landing-safety.md) | AD MotionWarping 统一窗口级碰撞与落点校验 | 已被 ADR-0025 取代 |
| [0025](0025-ad-motionwarping-ignore-only.md) | AD MotionWarping 仅保留穿敌碰撞作用域 | 已接受 |
| [0026](0026-motionwarping-target-offsets-per-notify.md) | MotionWarping Target 偏移归通知窗口 | 已被 ADR-0027 取代 |
| [0027](0027-remove-motionwarping-offset-compatibility-fields.md) | 移除 MotionWarping 偏移兼容字段 | 已接受 |
| [0028](0028-enemy-hit-reaction-component-and-statetree.md) | 敌人受击事实归组件，StateTree 编排表现 | 已被 ADR-0029 取代 |
| [0029](0029-enemy-hit-reaction-notify-orchestration.md) | StateTree 编排敌人受击，动画通知结束动作段 | 已被 ADR-0030 取代 |
| [0030](0030-enemy-hit-reaction-montage-sections.md) | 统一 Montage Section 持有敌人受击 Pose | 已被 ADR-0031 取代 |
| [0031](0031-enemy-hit-reaction-dual-montage-component-flow.md) | 双 Montage 与组件内受击流程 | 已接受 |
| [0032](0032-level-sequence-liberation-cinematics.md) | 大招特写使用 Level Sequence | 已接受（部分取代 ADR-0017） |
| [0033](0033-combat-audio-profile-driven-dual-entry.md) | 战斗音效采用 Profile 数据驱动双入口 | 已接受 |
| [0034](0034-montage-profile-component-combat-vfx.md) | 攻击特效采用 Montage + Profile + Component | 已接受 |
| [0035](0035-transactional-player-input-buffer.md) | 玩家预输入采用真实时间最新意图与 Revision 消费 | 已接受 |
| [0036](0036-confirmed-hit-payload-combat-vfx.md) | 命中特效消费冻结的确认命中 Payload | 已接受 |
| [0037](0037-predicted-melee-defense.md) | 近战预测防御与窗口身份 | 已接受 |
| [0038](0038-scoped-project-constraints.md) | 项目约束按作用域维护，验证按影响分层 | 已接受 |
| [0039](0039-character-hit-stop-time-ownership.md) | 命中卡肉与角色时间写入所有权 | 已接受（完美闪避部分由 ADR-0041 取代） |
| [0040](0040-elite-armor-hit-feedback.md) | 强敌霸体与局部受击反馈 | 已接受 |
| [0041](0041-defense-time-rewards.md) | 防御成功后的来源时间奖励 | 已接受 |
| [0042](0042-ui-observes-input-intent.md) | UI 观察输入意图而非执行结果 | 已接受 |
