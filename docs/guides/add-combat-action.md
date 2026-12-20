# 新增一个攻击动作

> 类型：How-to。以给 Feixue 新增一段攻击为例；链路原理见 [architecture/combat-runtime.md](../architecture/combat-runtime.md)。

## 1. 标签

在 `Source/ActionDemo/Core/Tags/ADGameplayTags.h/.cpp` 声明动作标签（如已有占位标签则复用），同一提交更新 [reference/gameplay-tags.md](../reference/gameplay-tags.md)。

## 2. 动作数据（DA）

新建 `UADCombatActionData` 资产（命名 `DA_<角色>_<动作>`）：

- `AttackMontage`、`DefaultAttackDuration`（兜底时长应长于 Montage）
- `DamageEffectClass`（默认 `UADGameplayEffect_Damage`）与 `DamageScale`
- 攻击目标选择：需要自由镜头吸附时保留 `bAcquireNearbyTargetForWarping`，并配置正数 `NearbyTargetWarpingRadius`。它只冻结本次攻击目标，不会进入锁敌镜头；Target 名与落点偏移在第 4 步的每个 `AD MotionWarping` 通知配置。
- **`CancelRules` 声明普通取消条件**。连段配置下一段输入与 `Window.Combo`，动画时机使用 `Window.*`，资源、形态与临时资格使用 `OwnerConditions`。确需全程拒绝普通取消时，保留空数组并填写编辑器字段 `NoCancelReason` 说明原因。恢复规则时清空该说明。死亡等硬中断仍按强制清理路径执行。
- `CombatAudioProfile`：指向角色共享的 `UADCombatAudioProfile`（如飞雪的 `DA_Feixue_CombatAudio`）；Montage 内 `AD Combat Audio` 通知的 EventId 必须存在于该 Profile，缺失会在资产校验时报 Error。

## 3. 攻击 Ability（GA）

普通地面攻击从 `UADGameplayAbility_AttackBase` 派生；普通空攻从 `UADGameplayAbility_AerialAttackBase` 派生，并配置 `EntryPolicy` 与 `ComboFamilyTag`；三阶段下落攻击从 `UADGameplayAbility_LandingAttack` 派生，并显式配置 Start/Loop/End Section 名。设 `AbilityTag`、`InputTag` 并引用第 2 步的 ActionData。段数不写入 C++。

空攻入口按用途选择：只作首段/地面升空用 `StartOnly`，只作续段用 `ContinueOnly`，既可作为 Jump 后首段又要承接上挑时用 `StartOrContinue`。不要为了特殊动画流程向 AttackBase 增加模式字段；新增专用 Ability 子类。

形态切换攻击从 `UADGameplayAbility_StyleSwitch` 派生，在 Defaults 中把 `TargetStyleEffectClass` 设为 `UADGameplayEffect_CommonStyle` 或 `UADGameplayEffect_BurstStyle`（两个蓝图 GA 各进入一种形态），并配置对应的 `AbilityTag`（`Ability.StyleSwitch.EnterCommon` / `Ability.StyleSwitch.EnterBurst`）。形态 GE 的切换在该攻击 `AD Attack Finished` 正常完成后自动完成（被打断/取消不切换），蓝图里无需额外写切换逻辑。

### 角色机制条件与成功规则

动作需要形态、资源或临时解锁资格时，在 GA Defaults 配置 `ActivationConditions`，不要在 StateTree 重复判断：

- 复杂标签布尔关系用 `OwnedTagQuery`；互斥形态等必须避免父标签误命中的事实用 `RequiredExactTags` / `BlockedExactTags`。
- 数值门槛加入 `AttributeConditions`，选择 `<`、`<=`、`==`、`>=`、`>`；所有 Attribute 条件按 AND 组合。消耗仍配置标准 `CostGameplayEffectClass`，不能用成功结束规则代替 Commit Cost。
- 持续窗口或解锁资格加入 `RequiredActiveEffects` / `BlockedActiveEffects`；Required 可选 All/Any，GE 类匹配包含派生类。
- Ability 在 Commit 成功时就应产生、且后续中断不回滚的资源或窗口变更，配置在有序 `SuccessfulCommitRules`。
- 正常完成后才发生的资源、窗口或解锁变更配置在有序 `SuccessfulEndRules`。每条规则可带同样的条件，并列出先移除、后应用到自身的 GE。不要在 Montage 蓝图事件或 StateTree 转移中复制这些结算。
- 攻击首次确认命中后发生的变化配置在 `SuccessfulHitRules`。公共攻击基类会校验来源 Avatar、精确 ActionTag 与 Action Serial，并按 Action Serial 去重；同一动作的多个命中窗口或多个目标只结算一次整组规则，但不会阻止各目标正常受击。不要从动画蓝图或伤害回调重复发放。

配置时保证 Attribute 有效、GE 类非空，且每条机制规则至少有一个应用或移除结果；否则资产校验会报 Error。Commit/结束规则每次激活各自只执行一次；命中规则在同一 Action Serial 的首次有效命中时执行。每个触发点都会先冻结整组命中结果，因此不能依赖同组前一条规则刚写入的事实触发后一条。Commit 规则在 Commit 成功后立即生效，结束规则只在非取消结束时生效。

新增角色专属资源时，从合适的通用 AttributeSet 派生角色 AttributeSet，并由该角色的 `CharacterDefinition.AttributeSetClass` 装配；资源增减使用 GE。临时资格使用无限或限时 GE 持有，必要时通过 GrantedTag 暴露给 StateTree、AnimBP、UI 和调试工具。不要把专属资源塞回共享玩家属性集。

## 4. 命中 Profile 与 Montage 通知

先在角色内容的 `HitProfiles/` 创建 `UADHitDetectionProfile`：

- 高速近战使用贴骨 Sphere/Capsule/Box 组合；只有迁移旧判定或确有双锚点语义时使用 `MeshSegmentFollow`。
- 突进攻击让体积跟随角色/骨骼，由连续 Sweep 覆盖大位移，不通过扩大盒体补漏。
- 范围技选择角色根跟随、角色世界快照或攻击目标快照；攻击目标可来自镜头锁敌或自由镜头自动选敌。窗口投射物选择 `WindowBoundProjectile` 并配置 `AADCombatProjectile` 派生类和生成锚点；投射物会追踪本动作冻结的攻击目标，无目标时保持直线飞行，飞行中不会重新索敌。
- 保持默认 `ActionHit` 通道；需要穿墙的明确设计才关闭 `bRequireLineOfSight`。
- 配置 `ImpactStrength`（Light/Medium/Heavy/Burst）：同时驱动命中音与命中特效的强度分层；飞雪目录下不允许 `None`，校验器会拦截。

- `AD Attack Finished` 单帧通知放在释放动作所有权的时点（收刀段之前）——**必配**，漏配时资产校验器会在保存时报 Error。
- 按需添加 `AD Combo Window`、`AD Action Cancel Window`、`AD Hit Detection`（引用上面的 Profile）、`AD MotionWarping`。每个 Warp 窗口在 Root Motion Modifier 配置自己的 `WarpTargetName`，并在通知配置自己的 `WarpTargetForwardOffset`、`WarpTargetRightOffset`、`WarpTargetUpOffset`；负 Forward Offset 可落在敌人身后。重叠窗口需要不同落点时必须使用不同的 Target 名。不得添加原生 `MotionWarping`：一般攻击保持 `bIgnoreEnemyCollision=false`；只有需要越过目标/人群的攻击才开启它。该开关只影响敌人角色的移动碰撞，不会检查场景落点；窗口结束碰撞立即恢复。
- 普通空攻必须在攻击段与下坠尾段分界添加 `AD Aerial Descent`，并确保 Montage 引用序列启用 Root Motion。
- 下落攻击在 GA 上配置 `StartSectionName`、`LoopSectionName`、`EndSectionName`，Montage 按所配名称建立 Start→Loop、Loop→Loop、End 不回环。Start 内在升空最高点或开始下砸处放且只放一个 `AD Aerial Descent`；通知前的 Z 位移来自完整根运动，通知后的 Z 位移由 Falling 重力驱动。`AD Attack Finished` 只能位于所配 End。
- 需要动作运镜时添加 `AD Camera Frame`，选择 Camera Rig；若参数需要按距离、目标或时间动态计算，配置一个 `UADCameraParameterProvider` 派生类。在其 `UpdateCameraParameters` 中读取 Context，并对 `CameraData` 调用该 Rig 的 `Set Camera Rig Parameters` 节点。Provider 每个 NotifyTick 更新，不能把计算结果预填成通知默认值。
- 添加 `AD Combat Audio` 声明出招瞬态音：在出招帧（命中窗口起点前约 0.12s）或蓄力起点放置，只填 `EventId`；多段动作用分段独立事件（如 `FeixueBurst_Attack3_1` / `_3_2`）。播放时机仍归 Montage；旧 Montage 的迟到通知运行时会被自动拒绝。
- 瞬态 Niagara 使用 `AD Combat VFX`，持续拖尾使用 `AD Combat VFX Window`；两者只填 `EventId`，事件必须存在于 ActionData 的 `CombatVFXProfile` 且类型匹配。刀光 Mesh 需要取武器触发帧位置但不跟随时使用 `AtSocketSnapshot`；Niagara 覆盖参数使用完整 `User.*` 名称，并保证类型与 Niagara System 暴露参数一致。窗口结束后需要尾迹时允许 Niagara 自然消散，取消和死亡由 VFX Component 统一清理。Montage 编辑器会从引用该 Montage 的 ActionData 自动解析唯一的 VFX Profile；同一 Montage 被不同 Profile 共用时，在 Notify 的 `PreviewProfile` 显式选择预览配置。预览武器 Socket 前，还需在 Skeleton/Montage 预览场景把对应武器作为 Preview Attached Asset 挂到角色 Mesh。
- 真实命中特效不放 Montage Notify：在同一 `CombatVFXProfile` 中按需配置 `Hit.Light/Medium/Heavy/Burst`，事件类型选 `Hit`、生成模式选 `AtHitLocation`。其本地 +Z 对齐命中法线，`RelativeLocation.Z` 可沿法线外推避免穿模；缺少对应强度事件时安全跳过。

## 5. 授予与接线

- 把 GA 加进角色 `CharacterDefinition` 引用的 `UADAbilitySet.Abilities`；若 GA 配置了 `AbilityTag`，同一 AbilitySet 必须添加同标签、同 GA 的 `ActionBindings`。所有动作都只能从 CharacterDefinition 的 AbilitySet 进入。
- 连段动作：在角色的 Combat StateTree 中加状态，用 `BufferedInputMatchesTag` + `CombatCurrentAction(In Combo Window)` 条件进入，任务 `PlayCombatAbility` 同时填写动作标签和与路由输入匹配的 `ConsumedInputTag`。
- 即时动作：在 `DA_<角色>Config` 输入绑定中加一行（DispatchMode 按需选 DirectAbility / BufferedStateTree）。DirectAbility 激活失败不会进入缓冲；`BufferedStateTree + Triggered` 必须使用 OneShot Hold，或开启 `bTrackHeldInput` 由按压 Serial 保证只提交一次。需要持续读取松手的动作必须采用后者和非 OneShot Hold。

若动作未能启动或在 Montage/通知阶段异常结束，优先查看 `PlayCombatAbility` Task Trace 的 `FailureReason` / `RuntimeDiagnostic`，以及 `LogActionDemo` 中同一 ActionTag 与 Serial 的诊断；不要用 StateTree 状态转移结果反推 GAS 拒绝原因。

资格失败时还应检查 Trace `RelevantTags`：`Ability.ActivateFail.Requirement.Tag`、`.Attribute`、`.Effect` 分别定位标签、资源与活动 GE 条件。目标资格或 Commit 预检失败必须发生在取消旧动作和消费缓冲输入之前。

## 6. 验证

按 [build-and-verify.md](build-and-verify.md)：编译 → 蓝图编译 → 资产校验无 Error → PIE 跑通该动作的出招/取消/命中，确认没有"动作结束后仍占用"（漏配完成通知的典型症状：后续输入全部被拒）。

## 近战预测与弹刀接入

敌人近战 ActionData 必须配置由 `ADPredictionBakingLibrary.Bake` 生成的 `AttackPredictionData`。传入 ActionData 与目标包路径；修改动画、骨骼、Socket、通知或 Profile 后重新生成并保存 ActionData。首期仅支持单 Slot、非叠加 Sequence、Montage 上的体积命中通知和原生根运动；MotionWarping、程序化或 Mesh 专属锚点不作距离降级。

普通／空中攻击需要启动弹刀时配置 `bParryOnStarted`、`ParryPredictionHorizon` 和 `ParrySuccessEventId`。按住攻击从 `HoldParryAttack` 派生，配置三个不同 Section；只有 End 放完成与伤害通知。输入开启 `bTrackHeldInput`；Started 只记录按压，战斗意图仍使用 InputConfig 配置的事件。带 Hold 条件时必须使用 Triggered 和非 OneShot Hold，达到门槛后只提交一次，Completed 才表示真实松手。不得为了读取按住状态把 Hold 的战斗分发改为 Started。成功音效必须存在于 ActionData 的音频 Profile，不在 Montage 上添加无条件成功音。

调试时使用 `ad.Prediction.Debug 1` 显示查询轨迹与预计接触时间；`ad.HitDetection.Debug 2` 对照真实命中轨迹。预测时间单位为游戏秒，使用来源角色时间缩放。

## 配置命中卡肉

在 `AD Hit Detection` 引用的 HitProfile 展开“卡肉 / Hit Stop”，开启 `bEnabled`，分别设置 `AttackerTimeScale`、`AttackerDurationSeconds`、`TargetTimeScale`、`TargetDurationSeconds`。倍率为 `[0.01, 1]`，时长为 `[0, 0.2]` 秒；单侧时长 0 或倍率 1 表示该侧不减速。默认关闭，开启后的初始参数为双方 0.1 倍率、0.05 秒。

同一 Profile 的所有引用共享配置；同 Montage 多个窗口要不同效果时使用不同 Profile。`ImpactStrength` 不决定卡肉参数。窗口开始后修改 Profile 不改变该窗口已冻结的参数。群攻同窗口攻击者仅停顿一次，新窗口可再次停顿；不同请求取最小倍率并独立到期。

配置后执行 DataValidation，并回归挥空、无敌接触、取消和群攻；带预测缓存的动作需重新 Bake，因为缓存指纹包含 HitProfile 的属性。手感验收需真实 RHI 的 PIE，NullRHI 自动化不能替代。
