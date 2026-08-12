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

通用玩家基类位于 `Characters/Shared/Blueprints/BP_PlayerCharacterBase`；通用闪避与锁敌 Ability 位于 `Characters/Shared/GAS/`。敌人逻辑和表现位于 `Enemies/CommonMelee/`，Gameplay 资产不得引用具体玩家角色目录。

## Montage 通知约定

| 通知 | 用途 | 要求 |
|---|---|---|
| `AD Attack Finished` | 释放攻击动作所有权 | 每个自动播放的攻击 Montage 必配；长收刀时放在收刀段前 |
| `AD Combo Window` | 连段衔接时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Action Cancel Window` | 技能和闪避取消时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Hit Detection` | 命中窗口 | 配置角色或装备武器来源、双插槽和盒体截面 |
| `MotionWarping` | 攻击位移修正 | Target 名与 ActionData 的 `LockOnWarpTargetName` 一致 |

## 输入与敌人配置

- `UADInputConfigData`：MappingContext 与战斗绑定；Move/Look 由 PlayerController 属性配置。
- `UADCharacterDefinition`：角色的 AttributeSet、AbilitySet、启动 GE、StateTree、输入和武器配置；Definition 存在时是唯一装配来源，角色 EndPlay 按保存句柄回收其授予。
- 角色基类旧启动字段和 `UADEnemyConfigData` 的 Ability/GE 字段只在 Definition 缺失时兼容；BaseMan、Feixue 和 CommonMelee 已由各自的 Definition 唯一装配，新内容不得使用旧字段。
- `UADEnemyConfigData`：CommonMelee 只保留攻击距离、丢失目标距离和感知参数；Ability 与启动 GE 由 `DA_CommonMeleeDefinition` 的 AbilitySet 管理。

## 第三方内容与版本控制

- `Content/ARPG_Samurai/`、`Content/Model/`、`Content/Wuwa/` 是 gitignore 的导入或源资产目录。
- 项目运行所需的精选副本必须进入 `Content/ActionDemo/`，项目资产不得依赖被忽略的源目录。
- `.uasset/.umap` 必须由 Git LFS 跟踪。
- 资产移动与改名只在编辑器或 AssetTools 中执行，完成后 Fix Up Redirectors。
