# R2 编辑器资产整理清单（需在 UE 编辑器内执行）

> 来源：`refactoring-plan.md` 阶段 R2。以下操作涉及资产移动/改名/引用修复，必须在编辑器（或 AssetTools/Python commandlet）内执行以生成并清理 Redirector；已在无头环境完成的部分（垃圾资产删除、gitignore、utrace 清理）不在此列。
> 纪律：每完成一批就 Fix Up Redirectors + `CompileAllBlueprints -ProjectOnly` + PIE 冒烟（三段连段/锁敌/受击/死亡）。资产移动不与逻辑修改混提交。

## 1. 引用审计（先做，产出后续步骤的事实依据）
- [ ] Reference Viewer 全面梳理跨角色引用：`Character/Player/Feixue/**` 是否引用 `BaseMan/**`（疑点：`DA_Feixue_InputConfig` 的 StartupAbilities 是否含 `GA_Dodge`/`GA_LockTarget`）；`Character/Enemy/**` 是否引用玩家目录资产（疑点：`DA_EnemyConfig` 的 StartupAbilities）。
- [ ] 验证 Skill 闭环：`IA_Skill` 绑定 → `Input.Skill` → `GA_CommonSkill` 是否在启动授予列表；缺则补授予或摘除绑定。
- [ ] `BP_BasePlayerCharacter`（游离于 BaseMan/Feixue 之外）：确认无引用后删除，或并入 BaseMan。

## 2. 拼写与命名修正（编辑器内 Rename + Fix Up Redirectors）
- [ ] `ST_Fexue_Combat` → `ST_Feixue_Combat`
- [ ] `GA_Enemy_ReciveHit` → `GA_Enemy_ReceiveHit`
- [ ] `WBP_TargetLockMaker` → `WBP_TargetLockMarker`
- [ ] `BP_Feixue_weapon` → `BP_Feixue_Weapon`；`feixueWeapon` → `SK_Feixue_Weapon`；`feixueWeapon_Skeleton` → `SKEL_Feixue_Weapon`
- [ ] `feixue_RootFixed_SkeletalMesh` → `SK_Feixue`；`_Physics` → `PA_Feixue`；`_Skeleton` → `SKEL_Feixue`
- [ ] `BP_Gamemode_dev` → `BP_GameMode_Dev`
- [ ] `GE_Feixue_StartupAttribute` → `GE_Feixue_InitialAttributes`（与 BaseMan/Enemy 命名对齐）
- [ ] `DA_Feixue_InputConfig` → `DA_FeixueConfig`（与 `DA_BaseManConfig`/`DA_EnemyConfig` 对齐）
- [ ] `BP_Feixue_Controller` → `BP_FeixueController`（与 `BP_BaseManController` 对齐）
- [ ] `Anim_Ui_Chip_Loop`、`AttackBurst06pro` 等大小写异常在去重时顺带统一

## 3. 目录重组（目标树见 refactoring-plan.md §6）
- [ ] `Asset/Player/**` → `Characters/BaseMan/{Meshes,Materials,Animations/Sequences,Animations/Montages}`
- [ ] `Asset/Player_Feixue/**` → `Characters/Feixue/{Meshes,Materials,Animations/Sequences,Animations/Montages,Weapons}`
- [ ] `Asset/Enemy/**` → `Enemies/CommonMelee/Animations`
- [ ] `Character/Player/BaseMan/**` → `Characters/BaseMan/{Blueprints,GAS,StateTree}`；Feixue 同理；消除 Feixue 的 `GAS/GA/` 冗余层
- [ ] `Character/Enemy/**` → `Enemies/CommonMelee/{Blueprints,GAS,StateTree}`
- [ ] `Asset/Weapon/Sword/BusterSwordFF7_merged/StaticMeshes/**` → `Items/Weapons/BusterSword/`（保留：`BP_TestWeapon` 正在使用 `SKM_BusterSwordFF7_merged`）
- [ ] `Item/Weapon` → `Items/Weapons`；`Map` → `Maps`（含 `TestMapMaterials`）
- [ ] 每批移动后：Fix Up Redirectors，确认 Content 里无残留 Redirector

## 4. Feixue 动画序列去重（约 150+ MB，删除前用 Reference Viewer 确认零引用）
同一动作最多四族命名并存，确认 `ABP_Feixue`/各 Montage 实际引用哪一族后删除其余：
- [ ] `Anim_Blended_BaseAnim_Move_B` vs `Anim_Blended_TaiDaoNv_CommonAnim_AM_Move_B`
- [ ] `Anim_Blended_TaiDaoNv_CommonAnim_Skill01` vs `..._CommonAnim_AM_Skill01`
- [ ] `..._SkillBurst01` vs `..._AM_SkillBurst01`；`..._SkillBurst02_{Start,Loop,End}` 两族
- [ ] `Stand1_Action01` 四份：`Anim_Blended_BaseAnim_*`、`Anim_Blended_TaiDaoNv_CommonAnim_*`、`..._AM_*`、`Anim_AM_*_SEQ1`
- [ ] `Jump_Second_B/F`、`Move_Limit_B/F` 同类比对
- [ ] 去重后把 272 个平铺文件按 `Locomotion/Attack/Skill/Burst/Hit/Interact` 分子目录

## 5. StateTree 枚举残留清理（与 C++ 联动）
- [ ] 打开并重新保存 `ST_Feixue_Combat`（当前序列化了隐藏枚举值 `InComboWindow`）与 `ST_PlayerCombat`（`InCancelWindow`），让 `CombatCurrentAction` 条件落到当前可见枚举值
- [ ] 资产重存后，删除 `ADStateTreeCondition_CombatCurrentAction.h` 中的 `InComboWindow`/`NotInComboWindow` Hidden 兼容枚举值并编译验证

## 6. 断引用修复（新克隆当前会丢引用）
- [ ] `BS_EightDirect_Walk` 引用被 gitignore 的 `/Game/ARPG_Samurai/Animations/Anim_ARPGSamurai_Walk_Forward_Left`：将该动画（连同其依赖）迁移进 `Characters/BaseMan/Animations/Sequences` 后修正引用，或改用已入库动画
- [ ] 14 个 `MI_R2T1Taidaonv*`/`T_R2T1Taidaonv*` 资产引用空目录 `/Game/Wuwa/Feixue`：确认这些悬挂引用是父级贴图路径残留还是实际缺资源；重指向本地副本或重导入，消除加载警告
- [ ] 修复后执行一次干净克隆（或 `git clean -xdf` 后）开图验证零丢引用

## 7. 验证地图
- [ ] 按 refactoring-plan.md §7 场景清单重建 `CombatTestMap`（原 `MCP_CombatTestArena` 从未提交），放入 `Maps/`

## 8. 资产内旧 GameplayTag 迁移（2026-07-26 CompileAllBlueprints 实证，属于失效数据）
- [ ] `GA_Enemy_NormalAttack`：`AbilityTag` 与 `ActivationOwnedTags` 仍是旧标签 `Ability.Attack.Light.01`（已不存在）——敌人攻击动作标签当前无效，改为敌人专属动作标签后重存
- [ ] `GA_Player_LightAttack_1`：`AbilityTag` 仍是 `Ability.Attack.Light.01`，改为 `Ability.CommonAttack.1` 后重存（2/3 段同查）
- [ ] `DA_BaseManConfig`：锁敌绑定 `InputTag` 仍是旧 `Input.Target.Lock`（已不存在）——BaseMan 锁敌输入当前为死配置，改为 `Input.LockTarget` 后重存
- [ ] 修复后 `CompileAllBlueprints` 不应再出现 Invalid GameplayTag 警告

## 9. 动画蓝图遗留警告（非重构引入，顺带清理）
- [ ] `ABP_BaseMan` / `ABP_Feixue`：Idle/Run/Walk 状态机转换条件未连接（每个 ABP 4 条 "will never be taken"）
- [ ] `ABP_Feixue`：`MainStateMachine` 入口节点未连接任何状态
