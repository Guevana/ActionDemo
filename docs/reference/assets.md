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

Feixue 的闪避由 `Characters/Feixue/GAS/GA_Feixue_Dodge` 配置：普通前/后表现使用 `AM_Feixue_Move_F`、`AM_Feixue_Move_B`，命中 Perfect 窗口后切换到 `AM_Feixue_Move_Limit_F`、`AM_Feixue_Move_Limit_B`。四类 Montage 都使用 `FullBodySlot`、引用已启用 Root Motion 的对应序列，并配置 `AD Dodge Finished`。

### Feixue 材质

Feixue 的角色材质集中在 `Characters/Feixue/TextureV2/`：公共材质函数负责各向异性高光、切线构造、SDF、Lambert 与前后发视角高度约束；面部、眼睛、刘海、头发及上下装使用各自的主材质或实例，纹理统一放在 `TextureV2/Texture/`。`Characters/Feixue/Meshes/SK_Feixue` 是这些分部材质实例的角色装配入口。修改公共函数后必须同时检查面部、双眼、双层刘海、双层头发及衣装实例，避免局部渲染回归。

### 战斗 UI

主战斗 Widget 为 `UI/WBP_MainCombatWidget`，由 Feixue Controller 在本地玩家创建。C++ 侧 `UI/Widgets/ADCombatHUDWidget` 只订阅 ViewModel 并把 `OnCombatSnapshotReady`、`OnAttributeSlotChanged`、`OnAbilitySlotChanged`、`OnCombatSnapshotCleared` 四个事件与 `FindAttributeState`/`FindAbilityState` 查询转发给蓝图；槽位映射、控件创建与布局全部由 WBP 负责，C++ 不生成任何行控件。`Characters/Feixue/UI/DA_Feixue_CombatUI` 配置四组 Feixue 专属资源与八个关键机制 ActionTag 的观察顺序，`Characters/Feixue/Blueprints/BP_FeixueController` 持有两项引用。UI 配置不保存资源阈值、形态要求、GameplayEffect 或 Cost，资格事实仍以 GA 与 ASC 为准。

### Feixue 攻击资产模组

Feixue 的攻击资产按动作族分布在 `Characters/Feixue/GAS/`，由 `DA_FeixueAbilitySet` 授予并由 `ST_Feixue_Combat` 按 ActionTag 选择；资产目录是具体段数、Montage、CancelRules 与 StateTree 接线的事实源。当前目录包含普通攻击、爆发地面攻击（含 `BurstAttack_6Pro`）、爆发空攻、爆发特殊攻击和爆发空中特殊攻击族。特殊攻击使用 `Input/Player/IA_SpAttack`，其 Native 输入语义为 `Input.StartSpAttack`。

攻击族的 ActionTag 由 [GameplayTag 表](gameplay-tags.md) 维护；新增或改名资产时，必须在编辑器内同步 AbilitySet、InputConfig、StateTree 与 Montage 通知，并按 [新增攻击动作](../guides/add-combat-action.md) 验证。

### FXv2 特效组件库

Feixue 的共享事件映射资产为 `Characters/Feixue/GAS/DA_Feixue_CombatVFX`。当前刀光事件和 Montage 通知只用于验证 Niagara 播放系统，正式刀光 Niagara 与普攻 1–3 最终接线尚未制作，不作为已完成资产事实。真实命中特效代码链路已启用，但该 Profile 尚未配置 `Hit.Light/Medium/Heavy/Burst`，因此当前命中安全无 VFX；配置时事件类型必须为 `Hit`、生成模式必须为 `AtHitLocation`。Attached 与 AtSocketSnapshot 的 Socket 可以位于角色主 Mesh 或其挂载的网格体组件；同名 Socket 出现在多个子组件时，必须在 Profile 中用 `AttachComponentTag` 唯一指定。AtSocketSnapshot 只取通知触发帧的 Socket Transform，适合不应继续跟随武器的刀光 Mesh。Montage 只保存 EventId 与窗口时机，不直接持有运行时清理逻辑。

`Fx/FXv2/` 是参照目标视频复现的战斗特效组件库，按「资产组件、后期拼装」的思路交付：Niagara 系统挂骨骼或落点即用，触发时机仍由 Montage 通知 / GameplayCue 配置，不写死在代码。目录分 `Niagara/`（13 个系统）、`Materials/`（15 个材质）、`Textures/`（11 张 AI 生图贴图，源图不入库，经 `_AISource/` 中转导入），另含预览地图 `L_FXv2_Preview` 与序列 `LS_FXv2_Preview`（全部系统已摆位绑定，沿 X 轴每 8m 一站）。

Niagara 命名遵循 `NS_Feixue_*`（角色挂载类：双拖尾、HitSpark、PetalBurst/Ambient、ShardBurst、SlashMark）与 `NS_Shared_*`（世界空间类：RedArc、SnowAmbient、IceSpikeEruption、GroundRing、FrostSpread）前缀；`NS_Feixue_LandImpact` 是 GroundRing+FrostSpread+Sparks 的三合一组合件。地面环与霜蔓延使用 Niagara Decal 渲染器，其材质参数 `Progress` / `Reveal` 需在渲染器 Material Parameters 中绑定 `Emitter.NormalizedAge` 实现激活时序播放（当前为静态默认值，属已知待办）；`NS_Shared_IceSpikeEruption` 的 Mesh 渲染器需手动指定 `IceMagicSkill_v01/Resource/Mesh/SM_Ice_01` 与 `M_FXv2_IceSpike`（MCP 无法写 Mesh 渲染器的 meshes 数组）。贴图统一为黑底亮度提取 alpha 的约定（`T_FXv2_*_D`），材质暴露 `Tint` / `Intensity` 参数。制作过程与工具坑位记录在仓库根 `UE_MCP_Notes.md`。

### 战斗音频

飞雪战斗音频遵循 [ADR-0033](../decisions/0033-combat-audio-profile-driven-dual-entry.md)。已导入的 SoundWave 位于 `audio/Feixue/`，沿用导入命名；后续整理遵循本页的资产移动与引用检查要求。混音资产位于 `audio/Mix/`：`SC_Shared_Combat`（战斗 SoundClass）、`CN_Shared_CombatAttack` / `CN_Shared_CombatHit`（攻击/命中并发限流）、`ATN_Shared_CombatHit`（命中衰减）。

`Characters/Feixue/GAS/DA_Feixue_CombatAudio` 是飞雪音频 Profile 的事实源：EventId 按音频资产命名机械派生（`role_FeixueBurst_bat_attack01_01__SFX_` → `FeixueBurst_Attack1`），攻击/释放/蓄力起止音为 2D 播放，命中事件 `Hit_Light/Medium/Heavy/Burst` 按 `role_Fuluoluo_hit_sword_L2/L3/L4` 与 `role_Fuluoluo_hit_Burst_sword_L3` 的强度分层在命中点 3D 播放。排除非飞雪攻击素材（`role_Chisa/Fuluoluo/Katixiya/Linnai/Younuo` 的攻击音）、UI（`ui_*`、gacha）、循环/持续音（`*_amb_*`、`*_hold_*`）、长 Foley（`*_foley_*`）；命中打击乐库与其他角色的攻击音是两类用途，只有后者被排除。各攻击 Montage 的出招事件由 `AD Combat Audio` 通知声明，飞雪全部攻击 Montage 已放置（`AM_Feixue_Attack_1..3` 等出招音、蓄力/切换起手音、多段动作分段事件）。

## Montage 通知约定

| 通知 | 用途 | 要求 |
|---|---|---|
| `AD Attack Finished` | 释放攻击动作所有权 | 每个自动播放的攻击 Montage 必配；长收刀时放在收刀段前 |
| `AD Dodge Finished` | 标记闪避段完成并决定移动/站定衔接 | 每个闪避 Montage 放在闪避段与站定段分界；有输入时 Ability 在此退出，无输入时继续站定段 |
| `AD Aerial Descent` | 标记空中攻击进入实际下坠 | 普通 `AerialAttackBase` 放在攻击段与根运动下坠尾段分界；`LandingAttack` 在所配 Start 内只放一个，位于升空最高点或开始下砸处 |
| `AD Combo Window` | 连段衔接时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Action Cancel Window` | 技能和闪避取消时机 | 只提供窗口，取消权限由 CancelRules 决定 |
| `AD Hit Detection` | 命中窗口 | 必须引用 `UADHitDetectionProfile`；通知只决定有效期，形状、锚点、采样和投射物由 Profile 配置；飞雪目录 Profile 必须配置 `ImpactStrength` |
| `AD Combat Audio` | 攻击瞬态音事件 | 只声明 `EventId`，事件必须存在于当前动作 ActionData 的 CombatAudioProfile；播放前自动校验当前动作、来源动画与 Montage 活跃状态，旧 Montage 迟到通知被拒绝 |
| `AD Camera Frame` | 动作镜头窗口 | 配置 Camera Rig、可选 Parameter Provider Class、`OrderKey` 与视角输入冻结；Provider 在 NotifyTick 中动态写 Rig 参数 |
| `AD Combat Sequence` | 大招 Level Sequence 特写窗口 | 配置 Level Sequence，默认 `FollowLocation`、隐藏 Combat HUD、冻结 Look、忽略移动并补偿角色时间；镜头按 [Character Actor Root 坐标契约](../guides/author-combat-sequence.md)制作；窗口时长必须与 Sequence 相差不超过一个显示帧，且不得和 Camera Frame/其他 Combat Sequence 重叠 |
| `AD MotionWarping` | 攻击位移修正 | 项目动画不得使用原生 `MotionWarping`；保留全部 Root Motion Modifier 配置。Root Motion Modifier 的 `WarpTargetName`、通知的 `WarpTargetForwardOffset` / `RightOffset` / `UpOffset` 都属于单个窗口；激活时据当前攻击冻结目标生成 Target。自由镜头下的目标仍由 ActionData 自动选敌半径临时提供，不改变镜头锁定。普通攻击保持 `bIgnoreEnemyCollision=false`；需要穿过全部敌人的攻击显式开启它。该开关仅让攻击者和 `AADEnemyCharacter` 在本通知窗口内相互忽略移动碰撞；不进行落点 Sweep 或 Target 回退，窗口结束即恢复碰撞。 |

空中攻击 Montage 引用的位移动画序列必须启用 Root Motion，AnimBP 使用 Montage Root Motion。空战不再提供统一高度归一化或 `AerialAnchor`；需要特殊位移协议时新增专用 Ability 子类。

Feixue Common Liberation 原型由 `AM_Feixue_Burst01` 的 0–5.0333 秒 `AD Combat Sequence` 引用 `Characters/Feixue/Camera/Sequence/LS_Feixue_Liberation_Common`；Montage 11.708333 秒配置 `AD Attack Finished`。Sequence 为 30 fps、Playback/Camera Cut 范围 0–151，Camera Cut 最后 6 帧 Ease Out，受控 Section 使用 Restore State，Slow Motion Track 为 0:1.0、6:0.1、135:0.1、151:1.0。`DA_Feixue_Liberation_Common.DefaultAttackDuration=12.5` 只在 Montage 无法启动时兜底；`CAS_Liberation_Burst` 未接入本原型。

下落攻击必须继承 `UADGameplayAbility_LandingAttack`，并在 GA 上明确配置 `StartSectionName`、`LoopSectionName`、`EndSectionName`（默认 `Start`、`Loop`、`End`）。三者必须有效且互不相同；同一 Montage 按时间顺序放置所配 Start、Loop、End，建立 Start→Loop、Loop→Loop、End 不回环。Start 内必须在升空最高点或开始下砸处放且只放一个 `AD Aerial Descent`；`AD Attack Finished` 只能位于所配 End。通知前以 Flying 消费完整升空根运动，通知后以 Falling 让动画提供水平根运动、重力提供竖直位移，落地事件负责跳转 End。具体 GA/DA、AbilitySet、取消规则和 StateTree 接续仍由编辑器资产决定。

Jump Ability 的派生 GA 必须配置正数 `JumpHeight`，同时配置不同的原地跳和前跳 Montage。`ForwardJumpRequiredTag` 决定何时选择前跳，默认 `State.Sprint`：角色 ASC 精确持有该标签时为 ForwardJump，否则为 StandingJump。两类 Montage 引用的序列都要启用 Root Motion；跳跃 Z 轴由 Jump Ability 根据高度与当前重力换算，前跳动画的水平根运动在 Falling 阶段驱动胶囊位移。

动作 Camera Rig 若需要动态调参，先在 Rig Interface 暴露 Blendable 或 Data 参数，再从 `UADCameraParameterProvider` 派生蓝图/C++ 类，并配置到 `AD Camera Frame.ParameterProviderClass`。Blueprint Provider 在 `UpdateCameraParameters` 中从 Context 读取角色、窗口进度等运行时事实，对 Context 的 `CameraData` 调用该 Rig 的 `Set Camera Rig Parameters` 节点；它会在每个 NotifyTick 生效。需要读取锁定目标时从 Context 的 PlayerCharacter 查询 TargetingComponent，或把目标作为 Rig Data 参数写入。

UE 5.8 的 Shared Camera Data 属于整个 Evaluation Context：同一 Rig 的多个并发实例无法通过公开 API 持有不同参数。此类需求使用不同 Evaluation Context 或把计算放进自定义 Camera Node，不能仅依赖 `FCameraRigInstanceID`。

锁敌构图使用 `Characters/Feixue/Camera/CR_LockOnFraming`。角色蓝图的 `LockOnControlComponent` 只需配置 Rig 与 OrderKey（默认 -100）；`CV_LockOnTargetLocation` 位于 `CC_LockOnCollection`，并由 Rig 根节点 `AD Lock-On Framing` 的 `Target Location` 引用。组件从该节点读取变量并在锁定 Tick 写入，避免蓝图普通对象选择器无法引用 Collection 内部变量的问题。Rig 未接线或根节点不匹配时，组件会构造等价的 `UADLockOnFramingCameraNode` 运行时 Rig。节点默认安全区为 X=30%–70% / Y=32%–68%、自动 Pitch 上限为 ±20°；后方约束在偏差 45° 时开始以 240°/s 跟随，最大偏差 75°，小于 50 cm 时复用最后稳定的玩家—目标方向。目标位置取锁定 Actor 的 `ActorLocation`，不取模型包围盒或骨骼焦点；镜头围绕玩家 Pawn 中心旋转且锁敌层不新增 Roll，动作 `AD Camera Frame` 保持更高表现优先级。

## 命中 Profile 约定

- Profile 与使用它的角色内容放在同一模块的 `HitProfiles/` 目录；共享和敌人内容不得引用 Feixue 专属 Profile。
- 高速近战优先用多个贴骨 Sphere/Capsule/Box 贴合可见轨迹，不用扩大单盒体补偿低帧率；连续路径由组件按 `MaxPathError` 自动采样。
- 范围攻击按语义选择角色根节点跟随、出招世界位置快照或攻击目标位置快照。攻击目标来自本动作冻结的攻击目标，可能是镜头锁敌或自由镜头自动选敌；没有攻击目标时目标快照体积禁用，不回退到攻击者位置。
- `MeshSegmentFollow` 只用于迁移或确实需要双锚点的 Box；不得把它重新当成所有攻击的默认方案。
- Profile 的目标反应随命中窗口开始冻结。`bLaunchTarget` 开启时，`LaunchVelocity` 使用攻击者局部空间 `(Forward, Right, Up)`，运行时只按攻击者 Yaw 转到世界空间；启用挑飞时 Z 必须为正值。
- `ImpactStrength`（None/Light/Medium/Heavy/Burst）同时驱动命中音与 `Hit.*` VFX 事件选择，随命中窗口冻结；`Characters/Feixue/HitProfiles/` 下不允许 `None`，由 DataValidation 强制。
- Feixue 地面 BurstSkill 使用 `Characters/Feixue/HitProfiles/HP_Feixue_BurstSkill_Ground`：`OwnerRootFollow` Sphere 半径 250cm、保持视线检查、局部挑飞速度 `(150, 0, 1200) cm/s`。其命中窗口配置在 `AM_Feixue_SkillBurst01` 的有效攻击帧。
- Feixue 空中 BurstAttack 首段使用 `Characters/Feixue/HitProfiles/HP_Feixue_BurstAttack_Air_1`：`OwnerWorldSnapshot` Box 半尺寸 `(400, 400, 400) cm`、局部前移 300cm、保持视线检查且不重复挑飞。其命中窗口配置在 `AM_Feixue_AirAttack_Burst01`。
- Feixue `CommonAttack_4` 使用 `Characters/Feixue/HitProfiles/HP_Feixue_CommonAttack_4_Projectile`：从 `Weapon_r` 生成 `BP_Feixue_Attack04ProProjectile`，命中强度 Heavy；`AM_Feixue_Attack04Pro` 在 `2.60s–3.90s` 配置窗口绑定投射物命中窗口。
- 投射物 Profile 在 Notify Begin 生成 `AADCombatProjectile` 派生类；存在本动作冻结攻击目标时投射物使用原生 Homing 追踪该目标，无目标时保持直线飞行。Notify End 或 Action Serial 失效时销毁；首期只支持首击/场景碰撞销毁，不在飞行中重新索敌。
- `ad.HitDetection.Debug 1` 绘制当前判定体，`2` 额外绘制采样轨迹和命中点；该状态不写入资产。

## 输入与敌人配置

- `UADInputConfigData`：MappingContext 与战斗绑定；Move/Look 由 PlayerController 属性配置。
- `UADCharacterDefinition`：角色的 AttributeSet、AbilitySet、启动 GE、StateTree 和输入配置，是唯一装配来源；角色 EndPlay 按保存句柄回收其授予。
- BaseMan、Feixue 和 CommonMelee 分别由各自的 Definition 装配；动作和启动 GE 不得配置在角色或组件蓝图字段。
- `UADEnemyConfigData`：CommonMelee 的攻击距离、丢失目标距离和感知参数；Ability 与启动 GE 由 `DA_CommonMeleeDefinition` 的 AbilitySet 管理。
- `UADEnemyHitReactionConfigData`：地面计数窗口与倒地等待、空中上升/滞空/落地等待、Air/Ground 两套 Montage 及 Section 名。CommonMelee 使用 `DA_Enemy_HitReactionConfig`、共享 AnimBP 和只含 HitReact Air/Ground 的 `ST_Enemy`。空中资产为 `Animations/Montages/AM_EnemyHit_Air`（AirHit、AirHold、LandingDown、DownHold、GetUp），地面资产为 `Animations/Montages/AM_EnemyHit_Ground`（GroundHit、LandingDown、DownHold、GetUp）。两者必须绑定敌人 Skeleton、使用 `FullBodySlot` 并关闭 Auto Blend Out；AirHold/DownHold 自循环且引用至多两枚关键帧、启用 Force Root Lock 的稳定 Pose，LandingDown 下一段为 DownHold，其余动作段 Next 为空。初次上挑只使用 HitProfile 的 Z 速度：在 `AirLaunchRiseDuration` 内恒速竖直上升，随后按 `AirHitHoldDuration` 原地滞空，再从零速度竖直下落；后续空中命中刷新滞空。受击流程不依赖动画通知；旧统一 `AM_EnemyHit`、`hit_down_up` 副本与 `GA_Enemy_HitReact` 已移除。

## 第三方内容与版本控制

- `Content/ARPG_Samurai/`、`Content/Model/`、`Content/Wuwa/` 是 gitignore 的导入或源资产目录。
- `Content/IceMagicSkill_v01/`、`Content/NiagaraMagicalSlashes/` 与 `Content/InsaneAirCombo/` 是纳入版本控制的第三方内容包；ActionDemo 内的精选动画、Niagara 或材质实例可引用它们，但不得直接移动或改名其资产而不处理 Redirector。
- 项目运行所需的精选副本必须进入 `Content/ActionDemo/`，项目资产不得依赖被忽略的源目录。
- `.uasset/.umap` 必须由 Git LFS 跟踪。
- 资产移动与改名只在编辑器或 AssetTools 中执行，完成后 Fix Up Redirectors。
- `NiagaraMagicalSlashes` 的两个历史遗留失效软引用已于 2026-08 修复：`Mat/M_CutSlash_01` 的 `CachedExpressionData` 曾残留 `/Game/NiagaraMagicalSlahes/Tex/T_Slash1`（目录拼写错误且资产不存在），在 Unreal Editor 中重编译材质后随缓存刷新消失；`Mat/Mat_IN/MI_Rock` 的 `TextureStreamingData` 曾残留指向 `/Game/Demo/Tex/T_Fire_Tiled_D` 的条目，由编辑器工具 `UADAssetRepairLibrary.StripMissingTextureStreamingData` 仅移除不存在纹理的条目。两者均不改变材质表现。

### 预测防御

CommonMelee 的 `DA_Enemy_NormalAttack` 当前引用 `combo01_1_Montage` 与 GAS 目录内的 `HP_Enemy_NormalAttack`；不能以历史 `AM_Enemy_NormalAttack` 名称推断实际出招。预测缓存引用同一 Montage，由编辑器生成，不是另一套手写攻击范围。

Feixue 新增普通 Burst06 的 Hold Ability、ActionData、三 Section Montage 和 End 命中 Profile；原 Pro 保持现有动作身份。弹刀成功音效单独配置为 CombatAudioProfile 的 `Defense.Parry.Success`，使用 `role_Feixue_sp_parry_01/02/03`。

### Feixue 卡肉样例

以下既有 HitProfile 已开启内嵌 `HitStop`，均位于 `Characters/Feixue/HitProfiles/`。参数为手感调试起点；其他 Profile 默认关闭。

| Profile | 攻击者倍率 / 秒 | 目标倍率 / 秒 |
|---|---|---|
| `HP_Feixue_CommonAttack_1` | 0.1 / 0.04 | 0.1 / 0.05 |
| `HP_Feixue_CommonAttack_3` | 0.05 / 0.07 | 0.05 / 0.08 |
| `HP_Feixue_BurstAttack_Air_1` | 0.1 / 0.04 | 0.1 / 0.05 |
| `HP_Feixue_CommonAttack_4_Projectile` | 0.15 / 0.03 | 0.1 / 0.06 |

`DA_Enemy_NormalAttackPrediction` 随 HitProfile 反射字段变化重新烘焙；预测几何和失效校验规则保持原有语义。配置操作见 [新增攻击动作](../guides/add-combat-action.md)。

## EliteSwordsman

独立内容在 `Enemies/EliteSwordsman/`：Config、Definition、AbilitySet、ST_EliteSwordsman、ABP_EliteSwordsman，以及 Probe、Combo2、Combo3、Heavy、Dash 各自的 GA/ActionData/Montage/预测缓存和逐刀 Profile。生成入口为 `-run=ADSetupEliteSwordsman`，完成后仍须执行蓝图编译、DataValidation、真实 RHI 与 PIE 验收。第三方源不修改，Samurai 使用项目副本，Insane 动画转换到共享 Mannequin Skeleton。

武器复用 CommonMelee 的 SKM_Sword 和共享 Skeleton 的 Weapon_r Socket，刀刃沿 Socket 局部负 Z。攻击 Montage 单一 FullBodySlot，不使用 MotionWarping；修改通知、Profile 或动画后重新烘焙 120 Hz 缓存。AS_Elite_ArmorHit 是参考 Pose 加法，仅 neck_01/head 保留受击变化，保存期校验禁止其他骨骼贡献。

生成通知必须持久化 GUID，并禁止并发 Montage 合并窗口生命周期。所有动画和 Profile 保存完成后才烘焙；仅重烘焙可运行 `-run=ADSetupEliteSwordsman -RebakeOnly`。采样终点去重，保证时间严格递增。2026-09-11 新进程中对 `Content/ActionDemo/Enemies/EliteSwordsman/` 的 57 个资产做目录校验，结果为 57 个有效、0 错误、0 警告；这不替代刀刃与出招提示的视觉校准。

同次资产注册表递归审计包含 112 个项目包，没有依赖被 Git 忽略。既有 `CommonMelee/GAS/GA_Enemy_ReceiveHit` 的注册表仍记录指向缺失 `CommonMelee/Animations/Montages/Anim_ARPGSamurai_Hit2_Montage` 的硬包引用（`hard=True`），而全项目 DataValidation 对该资产报告"包含有效数据"——目录校验与逐资产校验都不足以证明这项遗留引用已修复。最后一次全项目 DataValidation（09-10，早于 09-11 重烘焙）报告 22 项 Error 与 5 项"未配置取消规则"Warning：Burst02 时长错误，加上 `EliteSwordsman/GAS/` 下 10 个 `DA_Elite_*` 与 `PD_Elite_*` 的"缺少有效预测缓存"。后者已由 `-RebakeOnly` 重新生成，但重烘焙之后没有重跑全项目校验来确认清零。
