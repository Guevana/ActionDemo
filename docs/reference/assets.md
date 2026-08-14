# 资产组织与编辑器配置

事实源是 Content 目录和 UE 资产注册表；本文件记录跨资产约定与验证入口。命名规范见 [conventions.md](../guides/conventions.md)。

## 验证入口

- 默认地图：`Content/ActionDemo/Maps/DevelopMap_1.umap`，GameMode 为 `Content/ActionDemo/Core/Blueprints/BP_GameMode_Dev.uasset`。
- 战斗测试地图：`Content/ActionDemo/Maps/CombatTestMap.umap`，用于玩家、三名近战敌人、NavMesh 与战斗闭环回归。

## 双角色内容

| | BaseMan | Feixue |
|---|---|---|
| 定位 | 共享系统测试替身 | 主验证角色 |
| 蓝图 | `Characters/BaseMan/Blueprints/` | `Characters/Feixue/Blueprints/` |
| 配置与 GAS | `Characters/BaseMan/GAS/` | `Characters/Feixue/GAS/` |
| StateTree | `Characters/BaseMan/StateTree/` | `Characters/Feixue/StateTree/` |
| 美术 | `Characters/Shared/Mannequin/` | `Characters/Feixue/` |

通用玩家基类位于 `Characters/Shared/Blueprints/BP_PlayerCharacterBase`；共享闪避与锁敌 Ability 位于 `Characters/Shared/GAS/`。敌人逻辑和表现位于 `Enemies/CommonMelee/`；共享与敌人 Gameplay 资产不得反向引用具体玩家角色目录。

Feixue 的普通闪避由 `Characters/Feixue/GAS/GA_Feixue_Dodge` 配置，前向与后向表现分别使用 `AM_Feixue_Move_F`、`AM_Feixue_Move_B`。完美闪避 Montage 与判定仍属于 [roadmap](../plans/roadmap.md) 中的未完成项。

## Montage 通知约定

| 通知 | 用途 | 要求 |
|---|---|---|
| `AD Attack Finished` | 释放攻击动作所有权 | 每个自动播放的攻击 Montage 必配；长收刀时放在收刀段前 |
| `AD Dodge Finished` | 标记闪避段完成并决定移动/站定衔接 | 每个闪避 Montage 放在闪避段与站定段分界；有输入时 Ability 在此退出，无输入时继续站定段 |
| `AD Aerial Descent` | 标记普通空中攻击段结束并锁定下坠 | `NotifyDrivenTail` 空中 Montage 放在攻击段与根运动下坠尾段分界；`ImmediateLoopUntilLanding` 下落攻击不配置该通知 |
| `AD Combo Window` | 连段衔接时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Action Cancel Window` | 技能和闪避取消时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Hit Detection` | 命中窗口 | 配置角色或装备武器来源、双插槽和盒体截面 |
| `MotionWarping` | 攻击位移修正 | Target 名与 ActionData 的 `LockOnWarpTargetName` 一致 |

空中攻击 Montage 引用的位移动画序列必须启用 Root Motion，AnimBP 使用 Montage Root Motion；启用高度校准的动作统一使用独立固定 Target `AerialAnchor`，不得复用锁敌 `AttackTarget`。

下落攻击在 `AerialSettings` 选择 `ImmediateLoopUntilLanding`，并使用同一 Montage 的 Start、Loop、Landing 三个 Section（默认名 `Start`、`Loop`、`End`）。Montage 必须配置 Start→Loop、Loop→Loop，且 `AD Attack Finished` 位于 Landing Section；落地事件负责跳转 End，不能用完成通知提前结束循环。角色 AerialCombatConfig 的 `ImmediateLoopMinimumDescentSpeed` 默认 600 cm/s，运行时会尝试在 Loop 根运动不足时补充世界下落位移；普通 `NotifyDrivenTail` 空攻不受该参数影响。该参数目前不能保证高平台到低平台的落地，已知边界见 [roadmap](../plans/roadmap.md)。具体 GA/DA、AbilitySet、取消规则和 StateTree 接续仍由编辑器资产决定。

Jump Ability 的派生 GA 必须同时配置原地跳和前跳 Montage，且不能引用同一资产。两类 Montage 引用的序列都要启用 Root Motion；跳跃 Z 轴仍由 `FixedJumpHeight` 的物理初速度控制，前跳动画的水平根运动在 Falling 阶段驱动胶囊位移。Feixue 当前已有 `AM_Feixue_Jump_Walk_LF`，其余 `AS_Feixue_Jump_Walk_*`、`AS_Feixue_Jump_Run_*` 需要按实际根轨迹制作对应 Montage，再分别配置到 `GA_Feixue_Jump`。

## 输入与敌人配置

- `UADInputConfigData`：MappingContext 与战斗绑定；Move/Look 由 PlayerController 属性配置。
- `UADCharacterDefinition`：角色的 AttributeSet、AbilitySet、启动 GE、StateTree、输入和武器配置，是唯一装配来源；角色 EndPlay 按保存句柄回收其授予。
- BaseMan、Feixue 和 CommonMelee 分别由各自的 Definition 装配；动作、启动 GE 和武器不得配置在角色或组件蓝图字段。
- `UADEnemyConfigData`：CommonMelee 的攻击距离、丢失目标距离和感知参数；Ability 与启动 GE 由 `DA_CommonMeleeDefinition` 的 AbilitySet 管理。

## 第三方内容与版本控制

- `Content/ARPG_Samurai/`、`Content/Model/`、`Content/Wuwa/` 是 gitignore 的导入或源资产目录。
- 项目运行所需的精选副本必须进入 `Content/ActionDemo/`，项目资产不得依赖被忽略的源目录。
- `.uasset/.umap` 必须由 Git LFS 跟踪。
- 资产移动与改名只在编辑器或 AssetTools 中执行，完成后 Fix Up Redirectors。
