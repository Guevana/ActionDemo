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

### 战斗 UI

主战斗 Widget 为 `UI/WBP_MainCombatWidget`，由 Feixue Controller 在本地玩家创建；当前是验证机制联动的最小文本 HUD。`Characters/Feixue/UI/DA_Feixue_CombatUI` 配置四组 Feixue 专属资源与八个关键机制 ActionTag 的观察顺序，`Characters/Feixue/Blueprints/BP_FeixueController` 持有两项引用。UI 配置不保存资源阈值、形态要求、GameplayEffect 或 Cost，资格事实仍以 GA 与 ASC 为准。

### Feixue 攻击资产模组

Feixue 的攻击资产按动作族分布在 `Characters/Feixue/GAS/`，由 `DA_FeixueAbilitySet` 授予并由 `ST_Feixue_Combat` 按 ActionTag 选择；资产目录是具体段数、Montage、CancelRules 与 StateTree 接线的事实源。当前目录包含普通攻击、爆发地面攻击（含 `BurstAttack_6Pro`）、爆发空攻、爆发特殊攻击和爆发空中特殊攻击族。特殊攻击使用 `Input/Player/IA_SpAttack`，其 Native 输入语义为 `Input.StartSpAttack`。

攻击族的 ActionTag 由 [GameplayTag 表](gameplay-tags.md) 维护；新增或改名资产时，必须在编辑器内同步 AbilitySet、InputConfig、StateTree 与 Montage 通知，并按 [新增攻击动作](../guides/add-combat-action.md) 验证。

## Montage 通知约定

| 通知 | 用途 | 要求 |
|---|---|---|
| `AD Attack Finished` | 释放攻击动作所有权 | 每个自动播放的攻击 Montage 必配；长收刀时放在收刀段前 |
| `AD Dodge Finished` | 标记闪避段完成并决定移动/站定衔接 | 每个闪避 Montage 放在闪避段与站定段分界；有输入时 Ability 在此退出，无输入时继续站定段 |
| `AD Aerial Descent` | 标记空中攻击进入实际下坠 | 普通 `AerialAttackBase` 放在攻击段与根运动下坠尾段分界；`LandingAttack` 在所配 Start 内只放一个，位于升空最高点或开始下砸处 |
| `AD Combo Window` | 连段衔接时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Action Cancel Window` | 技能和闪避取消时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Hit Detection` | 命中窗口 | 必须引用 `UADHitDetectionProfile`；通知只决定有效期，形状、锚点、采样和投射物由 Profile 配置 |
| `AD Camera Frame` | 动作镜头窗口 | 配置 Camera Rig、可选 Parameter Provider Class、`OrderKey` 与视角输入冻结；Provider 在 NotifyTick 中动态写 Rig 参数 |
| `MotionWarping` | 攻击位移修正 | Target 名与 ActionData 的 `LockOnWarpTargetName` 一致 |

空中攻击 Montage 引用的位移动画序列必须启用 Root Motion，AnimBP 使用 Montage Root Motion。空战不再提供统一高度归一化或 `AerialAnchor`；需要特殊位移协议时新增专用 Ability 子类。

下落攻击必须继承 `UADGameplayAbility_LandingAttack`，并在 GA 上明确配置 `StartSectionName`、`LoopSectionName`、`EndSectionName`（默认 `Start`、`Loop`、`End`）。三者必须有效且互不相同；同一 Montage 按时间顺序放置所配 Start、Loop、End，建立 Start→Loop、Loop→Loop、End 不回环。Start 内必须在升空最高点或开始下砸处放且只放一个 `AD Aerial Descent`；`AD Attack Finished` 只能位于所配 End。通知前以 Flying 消费完整升空根运动，通知后以 Falling 让动画提供水平根运动、重力提供竖直位移，落地事件负责跳转 End。具体 GA/DA、AbilitySet、取消规则和 StateTree 接续仍由编辑器资产决定。

Jump Ability 的派生 GA 必须配置正数 `JumpHeight`，同时配置不同的原地跳和前跳 Montage。`ForwardJumpRequiredTag` 决定何时选择前跳，默认 `State.Sprint`：角色 ASC 精确持有该标签时为 ForwardJump，否则为 StandingJump。两类 Montage 引用的序列都要启用 Root Motion；跳跃 Z 轴由 Jump Ability 根据高度与当前重力换算，前跳动画的水平根运动在 Falling 阶段驱动胶囊位移。

动作 Camera Rig 若需要动态调参，先在 Rig Interface 暴露 Blendable 或 Data 参数，再从 `UADCameraParameterProvider` 派生蓝图/C++ 类，并配置到 `AD Camera Frame.ParameterProviderClass`。Blueprint Provider 在 `UpdateCameraParameters` 中从 Context 读取角色、窗口进度等运行时事实，对 Context 的 `CameraData` 调用该 Rig 的 `Set Camera Rig Parameters` 节点；它会在每个 NotifyTick 生效。需要读取锁定目标时从 Context 的 PlayerCharacter 查询 TargetingComponent，或把目标作为 Rig Data 参数写入。

UE 5.8 的 Shared Camera Data 属于整个 Evaluation Context：同一 Rig 的多个并发实例无法通过公开 API 持有不同参数。此类需求使用不同 Evaluation Context 或把计算放进自定义 Camera Node，不能仅依赖 `FCameraRigInstanceID`。

## 命中 Profile 约定

- Profile 与使用它的角色内容放在同一模块的 `HitProfiles/` 目录；共享和敌人内容不得引用 Feixue 专属 Profile。
- 高速近战优先用多个贴骨 Sphere/Capsule/Box 贴合可见轨迹，不用扩大单盒体补偿低帧率；连续路径由组件按 `MaxPathError` 自动采样。
- 范围攻击按语义选择角色根节点跟随、出招世界位置快照或锁定目标位置快照。无锁定目标时目标快照体积禁用，不回退到攻击者位置。
- `MeshSegmentFollow` 只用于迁移或确实需要双锚点的 Box；不得把它重新当成所有攻击的默认方案。
- 投射物 Profile 在 Notify Begin 生成 `AADCombatProjectile` 派生类，Notify End 或 Action Serial 失效时销毁；首期只支持首击/场景碰撞销毁。
- `ad.HitDetection.Debug 1` 绘制当前判定体，`2` 额外绘制采样轨迹和命中点；该状态不写入资产。

## 输入与敌人配置

- `UADInputConfigData`：MappingContext 与战斗绑定；Move/Look 由 PlayerController 属性配置。
- `UADCharacterDefinition`：角色的 AttributeSet、AbilitySet、启动 GE、StateTree 和输入配置，是唯一装配来源；角色 EndPlay 按保存句柄回收其授予。
- BaseMan、Feixue 和 CommonMelee 分别由各自的 Definition 装配；动作和启动 GE 不得配置在角色或组件蓝图字段。
- `UADEnemyConfigData`：CommonMelee 的攻击距离、丢失目标距离和感知参数；Ability 与启动 GE 由 `DA_CommonMeleeDefinition` 的 AbilitySet 管理。

## 第三方内容与版本控制

- `Content/ARPG_Samurai/`、`Content/Model/`、`Content/Wuwa/` 是 gitignore 的导入或源资产目录。
- 项目运行所需的精选副本必须进入 `Content/ActionDemo/`，项目资产不得依赖被忽略的源目录。
- `.uasset/.umap` 必须由 Git LFS 跟踪。
- 资产移动与改名只在编辑器或 AssetTools 中执行，完成后 Fix Up Redirectors。
