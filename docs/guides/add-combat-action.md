# 新增一个攻击动作

> 类型：How-to。以给 Feixue 新增一段攻击为例；链路原理见 [architecture/combat-runtime.md](../architecture/combat-runtime.md)。

## 1. 标签

在 `Source/ActionDemo/Core/Tags/ADGameplayTags.h/.cpp` 声明动作标签（如已有占位标签则复用），同一提交更新 [reference/gameplay-tags.md](../reference/gameplay-tags.md)。

## 2. 动作数据（DA）

新建 `UADCombatActionData` 资产（命名 `DA_<角色>_<动作>`）：

- `AttackMontage`、`DefaultAttackDuration`（兜底时长应长于 Montage）
- `DamageEffectClass`（默认 `UADGameplayEffect_Damage`）与 `DamageScale`
- Motion Warping 参数（`LockOnWarpTargetName` 默认 `AttackTarget`）
- **`CancelRules`：显式声明谁能取消本动作**——连段要配"下一段输入 + `Window.Combo`"，闪避要配"`Input.Dodge` + `Window.Cancel.Action`"（可开高优先级绕过）。不配规则 = 该动作期间一切取消输入被拒绝。

## 3. 攻击 Ability（GA）

普通地面攻击从 `UADGameplayAbility_AttackBase` 派生；普通空攻从 `UADGameplayAbility_AerialAttackBase` 派生，并配置 `EntryPolicy` 与 `ComboFamilyTag`；三阶段下落攻击从 `UADGameplayAbility_LandingAttack` 派生，并显式配置 Start/Loop/End Section 名。设 `AbilityTag`、`InputTag` 并引用第 2 步的 ActionData。段数不写入 C++。

空攻入口按用途选择：只作首段/地面升空用 `StartOnly`，只作续段用 `ContinueOnly`，既可作为 Jump 后首段又要承接上挑时用 `StartOrContinue`。不要为了特殊动画流程向 AttackBase 增加模式字段；新增专用 Ability 子类。

形态切换攻击从 `UADGameplayAbility_StyleSwitch` 派生，在 Defaults 中把 `TargetStyleEffectClass` 设为 `UADGameplayEffect_CommonStyle` 或 `UADGameplayEffect_BurstStyle`（两个蓝图 GA 各进入一种形态），并配置对应的 `AbilityTag`（`Ability.StyleSwitch.EnterCommon` / `Ability.StyleSwitch.EnterBurst`）。形态 GE 的切换在该攻击 `AD Attack Finished` 正常完成后自动完成（被打断/取消不切换），蓝图里无需额外写切换逻辑。

## 4. 命中 Profile 与 Montage 通知

先在角色内容的 `HitProfiles/` 创建 `UADHitDetectionProfile`：

- 高速近战使用贴骨 Sphere/Capsule/Box 组合；只有迁移旧判定或确有双锚点语义时使用 `MeshSegmentFollow`。
- 突进攻击让体积跟随角色/骨骼，由连续 Sweep 覆盖大位移，不通过扩大盒体补漏。
- 范围技选择角色根跟随、角色世界快照或锁定目标快照；窗口投射物选择 `WindowBoundProjectile` 并配置 `AADCombatProjectile` 派生类和生成锚点。
- 保持默认 `ActionHit` 通道；需要穿墙的明确设计才关闭 `bRequireLineOfSight`。

- `AD Attack Finished` 单帧通知放在释放动作所有权的时点（收刀段之前）——**必配**，漏配时资产校验器会在保存时报 Error。
- 按需添加 `AD Combo Window`、`AD Action Cancel Window`、`AD Hit Detection`（引用上面的 Profile）、`MotionWarping`（Warp Target 名与 ActionData 一致）。
- 普通空攻必须在攻击段与下坠尾段分界添加 `AD Aerial Descent`，并确保 Montage 引用序列启用 Root Motion。
- 下落攻击在 GA 上配置 `StartSectionName`、`LoopSectionName`、`EndSectionName`，Montage 按所配名称建立 Start→Loop、Loop→Loop、End 不回环。Start 内在升空最高点或开始下砸处放且只放一个 `AD Aerial Descent`；通知前的 Z 位移来自完整根运动，通知后的 Z 位移由 Falling 重力驱动。`AD Attack Finished` 只能位于所配 End。
- 需要动作运镜时添加 `AD Camera Frame`，选择 Camera Rig；若参数需要按距离、目标或时间动态计算，配置一个 `UADCameraParameterProvider` 派生类。在其 `UpdateCameraParameters` 中读取 Context，并对 `CameraData` 调用该 Rig 的 `Set Camera Rig Parameters` 节点。Provider 每个 NotifyTick 更新，不能把计算结果预填成通知默认值。

## 5. 授予与接线

- 把 GA 加进角色 `CharacterDefinition` 引用的 `UADAbilitySet.Abilities`；若 GA 配置了 `AbilityTag`，同一 AbilitySet 必须添加同标签、同 GA 的 `ActionBindings`。所有动作都只能从 CharacterDefinition 的 AbilitySet 进入。
- 连段动作：在角色的 Combat StateTree 中加状态，用 `BufferedInputMatchesTag` + `CombatCurrentAction(In Combo Window)` 条件进入，任务 `PlayCombatAbility` 填动作标签。
- 即时动作：在 `DA_<角色>Config` 输入绑定中加一行（DispatchMode 按需选 DirectAbility / BufferedStateTree）。

若动作未能启动或在 Montage/通知阶段异常结束，优先查看 `PlayCombatAbility` Task Trace 的 `FailureReason` / `RuntimeDiagnostic`，以及 `LogActionDemo` 中同一 ActionTag 与 Serial 的诊断；不要用 StateTree 状态转移结果反推 GAS 拒绝原因。

## 6. 验证

按 [build-and-verify.md](build-and-verify.md)：编译 → 蓝图编译 → 资产校验无 Error → PIE 跑通该动作的出招/取消/命中，确认没有"动作结束后仍占用"（漏配完成通知的典型症状：后续输入全部被拒）。
