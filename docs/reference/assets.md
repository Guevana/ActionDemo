# 资产组织与编辑器配置

> 类型：Reference。事实源是 Content 目录与资产本身；本表记录组织约定与验证入口。命名规范见 [guides/conventions.md](../guides/conventions.md)。
> 最后核对：2026-07-27。目标目录树见 [plans/refactoring-plan.md](../plans/refactoring-plan.md) §6；R2 编辑器资产重构已验收。

## 验证入口

- 默认地图：`Content/ActionDemo/Maps/DevelopMap_1.umap`，GameMode 为 `Core/Blueprints/BP_GameMode_Dev`。
- 战斗测试地图：`Content/ActionDemo/Maps/CombatTestMap.umap`；包含 PlayerStart、NavMesh、三名近战敌人与基础测试场地，专用于战斗闭环验收。

## 双角色内容（Feixue 为主验证角色）

| | BaseMan（测试替身） | Feixue（主角色） |
|---|---|---|
| 蓝图 | `Characters/BaseMan/Blueprints/`：BP_BaseMan、BP_BaseManController；共享 ABP 在 `Characters/Shared/Mannequin/Blueprints/` | `Characters/Feixue/Blueprints/`：BP_Feixue、BP_FeixueController、ABP_Feixue |
| 配置 | `Characters/BaseMan/GAS/`：DA_BaseManConfig、GE_BaseMan_InitialAttributes | `Characters/Feixue/GAS/`：DA_FeixueConfig、GE_Feixue_InitialAttributes |
| GAS | `Characters/BaseMan/GAS/`：GA_Player_LightAttack_1-3 + DA_ActionData_LightAttack_1-3 | `Characters/Feixue/GAS/`：GA_Feixue_CommonAttack_1-3 + DA_Feixue_CommonAttack_1-3、GA_Feixue_Dodge、GA_FeixueAttackBase、GA_CommonSkill |
| StateTree | `Characters/BaseMan/StateTree/`：ST_Common、ST_PlayerCombat | `Characters/Feixue/StateTree/`：ST_Feixue_Combat |
| 美术 | `Characters/Shared/Mannequin/`（Mesh、材质、共用动画与 Montage） | `Characters/Feixue/`：Meshes、Materials、Weapons、Animations；272 个序列已按用途分目录并统一为 `AS_Feixue_*` |

通用玩家基类资产已改名并上提为 `Characters/Shared/Blueprints/BP_PlayerCharacterBase`；通用 `GA_Dodge`、`GA_LockTarget` 位于 `Characters/Shared/GAS/`。敌人逻辑与动画统一位于 `Enemies/CommonMelee/`，Gameplay 资产不再引用玩家角色目录。敌人普攻使用专属 `AM_Enemy_NormalAttack`，命中窗口从角色 Mesh 的 `Hit_Start`/`Hit_End` 取样；动画序列和 Skeleton 仍复用 Shared。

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

- `Content/ARPG_Samurai/`（1 GB 动画源包）继续保持 gitignore；`BS_EightDirect_Walk` 所需的唯一序列已复制为 Shared 本地资产，项目资产不再依赖该源包。
- `Content/Model/`、`Content/Wuwa/`：gitignore 的导入根；R2 逐资产依赖审计与加载未发现项目资产引用 `/Game/Wuwa`，旧风险记录已过期。
- Git LFS：全部 `.uasset/.umap` 走 LFS。R2 最终审计共加载 406 个 ActionDemo 资产：0 加载失败、0 Redirector、0 旧根或外部内容依赖。
