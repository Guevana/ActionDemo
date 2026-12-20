# 当前能力

本表只描述当前能够验证的项目能力。实现原理见 [战斗运行时链路](../architecture/combat-runtime.md)，尚未完成的工作见 [路线图](../plans/roadmap.md)。

| 能力 | 状态 | 验证入口 |
|---|---|---|
| 三段轻攻击、连段窗口与事务化预输入 | 已验收 | `DevelopMap_1` PIE；自动化测试覆盖最新意图、真实时间过期、Revision 消费与取消矩阵 |
| Profile 驱动的 Niagara 播放与生命周期系统 | 已验收 | `DevelopMap_1` PIE；Attached、AtSocketSnapshot、AtCharacterLocation 与相对旋转调参回归；`ActionDemo.VFX` 自动化测试 |
| 地面贴花与命中特效 | 专项验证 | `ActionDemo.VFX.Attachment.ComponentResolution` 检查 `AtCharacterFeet` 对胶囊缩放和台阶高度的处理。精英生命周期测试复核重斩与突进贴花的落点。`ActionDemo.Time.PIE.Samples` 比较四档实际生成的命中特效缩放 |
| Feixue 普通闪避：有输入前闪、无输入后闪、攻击取消及移动/站定衔接 | 已验收 | `DevelopMap_1` PIE；`ActionDemo.AbilitySystem.DodgeMontageSelection` |
| Profile 驱动的连续命中检测、伤害、受击硬直和死亡闭环 | 已验收 | Feixue 普通/爆发/下落攻击与 CommonMelee Profile；30/60/120 FPS 上限、范围边界、多目标、遮挡、取消和死亡清理 PIE 回归 |
| 锁敌、切换、朝向、移动模式与 Motion Warping | 专项验证 | `ActionDemo.Feixue.PIE.TargetSwitch` 在三名敌人之间切换，检查已出手的攻击仍锁定原目标，完整收刀后转向新目标。`DevelopMap_1` 另覆盖移动与 Motion Warping |
| 锁敌安全区构图、玩家中心轨道旋转与 Pitch 限幅 | 已验收 | `DevelopMap_1` PIE；`CR_LockOnFraming`；`ActionDemo.Camera.LockOnFraming` |
| Walk 相机相对锁敌移动/面向目标、Sprint 最终镜头移动/输入朝向、渐进换侧与玩家后方硬约束 | 已验收 | `DevelopMap_1` PIE；`ActionDemo.Movement.LockOnCameraRelative`、`ActionDemo.Camera.LockOnFraming` |
| 锁敌朝向仅在无 Montage 的 Locomotion/空闲阶段生效 | 已验收 | `ActionDemo.Movement.LockOnCameraRelative`、`ActionDemo.Feixue.PIE.Control` 覆盖收刀混出、闪避、跳跃、空攻、疾跑释放和占有恢复 |
| 通用近战敌人感知、追击、攻击和死亡停机 | 已验收 | `CombatTestMap` PIE |
| 动作 Serial、Notify Instance 窗口隔离、条件化取消规则与输入 Revision | 已验收 | `DevelopMap_1` PIE；`Automation RunTests ActionDemo` |
| Feixue 攻击、爆发地面与空战连段 | 专项验证 | `ActionDemo.Feixue.PIE.Ground`、`Aerial`、`Defense` 经 Enhanced Input 验证预输入、地面轻击续段、空中动作、资源路由及收尾。`ActionDemo.Defense.PIE` 单独验证 Hold 与 Pro 选择 |
| 第三方 Niagara 演示地图 | 专项验证 | 冷加载恢复 29 个展示台、24 个交互区和 15 个骨骼网格 Actor。`ActionDemo.Validation.PIE.NiagaraDemo` 覆盖移动、跳跃、E/V 交互及重新占有 |
| BaseMan 共享链路 | 专项验证 | `ActionDemo.Combat.PIE.BaseMan` 从实际 Pawn 装配进入三段轻击，回到 Idle，再覆盖窗口内闪避取消与前后闪避结束 |
| 动作相机参数与视角锁 | 专项验证 | `ActionDemo.Feixue.PIE.Ground` 读取 `Attack04Location` 并检查角色投影。`ActionDemo.Feixue.PIE.Cinematic` 检查重叠、参数恢复、朝向与中断 |
| 攻击拒绝与 Montage 异步诊断 | 追踪、时间轴与帧事件专项通过 | `ActionDemo.Feixue.PIE.Ground` 覆盖未授权、缺缓冲、资源不足和窗口未开。另在临时 PIE 副本中移除结束通知和技能授予，读回 `StateTreeDebugger.TaskEvent`。通过 Rewind Debugger 接口在两次故障间往返定位，核对 `ST_Feixue_Combat` 对应实例、光标时间和 `PlayCombatAbility` 展开的 `RuntimeDiagnostic`、`FailureReason` 属性与调试文本。回放专项未纳入常规自动化 |
| CombatTestMap 基础战斗场地 | 已验收 | 地图加载、NavMesh 与三名敌人 PIE 冒烟 |
| ActionData、InputConfig、StateTree、GameplayAbility、CharacterDefinition 校验 | 专项验证 | DataValidation 和负例测试。各类资产的规则见 [testing.md](testing.md) |
| 角色机制条件和成功规则 | 专项验证 | `ActionDemo.AbilitySystem.CharacterMechanicConditions` 检查 Tag、Attribute、持续 GE 和激活条件。飞雪 PIE 覆盖资源结算、动作取消与解锁 |
| Feixue 本地战斗 UI | 数据链已验证 | `ActionDemo.AbilitySystem.AbilityAvailabilityQuery`、`ActionDemo.UI.CombatUIViewModel`、`ActionDemo.Feixue.PIE` 覆盖四项资源、八个 GA 的只读资格、换 Pawn 与特写。`WBP_Feixue_CombatHUD` 已接入属性、技能和输入事件，普通与爆发形态使用不同资源条 |
| Feixue 心念、重击与 Liberation 解锁 | 专项验证 | `ActionDemo.Feixue.PIE.Ground` 验证资源不足、技能与三段连击积累、重击消耗、正常结束解锁和切换 |
| Feixue 两套 Liberation 特写 | 专项验证 | `AM_Feixue_Burst01` 对应 `LS_Feixue_Common_NoRole`，`AM_Feixue_Burst02` 对应 `LS_Feixue_Burst`。`ActionDemo.Feixue.PIE.Ground` 覆盖正常返回与取消重试，`ActionDemo.Feixue.PIE.Cinematic` 覆盖入爆发的四向坐标、锁敌、换 Pawn 和死亡 |
| Feixue Burst 寒意→SpAttack→重击能量链路 | 已验收 | BurstAttack 1–5 在 `Chill < 100` 时允许 Dodge，`Chill >= 100` 路由 SpAttack1；已完成 Chill 99/100 与动作链 PIE 验收 |
| 分层空战 Ability、双入口空连、Jump 接入口与重力下落攻击 | 已验收 | 编辑器 PIE：Jump/上挑接入、普通空连、Landing Start 升空根运动→通知切重力，以及同高度与高台到低台落地进入 End |
| 按住疾跑：按下加速、松开回步行速度 | 已验收 | `DevelopMap_1` PIE；`MoveSpeed` 属性驱动 `MaxWalkSpeed` |

本表“已验收”限于所列验证范围；“待验证”表示仍有验证缺口；“首版”表示实现已存在但不代表完整链路通过。状态以验证证据为准，维护边界见 [文档维护](../guides/maintain-docs.md)。

## 命中卡肉

角色局部时间组件支持确认接触后的双方独立减速、逐 HitProfile 配置、群攻窗口去重、动作取消/死亡清理、Sequence 补偿合成与暂停安全计时。无敌接触有反馈，防御抵消无反馈；单机首期不包含联网时间同步与独立物理模拟冻结。飞雪样例与验证边界见 [资产约定](assets.md) 和 [测试与校验](testing.md)。飞雪的 17 个命中配置已分档，实机手感和声音辨识度仍待人工体验。

EliteSwordsman 的五招在 `ActionDemo.Enemy.Elite.PIE` 中按 30、60、120 FPS 上限检查攻击生命周期、逐刀防御、障碍物、背后与高差。每档在各招的选招距离内逐刀检查 8 个窗口的实际接触、表面位置和刀刃姿态偏差。霸体反馈对照使用相同动作时刻的两名敌人，同时采样头部和刀刃。重斩地环和突进冰纹已在渲染帧中确认可见。不同设备上的帧率和实战辨识度见[路线图](../plans/roadmap.md)。
