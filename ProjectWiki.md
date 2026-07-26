# ActionDemo Project Wiki

维护目标：本文件是可查询项目数据库，不是开发日志。新增信息优先更新已有记录；历史只保留为索引，技术细节归入对应数据库条目。

状态口径：`C++ 首版` 表示核心代码已落地并可编译；`待验证` 表示仍需编辑器场景跑通；`资产待配` 表示 C++ 入口存在但蓝图/资源尚未完成；`已验收` 只用于实际跑通过对应场景的链路。快速试错期间不记录临时代码，等编译通过且方向确定后再更新数据库条目。

复杂链路维护：表格行只保留可查询摘要；当单条逻辑链需要承载多阶段流程、边界条件或验收步骤时，可在对应数据库下追加同 ID 小节，避免把所有细节塞进一行导致后续维护遗漏。

文档状态：2026-07-26 更新（重构阶段 R0 事实对齐）。本次按 `RefactoringPlan.md` 全量核对源码、Content 与配置后修正了失真条目：GameplayTag 表重写为 `ADGameplayTags.h` 当前事实；验证入口更新为 BaseMan/Feixue 双角色资产；`MCP_CombatTestArena` 订正为从未提交。历史基线：项目已升级到 UE 5.8；`ActionDemoEditor Win64 Development` 在 `E:\UE_5.8` 下编译通过；旧 `ADAttributeSet` 资源引用已通过资产保存迁移清理；项目级 MCP/Toolsets 实验插件和 `GameFeatureData` 扫描规则未作为项目依赖保留。

## 查询索引
* 项目边界：`Project Snapshot`
* 类和模块职责：`Module Database`
* 已实现逻辑链：`Logic Chain Database`
* 标签：`GameplayTag Database`
* 数据资产和编辑器配置：`Asset / Editor Database`
* 已确认后续规划：`Planning Database`
* 历史原因：`Decision Ledger`、`Change Ledger`

## Project Snapshot
| 字段 | 当前事实 |
| --- | --- |
| 目标 | 高机动 ARPG 战斗 Demo，手感方向参考《鸣潮》 |
| 引擎 | Unreal Engine 5.8 |
| 本机引擎路径 | 当前机器默认 `E:\UE_5.8`，编译入口 `E:\UE_5.8\Engine\Build\BatchFiles\Build.bat`；若路径不存在，先探测本机 UE 5.8 安装或询问，不硬编码假路径 |
| 版本控制 | Git 仓库已初始化；`.uasset/.umap` 等二进制资产使用 Git LFS |
| 主模块 | `Source/ActionDemo` Runtime |
| 依赖 | GameplayAbilities、StateTree、GameplayStateTree、MotionWarping、Enhanced Input、AIModule |
| 架构 | C++ 负责核心链路，蓝图负责配置和表现微调 |
| 已有重点 | 轻攻击连段、连段窗口/动作取消窗口 C++ 首版、输入缓冲、锁敌、锁定反馈、锁定朝向控制、锁定镜头、锁定移动输入、攻击锁定 Motion Warping Target C++ 首版、轻攻击 Combo1-4 Motion Warping Notify 接入、命中事件、C++ 伤害/受击/死亡首版、敌人近战 AI 首版、武器生成/切换首版、武器来源命中窗口、受击硬直/反馈、死亡表现清理、属性集拆分、闪避/极限闪避 C++ 首版、BaseMan/Feixue 双角色内容拆分（Feixue 为主验证角色） |
| 主要缺口 | 属性公式与数值成长、弹刀、闪避表现验收、空中连段、双角色资产边界与命名整理（`RefactoringPlan.md` R2）、战斗测试地图重建 |

## Module Database
| ID | 主要文件 | 查询事实 | 状态 |
| --- | --- | --- | --- |
| MOD-Core-Tags | `Core/Tags/ADGameplayTags.*` | Native GameplayTags 唯一集中声明处 | 已实现 |
| MOD-Character-Base | `Character/Base/ADCharacterBase.*` | 战斗实体基类；组装 ASC、AttributeSet、Combat、AbilityQueue、Targeting、HitDetection、WeaponManager、CharacterStateTag、MotionWarping；`Get/SetEquippedWeapon` 仅委托武器管理组件；监听 Health 归零并进入死亡入口；死亡时经 CharacterStateTag 写入 `State.Dead` 并清理移动标签，同时清理 Ability、硬直/取消标签、Combat 状态、输入缓冲、命中窗口和锁定目标，并提供 `K2_OnDeath` 表现入口；`OnDamageDealt(FADDamageDealtResult)` 委托供攻击方监听实际伤害结果（FinalDamage、bKillingBlow、SourceActionTag 等），由目标侧 ReceiveHit 回传 | 已实现，死亡清理与伤害回传均已验收 |
| MOD-Character-Player | `Character/Player/ADPlayerCharacter.*` | 玩家 Pawn；相机、玩家 StateTree、连段窗口预输入重发和 DirectAbility 窗口重试。蓝图子类现为双角色：`BP_BaseMan`（UE4 Mannequin + ARPG Samurai 动画）与 `BP_Feixue`（飞霄模型 + Feixue 动画库），另有游离 `BP_BasePlayerCharacter` | C++ 已编译，资产待配/验证 |
| MOD-Character-Enemy | `Character/Enemy/ADEnemyCharacter.*` | 敌人 Pawn；敌人配置、启动属性 GE/Ability 授予、默认受击 Ability 授予、受击入口、死亡广播 | 已实现 |
| MOD-AI-Enemy | `AI/ADEnemyAIController.*` | 感知、CombatTarget、敌人 StateTree、追击和范围判断；目标死亡时清空 CombatTarget，受控敌人死亡时停止移动、StateTree 和感知记忆 | 首版，死亡清理已验收 |
| MOD-Input | `Input/Data/ADInputConfigData.h` | MappingContext、战斗 InputAction -> InputTag -> DispatchMode、StartupAbilities、StartupAttributeEffects；输入绑定可声明高优先级取消输入和取消失败缓冲 | C++ 已编译，资产待配/验证 |
| MOD-PlayerController | `Game/ADPlayerController.*` | Enhanced Input 绑定；Move/Look InputAction 直接由 Controller 配置；战斗输入统一经 `Ability_HandleConfiguredCombatInput` 按 DispatchMode 分发到输入缓冲/StateTree 或 ASC；DirectAbility 失败时可按配置缓冲，等待后续窗口重试；维护玩家移动模式枚举和锁定移动参数；非零移动输入会请求清理已结束动作的收刀残留表现 | C++ 已编译，资产待配/验证 |
| MOD-ASC | `AbilitySystem/ADAbilitySystemComponent.*` | 按 InputTag / ActionTag / AbilityClass 激活 Ability；激活前经 `CombatComponent::EvaluateCancelRequest()` 检查当前动作 `ActionData.CancelRules`，通过后才取消旧攻击并激活目标 Ability；受击/死亡等硬中断仍可强制取消 | C++ 已编译，资产待配/验证 |
| MOD-Ability-Base | `AbilitySystem/Abilities/ADGameplayAbility.*` | InputTag、AbilityTag、重复输入取消、是否需要动作取消规则、蓝图扩展点 | C++ 已编译，资产待配/验证 |
| MOD-Ability-Attack | `AbilitySystem/Abilities/ADGameplayAbility_AttackBase.*` | 攻击 Ability 只保留 GAS 身份、激活生命周期和 `ActionData` 引用；Montage、默认时长、伤害 GE、动作伤害系数和 Motion Warping 参数均从 `UADCombatActionData` 读取；攻击完成由 `AD Attack Finished` 单帧动画通知发送 `Event.Attack.Finished` 驱动，Montage 自然结束不再释放动作，漏配通知会记录错误并保持 Ability 活跃直到被取消；正常完成不停止 Montage，取消/受击/死亡/新攻击中断仍停止旧攻击 Montage；死亡/受击硬直状态下阻止攻击激活 | C++ 已编译，资产待配/场景待验 |
| MOD-Ability-ReceiveHit | `AbilitySystem/Abilities/ADGameplayAbility_ReceiveHit.*` | 受击 Ability；由 `Event.Hit.Confirm` 触发，目标侧应用伤害 GE，忽略无敌/死亡目标；`ApplyDamageEffect` 返回实际伤害值（Health Before/After Delta），`ActivateAbility` 回传 `FADDamageDealtResult` 给攻击方 `OnDamageDealt`；`K2_OnHitReceived` 和 `BeginHitReact` 现接收真实伤害值替代旧硬编码 0；扣血成功且未死亡时进入 `State.Hit.React` 硬直，停止移动、可取消攻击、可播放受击 Montage，持续时间结束后恢复 | 已验收 |
| MOD-Ability-Dodge | `AbilitySystem/Abilities/ADGameplayAbility_Dodge.*` | 闪避 Ability；按 `Input.Dodge` 直接激活，能否打断当前攻击由当前攻击 `ActionData.CancelRules` 决定；激活后只读取当前 `GetPendingMovementInputVector()` 捕获闪避方向；添加 `Status.Invincible` 与 `State.Dodge.Perfect` 窗口并监听 `Event.Defense.PerfectDodge`；位移和表现交给蓝图/资产 | C++ 已编译，资产待配/验证 |
| MOD-Effect-Damage | `AbilitySystem/Effects/ADGameplayEffect_Damage.*`、`AbilitySystem/Effects/ADDamageExecutionCalculation.*` | 默认即时伤害 GE；执行计算捕获来源 `AttackPower`、目标 `Defense`，并读取动作 `Data.DamageScale` 修改 `Health`；不再读取 `Data.Damage`/基础伤害回退 | C++ 首版已编译，待编辑器验证 |
| MOD-Ability-TargetLock | `AbilitySystem/Abilities/ADGA_Target_Lock.*` | 锁敌 Ability；目标事实委托给 TargetingComponent | 已实现 |
| MOD-Data-CombatAction | `AbilitySystem/Data/ADCombatActionData.*` | 攻击动作主数据源；配置 Montage、默认时长、自动播放/结束、取消淡出、伤害 GE、动作伤害系数、Motion Warping Target 参数和 `CancelRules`；连段跳转继续由 StateTree 配置，取消关系由当前动作数据资产声明 | C++ 已编译，资产待配/验证 |
| MOD-Equipment-Weapon | `Equipment/ADWeaponBase.*` | 简单武器 Actor 基类；提供 Weapon Mesh 和持有者引用，供武器管理组件绑定角色 owner、供命中检测读取武器插槽 | 首版，C++ 已编译 |
| MOD-Equipment-WeaponManager | `Components/Equipment/ADWeaponManagerComponent.*` | 角色武器事实源；按 `FADWeaponSpawnConfig` 生成武器实例、附着到角色 Mesh、维护武器实例列表和当前装备索引；切换时更新当前装备武器、显隐/碰撞状态、owner 绑定和装备变化广播；提供装备武器、武器 Mesh、按索引/前后切换查询函数 | 首版，C++ 已编译 |
| MOD-Attributes | `AbilitySystem/Attributes/ADBaseAttributeSet.*`、`ADPlayerAttributeSet.*`、`ADEnemyAttributeSet.*` | 属性集已从旧 `ADAttributeSet` 拆分：Base 承载 Health、MaxHealth、AttackPower、Defense、Toughness；Player 承载 Stamina、MaxStamina、Energy、MaxEnergy；Enemy 当前继承 Base 预留敌人专属属性扩展。玩家/敌人角色通过 `FObjectInitializer::SetDefaultSubobjectClass` 替换 `AttributeSet` 子对象类型；旧资产引用已保存迁移，不依赖 CoreRedirect 常驻 | UE 5.8 编译与蓝图编译通过 |
| MOD-Editor-RuntimeData | `Source/ActionDemoEditor` | Editor-only C++ 模块；通过 `Window > ActionDemo > Runtime Data Panel` 打开可停靠面板，PIE/SIE 中下拉选择带 ASC 的 Actor；Attribute 页反射 AttributeSet 显示 Current/Base；Tag 页显示 ASC 当前拥有 Tag，重复计数以括号追加；Ability 页显示已授予 Ability，激活中 Ability 高亮；后续数据页通过页接口扩展 | C++ 首版已编译，待编辑器场景验证 |
| MOD-Combat | `Components/Combat/ADCombatComponent.*` | 当前动作上下文、动作实例编号、命名窗口、取消规则判定、命中确认入口、命中伤害上下文补全；`Window.Combo` 只驱动连段预输入，`Window.Cancel.Action` 只参与动作取消判定；保存最近完成动作 AbilityClass 供残留 Montage 清理；死亡清理可重置动作和窗口状态 | C++ 已编译，资产待配/场景验证 |
| MOD-StateTags | `Components/State/ADCharacterStateTagComponent.*` | 角色稳定事实标签同步组件；首版只维护 `State.Dead`、`State.InAir`、`State.OnGround`，从角色 MovementMode 同步 InAir/OnGround 互斥标签，死亡时写入 Dead 并清理移动标签；不接管受击、闪避、取消窗口等 Ability/Combat 临时标签 | C++ 首版，待编辑器场景验证 |
| MOD-InputQueue | `Components/Input/ADAbilityQueueComponent.*` | InputTag 缓存、0.35 秒默认有效期、消费输入；可记录缓存是否来自 DirectAbility 以及是否以高优先级重试 | C++ 已编译，资产待配/验证 |
| MOD-Targeting | `Components/Target/ADTargetingComponent.*` | 候选目标搜索、评分、切换、目标变更广播；当前目标死亡时自动解锁，候选搜索排除死亡角色 | 已实现 |
| MOD-LockOnControl | `Components/Target/ADLockOnControlComponent.*` | 消费 TargetingComponent 的 `CurrentTarget`；锁定时缓存并覆盖移动旋转配置，按 Yaw 插值让玩家面向目标；锁定镜头按目标焦点平滑插值更新 Controller ControlRotation；锁定/解锁时切换 PlayerController 的 Free/LockOn 移动模式并传入目标和近距离参数；解锁、目标无效或角色死亡时关闭 Tick 并恢复原配置 | 已验收 |
| MOD-HitDetection | `Components/Combat/ADHitDetectionComponent.*` | 插槽驱动命中窗口 Sweep、同窗口去重、标准命中事件构造；死亡发起者不能开启/维持命中窗口，死亡目标不再产生命中事件 | 已验收 |
| MOD-HitTypes | `Components/Combat/ADCombatHitTypes.h`、`ADCombatHitReceiverInterface.h` | 标准命中数据和同步受击接口 | 已实现 |
| MOD-AnimNotifies | `Animation/Notifies/ADAnimNotify_AttackFinished.*`、`ADAnimNotifyState_ComboWindow.*`、`ADAnimNotifyState_ActionCancelWindow.*`、`ADAnimNotifyState_HitDetection.*` | 攻击完成、连段窗口、动作取消窗口和命中窗口时机源；`AD Combo Window` 只表示连段衔接，`AD Action Cancel Window` 只表示技能/闪避等动作取消时机；`AD Attack Finished` 负责发送 `Event.Attack.Finished` | C++ 已编译，资产待配/验证 |
| MOD-StateTree-Player | `Tree/StateTree/Conditions/*`、`Evaluators/ADStateTreeEvaluator_CombatSnapshot.*`、`Tasks/ADStateTreeTask_PlayCombatAbility.*` | 玩家战斗条件、快照、按 ActionTag 激活已授予 Ability 和动作实例跟踪；任务不再配置 AbilityClass，`UADStateTreeCondition_OwnedGameplayTags` 可从 StateTree Owner 解析角色并检查 ASC Owned Tags，支持 Any/All/None、精确/层级匹配和结果反转 | C++ 已编译，资产待配/验证 |
| MOD-StateTree-Enemy | `Evaluators/ADStateTreeEvaluator_EnemyCombatSnapshot.*`、`Tasks/ADStateTreeTask_MoveToEnemyTarget.*` | 敌人目标快照、硬直/死亡快照和追击任务；受击硬直期间追击任务停止移动并等待 | 首版，硬直链路已验收 |
| MOD-Tests | `Source/ActionDemo/Tests/ADCombatRulesTests.cpp` | 纯逻辑自动化测试（不依赖 PIE）：动作 Serial 迟到回调、窗口计数按来源动画隔离、取消规则矩阵（窗口/高优先级绕过/时间范围/空规则/硬中断）、输入缓冲语义；运行入口 `Automation RunTests ActionDemo` | 已实现，4 项全部通过（2026-07-26） |
| MOD-Editor-Validators | `Source/ActionDemoEditor/Private/Validation/ADCombatAssetValidators.*` | 资产校验器：ActionData 漏配 `AD Attack Finished`（Error）、取消规则无匹配字段（Error）、无取消规则（Warning）、Motion Warping Target 名不一致（Warning）；InputConfig 绑定缺失/重复（Error/Warning）；敌人配置引用玩家目录 Ability（Error）；随资产保存与 DataValidation commandlet 触发 | C++ 首版已编译，待编辑器故意注错验证 |

## Logic Chain Database
| ID | 查询目标 | 当前链路 | 状态 |
| --- | --- | --- | --- |
| LC-Input-Player | 玩家输入如何进入战斗 | `AADPlayerController` 读取 `UADInputConfigData` 并注入 MappingContext；Move/Look InputAction 由 Controller 自身属性绑定；战斗输入按 DispatchMode 分发，`BufferedStateTree` 写入队列并发送 StateTree 事件，`DirectAbility` 先经 ASC 取消规则判定再激活，失败时可按绑定配置缓冲到后续窗口重试；`StartupAttributeEffects/StartupAbilities` 只从 Controller 的 `InputConfig` 应用/授予 | C++ 首版，待编译/资产验证 |
| LC-Combo | 轻攻击连段如何跳转 | `Input.Attack.Light` 进入输入缓冲；StateTree 使用 `BufferedInputMatchesTag`、`CombatCurrentAction(In Combo Window)` 判断状态并选择下一段 ActionTag（`LastCompletedActionMatches` 条件类无任何资产/C++ 引用，重构 R1 删除）；`UADStateTreeTask_PlayCombatAbility` 消费输入后按 ActionTag 从 ASC 已授予 Ability 中选择并激活下一段；当前动作必须在 `ActionData.CancelRules` 显式配置轻攻击 + `Window.Combo` 规则 | C++ 已编译，资产待配/验证 |
| LC-StateTreeTagCondition | StateTree 如何按角色标签进状态 | `UADStateTreeCondition_OwnedGameplayTags` 在 `TestCondition` 中通过 `ADStateTreeContextHelpers::ResolveCharacter()` 兼容 Character/Controller Owner，再读取角色 `UADAbilitySystemComponent::GetOwnedGameplayTags()`；`Mode=HasAny/HasAll/HasNone` 控制多标签关系，`bExactMatch=false` 时允许父子层级匹配，适合 `State.Combat` 这类上层标签判断 | C++ 首版，待资产接入验证 |
| LC-CharacterStateTags | 角色稳定事实标签如何同步 | `AADCharacterBase` 挂载 `UADCharacterStateTagComponent`；BeginPlay 在 ASC ActorInfo 初始化后执行首次同步，`OnMovementModeChanged` 转发移动模式变化；组件按 `MOVE_Falling` 写入 `State.InAir` 并移除 `State.OnGround`，按 `MOVE_Walking/MOVE_NavWalking` 写入 `State.OnGround` 并移除 `State.InAir`，其他移动模式清理二者；死亡入口调用 `MarkDead()` 写入 `State.Dead` 并清理移动标签 | C++ 首版，待编辑器场景验证 |
| LC-AttackAbility | 攻击 Ability 生命周期 | `UADGameplayAbility_AttackBase` 要求配置 `ActionData`；Commit 后登记动作上下文并监听 `Event.Attack.Finished`；`AD Attack Finished` 单帧通知在动作逻辑完成点发送事件，Ability 只接受来源匹配 Montage 的完成事件并正常结束；收刀段可继续播放，漏配完成通知时保持动作占用直到被规则取消或硬中断；新攻击/闪避/技能能否取消当前攻击由当前动作 `CancelRules` 决定 | C++ 已编译，资产待配/验证 |
| LC-ActionContext | 如何防旧回调污染当前动作 | `UADCombatComponent` 维护 `CurrentActionTag/Serial/AbilityClass/StartTime` 与 `LastCompletedActionTag/Serial`；动作开始生成递增 Serial；动作结束必须 `NotifyActionEndedByContext(ActionTag, Serial)` 校验，过期回调忽略 | 已实现 |
| LC-ComboWindow | 连段窗口和预输入 | Montage `AD Combo Window` 驱动 `Window.Combo`；组件用按标签计数处理重叠窗口并同步 `Window.Combo`；连段窗口开启时广播并让玩家角色向 StateTree 重发仍有效的非 DirectAbility 缓冲输入 | C++ 已编译，资产待配/验证 |
| LC-ActionCancel | 动作取消如何判定 | `AD Action Cancel Window` 驱动 `Window.Cancel.Action`；输入或 StateTree 激活声明 `bRequiresActionCancelRule` 的 Ability 时，ASC 构造取消请求并交给 `UADCombatComponent::EvaluateCancelRequest()`；当前攻击的 `ActionData.CancelRules` 匹配输入/目标 Ability、窗口标签、动作时间和高优先级绕过配置，通过后先取消旧攻击再激活目标 Ability；锁敌等不占动作所有权的 Ability 不受该规则阻塞，受击/死亡仍走硬中断 | C++ 已编译，资产待配/场景验证 |
| LC-WeaponManagement | 武器如何生成和切换 | `UADWeaponManagerComponent` 在 BeginPlay 可按 `WeaponSpawnConfigs` 生成 `AADWeaponBase` 子类；生成参数包含 `WeaponClass`、`AttachSocketName`、`AttachRelativeTransform`，空插槽名回退到 `DefaultAttachSocketName`；生成武器注册到 `WeaponInstances`，默认隐藏未装备武器并关闭碰撞；`EquipWeaponByIndex/EquipNextWeapon/EquipPreviousWeapon` 只在管理实例列表内切换，切换后刷新当前装备索引、绑定 owner、附着角色 Mesh、广播 `OnEquippedWeaponChanged`；组件 EndPlay 可销毁自己生成的武器，不销毁手动引用的关卡武器 | C++ 已编译，资产待配置/验证 |
| LC-HitDetection | 命中确认如何产生 | Montage `AD Hit Detection` 只给时机、插槽来源、双插槽和盒体截面配置；`UADHitDetectionComponent` 按 `SocketSource` 从 Montage 角色 Mesh 或 `UADWeaponManagerComponent` 当前装备武器的 Weapon Mesh 读取 `StartSocketName/EndSocketName`，生成世界空间盒体 Sweep、去重并构造 `FADCombatHitEventData`；`UADCombatComponent::HandleHitConfirmed()` 从当前攻击 `ActionData` 补全 `DamageEffectClass/DamageScale`，若目标处于 `State.Dodge.Perfect` 则发送极限闪避事件并跳过普通受击，否则广播、发送普通 GAS GameplayEvent 并调用 Hit Receiver 接口；命中检测本身仍不直接扣血 | 已验收 |
| LC-Dodge | 闪避和极限闪避如何阻止受击 | `Input.Dodge` 可通过直接 Ability 输入入口激活 `UADGameplayAbility_Dodge`；Ability 激活时从 Pawn 当前 `PendingMovementInputVector` 捕获方向并换算为角色本地二维 `DodgeBlendSpaceInput`，无当前移动输入时不做方向兜底；Ability 添加 `Status.Invincible` 和 `State.Dodge.Perfect` 两个窗口并在结束时兜底清理；普通无敌继续由 `ReceiveHit` 忽略伤害，极限窗口内的命中由 `UADCombatComponent` 改发 `Event.Defense.PerfectDodge`，不再发送 `Event.Hit.Confirm`，因此不扣血也不进入受击硬直 | C++ 已编译，待资产配置/编辑器验证 |
| LC-Damage-ReceiveHit | 命中如何转为扣血、回调和死亡 | 当前攻击 `ActionData` 提供 `DamageEffectClass/DamageScale`；`Event.Hit.Confirm` 使用 `OptionalObject` 携带 GE 类，并通过事件数值传递 `DamageScale`；`UADGameplayAbility_ReceiveHit` 优先使用来源 ASC 创建伤害 Spec；`UADDamageExecutionCalculation` 捕获来源 `AttackPower` 与目标 `Defense`，按 `AttackPower * DamageScale - Defense` 修改 `UADBaseAttributeSet::Health`，不再读取 `DamageAmount/Data.Damage` 作为基础伤害；`ApplyDamageEffect` 按 GE 前后 Health 差值返回实际伤害（Instant GE 同步执行保证精度）；攻击方通过 `AADCharacterBase::OnDamageDealt(FADDamageDealtResult)` 获取伤害结果（FinalDamage、bKillingBlow、SourceActionTag、DamageEffectClass）；`K2_OnHitReceived` 和 `BeginHitReact` 现接收真实伤害值；敌人默认授予受击 Ability；Base/Player 属性集各自 Clamp 所属属性；`AADCharacterBase` 在 Health 归零时加 `State.Dead` 并清理运行态 | 已验收 |
| LC-HitReact | 受击硬直如何阻断行动 | `UADGameplayAbility_ReceiveHit` 扣血成功后，若目标未死亡且 `HitReactDuration > 0`，添加 Loose Tag `State.Hit.React`，按配置取消当前攻击 Ability、停止 CharacterMovement 和 Controller MoveTo、可播放 `HitReactMontage`，由 `UAbilityTask_WaitDelay` 在持续时间后移除标签；受击 Ability 支持重复命中重触发；攻击 Ability 和 StateTree 攻击任务在死亡/硬直时不可启动；敌人追击任务在硬直期间持续 StopMovement 并保持 Running | 已验收 |
| LC-TargetLock | 锁敌目标事实在哪里 | `UADGA_Target_Lock` 按 `Input.LockTarget` 激活；`UADTargetingComponent::CurrentTarget` 是唯一事实；`AcquireBestTarget()` 按半径、视角、距离、方向和可选 LineTrace 评分；重复输入取消 Ability 并清空目标；阶段一锁定标记反馈已验收 | 已实现，反馈已验收 |
| LC-LockOnFacing | 锁定后玩家如何面向目标 | `UADLockOnControlComponent` 挂在玩家角色上，监听 `OnTargetChanged`；锁定时关闭 `bOrientRotationToMovement` 和 `bUseControllerDesiredRotation`，Tick 中只按 Yaw 插值面向 `CurrentTarget`；解锁、目标无效或死亡时恢复进入锁定前的移动旋转配置 | 已验收 |
| LC-LockOnCamera | 锁定后镜头如何跟随目标 | `UADLockOnControlComponent` 在锁定 Tick 中读取 Controller ViewPoint 和 `CurrentTarget` 焦点位置，按 Yaw/Pitch 分别插值更新 `ControlRotation`；焦点高度、Pitch Clamp、Yaw/Pitch 插值速度和最小焦点距离均可配置；解锁后停止辅助但不回弹镜头 | 已验收 |
| LC-LockOnMovement | 锁定后移动输入如何解释 | `AADPlayerController` 维护 `EADPlayerMovementMode` 和 `FADLockOnMovementModeParams`；`UADLockOnControlComponent` 在锁定目标变化时调用 Controller 切换 Free/LockOn 模式并传入目标、最小距离和近距离前后移动开关；Free 模式沿 ControlRotation 移动，LockOn 模式 W/S 沿玩家到目标方向靠近/远离，A/D 沿目标切线横移 | 已验收 |
| LC-LockOnWarpTarget | 攻击如何写入锁定目标 Motion Warping Target | `AADCharacterBase` 统一挂载 `UMotionWarpingComponent`；`UADGameplayAbility_AttackBase` 在 Commit 成功后按 `ActionData` 的 Motion Warping 配置读取 `UADTargetingComponent::CurrentTarget`，有效目标写入指定 Warp Target Transform，无锁定/目标死亡/目标无效时移除同名 Warp Target；Warp Transform 位置来自目标位置加配置偏移，旋转只保留攻击者指向目标的 Yaw；Combo1-4 Montage 均已接入 `MotionWarping` Notify State 并消费 `AttackTarget`，具体窗口以各 Montage 资产配置为准 | 已验收 |
| LC-EnemyAI | 敌人首版近战 AI | `AADEnemyAIController` 持有感知、`CombatTarget` 和 StateTree；同步目标到 Pawn 的 TargetingComponent；`UADStateTreeEvaluator_EnemyCombatSnapshot` 输出目标/距离/攻击范围；`UADStateTreeTask_MoveToEnemyTarget` 追击到攻击范围；`AADEnemyCharacter` 授予启动 Ability 并接收命中 | 首版 |

## GameplayTag Database
| Tag | Native symbol | 用途 |
| --- | --- | --- |
| `State.Dead` | `State_Dead` | 死亡状态 |
| `State.Idle` | `State_Idle` | StateTree 根层 Idle 状态（C++ 未引用，供 StateTree 资产条件使用） |
| `State.Combat` | `State_Combat` | StateTree 根层 Combat 状态（C++ 未引用，供 StateTree 资产条件使用） |
| `State.InAir` | `State_InAir` | 空中移动状态，由 `UADCharacterStateTagComponent` 根据 MovementMode 同步 |
| `State.OnGround` | `State_OnGround` | 地面移动状态，由 `UADCharacterStateTagComponent` 根据 MovementMode 同步 |
| `State.Combat.CommonStyle` | `State_Combat_CommonStyle` | Combat 下常规风格分支（C++ 未引用） |
| `State.Combat.BurstStyle` | `State_Combat_BurstStyle` | Combat 下爆发风格分支（C++ 未引用） |
| `State.Dodge.Perfect` | `State_Dodge_Perfect` | 极限闪避判定窗口 |
| `State.Hit.React` | `State_Hit_React` | 受击硬直状态 |
| `Status.Invincible` | `Status_Invincible` | 无敌帧 |
| `Window.Combo` | `Window_Combo` | 连段衔接窗口 |
| `Window.Cancel.Action` | `Window_Cancel_Action` | 技能/闪避等动作取消窗口 |
| `Ability.CommonAttack.1` | `Ability_CommonAttack_1` | 常规普攻一段动作标签（资产侧 AbilityTag 使用） |
| `Ability.CommonAttack.2` | `Ability_CommonAttack_2` | 常规普攻二段动作标签 |
| `Ability.CommonAttack.3` | `Ability_CommonAttack_3` | 常规普攻三段动作标签 |
| `Ability.BurstAttack.1` - `Ability.BurstAttack.5` | `Ability_BurstAttack_1..5` | 爆发风格攻击段（占位，爆发系统未接入） |
| `Ability.BurstAirAttack.1` - `Ability.BurstAirAttack.3` | `Ability_BurstAirAttack_1..3` | 爆发空中攻击段（占位，空中连段未接入） |
| `Ability.BurstSpAttack.1` - `Ability.BurstSpAttack.3` | `Ability_BurstSpAttack_1..3` | 爆发特殊攻击段（占位；2/3 段目前只在 .cpp 定义、头文件缺 EXTERN 声明） |
| `Ability.CommonSkill` | `Ability_CommonSkill` | 常规技能动作标签（占位，Skill 闭环未接入） |
| `Ability.BurstSkill.1` / `Ability.BurstSkill.2` | `Ability_BurstSkill_1/2` | 爆发技能段（占位） |
| `Ability.Dodge` | `Ability_Dodge` | 闪避 Ability |
| `Ability.LockTarget` | `Ability_LockTarget` | 锁敌 Ability |
| `Ability.Hit.React` | `Ability_Hit_React` | 受击 Ability |
| `Data.DamageScale` | `Data_DamageScale` | 动作伤害系数 SetByCaller |
| `Event.Defense.PerfectDodge` | `Event_Defense_PerfectDodge` | 极限闪避成功事件 |
| `Event.Attack.Finished` | `Event_Attack_Finished` | 攻击完成动画通知事件 |
| `Event.Hit.Confirm` | `Event_Hit_Confirm` | 命中确认事件 |
| `Event.Target.Locked` | `Event_Target_Locked` | 目标锁定事件（C++ 未使用，目标变更实际走组件委托；删除候选） |
| `Event.Target.Unlocked` | `Event_Target_Unlocked` | 目标解锁事件（同上，删除候选） |
| `Input.Attack.Light` | `Input_Attack_Light` | 轻攻击输入 |
| `Input.Dodge` | `Input_Dodge` | 闪避输入 |
| `Input.Skill` | `Input_Skill` | 技能输入（C++ 未引用，等待 Skill 闭环接入） |
| `Input.LockTarget` | `Input_LockTarget` | 锁敌输入 |

维护规则：新增核心标签时同步更新 `ADGameplayTags.h/.cpp` 和本表。

## Asset / Editor Database
| 配置 | 当前约定 | 状态 |
| --- | --- | --- |
| 玩家输入 | `UADInputConfigData` 配置 MappingContexts、战斗 AbilityInputBindings、StartupAbilities、StartupAttributeEffects；Move/Look InputAction 改由 `AADPlayerController` 自身配置；启动属性 GE 由 PlayerController 在 Authority 上应用到玩家自身 ASC | UE 5.8 资产已保存迁移，蓝图编译通过 |
| 输入分发 | `FADAbilityInputBinding::DispatchMode` 替代旧 `FunctionNameToCall`：轻攻击等连段输入设 `BufferedStateTree`，锁敌/闪避等即时 Ability 设 `DirectAbility`；DirectAbility 可配置高优先级取消和取消失败缓冲 | C++ 已编译，资产待配/验证 |
| 验证入口 | 全项目唯一地图 `DevelopMap_1` 引用 `Core/BP_Gamemode_dev`。玩家资产已拆为双角色：BaseMan（`Character/Player/BaseMan/`：`BP_BaseMan`、`BP_BaseManController`、`ABP_BaseMan`、`DA_BaseManConfig`、`GE_BaseMan_InitialAttributes`、`StateTree/ST_Common`+`ST_PlayerCombat`）与 Feixue（`Character/Player/Feixue/`：`BP_Feixue`、`BP_Feixue_Controller`、`ABP_Feixue`、`DA_Feixue_InputConfig`、`GE_Feixue_StartupAttribute`、`StateTree/ST_Fexue_Combat`）。另有游离的 `BP_BasePlayerCharacter` 待处置。旧 `BP_PlayerCharacter`/`BP_PlayerController`/`DA_PlayerConfig`/`ABP_PlayerCharacter` 已于 2026-06-11 提交 `2f03409` 删除 | 2026-07-26 已核对 |
| MCP 战斗测试地图 | 订正：`MCP_CombatTestArena` 从未进入任何提交，本地也未保留；仓库仅剩 `Map/TestMapMaterials/` 下 5 个 `M_MCP_Arena_*` 材质。战斗测试地图需按重构计划重建 | 已废弃（原"已生成"记录失真） |
| 轻攻击 Ability | BaseMan：`GA_Player_LightAttack_1/2/3` + `DA_ActionData_LightAttack_1/2/3`（`Character/Player/BaseMan/GAS/`），由 `DA_BaseManConfig` 和 `ST_PlayerCombat` 引用。Feixue：`GA_Feixue_CommonAttack_1/2/3` + `DA_Feixue_CommonAttack_1/2/3` + `GA_FeixueAttackBase`（`Character/Player/Feixue/GAS/GA/`）。跨角色引用关系待编辑器 Reference Viewer 审计（重构 R2） | 资产存在，编辑器流程待验证 |
| 攻击参数 | 攻击 Ability 只配置 `ActionData`；`UADCombatActionData` 配置 `AttackMontage`、`DefaultAttackDuration`、`bAutoPlayMontage`、`bAutoEndAbility`、`CancelMontageBlendOutTime`、`DamageEffectClass`、`DamageScale`、Motion Warping 参数和 `CancelRules`；连段和取消关系必须在资产中显式配置 | C++ 已编译，资产待配/验证 |
| 受击 Ability | `UADGameplayAbility_ReceiveHit` 默认监听 `Event.Hit.Confirm`；敌人 `DefaultHitReactionAbilityClass` 默认指向该 C++ Ability，也可在蓝图子类替换；硬直参数包含 `HitReactDuration`、`HitReactMontage`、`HitReactMontageRate`、`bCancelActiveAttackOnHit`、`bStopMovementOnHit` | 伤害扣血与受击硬直/反馈均已验收 |
| 默认伤害 GE | `UADGameplayEffect_Damage` 为 instant GE；执行计算使用 `Source.AttackPower * Data.DamageScale - Target.Defense`，来源攻击力和动作系数大于 0 时最终至少 1 点伤害，不再需要 `Data.Damage` SetByCaller | 已验收 |
| 武器生成/切换 | 角色 `WeaponManagerComponent` 配置 `WeaponSpawnConfigs`；每项指定 `AADWeaponBase` 蓝图类、附着 Socket 和相对变换；`InitialWeaponIndex` 指定默认装备；`DefaultAttachSocketName` 用作空 Socket 回退；未装备武器默认隐藏且关闭碰撞；切换函数由蓝图、输入或 Ability 调用 | C++ 已编译，资产待配置/验证 |
| 连段窗口 | Montage 添加 `AD Combo Window`；不保留旧 `AD Cancel Window` 重定向，旧资产需要手动改为新通知 | C++ 已编译，资产待配/验证 |
| 动作取消窗口 | Montage 添加 `AD Action Cancel Window`；是否可在该窗口取消由当前动作 `ActionData.CancelRules` 决定 | C++ 已编译，资产待配/验证 |
| 攻击完成点 | 攻击 Montage 在真正释放动作所有权的位置添加 `AD Attack Finished` 单帧通知；长收刀动画中该通知应放在收刀段之前，漏配时攻击 Ability 会保持活跃并输出错误日志 | C++ 已编译，资产待配/场景待验 |
| GameplayTag 现状 | 动作标签当前为平铺方案：`Ability.CommonAttack.1/2/3` + `Ability.Burst*` 系列占位（见 GameplayTag Database）；`State.Combat.*` 只保留 CommonStyle/BurstStyle 两个分支标签；`Config/DefaultGameplayTags.ini` 只含引擎设置，**没有**任何 GameplayTagList/Redirect 条目；`Config/Tags/Feixue.ini` 为空占位文件（重构 R1 删除）。旧 Wiki 记录的 `Ability.Combat.CommonStyle.Attack.Ground.*` 分层方案与 ini 重定向已随源码演进废弃 | 2026-07-26 已核对 |
| 命中窗口 | Montage 添加 `AD Hit Detection`，配置 `SocketSource`、`StartSocketName`、`EndSocketName`、`SocketAxisPadding`、`CrossSectionHalfExtent`、TraceChannel、HitEventTag、Debug；`SocketSource=CharacterMesh` 时从 Montage 角色 Mesh 读取插槽，`SocketSource=EquippedWeapon` 时从角色 `WeaponManagerComponent` 当前装备武器的 Weapon Mesh 读取插槽；推荐插槽名 `Hit_Start` / `Hit_End`，实际名称以每个 Notify 配置为准；插槽缺失、武器未设置或两插槽距离过短时本窗口跳过 | 角色来源与武器来源均已验收 |
| Motion Warping 窗口 | `Anim_ARPGSamurai_Attack_Combo1_Montage`、`Anim_ARPGSamurai_Attack_Combo2_Montage`、`Anim_ARPGSamurai_Attack_Combo3_Montage`、`Anim_ARPGSamurai_Attack_Combo4_Montage` 均配置 `MotionWarping` Notify State，`RootMotionModifier_SkewWarp` 使用 `AttackTarget`；Combo1 当前窗口为 `0.05s` 起、`0.32s` 时长，Combo2/3/4 窗口以资产配置为准 | Combo1-4 已验收 |
| 敌人配置 | `UADEnemyConfigData` 配置 StartupAbilities、StartupAttributeEffects、AttackRange、LoseTargetDistance、SightRadius、LoseSightRadius、PeripheralVisionAngleDegrees；启动属性 GE 由 EnemyCharacter 在 Authority 上应用到自身 ASC | 首版，C++ 已编译 |
| 连段跳转 | 轻攻击连段跳转由玩家 Combat StateTree 配置；`UADCombatActionData` 只承载当前动作参数，不配置下一段 Ability | 已确认 |
| 实时数据面板 | `Source/ActionDemoEditor` 注册 `Runtime Data Panel`；只扫描 PIE/SIE 世界中实现 `IAbilitySystemInterface` 且有 ASC 的 Actor；Attribute 页反射 `ASC->GetSpawnedAttributes()` 中所有 `FGameplayAttributeData`；Tag 页使用 `GetOwnedGameplayTags/GetTagCount`；Ability 页使用 `GetActivatableAbilities/Spec.IsActive`；10Hz 刷新，搜索过滤 | C++ 首版已编译，待编辑器场景验证 |
| 引擎升级配置 | `.uproject` EngineAssociation 为 `5.8`；Target.cs 使用 `BuildSettingsVersion.V7` 和 `EngineIncludeOrderVersion.Unreal5_8`；`.vsconfig` 更新到 VS 2022 14.50 组件；删除 UE 5.8 废弃的 `r.Mobile.VirtualTextures`；不提交 MCP/Toolsets 实验插件和 MCP 自动启动配置；删除未启用 GameFeatures 时会触发 ensure 的 `GameFeatureData` AssetManager 扫描规则 | 2026-06-01 已迁移 |
| 编译验收 | `ActionDemoEditor Win64 Development` 优先使用 `Project Snapshot` 记录的 UE 5.8 路径编译；若路径不存在，先探测本机 UE 5.8 安装或询问。重构 R0-R5 后最近一次验收（2026-07-26，副本 `refactor` 分支）：C++ 编译通过；自动化测试 `Automation RunTests ActionDemo` 4 项全部通过；`CompileAllBlueprints -ProjectOnly` 结果 0 errors、10 warnings、0 blueprints failed to load。10 个警告均为遗留资产问题：`ABP_BaseMan`/`ABP_Feixue` 状态机转换未连接（8+2 条）与资产内旧 GameplayTag（`GA_Enemy_NormalAttack`/`GA_Player_LightAttack_1` 的 `Ability.Attack.Light.01`、`DA_BaseManConfig` 的 `Input.Target.Lock`，均为失效数据），迁移清单见 `Docs/R2-EditorAssetChecklist.md` §8-§9 | 2026-07-26 已通过（遗留警告待 R2 编辑器阶段清理） |

## Planning Database
| ID | 规划主题 | 已确认方向 | 关联记录 |
| --- | --- | --- | --- |
| PLAN-Combat-01 | 真实命中到受击链路 | 基础闭环已验收：攻击 Ability 携带 `DamageEffectClass`，`UADCombatComponent::HandleHitConfirmed` 经 GameplayEvent 投递，目标侧 `UADGameplayAbility_ReceiveHit` 通过 GameplayEffect 修改 `Health`，Health 归零进入死亡入口，未死亡则进入 `State.Hit.React` 硬直并暂停行动。后续收尾进入 `PLAN-Combat-02` |  `LC-HitDetection`、`LC-Damage-ReceiveHit`、`LC-HitReact`、`MOD-Combat`、`MOD-Attributes` |
| PLAN-Combat-02 | 死亡表现清理 | 已验收：死亡时停止移动、攻击、硬直和 AI 行为；清理或禁用命中窗口、锁敌目标、感知/追击状态；提供 `K2_OnDeath` 蓝图表现入口；敌人死亡后不再移动/攻击/进入硬直循环，玩家锁敌和命中链路不保留悬挂目标 | `LC-Damage-ReceiveHit`、`LC-HitReact`、`MOD-Character-Base`、`MOD-StateTree-Enemy`、`MOD-Targeting` |
| PLAN-Movement-01 | 锁敌移动链路 | 已验收：阶段一锁定反馈、阶段二 2A 锁定朝向控制、2B 锁定镜头、2C 锁定移动输入、阶段三 3AB 攻击锁定 Motion Warping Target、3C Combo1 Motion Warping、3D Combo2/3/4 Motion Warping 均已完成并通过编辑器场景验收。后续锁定攻击只保留资产参数微调，不再阻塞本计划 |  `LC-TargetLock`、`LC-LockOnFacing`、`LC-LockOnCamera`、`LC-LockOnMovement`、`LC-LockOnWarpTarget`、`MOD-Targeting`、`MOD-LockOnControl`、`MOD-PlayerController`、`MOD-Ability-Attack` |
| PLAN-Attribute-01 | 属性集与 GE 流水扩展 | 已验收：新增 AttackPower/Defense/Toughness/Energy/MaxEnergy，默认伤害 GE 完全由 `AttackPower` 与动作 `DamageScale` 接管并扣除目标 `Defense`；玩家从 `InputConfig`、敌人从 `EnemyConfig` 应用 `StartupAttributeEffects`；攻击动作配置已迁移到 `ActionData` 主数据源，玩家轻攻击 1-3 已完成资产配置和场景验收 |  `MOD-Attributes`、`MOD-Effect-Damage`、`MOD-Input`、`MOD-Character-Enemy`、`MOD-Ability-ReceiveHit`、`LC-Damage-ReceiveHit`、`PLAN-Combat-01` |
| PLAN-Editor-01 | 实时数据面板 | 新增 Editor-only `ActionDemoEditor` 模块和可停靠 Runtime Data Panel；首版支持 PIE/SIE Actor 下拉、数据类型导航、Attribute/Tag/Ability 页、GAS AttributeSet 通用反射、Owned Tag 计数显示、Ability 激活高亮、搜索过滤、滚动和 10Hz 刷新；后续 Combat/Targeting 等页通过页接口扩展 | `MOD-Editor-RuntimeData`、`MOD-Attributes`、`PLAN-Attribute-01` |
| PLAN-Defense-01 | 闪避与极限闪避 | 弹刀暂缓；首版仅落闪避逻辑闭环：`Input.Dodge` 直接激活 `UADGameplayAbility_Dodge`，Ability 捕获当前移动输入方向给蓝图方向动画使用，并维护 `Status.Invincible` 与 `State.Dodge.Perfect` 窗口；`UADCombatComponent::HandleHitConfirmed()` 在普通受击事件前检查极限闪避窗口，命中时改发 `Event.Defense.PerfectDodge` 并跳过伤害/受击硬直；位移、Montage、特效由蓝图/资产配置 |  `LC-Dodge`、`LC-HitDetection`、`MOD-Ability-Dodge`、`MOD-Combat` |
| PLAN-Air-01 | 空中状态与空中连段 | 利用现有 `State.InAir` / `State.OnGround` 与 `UADCombatActionData::bAllowInAir`；移动状态标签由 `UADCharacterStateTagComponent` 统一维护；StateTree 增加空中分支；空中攻击 Ability 通过自定义 RootMotion/Launch 锁定高度，落地或目标距离断裂时结束 |  `MOD-Data-CombatAction`、`MOD-Character-Player`、`MOD-StateTags` |
| PLAN-Refactor-01 | 全项目重构（副本执行） | 按根目录 `RefactoringPlan.md` 在项目副本 `ActionDemo_Refactor`（分支 `refactor`）执行：R0 文档对齐（进行中）→ R1 死代码/配置清理 → R2 资产边界与命名（编辑器操作部分延后）→ R3 正确性加固 B1-B12 → R4 重复收敛 → R5 测试与资产校验器 → R6-R9 架构收敛。§4 决策项按计划推荐值执行：Feixue 为主角色、Deadman 等垃圾资产删除、断引用包迁移最小子集、占位属性/标签保留并标注 | `RefactoringPlan.md`、`PLAN-Verify-01` |
| PLAN-Verify-01 | 阶段验收与编辑器验证 | 每个 PLAN 落地时执行：① 使用 `E:\UE_5.8\Engine\Build\BatchFiles\Build.bat` 执行 `ActionDemoEditor Win64 Development` 编译；② 使用 `E:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe` 执行 `CompileAllBlueprints -ProjectOnly -Unattended -NullRHI -NoSound -NoSplash -NoLogTimes`，确认没有 handled ensure、旧类加载、invalid GameplayAttribute 或蓝图加载失败；③ 编辑器场景跑通对应 Logic Chain（命中扣血/弹刀反制/空中三段等）；④ Wiki 把对应规划状态同步到模块/Logic Chain 条目；⑤ 在 `Decision Ledger` 留决策行 |  `Planning Database`、`Decision Ledger` |

## Decision Ledger
| 日期 | 决策 | 关联记录 |
| --- | --- | --- |
| 2026-07-26 | 确认执行 `RefactoringPlan.md`：在项目副本 `ActionDemo_Refactor` 分支 `refactor` 上按阶段推进，每阶段独立提交并跑统一验收；原仓库不动 | `PLAN-Refactor-01`、`RefactoringPlan.md` |
| 2026-07-26 | R0 文档对齐：Wiki 标签表/资产表/验证入口按源码与 Content 实况重写；确认 `MCP_CombatTestArena` 从未提交、旧玩家蓝图已删、动作标签为平铺 `Ability.CommonAttack.*` 方案且无 ini 重定向 | `GameplayTag Database`、`Asset / Editor Database` |
| 2026-07-26 | R1 保留项：武器切换 API 保留（已文档化的功能面，等待资产接入）；`CombatCurrentAction` 枚举兼容值保留（`ST_Fexue_Combat` 仍序列化隐藏值 `InComboWindow`，需编辑器重存后才能删除）；渲染实验开关（Substrate/RT/PathTracing 等）本轮不动，避免无头环境下改变视觉与 DDC | `MOD-Equipment-WeaponManager`、`Docs/R2-EditorAssetChecklist.md` |
| 2026-07-26 | R2 无头部分：删除 `Asset/Deadman`（32 个 Maya 原始导出，零入站引用）；保留 `BusterSwordFF7`（`BP_TestWeapon` 使用其 `SKM_` 网格体）；清理空目录 `Model/`、`Wuwa/`、`Collections/`、`Developers/`、`Player_Feixue/FX/`；`Content/Wuwa/` 加入 gitignore；编辑器内操作（改名/移动/去重/重存）见 `Docs/R2-EditorAssetChecklist.md` | `Asset / Editor Database`、`PLAN-Refactor-01` |
| 2026-07-26 | R4 收敛决策：目标存活校验统一到 `AADCharacterBase::IsAliveCombatTarget`（Targeting 的宽松变体按原语义保留）；启动授予/GE 应用统一到基类 `GrantAbilityClasses/ApplyEffectClassesToSelf`；预输入重发语义收口到 PlayerController；全项目日志类别统一为 `LogActionDemo`。延后到编辑器阶段：`ADGA_Target_Lock` 类改名（需 CoreRedirect+资产重存）、Combat/Targeting 公共字段私有化（与 StateTree Snapshot 改造一起做）、Dodge/HitReact 时长迁入数据资产、敌人感知参数收口 EnemyConfig、编辑器面板去重 | `PLAN-Refactor-01`、`MOD-Combat`、`MOD-PlayerController` |
| 2026-07-14 | StateTree `PlayCombatAbility` 只保存 ActionTag，由 ASC 在已授予 Ability 中解析并激活目标实例；移除任务对具体 AbilityClass 和旧 ExpectedActionTag 字段的配置依赖 | `MOD-ASC`、`MOD-StateTree-Player`、`LC-Combo` |
| 2026-06-08 | 角色稳定事实标签收口到 `UADCharacterStateTagComponent`：首版仅接管 `State.Dead`、`State.InAir`、`State.OnGround`；受击、闪避、取消窗口等临时标签继续由 Ability/Combat 维护，避免 StateTree 事实源和动作窗口职责混杂 | `MOD-StateTags`、`LC-CharacterStateTags`、`MOD-Character-Base` |
| 2026-06-08 | 玩家动作 GameplayTag 跟随规划的 StateTree 分层：宏观状态使用 `State.Combat.*`，动作身份使用 `Ability.Combat.CommonStyle.Attack.Ground.CommonAttack.*`，输入仍保留 `Input.Attack.Light` 作为按键语义；旧 Light/Common01 标签通过 GameplayTagRedirects 迁移 | `GameplayTag Database`、`Asset / Editor Database`、`LC-Combo` |
| 2026-06-19 | 连段窗口明确命名为 `AD Combo Window`；广义取消另建 `AD Action Cancel Window`，并由当前动作 `ActionData.CancelRules` 显式决定哪些输入/Ability 可取消当前攻击；不保留旧 `AD Cancel Window` 重定向或默认规则 | `LC-ComboWindow`、`LC-ActionCancel`、`MOD-Combat`、`MOD-Data-CombatAction` |
| 2026-06-19 | StateTree 条件编辑器只展示 `In Combo Window/Not In Combo Window`；运行时将已保存资产里出现过的 `InCancelWindow/NotInCancelWindow` 与 `InComboWindow/NotInComboWindow` 都映射到 `Window.Combo` 判断，避免枚举键变化导致连段窗口条件失效 | `LC-ComboWindow`、`MOD-StateTree-Player` |
| 2026-06-10 | 移动输入打断收刀表现不回滚攻击状态；通过 `StopResidualActionMontage()` 只清理无当前动作时的最近完成攻击 Montage，避免打断正常攻击 | `LC-Input-Player`、`LC-AttackAbility`、`MOD-Combat`、`MOD-PlayerController` |
| 2026-06-07 | 攻击动作完成从 Montage 自然结束改为 `AD Attack Finished` 单帧动画通知驱动；收刀段可继续播放，漏配完成通知时不兜底释放动作 | `LC-AttackAbility`、`MOD-Ability-Attack`、`MOD-AnimNotifies` |
| 2026-04-24 | 连段窗口由 Ability 时间参数改为 Montage 通知状态驱动 | `LC-ComboWindow` |
| 2026-04-24 | 输入缓冲增加写入时间和有效期，连段窗口开启时重发预输入 | `LC-Input-Player`、`LC-ComboWindow` |
| 2026-04-26 | 连段切换前主动取消旧攻击 Ability | `LC-AttackAbility` |
| 2026-04-26 | 攻击结束通知改为标签/实例保护 | `LC-ActionContext` |
| 2026-04-27 | 攻击 Ability 生命周期统一由 Montage AbilityTask 驱动 | `LC-AttackAbility` |
| 2026-04-28 | Combat 动作实例编号和 StateTree 任务跟踪收口 | `LC-ActionContext`、`LC-Combo` |
| 2026-05-18 | Wiki 改为查询型数据库，ProjectContext 只保留稳定约束 | 全文 |
| 2026-05-19 | 已确认后续开发规划必须进入 `Planning Database` 或对应数据库条目，并随开发进度更新 | `Planning Database` |
| 2026-05-19 | Planning Database 扩展为带阶段方案的下一步规划集合：受击链路、Motion Warping、属性扩展、弹反/极限闪避、空中连段、阶段验收 | `Planning Database` |
| 2026-05-19 | 移除冗余规划章节，后续规划统一维护在 `Planning Database` | `Planning Database` |
| 2026-05-19 | 本机 UE 5.7 引擎路径确认为 `E:\UE_5.7`，后续构建命令固定使用该路径 | `Project Snapshot`、`PLAN-Verify-01` |
| 2026-05-23 | 项目版本控制采用 Git + Git LFS；UE 二进制资产走 LFS | `Project Snapshot` |
| 2026-05-23 | 真实命中到受击链路先落 C++ 最小闭环：攻击侧提供伤害和 GE 类，目标侧受击 Ability 消费 GameplayEvent 并应用 GE，死亡入口归 CharacterBase | `PLAN-Combat-01`、`LC-Damage-ReceiveHit` |
| 2026-05-23 | 命中检测盒体改为 Montage Mesh 双插槽驱动，缺失插槽时跳过窗口，不回退旧本地偏移 | `LC-HitDetection`、`MOD-HitDetection` |
| 2026-05-24 | 插槽驱动命中窗口已通过编辑器场景验收 | `LC-HitDetection`、`MOD-HitDetection`、`PLAN-Verify-01` |
| 2026-05-24 | 命中窗口插槽来源改为可配置：角色 Mesh 或当前装备武器 Mesh；武器只作为插槽/表现载体，命中事实仍归角色 HitDetection/Combat 组件 | `LC-HitDetection`、`MOD-HitDetection`、`MOD-Equipment-Weapon` |
| 2026-05-24 | 武器运行时事实收口到 `UADWeaponManagerComponent`；角色基类只负责装配和兼容转发，不再直接承接武器管理职责 | `MOD-Character-Base`、`MOD-Equipment-WeaponManager`、`LC-HitDetection` |
| 2026-05-24 | 武器生成和切换职责继续收口到 `UADWeaponManagerComponent`：生成配置、实例列表、当前装备索引、前后切换、显隐/碰撞和生命周期清理都归组件负责 | `MOD-Equipment-WeaponManager`、`LC-WeaponManagement` |
| 2026-05-26 | 武器插槽来源命中窗口已通过编辑器场景验收；`SocketSource=EquippedWeapon` 可从当前装备武器 Mesh 读取命中插槽并完成命中链路 | `LC-HitDetection`、`MOD-HitDetection`、`MOD-Equipment-WeaponManager` |
| 2026-05-26 | 受击硬直首版继续收口到受击 Ability：扣血后由 `UADGameplayAbility_ReceiveHit` 持有 `State.Hit.React`，敌人 AI 和攻击 Ability 只查询该状态阻断行动 | `LC-HitReact`、`MOD-Ability-ReceiveHit`、`MOD-StateTree-Enemy` |
| 2026-05-27 | 武器来源命中窗口和受击硬直/反馈均已通过编辑器场景验收；真实命中到受击基础闭环转为已验收状态 | `PLAN-Combat-01`、`LC-HitDetection`、`LC-HitReact` |
| 2026-05-27 | 下一阶段优先进行死亡表现清理：死亡时的移动/攻击/硬直/AI/锁敌/命中窗口状态需要形成可验收闭环 | `PLAN-Combat-02`、`LC-Damage-ReceiveHit`、`MOD-StateTree-Enemy` |
| 2026-05-27 | 死亡清理收口为 CharacterBase 死亡入口统一清理运行态，AI、Targeting、Combat、HitDetection 只负责各自边界内的失效过滤和状态清除 | `PLAN-Combat-02`、`MOD-Character-Base`、`MOD-Targeting`、`MOD-HitDetection` |
| 2026-05-27 | 死亡表现清理链路已通过编辑器场景验收，真实命中到受击/硬直/死亡基础战斗闭环完成 | `PLAN-Combat-02`、`LC-Damage-ReceiveHit`、`LC-HitReact` |
| 2026-05-28 | 锁定朝向控制已通过编辑器场景验收：锁定后玩家稳定面向目标，解锁或目标失效后恢复自由移动旋转配置 | `PLAN-Movement-01`、`LC-LockOnFacing`、`MOD-LockOnControl` |
| 2026-05-28 | 锁定镜头已通过编译和编辑器场景验收：锁定时平滑驱动 Controller ControlRotation 看向目标焦点，解锁后停止辅助但不回弹镜头 | `PLAN-Movement-01`、`LC-LockOnCamera`、`MOD-LockOnControl` |
| 2026-05-28 | 锁定移动输入职责拆分：PlayerController 维护移动模式枚举并实现 Free/LockOn 输入解释，LockOnControlComponent 只负责按目标状态切换模式并传入参数 | `PLAN-Movement-01`、`LC-LockOnMovement`、`MOD-PlayerController`、`MOD-LockOnControl` |
| 2026-05-28 | 锁定移动输入已通过编辑器场景验收：Free/LockOn 移动模式切换正常，锁定时 W/S 靠近远离目标、A/D 沿目标切线横移，解锁或目标失效后恢复自由移动 | `PLAN-Movement-01`、`LC-LockOnMovement`、`MOD-PlayerController`、`MOD-LockOnControl` |
| 2026-05-28 | 攻击锁定 Motion Warping Target 首版落地：角色基类统一挂载 MotionWarpingComponent，攻击 Ability Commit 后刷新或清理 `AttackTarget` | `PLAN-Movement-01`、`LC-LockOnWarpTarget`、`MOD-Character-Base`、`MOD-Ability-Attack` |
| 2026-05-28 | 轻攻击一段 Combo1 Montage 接入 Motion Warping Notify：窗口 `0.05s-0.37s`，SkewWarp 消费 `AttackTarget` | `PLAN-Movement-01`、`LC-LockOnWarpTarget` |
| 2026-05-28 | 轻攻击一段 Combo1 Motion Warping 已通过编辑器场景验收 | `PLAN-Movement-01`、`LC-LockOnWarpTarget` |
| 2026-05-29 | 轻攻击 Combo2/3/4 Montage 已接入 Motion Warping Notify 并通过编辑器场景验收，锁定攻击 Motion Warping 覆盖 Combo1-4 | `PLAN-Movement-01`、`LC-LockOnWarpTarget` |
| 2026-05-29 | `PLAN-Movement-01` 标记为整体已验收；下一阶段启动 `PLAN-Attribute-01`，优先沿现有受击 Ability 和 Damage GE 流水扩展属性与伤害计算 | `PLAN-Movement-01`、`PLAN-Attribute-01`、`LC-Damage-ReceiveHit` |
| 2026-05-30 | `PLAN-Attribute-01` 先落属性底座和 GE 伤害计算入口：伤害公式继续经受击 Ability 与 Damage GE 进入 AttributeSet，避免回流到命中检测、Combat 组件或角色类 | `PLAN-Attribute-01`、`MOD-Attributes`、`MOD-Effect-Damage`、`LC-Damage-ReceiveHit` |
| 2026-05-30 | 玩家 `InputConfig` 与敌人 `EnemyConfig` 增加 `StartupAttributeEffects`，启动时在 Authority 上应用到自身 ASC，作为角色属性数值配置入口 | `PLAN-Attribute-01`、`MOD-Input`、`MOD-Character-Enemy`、`MOD-Attributes` |
| 2026-05-30 | 默认伤害 GE 移除 `Data.Damage` 基础伤害回退，伤害由来源 `AttackPower` 扣除目标 `Defense` 后产生 | `PLAN-Attribute-01`、`MOD-Effect-Damage`、`LC-Damage-ReceiveHit` |
| 2026-05-30 | 动作伤害系数收口到 `UADCombatActionData::DamageScale`，通过命中事件写入 Damage GE Spec，由执行计算消费；命中检测仍不计算伤害 | `PLAN-Attribute-01`、`MOD-Data-CombatAction`、`MOD-Effect-Damage`、`LC-HitDetection` |
| 2026-05-30 | 攻击动作配置直接迁移到 `UADCombatActionData`，攻击 Ability 不再保留 Montage、时长、伤害 GE 或 Motion Warping 参数入口 | `MOD-Ability-Attack`、`MOD-Data-CombatAction`、`LC-AttackAbility` |
| 2026-05-30 | 攻击动作 `ActionData` 主数据迁移已通过编辑器场景验收，玩家轻攻击 1-3 已绑定对应动作数据资产 | `PLAN-Attribute-01`、`MOD-Ability-Attack`、`MOD-Data-CombatAction` |
| 2026-05-30 | 连段跳转继续由 StateTree 负责，`ActionData` 不作为下一段 Ability 决策源 | `LC-Combo`、`MOD-Data-CombatAction` |
| 2026-05-30 | 实时数据调试工具收口为独立 Editor-only C++ 模块，避免编辑器 UI 依赖进入 Runtime；Attribute 页使用 GAS AttributeSet 通用反射而非硬编码项目属性 | `PLAN-Editor-01`、`MOD-Editor-RuntimeData`、`MOD-Attributes` |
| 2026-05-30 | Runtime Data Panel 扩展 Tag 与 Ability 页：Tag 显示当前拥有数量，Ability 按 `FGameplayAbilitySpec::IsActive()` 高亮激活中条目 | `PLAN-Editor-01`、`MOD-Editor-RuntimeData` |
| 2026-05-30 | `PLAN-Defense-01` 首版收窄为闪避与极限闪避，弹刀暂缓；极限闪避分流放在 Combat 命中确认入口，普通无敌仍由 ReceiveHit 忽略伤害 | `PLAN-Defense-01`、`LC-Dodge`、`MOD-Ability-Dodge`、`MOD-Combat` |
| 2026-05-30 | 玩家战斗输入绑定从任意 Controller 函数名收敛为 `DispatchMode`，Move/Look 改为 Controller 独立 InputAction 配置，避免数据资产暴露反射函数名 | `LC-Input-Player`、`MOD-Input`、`MOD-PlayerController` |
| 2026-05-31 | Dodge 方向输入由 Ability 从 Pawn 当前 `PendingMovementInputVector` 捕获；不引入 Controller Payload，不做 LastInput/Velocity/朝向兜底 | `PLAN-Defense-01`、`LC-Dodge`、`MOD-Ability-Dodge` |
| 2026-06-01 | 项目技术基线升级到 UE 5.8；构建设置同步为 V7/Unreal5_8，验证入口改用 `E:\UE_5.8` | `Project Snapshot`、`PLAN-Verify-01` |
| 2026-06-01 | 旧 `ADAttributeSet` 资产引用通过编辑器保存迁移到拆分后的 Base/Player/Enemy 属性集；迁移完成后不保留属性集 CoreRedirect 常驻配置 | `MOD-Attributes`、`Asset / Editor Database` |
| 2026-06-01 | UE 5.8 实验性 MCP/Toolsets 插件不作为项目级依赖提交；相关自动启动配置和未启用 GameFeatures 时触发 ensure 的 `GameFeatureData` 扫描规则不保留 | `Project Snapshot`、`Asset / Editor Database` |
| 2026-06-02 | 伤害结果回传采用 Health Before/After Delta 方案：`ApplyGameplayEffectSpecToSelf` 前后各读一次目标 Health，差值即为实际伤害；Instant GE 的 ExecutionCalculation 同步完成扣血与死亡处理，无需新增 GAS 基础设施 | `LC-Damage-ReceiveHit`、`MOD-Ability-ReceiveHit`、`MOD-Character-Base` |

## Change Ledger
| 日期 | 摘要 | 详情 |
| --- | --- | --- |
| 2026-07-26 | 重构 R1-R5 在副本执行完成 | R1 死代码/配置清理（含泄露 Token 移除、插件 Editor 限定）；R2 无头部分（Deadman 删除等）；R3 正确性加固 B1-B10；R4 重复收敛（目标校验/授予管线/ASC 循环/事件构造/预输入重发统一，LogActionDemo 全量替换）；R5 自动化测试 4 项通过 + 资产校验器 3 类落地；每阶段独立提交并通过 `ActionDemoEditor Win64 Development` 编译 |
| 2026-07-26 | 重构 R0：文档事实对齐 | 重写 GameplayTag Database（平铺标签方案 + 占位标注）、验证入口（BaseMan/Feixue 双角色资产清单）、轻攻击 Ability 双套资产、GameplayTag 现状（无 ini 重定向）；订正 MCP 地图为从未提交；LC-Combo 移除死条件类引用；README 同步 UE 5.8 与新通知名；新增 PLAN-Refactor-01 |
| 2026-07-14 | StateTree PlayCombatAbility 改为按 ActionTag 激活 | `UADStateTreeTask_PlayCombatAbility` 不再配置具体 `AbilityClass` 或 `ExpectedActionTag`；ASC 从已授予 Ability 中按 `UADGameplayAbility::AbilityTag` 解析目标实例并复用动作取消规则；ActionDemoEditor 编译通过，蓝图编译 0 errors |
| 2026-06-20 | 新增 MCP 战斗测试地图 | 通过 `ue58` MCP 确认并加载 UE 工具集后，使用 UE 5.8 Python commandlet 生成 `/Game/ActionDemo/Map/MCP_CombatTestArena` 及 `TestMapMaterials`；地图用于连段、锁敌、闪避取消、敌人 AI 和空中状态台阶的场景验收，尚待 PIE 跑通 |
| 2026-06-08 | 新增角色状态标签同步组件 C++ 首版 | `UADCharacterStateTagComponent` 维护 `State.Dead`、`State.InAir`、`State.OnGround`；`AADCharacterBase` 挂载组件并转发 BeginPlay、MovementModeChanged、死亡入口 |
| 2026-06-19 | 动作取消系统 C++ 首版 | 新增 `AD Combo Window` / `AD Action Cancel Window`、命名窗口状态、ActionData CancelRules、ASC 取消规则判定和 DirectAbility 取消失败缓冲；不提供旧通知重定向或默认 CancelRules；`ActionDemoEditor Win64 Development` 已通过，`CompileAllBlueprints -ProjectOnly` 0 errors、51 warnings、0 blueprints failed to load，资产侧旧枚举值/旧 GameplayTag 待显式迁移 |
| 2026-06-08 | 新增 StateTree 通用 Owned GameplayTags 条件 | `UADStateTreeCondition_OwnedGameplayTags` 支持从 StateTree Owner 解析角色 ASC 并按 Any/All/None、精确/层级匹配判断 Owned GameplayTags |
| 2026-06-08 | GameplayTag 架构按玩家 StateTree 规划重构首版 | 新增 `State.Combat.*` / `State.Idle` 宏观标签；三段普攻动作标签迁移到 `Ability.Combat.CommonStyle.Attack.Ground.CommonAttack.1/2/3`；新增 `DefaultGameplayTags.ini` redirect 兼容旧 `Ability.Attack.Light.*` 与 `Ability.Attack.Common01/02/03` |
| 2026-06-10 | 移动输入打断残留收刀 Montage C++ 首版 | `UADCombatComponent` 新增 `StopResidualActionMontage()` 并记录最近完成动作 AbilityClass；`AADPlayerController` 非零 Move 输入调用该接口，当前有动作占用时不停止 Montage |
| 2026-06-07 | 攻击完成通知驱动 C++ 首版并通过编译 | 新增 `AD Attack Finished` 动画通知和 `Event.Attack.Finished`，攻击 Ability 改为通知事件正常结束，Montage 自然结束仅报漏配错误；C++ 编译和蓝图编译通过，攻击 Montage 通知点待资产配置 |
| 2026-06-02 | 落地伤害应用回调 C++ 首版并通过编译 | `FADDamageDealtResult`、`OnDamageDealt`、`ApplyDamageEffect` 改为 Health Before/After Delta、`ActivateAbility` 回传攻击方 |
| 2026-05-18 | 文档审计与整理 | `ProjectContext.md`、本 Wiki |
| 2026-05-19 | 增加后续规划数据库和维护规则 | `Planning Database`、`ProjectContext.md` |
| 2026-05-19 | 扩充 Planning Database：受击链路、Motion Warping、属性、弹反/闪避、空中连段、阶段验收 | `Planning Database`、`Decision Ledger` |
| 2026-05-19 | 移除冗余规划章节，清理旧 TODO/RISK 引用 | `Planning Database` |
| 2026-05-19 | 同步进度核对偏差：记录本机 UE 5.7 路径、真实轻攻击资产名、DevelopMap 验证入口和编译验收结果 | `Project Snapshot`、`Asset / Editor Database`、`PLAN-Verify-01` |
| 2026-05-23 | 初始化 Git 仓库并新增 `.gitignore`、`.gitattributes`；启用本仓库 Git LFS hooks | `Project Snapshot` |
| 2026-05-23 | 落地 C++ 伤害/受击/死亡首版 | `MOD-Ability-ReceiveHit`、`MOD-Effect-Damage`、`LC-Damage-ReceiveHit` |
| 2026-05-24 | 伤害/受击/死亡链路编辑器验收通过 | `LC-Damage-ReceiveHit`、`PLAN-Combat-01`、`PLAN-Verify-01` |
| 2026-05-23 | 命中检测改为双插槽驱动盒体 | `MOD-HitDetection`、`LC-HitDetection` |
| 2026-05-24 | 插槽驱动命中窗口编辑器验收通过 | `MOD-HitDetection`、`LC-HitDetection`、`PLAN-Verify-01` |
| 2026-05-24 | 命中检测支持从当前装备武器 Mesh 读取插槽 | `MOD-HitDetection`、`MOD-Equipment-Weapon`、`LC-HitDetection` |
| 2026-05-24 | 新增武器管理组件，集中装备武器查询、切换、owner 绑定和装备变化广播 | `MOD-Equipment-WeaponManager`、`MOD-Character-Base`、`LC-HitDetection` |
| 2026-05-24 | 武器管理组件新增按配置生成武器、附着角色 Mesh、按索引/前后切换和生成实例清理 | `MOD-Equipment-WeaponManager`、`LC-WeaponManagement` |
| 2026-05-26 | 武器来源命中窗口编辑器验收通过 | `MOD-HitDetection`、`LC-HitDetection`、`PLAN-Verify-01` |
| 2026-05-26 | 落地受击硬直/反馈 C++ 首版 | `MOD-Ability-ReceiveHit`、`LC-HitReact`、`PLAN-Combat-01` |
| 2026-05-27 | 受击硬直/反馈编辑器验收通过 | `MOD-Ability-ReceiveHit`、`LC-HitReact`、`PLAN-Combat-01` |
| 2026-05-27 | 新增死亡表现清理下一阶段规划 | `PLAN-Combat-02`、`LC-Damage-ReceiveHit` |
| 2026-05-27 | 落地死亡表现清理 C++ 首版 | `PLAN-Combat-02`、`MOD-Character-Base`、`MOD-AI-Enemy`、`MOD-Targeting`、`MOD-HitDetection` |
| 2026-05-27 | 死亡表现清理编辑器验收通过 | `PLAN-Combat-02`、`LC-Damage-ReceiveHit`、`MOD-Character-Base` |
| 2026-05-28 | 锁定朝向控制编辑器验收通过 | `PLAN-Movement-01`、`LC-LockOnFacing`、`MOD-LockOnControl` |
| 2026-05-28 | 落地锁定镜头 C++ 首版 | `PLAN-Movement-01`、`LC-LockOnCamera`、`MOD-LockOnControl` |
| 2026-05-28 | 锁定镜头编译和编辑器验收通过 | `PLAN-Movement-01`、`LC-LockOnCamera`、`MOD-LockOnControl` |
| 2026-05-28 | 落地锁定移动输入 C++ 首版 | `PLAN-Movement-01`、`LC-LockOnMovement`、`MOD-PlayerController`、`MOD-LockOnControl` |
| 2026-05-28 | 锁定移动输入编辑器验收通过 | `PLAN-Movement-01`、`LC-LockOnMovement`、`MOD-PlayerController`、`MOD-LockOnControl` |
| 2026-05-28 | 落地攻击锁定 Motion Warping Target C++ 首版 | `PLAN-Movement-01`、`LC-LockOnWarpTarget`、`MOD-Character-Base`、`MOD-Ability-Attack` |
| 2026-05-28 | 轻攻击一段 Combo1 Montage 接入 Motion Warping Notify | `PLAN-Movement-01`、`LC-LockOnWarpTarget` |
| 2026-05-28 | 轻攻击一段 Combo1 Motion Warping 编辑器验收通过 | `PLAN-Movement-01`、`LC-LockOnWarpTarget` |
| 2026-05-29 | 轻攻击 Combo2/3/4 Motion Warping 编辑器验收通过 | `PLAN-Movement-01`、`LC-LockOnWarpTarget` |
| 2026-05-29 | `PLAN-Movement-01` 标记整体验收并启动 `PLAN-Attribute-01` 阶段规划 | `Planning Database`、`MOD-Attributes` |
| 2026-05-30 | 落地属性底座和 GE 伤害执行计算 C++ 首版 | `MOD-Attributes`、`MOD-Effect-Damage`、`LC-Damage-ReceiveHit` |
| 2026-05-30 | 新增 InputConfig/EnemyConfig 启动属性 GE 配置入口 | `PLAN-Attribute-01`、`MOD-Input`、`MOD-Character-Enemy` |
| 2026-05-30 | 移除默认伤害 GE 的 Data.Damage 基础伤害回退 | `MOD-Effect-Damage`、`LC-Damage-ReceiveHit` |
| 2026-05-30 | 属性配置入口编辑器验收通过，动作数据新增 `DamageScale` 并接入默认伤害执行计算 | `PLAN-Attribute-01`、`MOD-Data-CombatAction`、`MOD-Effect-Damage` |
| 2026-05-30 | 攻击动作配置直接迁移到 ActionData 主数据源 | `MOD-Ability-Attack`、`MOD-Data-CombatAction` |
| 2026-05-30 | 攻击动作 ActionData 主数据迁移编辑器验收通过 | `PLAN-Attribute-01`、`MOD-Ability-Attack`、`MOD-Data-CombatAction` |
| 2026-05-30 | 保留 StateTree 连段跳转职责，移除不符合架构的连段规划 | `Planning Database`、`LC-Combo` |
| 2026-05-30 | 落地闪避与极限闪避 C++ 首版并通过 `ActionDemoEditor Win64 Development` 编译 | `PLAN-Defense-01`、`MOD-Ability-Dodge`、`LC-Dodge` |
| 2026-05-30 | 输入绑定从 `FunctionNameToCall` 改为 `DispatchMode`，Move/Look 从战斗输入配置移至 Controller 配置，并通过 `ActionDemoEditor Win64 Development` 编译 | `MOD-Input`、`MOD-PlayerController`、`LC-Input-Player` |
| 2026-05-31 | Dodge Ability 增加当前移动输入方向捕获，输出世界方向、本地方向和 BlendSpace 二维参数，并通过 C++ 编译 | `PLAN-Defense-01`、`MOD-Ability-Dodge`、`LC-Dodge` |
| 2026-06-01 | 升级项目到 UE 5.8 并清理迁移配置 | `Project Snapshot`、`Asset / Editor Database`、`PLAN-Verify-01` |
| 2026-06-01 | 属性集拆分资产完成保存迁移，蓝图编译不再出现旧 `ADAttributeSet` 或 invalid GameplayAttribute 警告 | `MOD-Attributes`、`Asset / Editor Database` |
| 2026-05-30 | 落地实时数据面板 Editor 模块 C++ 首版 | `MOD-Editor-RuntimeData`、`PLAN-Editor-01` |
| 2026-05-30 | 实时数据面板新增 Tag 和 Ability 页 | `MOD-Editor-RuntimeData`、`PLAN-Editor-01` |
| 2026-04-28 | 动作实例跟踪与 Combat 动作上下文 | `LC-Combo`、`LC-ActionContext` |
| 2026-04-27 | 攻击 Ability 生命周期统一化 | `LC-AttackAbility` |
| 2026-04-26 | 连段旧 Ability 主动取消和旧回调保护 | `LC-AttackAbility`、`LC-ActionContext` |
| 2026-04-24 | 预输入、连段窗口通知状态和 StateTree 触发链路 | `LC-Input-Player`、`LC-ComboWindow` |
