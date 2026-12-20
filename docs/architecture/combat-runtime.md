# 战斗运行时链路

> 逐条说明战斗的实际运行链路；类职责查 [reference/modules.md](../reference/modules.md)。本文只写链路，不维护实施进度。

## 玩家输入

`AADPlayerController` 从当前玩家 `CharacterDefinition` 读取 `UADInputConfigData` 并注入 MappingContext；换 Pawn 时只移除自身上一个 Definition 注入的映射和战斗绑定，再写入新配置。移动、视角和锁敌后的左右选取由 Controller 自身属性绑定，战斗输入统一经 `Ability_HandleConfiguredCombatInput` 按绑定的 `DispatchMode` 分发：

- **BufferedStateTree**（连段类输入，如轻攻击）：写入 `AbilityQueueComponent` 的单槽最新意图（默认按单调真实时间保留 0.35s）并发送 StateTree 事件；新输入覆盖旧输入并生成新 Revision。
- **DirectAbility**（即时输入，如 Dodge、Jump、Sprint）：立即交给 ASC；激活失败直接丢弃，不进入缓冲或窗口重试。Dodge、Jump 在按下时激活，Sprint 在按住时激活、松开时取消。

分发完成后，Controller 广播一次 `OnCombatInputObserved(InputTag, DispatchMode, bAccepted)`，把输入意图作为独立于 GAS 的事实提供给本地 UI；缓冲被精确消费的时点由 `AbilityQueueComponent::OnBufferedInputConsumed` 广播，因为消费发生在 `CombatComponent` 内部。UI 只订阅这两处，不参与分发决策也不读取执行结果，边界见 [ADR-0042](../decisions/0042-ui-observes-input-intent.md)。被早退守卫（无绑定、Tag 无效、无角色、角色已死亡）拦下的输入不广播。

连段窗口开启时，`AADPlayerCharacter` 只把时机转发给 Controller 的 `TryResendBufferedStateTreeInput()`；事件只负责唤醒 StateTree，真实意图始终以组件的 Fresh Snapshot 为准。死亡后 Controller 拒绝新缓冲，死亡、UnPossess、换 Pawn 与 EndPlay 都会清空旧意图。

Feixue 的轻攻击与 TriggerAttack 共用左键：轻攻击在 Started 提交，TriggerAttack 在 IA 的 Hold 门槛满足后才提交。`bTrackHeldInput` 将 Started 的按压记录与 Triggered 的战斗分发分开，每次按压 Serial 最多提交一次，不因持续 Triggered 刷新缓冲。Hold 使用非 OneShot，避免触发后下一帧提前 Completed；Completed 正常释放，Canceled／失焦异常释放。原有 Trigger 招式收到合格意图即路由执行，Burst06 在启动后继续读取同次按压的松手事实。

## 轻攻击连段

`Input.Attack.Light` 进缓冲 → StateTree 用 `BufferedInputMatchesTag` + `CombatCurrentAction(In Combo Window)` 条件选择下一段 → `UADStateTreeTask_PlayCombatAbility` 提出 `(ActionTag, ConsumedInputTag)` 意图 → `CombatComponent` 在执行前捕获 Fresh Snapshot，并仅在激活成功后按 Revision 精确消费。若激活期间产生了新输入，旧 Revision 消费失败但本次激活仍返回成功，新意图保留给下一次路由。前提：当前动作的 `ActionData.CancelRules` 显式配置了"轻攻击 + `Window.Combo`"规则。

调试时，该任务通过结构化执行结果保留从输入缓冲、ASC 预检、取消规则、空战入口到 `UADGameplayAbility_AttackBase` 启动阶段的拒绝原因。`FailureReason` 与 `RuntimeDiagnostic` 是任务实例属性，会由 StateTree 自身的 Task Trace 序列化进 Rewind Debugger 的 `OnTaskCompleted` / `OnTicked` 事件；任务同时用 `SET_NODE_CUSTOM_TRACE_TEXT` 把变化原因追加为节点调试文本，因此可直接在 StateTree 事件栈展开查看。后者也用于暴露 Montage 已播完但缺少 `AD Attack Finished` 等异步故障。普通 Output Log 同时使用 `LogActionDemo` 输出相同上下文。

## 攻击 Ability 生命周期

`UADGameplayAbility_AttackBase` 要求配置 `ActionData`。Commit 后先冻结本次攻击目标：镜头已锁敌时优先使用镜头锁定目标；自由镜头则在 `NearbyTargetWarpingRadius` 内选择最近存活战斗目标。该查询不会写入 `TargetingComponent.CurrentTarget`，所以不会启动锁敌镜头、冻结 Look 或改变锁敌移动。Ability 将同一攻击目标随动作 Serial 登记到 `CombatComponent`，供命中窗口和 `AD MotionWarping` 通知消费；再监听 `Event.Attack.Finished` 并播 Montage。

所有项目 Warp 窗口使用 `AD MotionWarping` 通知状态。引擎扫描根运动时，只有当前动作已登记的主 Mesh 播放实例可以创建修饰器。通知继续由引擎 Root Motion Modifier 执行 Warp Point、旋转、动态 Target 和平移算法；通知激活时以自身 Modifier 的 `WarpTargetName` 和自身 `WarpTargetForwardOffset`、`WarpTargetRightOffset`、`WarpTargetUpOffset`，从 `CombatComponent` 当前动作冻结的目标生成 Target。因此同一 Montage 的不同窗口可以使用不同落点；若窗口重叠且需要不同落点，必须配置不同的 `WarpTargetName`。开启 `bIgnoreEnemyCollision` 时，攻击者胶囊与所有 `AADEnemyCharacter` 双向临时忽略移动 Sweep，重叠窗口按引用计数合并，动态生成敌人也会加入；既有 Ignore 关系绝不被移除。项目不执行场景落点 Sweep 或回退，场景落点与 Root Motion 位移完全保留引擎原生行为。取消、死亡和 EndPlay 都回收作用域；窗口结束立即恢复碰撞。

- 正常完成：Montage 中的 `AD Attack Finished` 单帧通知发事件，Ability 校验事件来源 Montage 匹配后正常结束；收刀段可继续播放。
- **漏配完成通知：Ability 故意保持活跃占用动作所有权**（记 Error 日志），由资产校验器在保存期拦截（见 [reference/testing.md](../reference/testing.md)）。
- 取消/受击/死亡/新攻击：停止旧 Montage 并按上下文结束；结束通知必须携带正确的 (ActionTag, Serial)，过期回调被忽略。

## 形态切换（CommonStyle / BurstStyle）

角色 ASC 持续持有且仅持有 `State.Combat.CommonStyle` 与 `State.Combat.BurstStyle` 二者之一（互斥不变式）。默认形态为 CommonStyle，由 `CharacterDefinition.StartupGameplayEffects` 在装配期授予无限时长 GE `UADGameplayEffect_CommonStyle`；`UADGameplayEffect_CommonStyle` / `UADGameplayEffect_BurstStyle` 各自通过 GrantedTag 授予对应标签。

切换手段是释放从 `UADGameplayAbility_StyleSwitch` 派生的切换攻击 GA：攻击照常走 Commit → Montage → `AD Attack Finished` 生命周期，仅在正常完成时（`CleanupAttackSpecialization`，即 `AD Attack Finished` 消费后、释放动作所有权前）先用 `RemoveActiveEffectsWithGrantedTags` 清空全部形态 GE，再 `ApplyGameplayEffectSpecToSelf` 应用 `TargetStyleEffectClass` 指定的目标形态 GE。被打断或取消不切换；未配置目标 GE 时切换攻击在激活前即被拒绝。因此形态标签直到攻击结束才变化，StateTree 依据形态标签的转移不会提前触发。

StateTree 与 AnimBP 只读这些标签判断当前形态：用 `OwnedGameplayTags` 条件并开启 `bExactMatch`，避免 `State.Combat` 父子层级互相命中。两个切换攻击的身份标签为 `Ability.StyleSwitch.EnterCommon` / `Ability.StyleSwitch.EnterBurst`。

## 可扩展角色机制层

角色机制的运行时事实继续归 GAS：持续数值资源放在角色专属 AttributeSet，形态、一次性增益窗口和派生技能解锁由 GameplayEffect 持有，并用 GrantedTag 提供可观察语义。StateTree 只根据输入和已公开事实路由动作意图，不复制资源阈值、活动 GE 或成功结算规则。

`UADGameplayAbility` 在引擎原生 `CanActivateAbility` 通过后统一评估 `ActivationConditions`。`FADAbilityConditionSet` 支持 GameplayTagQuery、精确 Required/Blocked Tag、Attribute 的 `<`、`<=`、`==`、`>=`、`>` 比较，以及 Required/Blocked Active GE；四类条件整体按 AND 组合，Required GE 可选 All/Any，GE 类匹配接受派生类。ASC 缺失、Attribute 不存在或配置无效都安全拒绝。Tag、Attribute、Effect 三类运行时拒绝分别写入 `Ability.ActivateFail.Requirement.*`，由现有执行结果和 StateTree Trace 的 `RelevantTags` 暴露原因。

通过资格检查不代表可以绕过动作取消规则。ASC 仍在取消旧动作前完成目标 Ability 的资格与 Commit 级只读预检；任一预检失败时不取消当前动作，也不消费匹配的缓冲输入。

`SuccessfulCommitRules` 描述 Ability 释放成功（`CommitAbility` 返回成功）后立即发生的条件化 GE 变更；后续取消或中断不会回滚。未 Commit、Commit 失败不执行，同一次激活重复 Commit 也只执行一次。`SuccessfulEndRules` 描述 Ability 正常结束后才发生的变更；取消、Commit 失败和异常结束不执行。攻击 Ability 额外提供 `SuccessfulHitRules`，只接受当前 Avatar、精确 ActionTag 和 Action Serial 均匹配的有效命中确认；迟到命中、其他动作命中与完美闪避不会结算。同一 Action Serial 即使包含多个命中窗口或命中多个目标，也只在首次有效命中时结算一次整组命中规则；各目标的伤害确认不受影响。三类规则都会先基于修改前的 ASC 状态冻结本次全部命中规则，再按配置顺序移除和应用 GE，避免前一条规则改变后一条资格。应用 GE 使用当前 Ability Level，并把 Avatar 设为 SourceObject。

Feixue 首期接线契约如下，资产配置与 PIE 结果仍以 [当前能力](../reference/capabilities.md) 和 [测试与资产校验](../reference/testing.md) 为准：

- `UADFeixueAttributeSet` 在通用玩家属性上增加 `Mind/MaxMind`，初始为 `0/300`，并把心念限制在 `[0, MaxMind]`。
- `CommonAttack_3` 正常收到匹配的 `AD Attack Finished` 后获得 100 心念；若存在 CommonSkill 一次性窗口则额外获得 100 并消费窗口。被打断时不结算，挥空但正常完成仍结算。
- `CommonSkill` 正常完成后授予无限时长、最大一层的普攻三段加成窗口；重复授予只刷新或保持一层。
- `CommonAttack_4` 要求精确持有 CommonStyle 且 `Mind >= 300`，Commit 通过标准 Cost GE 消耗 300；中断不返还，只有正常完成才授予 Liberation 解锁窗口。
- `SwitchAttack_Common` 的动作身份仍为 `Ability.StyleSwitch.EnterBurst`；要求 CommonStyle 和 Liberation 解锁事实。中断保留解锁，正常完成且切换结果已是 BurstStyle 时才消费解锁窗口。

Burst 形态首期机制同样由 Feixue AttributeSet 与即时 GE 驱动：

- `Chill/MaxChill` 初始 `0/300`。`SwitchAttack_Common` Commit 成功获得 50，地面/空中 BurstSkill Commit 成功获得 100，`BurstAttack_1` 至 `_5` 每次有效命中获得 10。
- 地面与空中 Burst SpAttack 第一段是架势段，要求 BurstStyle 且 Chill 至少 100；该段没有 Cost，也不改变 Chill、PreHeavyPower 或 HeavyPower。
- 地面与空中 Burst SpAttack 第二、三段要求 BurstStyle 且 Chill 至少 100，并使用标准 Cost GE 在 Commit 时消耗 100；后续中断不返还。
- `PreHeavyPower/MaxPreHeavyPower` 与 `HeavyPower/MaxHeavyPower` 均初始 `0/3`。`SwitchAttack_Common` Commit 成功补充 3 点 PreHeavyPower；SpAttack 第二、三段 Commit 成功且 PreHeavyPower 至少 1 时，消耗 1 点 PreHeavyPower 并增加 1 点 HeavyPower。
- `BurstAttack_6Pro` 要求 BurstStyle 且 HeavyPower 达到 3，激活与完成均不消耗 HeavyPower。`SwitchAttack_Burst` 要求 BurstStyle 且 HeavyPower 达到 3，并通过标准 Cost GE 在 Commit 时消耗 3 点。

### UI 只读观察

本地玩家 HUD 不直接读取 AttributeSet、活动 GE 或复制 Ability 条件。`AADPlayerController` 持有 `UADCombatUIConfigData` 与 `UADCombatUIViewModel`：配置只声明需要观察的 Current/Max Attribute 和精确 ActionTag，ViewModel 从 ASC 生成快照并以属性委托、Ability/GE 事件和 0.1 秒定时补偿刷新 Widget。首次构建与重新挂载时向槽位补发完整状态，换 Pawn 时先解绑旧快照，避免旧角色更新新 HUD。

`UADAbilitySystemComponent::QueryAbilityAvailabilityByActionTag()` 是无副作用的基础机制资格入口：结果要求 GA 已授予，并依次通过完整虚函数链 `CanActivateAbility` 与 `CanCommitAbility`。公开字段使用 `bMechanicallyAvailable`，明确不包含 `ActionData.CancelRules`、StateTree 路由、空战入口/Handoff 或输入缓冲；真正执行仍走原有 ASC 执行边界。查询不得取消 Ability、修改 GE/Attribute、消费缓冲或改变动作 Serial。

## 空中攻击与跳跃

`UADAerialCombatComponent` 是空战周期的事实源，区分物理 `State.InAir` 与一次离地可消费的空连机会。固定高度 Jump Ability 不占 Combat 动作所有权，只在地面打开一次 `Eligible` 机会；`JumpHeight`、原地/前跳 Montage 与决定前跳的角色持有标签属于 Jump Ability 自身。默认所需标签为 `State.Sprint`，ASC 精确持有该可配置标签时选择前跳，否则原地跳。Falling 阶段由 CharacterMovement 计算竖直速度，只消费动画水平根运动。空中攻击 Montage 抢占 Jump Montage 时只结束 Jump Ability，不回收已打开的机会。

`UADGameplayAbility_AerialAttackBase` 只配置 `EntryPolicy` 与 `ComboFamilyTag`。`StartOnly` 用于 Jump 后首段或地面升空攻击，`ContinueOnly` 只接同族活动周期，`StartOrContinue` 可同时作为首段与上挑后的续段。ASC 在取消旧动作前解析本次实际入口；只有 Continue 建立 Handoff。段数与跳转仍全部由 StateTree 和 `ActionData.CancelRules` 决定。

普通空攻在动作期间使用 `MOVE_Flying` 消费三轴根运动；`AD Aerial Descent` 经 `Event.Aerial.Descent`（校验 AbilityTag、来源 Montage、Cycle/Action Serial）锁入下坠，组件按胶囊接近地面的碰撞事实切回 Walking。提前结束、交接失败或受击中断恢复 Falling。系统不再提供 `AerialAnchor` 高度归一化，动作从实际出招高度播放。

`UADGameplayAbility_LandingAttack` 使用可命名的 Start→Loop、Loop→Loop、End 三阶段协议。三个 Section 名由具体 GA 配置，默认值为 `Start`、`Loop`、`End`；启动成功后 Ability 会把 Montage 播放位置重新钉到所配 Start 的精确起点，并进入锁定空连的 `Descending`，但保持 Flying 以消费 Start 中“先上升”的三轴根运动。Start 内唯一的 `AD Aerial Descent` 标记最高点或开始下砸的时机，匹配双 Serial 与来源 Montage 后才切为 Falling；此后水平根运动继续生效，竖直移动、任意高度平台碰撞和落地由 CharacterMovement 重力权威处理。自然进入 Walking 后，落地事件只跳转所配 End；End 内匹配来源 Montage 的 `AD Attack Finished` 才释放 Combat 动作。

同族续段在 ASC 取消旧攻击前先做目标预检并建立一次性 Handoff：旧 Ability 只释放动作 Serial，不释放空战移动控制；新 Ability 以新 Combat Serial 领取交接。目标预检或激活失败不会消费缓冲输入，交接失败会回滚为下坠。落地自动清空本周期；`ResetAerialComboUsage()` 只为后续技能显式刷新机会，并递增周期 Serial 隔离迟到回调。

## 取消判定

输入或 StateTree 要激活声明了 `bRequiresActionCancelRule` 的 Ability 时，ASC 构造取消请求交给 `CombatComponent::EvaluateCancelRequest()`。组件将当前动作、窗口与经过时间复制为 `FADCombatSnapshot`，并由当前动作所有者 ASC 预先评估每条规则的 `OwnerConditions`；无效或不满足的条件都拒绝并返回 `MechanicConditionsNotMet`。随后无状态 `FADCombatCancelResolver` 按当前动作 `CancelRules` 匹配【输入/目标 Ability】→【动作时间范围】→【OwnerConditions】→【窗口开启或高优先级绕过】。通过则先取消旧攻击（可带淡出覆盖）再激活目标。取消旧攻击前，ASC 会先对目标做一次 `CanCommitAbility` 只读预检（冷却/消耗，与引擎 `CommitCheck` 同源），预检不通过即拒绝且不取消旧动作，避免"先取消、随后 Commit 失败"导致旧动作被白白取消。锁敌等不占动作所有权的 Ability 不受阻塞；受击/死亡走 `bForceCancel` 硬中断。

战斗窗口只接受角色主 Mesh 的通知，附属网格即使转发相同的通知 ID 也不能开窗、更新或关闭窗口。通知开始时还要校验动画资产和 Montage 播放实例。攻击类通知还须匹配本次动作登记的播放 ID。`AD Attack Finished` 可在混出时到达，此时按已登记的播放 ID 验证。通知窗口按标签、Action Serial 与 Notify Instance ID 隔离，同一 ID 重复开始只记一次。结束时按已登记的来源和 ID 回收。手工 `Begin/EndCancelWindowByTag` 独立计数。`Window.Combo` 与 `Window.Cancel.Action` 从关闭变为开放时各向 ASC 增加一份引用，最后一个来源关闭或重置时只撤回本组件的一份。

## 命中到伤害

`AD Hit Detection` 仍是命中有效期的唯一来源，但通知只引用 `UADHitDetectionProfile`。窗口 Begin 时，`UADHitDetectionComponent` 按 Notify Instance ID 冻结当前 `(ActionTag, Serial)`、`DamageEffectClass/DamageScale`、目标反应配置和攻击目标；攻击目标来自当前动作上下文，可能来自镜头锁敌，也可能来自自由镜头自动选敌。Profile 可选择多 Sphere/Capsule/Box 体积或窗口绑定投射物。体积可跟随 Mesh 骨骼/插槽或角色根节点，也可冻结在出招位置或攻击目标位置；直线平移由连续 Sweep 覆盖。旋转时先插值挂点，再用四元数球面插值旋转局部偏移，得到各子步的判定中心。步数同时考虑形状旋转、尺寸变化和偏心弧线的弦误差。预测的粗筛半径包含偏心量。运行检测与预测复用 `FADHitGeometry`，同一窗口内按 Actor 去重。视线起点插值至接触时刻的攻击者位置。投射物由窗口 Begin 生成；存在冻结攻击目标时先朝向该目标并使用引擎原生 Homing 持续追踪，不在飞行中重新查询后来切换的锁敌目标，没有有效目标时保持直线飞行。命中首个角色或场景、窗口 End、动作失效或死亡时销毁。

每次采样先收集所有体积的接触并更新上一帧姿态，再按体积和子步顺序提交。提交前核对窗口的 Action Serial、通知对象和出现次数。如果首次命中的同步回调关闭窗口并重用相同的 Notify Instance ID，剩余接触随原窗口作废。

攻击上下文和命中窗口通过弱引用保存攻击目标。投射物延迟生成时，在 `SpawnActorDeferred` 返回后复核上述窗口身份，通过后才登记弹体并调用 `FinishSpawning`。回报命中时同时核对弹体和通知 ID。生成时已经重叠的回调可能没有扫掠结果，此时用弹体位置求目标表面点和法线，保留原始 `FHitResult`。回收窗口时先移除登记和预测身份，再销毁弹体，防止销毁回调误关后来开启的窗口。

所有候选统一构造 `FADCombatHitEventData`（包含 `SourceActionSerial`）→ `CombatComponent::HandleHitConfirmed()`；命中发生时不再读取可能已经切换的当前动作：

- 目标的 DefenseComponent 已抵消该来源动作、通知及出现次数对应的窗口 → 在确认广播前跳过伤害、硬直与命中奖励。
- 否则广播命中并发送 `Event.Hit.Confirm`。命中检测本身不扣血，也不直接调用目标反应接口。

目标侧 `UADGameplayAbility_ReceiveHit` 先冻结 `FADDamageRequest`（来源/目标、动作、效果、倍率、攻击力和防御），由无状态 `UADDamageExecutionCalculation::EvaluateDamageRequest()` 得到 `FADDamageResult`；GE 只消费 `Data.DamageAmount` 的明确结果。完整结果以 `OnDamageResolved` 回传攻击方，并与窗口开始时冻结的原始命中数据组成 `FADResolvedCombatHit`。完整命中数据由临时事件 Payload 跨过 GameplayEvent 边界，因此迟到命中不会读取已切换的 Profile。只有伤害实际应用、目标未死亡且目标实现 Hit Receiver 时，`ReceiveHit` 才提交已结算命中；未实现接口的目标只结算伤害，不存在第二条受击表现事件链。极限闪避、无效伤害和致死命中均不启动普通反应。

CommonMelee 的 `UADEnemyHitReactionComponent` 是受击流程唯一运行时所有者：快照对外只暴露 `None/Ground/Air` 模式、内部诊断步骤、Reaction Serial、地面累计次数和冻结事实。普通地面命中在 1.5 秒窗口内累计并从 GroundHit 起点重播，第 3 次完整播放后进入 LandingDown→DownHold，等待配置时长再进入 GetUp；倒地和起身期间只结算伤害。初次上挑只读取 HitProfile 的 Z 速度，以 Flying 做定时恒速竖直上升，随后速度归零并按配置时长原地滞空；后续空中命中也会重播 AirHit、归零速度并刷新滞空。滞空超时后从零速度切 Falling，因此轨迹保持直上直下。落地后进入 LandingDown→DownHold，等待配置时长再进入 GetUp。组件用 Landed 事实与自身未冻结 Tick 推进倒计时，死亡清空全部流程。

敌人 StateTree 保持 `Dead > HitReaction > NoTarget/Combat`，HitReaction 下只保留 Ground 与 Air 两个子状态。条件按组件 ActiveMode 选择，唯一受击等待 Task 只检查该 Mode 是否仍活动，不持有 Montage、Section 或计时。Combat 分支优先于无条件的 NoTarget 兜底；目标事实变化会触发 StateTree 重选。追击的寻路接受半径与中心距离攻击判定保持同一语义，不叠加代理胶囊半径。敌人攻击任务在动作正常完成后继续等待资产配置的时长再返回成功，CommonMelee 当前为 5 秒、正负 1 秒随机偏差；玩家攻击任务保持 0。CommonMelee 分别使用关闭 Auto Blend Out 的 `AM_EnemyHit_Ground` 和 `AM_EnemyHit_Air`；空中 Montage 同时包含 AirHold 与落地后的 DownHold，持续姿势由对应 Hold Section 自循环保持，共享 AnimBP 不读取反应状态，也没有受击完成通知协议。Montage 被外部停止、Section 缺失或播放失败时组件记录一次 Error，并按逻辑步骤降级完成，保证 `State.Hit.React` 最终移除。冻结作为覆盖层暂停 Montage、移动、寻路、StateTree 和组件倒计时，死亡不恢复旧动作。

## 闪避

`Input.Dodge` 直接激活 `UADGameplayAbility_Dodge`；能否打断当前攻击由当前攻击的 `CancelRules` 决定。Feixue 的 BurstAttack 1–5 不依赖动画窗口，其 Dodge 规则要求当前动作所有者 `Chill < 100`；`Chill >= 100` 时该规则返回 `MechanicConditionsNotMet`，现有 BurstAttack→SpAttack1 规则与 SpAttack1 的 `BurstStyle + Chill >= 100` 激活条件继续生效。该限制只作用于已有攻击动作，空闲态不增加 Shift 仲裁。激活时优先从 `PendingMovementInputVector` 捕获方向；若该输入已在本帧被 CharacterMovement 消费，则回退到 `LastMovementInputVector`。有输入则转向输入方向并选普通前向 Montage，两者都为空才保持朝向并选普通后向 Montage。Dodge 在 Commit 后、位移前只读预测未来 0.20 游戏秒内的近战命中，直接选择普通或完美 Montage；动画启动后登记预测结果并回调一次。`Status.Invincible` 保留原独立计时，`State.Dodge.Perfect` 只表示本次成功结果，不提供命中判定或独立免伤窗口。

四类闪避 Montage 都以 `AD Dodge Finished` 标记闪避段与站定段的分界。运行中提升时先终止旧 Montage Task 的委托，再由完美 Montage 重新持有完成生命周期；旧 Montage 的迟到通知会因来源不匹配被忽略。通知时有移动输入则淡出并衔接移动，无输入则继续播放站定段；站定期间首次出现移动输入也会立即退出，完整播放则在 Montage 自然结束时结束 Ability。Montage 未经过该通知便播完时记 Error 并保持 Ability 活跃，避免错误时机被静默接受。

## 锁敌与锁定控制

`UADGA_Target_Lock` 通过 `Input.LockTarget` 开始或结束锁定。`TargetingComponent.CurrentTarget` 是唯一目标事实。首次锁定按半径、视角与遮挡过滤后，以方向和距离评分。锁定期间，Controller 在 `IA_SwitchTarget` 的 `Started` 事件按轴符号调用 `SwitchTarget`。组件以当前目标的镜头水平角为起点，选指定方向的相邻目标，边缘保持原目标。该输入沿用锁定能力的生命周期，独立于攻击缓冲。特写禁用移动期间忽略切换。切换只改变镜头和移动的目标，已经开始的攻击继续使用动作开始时冻结的目标。

`LockOnControlComponent` 消费目标：在无 Montage 的 Locomotion/空闲阶段做 Yaw 插值朝向，启动低 OrderKey 的 `UADLockOnFramingCameraNode` Global Modifier Rig，并在锁定 Tick 将目标 Actor 中心写入 Rig 根节点 `Target Location` 引用的 Camera Variable。节点在 Build 阶段把该变量注册为共享数据，组件首次写入时也会补注册，确保 Global Modifier 可读取它。Controller 仅在 LockOn 且角色 ASC 不持有 `State.Sprint`（普通 Walk）时使用锁定输入映射：以 `PlayerCameraManager` 最终输出镜头的水平 Forward/Right 为坐标系，近距离只从世界移动向量中剔除朝目标分量，保留横移和后退。主 AnimInstance 只要仍有 Montage 播放，攻击、闪避、跳跃等完整表现期（包括 `AD Attack Finished` 之后的收刀段与 Blend Out）都保留动画或 Ability 自身朝向，不写入锁敌 Yaw。Sprint 活跃期无论是否锁定，都以最终输出镜头而非 `ControlRotation` 计算水平 Forward/Right，且不应用锁敌贴身约束；锁定时同时停止面向目标并启用 `bOrientRotationToMovement`，让角色朝实际输入/加速度方向旋转。目标事实和 Camera Rig 始终保持运行；Montage 完全退出或松开 Sprint 后，才在满足 Locomotion 条件时恢复面向目标。

锁敌节点先约束镜头位于玩家背离目标的一侧，再处理屏幕安全区：镜头相对“玩家→目标”的反方向偏差超过 45° 后以最大 240°/s 渐进绕玩家追随，超过 75° 时当帧钳回硬边界；水平距离小于 50 cm 时复用最后稳定连线，避免重合点方向翻转。随后只有目标中心越出 X=30%–70% / Y=32%–68% 时才将其硬钳回最近边界，区内不回中；安全区 Yaw 也不得突破后方硬边界。镜头围绕玩家 Pawn 的 `ActorLocation` 轨道旋转，锁敌只叠加 Yaw/Pitch 而不产生 Roll；自动 Pitch 相对本次锁定起点限制为 ±20°，饱和后仍保留 Yaw。切换目标会重启 Rig 并清累计状态；解锁、目标失效、角色死亡和 EndPlay 均立即停 Rig 并清变量。锁敌 Rig 位于 Global 层且默认 `OrderKey=-100`，动作 `AD Camera Frame` 使用更高 OrderKey 时可临时覆盖构图。组件配置无效时创建等价运行时 Rig，不退回 `AimAtActor`。攻击的 Motion Warping 目标是独立的动作事实：锁敌时复用镜头目标，自由镜头时按 ActionData 半径临时选取最近目标。

锁敌在整个期间独立持有 Look 输入锁；`AD Camera Frame` 的特写冻结是另一理由，两者任一存在时都忽略手动 Look。因此大招镜头结束不会解除锁敌输入锁。动作 Rig 的 OrderKey 更高，可临时覆盖安全区构图以服务表现，不保证该窗口内目标仍在安全区。

## 攻击特效表现

攻击瞬态与持续拖尾的时机归 Montage：`AD Combat VFX` 触发单次 Niagara，`AD Combat VFX Window` 管理持续窗口。两者只声明 EventId，实际资产、挂接 Socket 与生成模式来自 ActionData 引用的 `UADCombatVFXProfile`；Attached 事件优先解析角色主 Mesh，未命中时搜索其挂载的网格体组件，多个同名 Socket 必须用可选 `AttachComponentTag` 消除歧义，否则拒绝生成。Profile 将相对变换拆成 `RelativeLocation`、`RelativeRotation` 与 `RelativeScale`，使编辑器直接保存 `FRotator` 欧拉角，避免调参时因 `FTransform` 四元数回转产生 180 度跳变。Attached 与 `AtSocketSnapshot` 都继承 Socket 的位置和旋转，但最终缩放只取 Profile 的 `RelativeScale`，避免武器骨骼导入缩放把 Niagara 缩小；后者只冻结通知触发帧的 Socket 世界位置和旋转，生成后不再跟随武器，适用于刀光 Mesh。

`AtCharacterLocation` 使用触发帧的角色中心。`AtCharacterFeet` 在触发时通过角色移动组件查询脚下可行走面，超出台阶范围时回退到胶囊底部。两者使用角色旋转和缩放叠加 Profile 相对变换，生成后不跟随角色移动，均不接受 Socket 或组件标签。独立动画预览没有角色胶囊，以预览网格原点为脚下位置。

战斗通知生成关闭 Niagara 的静默预剔除，后续可见性与性能仍由 Effect Type 和系统可伸缩性控制，真实生成失败统一写入 `LogActionDemo`。Profile 还可配置 Float、Int、Bool、Vector、LinearColor 与 Object 类型的 `User.*` 参数，组件在 Niagara 首次激活前写入。`UADCombatVFXComponent` 以 ActionTag、Serial、来源动画和 Notify Instance ID 隔离实例，并在动作结束、取消、死亡或 EndPlay 时回收。运行时窗口使用 ManualRelease 池化；不允许尾迹时先立即停止粒子再归还对象池，避免直接销毁仍由池持有的组件。Montage 编辑器的 `EditorPreview` 世界没有角色与 GAS 上下文，因此 Notify 改走独立的非池化预览实例：优先使用自身 `PreviewProfile`，未配置时从引用当前 Montage 的 ActionData 唯一解析 Profile，并在预览 Mesh 及其 Preview Attached Asset 中解析 Socket；PIE/Game 仍只走上述严格动作校验。Niagara 播放与生命周期系统已经 PIE 验收；当前 Profile 中的刀光事件仍是占位配置，正式资产和普攻 1–3 最终接线另行制作。

真实命中特效复用同一 Profile 与确认命中 Payload：攻击者的 VFX Component 监听自身 `OnCombatHitConfirmed`，只消费窗口开始时冻结的 Profile 与 `ImpactStrength`，按 `Hit.Light/Medium/Heavy/Burst` 查找 `Hit + AtHitLocation` 事件。命中坐标系原点取 `HitLocation`，本地 +Z 对齐表面法线，本地 +X 优先对齐攻击方向在表面上的投影，再叠加 Profile 相对变换；实例以世界空间自动回收，不跟随受击目标。极限闪避、死亡目标、无效命中和挥空不会进入该广播。当前 Feixue Profile 尚未配置 `Hit.*` 事件，因此链路已启用但默认安全无表现。

Sweep 从重叠状态开始时，命中检测层从检测体的形状、朝向及目标位置计算探测点。优先查询实际碰撞体表面，胶囊或体内退化情形使用目标胶囊轴段及半径求表面位置和外法线。探测点恰在中轴时优先朝向攻击者。结果只写 `HitLocation` 和 `HitNormal`，保留原始 `FHitResult`、伤害方向及去重语义。

## 动作相机表现

连段/大招/震屏等动作期相机表现仍由 `AD Camera Frame` 通知状态提供时机，但运行态统一归 `UADCombatCameraComponent`：`NotifyBegin` 用引擎生成的 Notify Instance ID 登记窗口、以 `bForceActivate` 强制创建独立 Global Modifier Rig 实例（保留 Modifier 排序偏移与相机组件 EvaluationContext），并为可选的 `UADCameraParameterProvider` 创建独立运行实例；`NotifyTick` 每帧把角色、来源动画、Rig、DeltaTime、窗口时间/归一化进度与 `FBlueprintCameraEvaluationDataRef` 交给 Provider 动态计算；`NotifyEnd` 只停止同一实例和来源动画。相同 Rig 在旧窗口仍活跃或淡出时也可重新启动，避免 GCS 按 Rig、Context、OrderKey 判重而返回无效句柄；结束仍按实例句柄淡出。被打断旧 Montage 的迟到回调不会停止新镜头，组件也会按所有重叠窗口汇总 `bFreezeLookInput`。

Provider 在 Blueprint 中对 Context 的 `CameraData` 调用对应 Rig 的 `Set Camera Rig Parameters` 节点；C++ Provider 可按 Rig 的 `FCameraObjectInterfaceParameterDefinition` 写入 `CameraData.GetResult()->VariableTable` 或 `ContextDataTable`。因此 Blendable 与 Data 参数都能消费逐帧计算值，包括目标 Actor。首次调用提供者前，组件按 Rig 接口注册缺少的 Blendable 变量并应用默认值。同 Rig 写入权优先给 `OrderKey` 较大的提供者，同层交给后进入的实例。每个窗口按当前 Montage 播放位置减去通知起始时间计算进度，并限制在窗口时长内。当前提供者退出后立即按剩余实例的进度重算，全部退出后从新建的参数表恢复该 Rig 的默认值。UE 5.8 的公开写入目标属于 Camera Evaluation Context 而非单个 `FCameraRigInstanceID`，所以同一 Context 内同一 Rig 的并发实例会共享参数；确需并发不同值时使用独立 Evaluation Context 或自定义 Camera Node。锁敌的独立自定义节点正是后者，不能退回为单目标居中的 `AimAtActor`。

大招特写使用独立的 `AD Combat Sequence` 通知和 `UADCombatSequenceComponent`，不经过动作 GCS Rig。组件只在本地控制玩家启动 `LevelSequencePlayer`，以通知开始点后的 Montage Position 映射 Sequence Playback Range 并手动求值；Sequence 不独立计时。实例上下文同时校验 Notify Instance ID、来源动画、ActionTag 和 ActionSerial，旧 Montage 的 Tick/End 不得停止新特写。

Sequence 使用唯一的 Actor Root 坐标契约：制作原点对应玩家 Character Actor Location（胶囊中心），制作 +X 对应 Character Actor Forward。运行时瞬态 `USceneComponent` Anchor 冻结通知开始瞬间的 Actor Yaw；Spawnable CineCamera 首次求值后以 `KeepRelativeTransform` 挂到 Anchor，后续 Transform Track 直接作为局部关键帧求值。`FollowLocation` 播放期间只更新 Actor Location，不跟随之后的旋转，也不根据目标重新定向。可选 `Hero`、`Target` Binding Tag 存在时才绑定。Sequence Camera Cut 临时覆盖仍在运行的锁敌 Rig；正常结束由末尾 Camera Cut Ease Out 回战斗镜头，中断、死亡、换 Pawn 或 EndPlay 立即停止并恢复状态，只有仍控制原角色时才可切回原角色的 ViewTarget。特写使用独立 Look Lock，并成对管理 Move Ignore 和 Controller 的电影 HUD 隐藏理由，恢复进入前 HUD 可见性。制作步骤见 [录制战斗特写 Sequence](../guides/author-combat-sequence.md)。

Slow Motion Track 改变世界 EffectiveTimeDilation 时，角色时间组件合成玩家补偿，退出时释放句柄。特写期间禁止与同 Montage 的其他 Combat Sequence 或 Camera Frame 重叠。动作取消时直接监听 `OnCombatActionEnded` 回收特写，不能依赖中断后的 NotifyTick。两个形态切换的实际引用和时间见[资产表](../reference/assets.md)。

## 战斗音效

战斗音效是纯表现层，遵循 [ADR-0033](../decisions/0033-combat-audio-profile-driven-dual-entry.md)：`UADCombatAudioProfile` 用 `EventId` 把战斗事件映射到原生 `SoundBase` 随机变体、播放模式（2D/Attached/AtLocation）、音量/音调随机幅度、衰减与并发。`AADCharacterBase` 默认持有 `UADCombatAudioComponent`，专用服务器不播放。

每个角色按 Profile 与事件分别记录上次提交的变体，首次可选全部，之后仅在多变体时排除上次选择。Attached 有插槽名时挂到主 Mesh 的骨骼或插槽，未指定时挂到根组件。Attached 和 AtLocation 均使用事件配置的衰减。缺失变体或无效插槽不更新记录。播放计数反映向引擎提交的请求，不能证明音频设备已出声。

攻击瞬态音由 `AD Combat Audio` 单帧通知驱动：通知只声明 `EventId`，播放前校验当前动作存在、来源动画等于当前动作 Montage 且该 Montage 仍活跃，被取消或切换的旧 Montage 迟到通知被静默拒绝；组件再按当前动作 `ActionData.CombatAudioProfile` 解析事件。多变体事件不连续重复同一变体；缺失 Profile 或事件安全跳过并写 `LogActionDemo` 警告。

命中音由真实命中驱动：`UADHitDetectionProfile` 声明 `EADCombatImpactStrength`（飞雪目录下不允许 None），窗口开始时与音频、VFX Profile 一起冻结进 `FADHitSourceContext`，随 `FADCombatHitEventData` 传递；音频组件监听 `OnCombatHitConfirmed`，按强度解析 `Hit_Light/Medium/Heavy/Burst` 事件在命中位置 3D 播放。预测防御抵消的窗口在真实命中确认前早退不广播，因此不播放普通命中表现；挥空没有命中事件。同帧多目标命中音由 `CN_Shared_CombatHit` 并发限流。

## 敌人 AI

`AADEnemyAIController` 持有感知与 `CombatTarget`（同步到 Pawn 的 TargetingComponent），敌人 StateTree 用 `EnemyCombatSnapshot`（目标/距离/攻击范围/受击 Mode/冻结/死亡）及角色 `FADCombatSnapshot` 驱动 HitReaction、Chase（`MoveToEnemyTarget`）与 Attack（`PlayCombatAbility`）。StateTree 对受击组件只读；组件进入模式时已取消攻击并停止移动，模式结束后树恢复常规决策。目标死亡清空。

## 死亡

`AADCharacterBase` 监听 Health 归零进入死亡入口：经 `CharacterStateTagComponent` 写 `State.Dead`、清移动标签，取消 Ability、清硬直/窗口标签、重置 Combat/输入缓冲/命中窗口/锁定目标、停移动，并提供 `K2_OnDeath` 表现入口。敌人死亡后 AIController 停移动、停 StateTree、清感知记忆（死亡闩锁随 Possess/UnPossess 复位）。

## 近战预测与弹刀

`UADAttackPredictionComponent` 在动作开始冻结 Serial 和生成缓存，按当前 Montage 位置、倍率、Section 后继与根运动查询未来轨迹；`UADDefenseComponent` 区分只读查询和成功启动后的抵消登记。每次查询固定防御者当前胶囊位置，不模拟本次防御位移。未开窗时按推演到的攻击者位置或动作目标位置生成快照。已开窗后读取真实体积的启用状态和快照，定位目标死亡或销毁不改变已生成的范围，后来补选目标也无法启用开窗时已禁用的体积。分段投影敌方根运动时按移动组件的碰撞设置扫掠自身胶囊，遇到阻挡时只推进到首次阻挡时间。接触视线按该时刻的来源位置另行检查。数据过期或不支持时拒绝预测，不回退到距离判定。

预测查询按实际播放倍率把动画时间换算成游戏秒，以双精度累计经过的游戏时间。预测区间包含末端。查询恰好在开窗时刻结束时仍检测该位置一次，返回的接触时间不超过查询时长。浮点精度已不足以推进时间时结束模拟。只有当前 Section 没有后继，且目标在所有窗口中均已命中或错过时，才能提前结束剩余轨迹查询。

预测缓存按通知与 HitProfile 以 120 Hz 为基础采样率。编辑器用 UE 的压缩动画姿态求值，应用骨架重定向和根锁定。缓存保存 Mesh 组件空间的骨骼或插槽，世界根运动只在查询时推进一次。高速区间用真实中点检查插值。如果形状偏差超过 `MaxPathError` 的四分之一，继续二分并保留中间姿态。细分四层仍超限则烘焙失败。查询按时间推进到相邻采样点，区间内部插值。开窗时序和下标必须与源 Montage 逐一对应。

窗口以来源角色、Action Serial、通知对象和出现次数隔离。一次弹刀抵消预测范围内全部窗口，并只播放一次 `Defense.Parry.Success` 音效；不会打断来源，也不提供全局无敌。窗口结束、来源取消或死亡使抵消记录失效，下一次登记清除旧记录。真实检测与预测共用 `FADHitGeometry`，投射物仍走普通伤害和闪避无敌流程。

Burst06 使用专用 `HoldParryAttack` Ability 的 Start/Loop/End Section，同一次动作持有相同 Serial。Start 与 Loop 正常松手均立即跳转 End，不等待当前段播放完；Start 松手不判定弹刀，只有 Loop 松手才预测未来 0.15 游戏秒。预输入启动前已松手也直接进入 End。成功时冻结最早来袭者为反击目标；成功和失败的 End 均正常命中。按压 Serial 与预输入 Revision 分离，消费缓冲不清除按住状态，异常释放取消等待且不奖励。

SpAttack 与 SpAirAttack 第二、三段通过 `bParryOnStarted` 在 Commit、动作登记和 Montage 启动后判定一次。StateTree 的 `AbilityMechanics` 条件只读取目标 GA 的 ActivationConditions，使满 HeavyPower 的 Pro 与不足 3 的普通 Burst06 互斥，阈值只配置在 GA。

## 命中卡肉与角色时间

`UADCombatTimeComponent` 是角色 `CustomTimeDilation` 的唯一项目写入者，合成基础倍率、Sequence 补偿以及活动卡肉与限时局部慢放的最小倍率。HitProfile 的 `HitStop` 在窗口 Begin 按值冻结，经连续 Sweep/投射物进入 `OnCombatHitConfirmed`；防御抵消后不广播，无敌接触仍触发，致死命中由死亡清理立即解除目标减速。

请求按来源角色、Action Serial、通知与出现次数隔离。同窗口攻击者仅触发一次，各目标独立；请求独立到期，不相乘或累计时长。攻击者要求当前动作身份匹配，结束/取消只移除该动作的攻击者请求，受击请求独立到期；死亡与 EndPlay 清理自身全部请求。暂停期间不推进卡肉真实时间。Sequence 只领取、更新与释放自身补偿句柄，不再保存或恢复合成后的角色倍率。

`ActionElapsedTime` 使用时间组件累计的角色有效游戏时间，倍率切换前先结算旧段；输入缓冲仍按单调真实时间过期。弹刀的敌人动作冻结以世界游戏秒到期，其受击倒计时和普通角色组件随局部倍率推进。镜头输入和 HUD 不增加时间缩放，通知驱动的动作镜头与 Sequence 保留 Montage 时间语义；不额外冻结音效、Niagara 或独立物理模拟。设计边界见 [ADR-0039](../decisions/0039-character-hit-stop-time-ownership.md)。

相机 Frame 与锁敌组件在退出 PIE/销毁时只向仍有效的相机 EvaluationContext 写入参数，避免相机先停用后的迟到清理访问。音频组件在公共播放入口更新最后选择的事件/变体诊断，覆盖 Montage、命中与防御成功音。

## 单体强敌战术与防御时间奖励

`UADEnemyConfigData.Attacks` 非空时启用独立战术链路。`UADEnemyCombatBehaviorComponent` 持有成功启动后的招式冷却、上次招式、移动重试和 Pawn 局部时钟；普通距离变化不会重启 StateTree。`UADStateTreeTask_EnemyTactics` 筛选距离、高度、视线、冷却与 ASC 基础资格后按权重选招，有替代候选时排除上一招；输出绑定至 `FaceTarget` 与 `PlayCombatAbility`。对准只在攻击提交前进行，提交后停止导航并只消费动画根运动。导航任务跟踪请求 ID，退出只取消自身请求，失败至少等待 `MoveRetryDelay` 局部秒再试。

强敌树按 `Dead`、`HitReact`、`Combat`、`NoTarget` 选择，Ground/Air 反应继续由受击组件推进。冻结暂停树 Tick、Montage 与自己的路径请求，保留原攻击；UnPossess 清理攻击、霸体、路径和冻结，重新占有不能遗留禁用 Tick 或 `MOVE_None`。短暂失去视线时按 `TargetMemoryDuration` 保留目标，但不开始新攻击。

霸体由 `AD Attack Armor` 通知窗口和 `UADEnemyHitReactionComponent` 持有，窗口内扣血而不进入普通受击，局部反馈只混合头颈。详见 [ADR-0040](../decisions/0040-elite-armor-hit-feedback.md)。

`UADDefenseComponent` 只对本次新增登记的有效抵消窗口发放奖励：弹刀对本次去重后的每个来袭来源各冻结一次；完美闪避为自身与这些来源分别领取 `UADCombatTimeComponent` 的独立限时慢放句柄。完美闪避不冻结，不因闪避结束而解除；请求之间取最小倍率并独立到期，暂停不计入时长。Feixue 的配置目标为弹刀 0.6 世界游戏秒，以及完美闪避双方 0.2 倍、0.35 暂停安全真实秒；接线与验收状态见路线图和 [ADR-0041](../decisions/0041-defense-time-rewards.md)。
