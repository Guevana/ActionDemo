# 资产组织与编辑器配置

> 类型：Reference。事实源是 Content 目录与资产本身；本表记录组织约定与验证入口。命名规范见 [guides/conventions.md](../guides/conventions.md)。
> 最后核对：2026-07-26。目标目录树（重构 R2 编辑器阶段迁移后生效）见 [plans/refactoring-plan.md](../plans/refactoring-plan.md) §6。

## 验证入口

- 唯一地图：`Content/ActionDemo/Map/DevelopMap_1.umap`，GameMode 为 `Core/BP_Gamemode_dev`。
- 战斗测试地图：不存在（旧文档记录的 `MCP_CombatTestArena` 从未提交），待重建；仅遗留 `Map/TestMapMaterials/` 材质。

## 双角色内容（Feixue 为主验证角色）

| | BaseMan（测试替身） | Feixue（主角色） |
|---|---|---|
| 蓝图 | `Character/Player/BaseMan/`：BP_BaseMan、BP_BaseManController、ABP_BaseMan | `Character/Player/Feixue/`：BP_Feixue、BP_Feixue_Controller、ABP_Feixue |
| 配置 | DA_BaseManConfig、GE_BaseMan_InitialAttributes | DA_Feixue_InputConfig、GE_Feixue_StartupAttribute |
| GAS | `BaseMan/GAS/`：GA_Player_LightAttack_1-3 + DA_ActionData_LightAttack_1-3、GA_Dodge、GA_LockTarget | `Feixue/GAS/GA/`：GA_Feixue_CommonAttack_1-3 + DA_Feixue_CommonAttack_1-3、GA_Feixue_Dodge、GA_FeixueAttackBase、GA_CommonSkill |
| StateTree | ST_Common、ST_PlayerCombat | ST_Fexue_Combat（拼写错误，R2 改名） |
| 美术 | `Asset/Player/`（UE4 Mannequin + ARPG Samurai 动画） | `Asset/Player_Feixue/`（飞霄模型 + 272 个序列，R2 去重分目录） |

游离的 `BP_BasePlayerCharacter` 待处置（R2 审计后合并或删除）。敌人：逻辑在 `Character/Enemy/`，美术在 `Asset/Enemy/`。

## Montage 通知配置约定

| 通知 | 用途 | 要求 |
|---|---|---|
| `AD Attack Finished` | 攻击释放动作所有权的时点 | **每个自动播放的攻击 Montage 必配**；长收刀放在收刀段之前。漏配时 Ability 保持占用（资产校验器报 Error） |
| `AD Combo Window` | 连段衔接窗口 | 只表示连段时机；能否取消由 CancelRules 决定 |
| `AD Action Cancel Window` | 技能/闪避取消窗口 | 同上 |
| `AD Hit Detection` | 命中窗口 | 配 SocketSource（角色 Mesh / 装备武器）、双插槽名（推荐 `Hit_Start`/`Hit_End`）、盒体截面；插槽缺失或间距过短时该窗口跳过 |
| `MotionWarping` | 攻击位移修正 | `RootMotionModifier_SkewWarp`，Warp Target 名必须与 ActionData 的 `LockOnWarpTargetName`（默认 `AttackTarget`）一致（校验器 Warning） |

## 输入与敌人配置

- `UADInputConfigData`：MappingContexts + 战斗绑定（InputAction → InputTag → DispatchMode，可配高优先级取消与取消失败缓冲）。Move/Look 由 PlayerController 自身属性配置。
- 启动 Ability/属性 GE：配置在角色（基类 `StartupAbilities/StartupAttributeEffects`）或敌人 `UADEnemyConfigData`；授予统一走基类管线。
- `UADEnemyConfigData` 另含 AttackRange、LoseTargetDistance、感知参数。

## 第三方与忽略目录

- `Content/ARPG_Samurai/`（1 GB 动画源包）：gitignore，仅本机存在；`BS_EightDirect_Walk` 引用其中 1 个动画——新克隆会丢引用，R2 需把被引用子集迁入项目目录。
- `Content/Model/`、`Content/Wuwa/`：gitignore 的导入根，当前为空；14 个 Feixue 材质/贴图仍悬挂引用 `/Game/Wuwa/Feixue`（R2 修复）。
- Git LFS：全部 `.uasset/.umap` 走 LFS（当前 434 个，全部位于 `Content/ActionDemo`）。
