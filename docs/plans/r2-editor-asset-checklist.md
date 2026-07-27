# R2 编辑器资产整理清单（需在 UE 编辑器内执行）

> 来源：`refactoring-plan.md` 阶段 R2。以下操作涉及资产移动/改名/引用修复，必须在编辑器（或 AssetTools/Python commandlet）内执行以生成并清理 Redirector；已在无头环境完成的部分（垃圾资产删除、gitignore、utrace 清理）不在此列。
> 纪律：每完成一批就 Fix Up Redirectors + `CompileAllBlueprints -ProjectOnly` + PIE 冒烟（三段连段/锁敌/受击/死亡）。资产移动不与逻辑修改混提交。

## 1. 引用审计（先做，产出后续步骤的事实依据）
- [x] 通过 Asset Registry 逐资产依赖审计确认：Feixue → BaseMan 为 0，Enemy → BaseMan/Feixue Gameplay 为 0；审计输出在未跟踪的 `Saved/R2Audit/boundary-audit.json`。
- [x] 验证 Skill 闭环：`IA_Skill` 绑定 → `Input.Skill` → `GA_CommonSkill` 已在 Feixue 启动授予列表，ActionData 已接线；表现待最终 PIE 验收。
- [x] `BP_BasePlayerCharacter` 保留并上提 Shared，改名为 `BP_PlayerCharacterBase`。

## 2. 拼写与命名修正（编辑器内 Rename + Fix Up Redirectors）
- [x] `ST_Fexue_Combat` → `ST_Feixue_Combat`
- [x] `GA_Enemy_ReciveHit` → `GA_Enemy_ReceiveHit`
- [x] `WBP_TargetLockMaker` → `WBP_TargetLockMarker`
- [ ] `BP_Feixue_weapon` → `BP_Feixue_Weapon`；`feixueWeapon` → `SK_Feixue_Weapon`；`feixueWeapon_Skeleton` → `SKEL_Feixue_Weapon`
- [ ] `feixue_RootFixed_SkeletalMesh` → `SK_Feixue`；`_Physics` → `PA_Feixue`；`_Skeleton` → `SKEL_Feixue`
- [ ] `BP_Gamemode_dev` → `BP_GameMode_Dev`
- [x] `GE_Feixue_StartupAttribute` → `GE_Feixue_InitialAttributes`（与 BaseMan/Enemy 命名对齐）
- [x] `DA_Feixue_InputConfig` → `DA_FeixueConfig`（与 `DA_BaseManConfig`/`DA_EnemyConfig` 对齐）
- [x] `BP_Feixue_Controller` → `BP_FeixueController`（与 `BP_BaseManController` 对齐）
- [ ] `Anim_Ui_Chip_Loop`、`AttackBurst06pro` 等大小写异常在去重时顺带统一

## 3. 目录重组（目标树见 refactoring-plan.md §6）
- [x] `Asset/Player/**` → `Characters/Shared/Mannequin/{Meshes,Materials,Animations/Sequences,Animations/Montages}`
- [x] `Asset/Player_Feixue/**` → `Characters/Feixue/{Meshes,Materials,Animations/Sequences,Animations/Montages,Weapons}`
- [x] `Asset/Enemy/**` → `Enemies/CommonMelee/Animations`
- [x] `Character/Player/BaseMan/**` → `Characters/BaseMan/{Blueprints,GAS,StateTree}`；Feixue 逻辑同理；已消除 Feixue 的 `GAS/GA/` 冗余层
- [x] `Character/Enemy/**` → `Enemies/CommonMelee/{Blueprints,GAS,StateTree}`
- [x] `Asset/Weapon/Sword/BusterSwordFF7_merged/StaticMeshes/**` → `Items/Weapons/BusterSword/`，并按真实资产类改名为 `SM_/SK_/SKEL_BusterSword`
- [ ] `Item/Weapon` → `Items/Weapons`；`Map` → `Maps`（含 `TestMapMaterials`）
- [ ] 每批移动后：Fix Up Redirectors，确认 Content 里无残留 Redirector

## 4. Feixue 动画序列归档与重复审计

- [x] 272 个序列已统一为 `AS_Feixue_*`，归档到 Locomotion、Attack、Skill、Burst、Hit、Interact；15 组语义重名资产的源 MD5 不同，保留为稳定 Variant。未发现可安全证明动画数据相同的资产，因此本批未删除序列；审计与映射位于未跟踪的 `Saved/R2Audit/`。
重点比对已覆盖 Move、Skill、Burst、Stand1_Action、Jump 与 Limit 族。名称相似的资产在源 MD5、压缩大小或引用关系上存在差异，未按名称猜测删除。

## 5. StateTree 枚举残留清理（与 C++ 联动）
- [ ] 打开并重新保存 `ST_Feixue_Combat`（当前序列化了隐藏枚举值 `InComboWindow`）与 `ST_PlayerCombat`（`InCancelWindow`），让 `CombatCurrentAction` 条件落到当前可见枚举值
- [ ] 资产重存后，删除 `ADStateTreeCondition_CombatCurrentAction.h` 中的 `InComboWindow`/`NotInComboWindow` Hidden 兼容枚举值并编译验证

## 6. 断引用修复（新克隆当前会丢引用）
- [x] `BS_EightDirect_Walk` 所需序列已复制为 `AS_Shared_Walk_Forward_Left` 并重指向，项目资产对 `/Game/ARPG_Samurai` 的依赖为 0
- [x] 逐资产依赖与加载复核未发现 `/Game/Wuwa` 依赖；该风险为旧文档误报，无需重指向
- [ ] 修复后执行一次干净克隆（或 `git clean -xdf` 后）开图验证零丢引用

## 7. 验证地图
- [ ] 按 refactoring-plan.md §7 场景清单重建 `CombatTestMap`（原 `MCP_CombatTestArena` 从未提交），放入 `Maps/`

## 8. 资产内旧 GameplayTag 迁移（2026-07-26 CompileAllBlueprints 实证，属于失效数据）
- [x] `GA_Enemy_NormalAttack`：`AbilityTag` 与 `ActivationOwnedTags` 已迁移为敌人专属 `Ability.Enemy.CommonAttack.1`
- [x] `GA_Player_LightAttack_1-3`：`AbilityTag` 与 `ActivationOwnedTags` 已迁移为 `Ability.CommonAttack.1-3`
- [x] `DA_BaseManConfig`：锁敌绑定已迁移为 `Input.LockTarget`
- [x] 修复后 `CompileAllBlueprints` 为 0 errors / 0 failed loads / 0 Invalid GameplayTag

## 9. 动画蓝图遗留警告（非重构引入，顺带清理）
- [ ] `ABP_BaseMan` / `ABP_Feixue`：Idle/Run/Walk 状态机转换条件未连接（每个 ABP 4 条 "will never be taken"）
- [ ] `ABP_Feixue`：`MainStateMachine` 入口节点未连接任何状态
