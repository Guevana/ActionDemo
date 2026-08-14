# 战斗运行时链路

> 逐条说明战斗的实际运行链路；类职责查 [reference/modules.md](../reference/modules.md)。本文只写链路，不维护实施进度。

## 玩家输入

`AADPlayerController` 从当前玩家 `CharacterDefinition` 读取 `UADInputConfigData` 并注入 MappingContext；换 Pawn 时只移除自身上一个 Definition 注入的映射和战斗绑定，再写入新配置。Move/Look 由 Controller 自身属性绑定，战斗输入统一经 `Ability_HandleConfiguredCombatInput` 按绑定的 `DispatchMode` 分发：

- **BufferedStateTree**（连段类输入，如轻攻击）：写入 `AbilityQueueComponent`（默认 0.35s 有效期）并发送 StateTree 事件。
- **DirectAbility**（即时输入，如闪避/锁敌）：ASC 先做取消规则判定再激活；失败且绑定配置了 `bBufferIfCancelRejected` 时缓冲，等窗口开启后由 Controller 的 `TryRetryBufferedDirectAbilityInput()` 重试。

连段窗口开启时，`AADPlayerCharacter` 只把时机转发给 Controller 的 `TryResendBufferedStateTreeInput()` 重发缓冲输入——分发语义全部集中在 Controller。

## 轻攻击连段

`Input.Attack.Light` 进缓冲 → StateTree 用 `BufferedInputMatchesTag` + `CombatCurrentAction(In Combo Window)` 条件选择下一段 → `UADStateTreeTask_PlayCombatAbility` 仅提出 `(ActionTag, InputTag)` 意图 → `CombatComponent` 的执行边界校验并在激活成功后消费匹配输入。前提：当前动作的 `ActionData.CancelRules` 显式配置了"轻攻击 + `Window.Combo`"规则。

## 攻击 Ability 生命周期

`UADGameplayAbility_AttackBase` 要求配置 `ActionData`。Commit 后：写 Motion Warping Target（有锁定目标时）→ 向 `CombatComponent` 登记动作上下文（拿到递增 Serial）→ 监听 `Event.Attack.Finished` → 播 Montage。

- 正常完成：Montage 中的 `AD Attack Finished` 单帧通知发事件，Ability 校验事件来源 Montage 匹配后正常结束；收刀段可继续播放。
- **漏配完成通知：Ability 故意保持活跃占用动作所有权**（记 Error 日志），由资产校验器在保存期拦截（见 [reference/testing.md](../reference/testing.md)）。
- 取消/受击/死亡/新攻击：停止旧 Montage 并按上下文结束；结束通知必须携带正确的 (ActionTag, Serial)，过期回调被忽略。

## 空中攻击与跳跃

`UADAerialCombatComponent` 是空战周期的事实源，区分物理 `State.InAir` 与一次离地可消费的空连机会。固定高度 Jump Ability 不占 Combat 动作所有权，只在地面打开一次 `Eligible` 机会，并根据 `FixedJumpHeight` 与当前重力计算点按跳跃初速度。Jump 激活时依次读取 Pending Input、Last Input 与当前加速度：无移动输入播放原地跳 Montage，有输入播放前跳 Montage；固定跳高继续由 CharacterMovement 负责，Falling 阶段只消费动画的水平根运动。空中攻击 Montage 抢占 Jump Montage 时只结束 Jump Ability，不回收已打开的空连机会。

配置为 `StartCombo` 的地面升空攻击也可创建并立即消费离地机会。首段用 `ComboFamilyTag` 定下 Common/Burst 等连段族，`ContinueCombo` 只能在同族且未进入下坠时接续；段数与跳转仍全部由 StateTree 和 `ActionData.CancelRules` 决定。

空战 Montage 播放期间组件临时切换 `MOVE_Flying`，使动画根运动完整驱动 Z 轴；每段开始可向下探地并写入独立 `AerialAnchor`，探地或空间校验失败时移除 Target、按当前高度降级播放。`AD Aerial Descent` 通知经 `Event.Aerial.Descent`（校验来源 Montage）把周期锁入下坠，之后落地前不能重新起连。下坠继续使用 Flying 消费根运动，组件按胶囊与地面距离检测实际接触并权威切回 Walking；提前结束或受击中断则恢复 Falling。

`ImmediateLoopUntilLanding` 下落攻击不等待下降通知：Montage 从配置的 Start Section 启动，播放成功后立即用当前 Cycle/Action Serial 进入 `Descending`。Loop Section 继续提供根运动；组件在 CharacterMovement 结算后尝试按 AerialCombatConfig 的最小下落速度补足缺少的世界 Z 位移。权威落地事件只把 Montage 跳转到 Landing Section，Ability 与 Combat 动作仍保持活跃；Landing Section 内匹配来源 Montage 的 `AD Attack Finished` 才释放动作。Section 或运行时 Montage 上下文失效时按取消路径清理，默认 `NotifyDrivenTail` 行为不变。

当前存在一个暂缓处理的跨平台边界：从高平台开始空中连段、朝低平台触发下落攻击时，角色仍可能停留在高平台高度，现有最小下落补偿未能可靠驱动胶囊到低平台，因此不能把该补偿视为跨平台落地保证。复现与完成条件记录在 [roadmap](../plans/roadmap.md)。

同族续段在 ASC 取消旧攻击前先做目标预检并建立一次性 Handoff：旧 Ability 只释放动作 Serial，不释放空战移动控制；新 Ability 以新 Combat Serial 领取交接。目标预检或激活失败不会消费缓冲输入，交接失败会回滚为下坠。落地自动清空本周期；`ResetAerialComboUsage()` 只为后续技能显式刷新机会，并递增周期 Serial 隔离迟到回调。

## 取消判定

输入或 StateTree 要激活声明了 `bRequiresActionCancelRule` 的 Ability 时，ASC 构造取消请求交给 `CombatComponent::EvaluateCancelRequest()`。组件将当前动作、窗口与经过时间复制为 `FADCombatSnapshot`，再由无状态 `FADCombatCancelResolver` 按当前动作 `CancelRules` 匹配【输入/目标 Ability】→【动作时间范围】→【窗口开启或高优先级绕过】。通过则先取消旧攻击（可带淡出覆盖）再激活目标。锁敌等不占动作所有权的 Ability 不受阻塞；受击/死亡走 `bForceCancel` 硬中断。

窗口计数按"窗口标签 + 来源动画"隔离：被打断旧 Montage 的迟到 NotifyEnd 不会关掉新动作的窗口。

## 命中到伤害

`AD Hit Detection` 通知窗口内，`UADHitDetectionComponent` 按 `SocketSource` 从角色 Mesh 或当前装备武器 Mesh 读取双插槽，生成盒体 Sweep、同窗口去重、构造 `FADCombatHitEventData` → `CombatComponent::HandleHitConfirmed()` 从当前动作 ActionData 补全 `DamageEffectClass/DamageScale`：

- 目标处于 `State.Dodge.Perfect` → 改发 `Event.Defense.PerfectDodge`，跳过伤害与硬直（极限闪避）。
- 否则广播命中、发送 `Event.Hit.Confirm`、调用 Hit Receiver 接口。命中检测本身不扣血。

目标侧 `UADGameplayAbility_ReceiveHit` 先冻结 `FADDamageRequest`（来源/目标、动作、效果、倍率、攻击力和防御），由无状态 `UADDamageExecutionCalculation::EvaluateDamageRequest()` 得到 `FADDamageResult`；GE 只消费 `Data.DamageAmount` 的明确结果。完整结果仅以 `OnDamageResolved` 回传攻击方，不通过 Health 前后差值反推。伤害接收器按数据映射发送反应事件，`UADGameplayAbility_HitReact` 等具体 Reaction Ability 独立处理 `State.Hit.React`、移动停止、攻击打断与 Montage；增加新反应只需授予 Ability 并增添映射。极限闪避仍在伤害请求之前改发 `Event.Defense.PerfectDodge`，不进入伤害或反应链。

## 闪避

`Input.Dodge` 直接激活 `UADGameplayAbility_Dodge`；能否打断当前攻击由当前攻击的 `CancelRules` 决定。激活时优先从 `PendingMovementInputVector` 捕获方向；若该输入已在本帧被 CharacterMovement 消费，则回退到 `LastMovementInputVector`。有输入则转向输入方向并选前向 Montage，两者都为空才保持朝向并选后向 Montage。普通/完美由激活瞬间的可扩展判定组成四类 Montage；当前可靠运行链只选择并配置普通前/后类型，完美类型保留接口，后续接入受击前判定信号。Ability 维护 `Status.Invincible` 与 `State.Dodge.Perfect` 两个独立计时窗口，完美命中事件只触发表现回调，不在运行中切换 Montage。

闪避 Montage 以 `AD Dodge Finished` 标记闪避段与站定段的分界。Ability 校验 `Event.Dodge.Finished` 携带的来源 Montage：通知时有移动输入则淡出并衔接移动，无输入则继续播放站定段；站定期间首次出现移动输入也会立即退出，完整播放则在 Montage 自然结束时结束 Ability。Montage 未经过该通知便播完时记 Error 并保持 Ability 活跃，避免错误时机被静默接受。

## 锁敌与锁定控制

`UADGA_Target_Lock` 按 `Input.LockTarget` 切换；`TargetingComponent.CurrentTarget` 是唯一目标事实（半径/视角/距离/遮挡评分）。`LockOnControlComponent` 消费目标：Yaw 插值朝向、镜头 ControlRotation 插值、并切换 Controller 的 Free/LockOn 移动模式（LockOn 下 W/S 沿目标方向、A/D 切线横移）。攻击 Commit 时按 ActionData 配置把锁定目标写入 Motion Warping 的 `AttackTarget`。

## 敌人 AI

`AADEnemyAIController` 持有感知与 `CombatTarget`（同步到 Pawn 的 TargetingComponent），敌人 StateTree 用 `EnemyCombatSnapshot`（目标/距离/攻击范围/硬直/死亡）及角色 `FADCombatSnapshot` 驱动 Chase（`MoveToEnemyTarget`）与 Attack（`PlayCombatAbility`）。StateTree 只读快照并提出动作意图，不直接改写战斗事实。硬直期间追击任务停止移动等待；目标死亡清空。

## 死亡

`AADCharacterBase` 监听 Health 归零进入死亡入口：经 `CharacterStateTagComponent` 写 `State.Dead`、清移动标签，取消 Ability、清硬直/窗口标签、重置 Combat/输入缓冲/命中窗口/锁定目标、停移动，并提供 `K2_OnDeath` 表现入口。敌人死亡后 AIController 停移动、停 StateTree、清感知记忆（死亡闩锁随 Possess/UnPossess 复位）。
