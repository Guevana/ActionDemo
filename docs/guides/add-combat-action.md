# 新增一个攻击动作

> 类型：How-to。以给 Feixue 新增一段攻击为例；链路原理见 [architecture/combat-runtime.md](../architecture/combat-runtime.md)。

## 1. 标签

在 `Source/ActionDemo/Core/Tags/ADGameplayTags.h/.cpp` 声明动作标签（如已有占位标签则复用），同一提交更新 [reference/gameplay-tags.md](../reference/gameplay-tags.md)。

## 2. 动作数据（DA）

新建 `UADCombatActionData` 资产（命名 `DA_<角色>_<动作>`）：

- `AttackMontage`、`DefaultAttackDuration`（兜底时长应长于 Montage）
- `DamageEffectClass`（默认 `UADGameplayEffect_Damage`）与 `DamageScale`
- Motion Warping 参数（`LockOnWarpTargetName` 默认 `AttackTarget`）
- 空中动作填写 `AerialSettings`：首段/地面升空为 `StartCombo`，续段为 `ContinueCombo`，同一套使用相同 `ComboFamilyTag`；段数不写入 C++。
- **`CancelRules`：显式声明谁能取消本动作**——连段要配"下一段输入 + `Window.Combo`"，闪避要配"`Input.Dodge` + `Window.Cancel.Action`"（可开高优先级绕过）。不配规则 = 该动作期间一切取消输入被拒绝。

## 3. 攻击 Ability（GA）

从 `UADGameplayAbility_AttackBase`（或角色攻击基类蓝图）派生 `GA_<角色>_<动作>`：设 `AbilityTag` 为动作标签、`InputTag` 为触发输入，引用第 2 步的 ActionData。Ability 本身不再配置 Montage/伤害参数。

## 4. Montage 通知

- `AD Attack Finished` 单帧通知放在释放动作所有权的时点（收刀段之前）——**必配**，漏配时资产校验器会在保存时报 Error。
- 按需添加 `AD Combo Window`、`AD Action Cancel Window`、`AD Hit Detection`（配插槽来源与双插槽名）、`MotionWarping`（Warp Target 名与 ActionData 一致）。
- 空中动作还必须在攻击段与下坠尾段分界添加 `AD Aerial Descent`，并确保 Montage 引用的位移动画启用 Root Motion；高度校准窗口使用角色 AerialCombatConfig 的 `AerialAnchor`。

## 5. 授予与接线

- 把 GA 加进角色 `CharacterDefinition` 引用的 `UADAbilitySet.Abilities`；若 GA 配置了 `AbilityTag`，同一 AbilitySet 必须添加同标签、同 GA 的 `ActionBindings`。所有动作都只能从 CharacterDefinition 的 AbilitySet 进入。
- 连段动作：在角色的 Combat StateTree 中加状态，用 `BufferedInputMatchesTag` + `CombatCurrentAction(In Combo Window)` 条件进入，任务 `PlayCombatAbility` 填动作标签。
- 即时动作：在 `DA_<角色>Config` 输入绑定中加一行（DispatchMode 按需选 DirectAbility / BufferedStateTree）。

## 6. 验证

按 [build-and-verify.md](build-and-verify.md)：编译 → 蓝图编译 → 资产校验无 Error → PIE 跑通该动作的出招/取消/命中，确认没有"动作结束后仍占用"（漏配完成通知的典型症状：后续输入全部被拒）。
