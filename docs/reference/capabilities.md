# 当前能力

本表只描述当前能够验证的项目能力。实现原理见 [战斗运行时链路](../architecture/combat-runtime.md)，尚未完成的工作见 [路线图](../plans/roadmap.md)。

| 能力 | 状态 | 验证入口 |
|---|---|---|
| 三段轻攻击、连段窗口与事务化预输入 | 已验收 | `DevelopMap_1` PIE；自动化测试覆盖最新意图、真实时间过期、Revision 消费与取消矩阵 |
| Profile 驱动的 Niagara 播放与生命周期系统 | 已验收 | `DevelopMap_1` PIE；Attached、AtSocketSnapshot、AtCharacterLocation 与相对旋转调参回归；`ActionDemo.VFX` 自动化测试 |
| Feixue 普通闪避：有输入前闪、无输入后闪、攻击取消及移动/站定衔接 | 已验收 | `DevelopMap_1` PIE；`ActionDemo.AbilitySystem.DodgeMontageSelection` |
| Profile 驱动的连续命中检测、伤害、受击硬直和死亡闭环 | 已验收 | Feixue 普通/爆发/下落攻击与 CommonMelee Profile；30/60/120 FPS、范围边界、多目标、遮挡、取消和死亡清理 PIE 回归 |
| 锁敌、切换、朝向、移动模式与 Motion Warping | 已验收 | `DevelopMap_1` PIE |
| 锁敌安全区构图、玩家中心轨道旋转与 Pitch 限幅 | 已验收 | `DevelopMap_1` PIE；`CR_LockOnFraming`；`ActionDemo.Camera.LockOnFraming` |
| Walk 相机相对锁敌移动/面向目标、Sprint 最终镜头移动/输入朝向、渐进换侧与玩家后方硬约束 | 已验收 | `DevelopMap_1` PIE；`ActionDemo.Movement.LockOnCameraRelative`、`ActionDemo.Camera.LockOnFraming` |
| 锁敌朝向仅在无 Montage 的 Locomotion/空闲阶段生效 | 待验证 | `ActionDemo.Movement.LockOnCameraRelative`；需复验攻击收刀、闪避、跳跃 Montage 期间角色朝向不被覆盖，Montage 结束后恢复 |
| 通用近战敌人感知、追击、攻击和死亡停机 | 已验收 | `CombatTestMap` PIE |
| 动作 Serial、Notify Instance 窗口隔离、条件化取消规则与输入 Revision | 已验收 | `DevelopMap_1` PIE；`Automation RunTests ActionDemo` |
| Feixue 攻击资产模组：爆发地面 1-6Pro、爆发空攻、爆发特殊攻与爆发空中特殊攻 | 待验证 | `Characters/Feixue/GAS/`、`IA_SpAttack`、`ST_Feixue_Combat`；需完成攻击/连段/取消/命中 PIE 回归 |
| 攻击执行拒绝原因与 Montage/Notify 异步诊断写入 StateTree Trace | C++ 首版 | `UADCombatAbilityExecutionTypes`、`PlayCombatAbility` Task Trace 与 `LogActionDemo`；需在 Rewind Debugger/PIE 复验 |
| CombatTestMap 基础战斗场地 | 已验收 | 地图加载、NavMesh 与三名敌人 PIE 冒烟 |
| ActionData、InputConfig、StateTree、GameplayAbility、CharacterDefinition 资产校验规则 | C++ 首版 | DataValidation；规则见 [testing.md](testing.md) |
| 可扩展角色机制层：Tag/Attribute/Active GE 激活条件与 Commit 成功/正常结束 GE 规则 | C++ 首版 | `ActionDemo.AbilitySystem.CharacterMechanicConditions`；完整自动化与资产链路仍需验证 |
| Feixue 本地战斗 UI：四项机制资源与八个关键 GA 的基础机制资格只读联动 | 待验证 | `ActionDemo.AbilitySystem.AbilityAvailabilityQuery`、`ActionDemo.UI.CombatUIViewModel`；C++ 观察层已验证，WBP 尚未接线新的槽位事件，需完成接线后重跑 `DevelopMap_1` PIE |
| Feixue 首期心念→重击→Liberation 解锁链路 | 待验证 | CommonAttack_3/CommonSkill/CommonAttack_4/SwitchAttack_Common、Feixue Definition/AbilitySet；需经蓝图编译、DataValidation 与 PIE 链路验收 |
| Feixue Common Liberation Level Sequence 特写 | C++/资产首版 | `AM_Feixue_Burst01`、`LS_Feixue_Liberation_Common`、`ActionDemo.Camera.CombatSequence.RuntimeRules`；需完成自由/锁敌、正常结束、取消/死亡/换 Pawn 与连续释放 PIE 验收 |
| Feixue Burst 寒意→SpAttack→重击能量链路 | 已验收 | BurstAttack 1–5 在 `Chill < 100` 时允许 Dodge，`Chill >= 100` 路由 SpAttack1；已完成 Chill 99/100 与动作链 PIE 验收 |
| 分层空战 Ability、双入口空连、Jump 接入口与重力下落攻击 | 已验收 | 编辑器 PIE：Jump/上挑接入、普通空连、Landing Start 升空根运动→通知切重力，以及同高度与高台到低台落地进入 End |
| 按住疾跑：按下加速、松开回步行速度 | 已验收 | `DevelopMap_1` PIE；`MoveSpeed` 属性驱动 `MaxWalkSpeed` |

本表“已验收”限于所列验证范围；“待验证”表示仍有验证缺口；“首版”表示实现已存在但不代表完整链路通过。状态以验证证据为准，维护边界见 [文档维护](../guides/maintain-docs.md)。

## 命中卡肉

角色局部时间组件支持确认接触后的双方独立减速、逐 HitProfile 配置、群攻窗口去重、动作取消/死亡清理、Sequence 补偿合成与暂停安全计时。无敌接触有反馈，防御抵消无反馈；单机首期不包含联网时间同步与独立物理模拟冻结。飞雪样例与验证边界见 [资产约定](assets.md) 和 [测试与校验](testing.md)。初始参数可供调试，不代表全部攻击已完成手感验收。

EliteSwordsman 已接入独立 StateTree、五招、霸体局部反馈及防御时间奖励，57 个独立资产通过新进程校验。真实 RHI 生命周期与三分钟自主对战已有通过记录，整套攻防闭环仍待 [路线图](../plans/roadmap.md) 中的防御和视觉验收，不能沿用 CommonMelee 或先前卡肉测试的结论。
