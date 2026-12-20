# 模块与类职责

> 事实源是源码本身；本表只记录从单个文件读不出来的职责边界。发现不符时以源码为准并修表。

## Runtime 模块 `Source/ActionDemo`

当前保持组件化单体：目录表达职责而非独立编译模块。R9 审计发现 AbilitySystem、Character 与 Components 之间仍有双向 include，故不拆出物理 Runtime 模块；详见 [ADR-0012](../decisions/0012-retain-componentized-monolith.md)。

| 目录/类 | 职责 | 不负责 |
|---|---|---|
| `Core/Tags/ADGameplayTags.*` | Native GameplayTag 唯一集中声明处 | — |
| `Core/ADLog.*` | 项目日志类别 `LogActionDemo`（全项目唯一，不用 LogTemp） | — |
| `Character/Base/ADCharacterBase.*` | 战斗实体基类：Definition 组件预配置、属性集/ActorInfo 初始化、可回收 AbilitySet/启动 GE 装配与 EndPlay 反装配；缺 Definition 记录错误并拒绝装配。还负责全部战斗组件、死亡入口与清理，`IsAliveCombatTarget` 全局目标校验 | 战斗细节逻辑、输入绑定 |
| `Character/Data/ADCharacterDefinition.h` | 角色装配配方：AttributeSet、AbilitySet、启动 GE、StateTree、输入 | 运行时句柄、输入状态和 StateTree 状态 |
| `Character/Player/ADPlayerCharacter.*` | 相机、玩家 StateTree 组件挂载、把窗口时机转发给 Controller | 输入分发（归 Controller） |
| `Character/Enemy/ADEnemyCharacter.*` | 敌人 AI/受击配置引用、已结算命中与冻结接口转发、死亡广播 | 感知/目标/决策（归 AIController），反应事实（归 EnemyHitReactionComponent） |
| `Character/Enemy/ADEnemyConfigData.h` | 敌人 AI 感知与战斗距离参数 | Ability/GE 授予（归 CharacterDefinition） |
| `Character/Enemy/ADEnemyHitReactionConfigData.h`、`ADEnemyHitReactionTypes.*` | Ground/Air 宏观模式、内部诊断步骤，以及双 Montage、Section、计数和等待配置 | 运行时流程推进 |
| `Game/ADPlayerController.*`、`ADPlayerMovementMath.h` | Enhanced Input 绑定与 MappingContext、消费 CharacterDefinition InputConfig、战斗输入 DispatchMode 分发、缓冲输入重发/重试、失焦与换 Pawn 清理按住输入及需松开取消的能力、向 UI 广播输入意图观察、锁定后的方向选择、Free/LockOn 移动模式解释；LockOn 仅在 Walk 使用锁定控制，Sprint 以最终输出镜头移动并朝输入方向 | Ability 授予（归角色） |
| `UI/Data/ADCombatUIConfigData.h` | PlayerController 使用的 Attribute/ActionTag UI 观察清单与显示元数据 | 机制阈值、GE 资格和数值事实 |
| `UI/ADCombatUIViewModel.*` | 绑定本地玩家 ASC，生成资源与基础机制资格快照，管理委托、定时刷新和换 Pawn 解绑；订阅 Controller 与 QueueComponent 的输入意图广播，维护预输入槽位的存活快照与倒计时 | 修改 GAS 事实、输入分发和 Widget 布局 |
| `UI/Widgets/ADCombatHUDWidget.*` | 订阅 ViewModel 并把快照事件与 `ViewId` 查询转发给蓝图 | 创建控件、决定布局顺序、直接访问 ASC、AttributeSet 或激活 Ability |
| `Game/ADGameModeBase.*` | 项目 GameMode C++ 基类 | 开发地图的具体资产配置 |
| `AI/ADEnemyAIController.*` | 感知、`CombatTarget` 事实与同步、敌人 StateTree 宿主；占有前从 CharacterDefinition 读取 StateTree，缺失时拒绝启动逻辑，死亡停机 | 动作执行 |
| `AbilitySystem/ADAbilitySystemComponent.*` | 按 InputTag/ActionTag 激活已授予 Ability（统一谓词循环）、激活前取消规则判定与 Commit 级预检、返回供 StateTree Trace 使用的结构化拒绝原因、取消活跃攻击 | 取消规则内容（归 CombatComponent/ActionData） |
| `Components/Combat/ADCombatAbilityExecutionTypes.*` | 统一描述动作执行成功/失败、取消规则失败、空战入口失败和攻击启动/异步诊断，供 CombatComponent、ASC 与 StateTree Trace 复用 | 具体取消规则与资产配置 |
| `AbilitySystem/Data/ADAbilitySet.*` | 可复用 Ability/启动 GE/动作映射配方；授予并返回可回收 AbilitySpec/ActiveEffect 句柄 | 角色装配时序与运行时 Ability 状态 |
| `Components/VFX/ADCombatVFXProfile.*`、`ADCombatVFXComponent.*` | EventId 到 Niagara 的映射；校验 Montage 动作上下文、解析脚下可行走面及 Socket 快照、管理瞬态/窗口生命周期，并消费冻结命中 Payload 生成世界空间命中特效 | Montage 时机与 Niagara 美术内容 |
| `Animation/Notifies/ADAnimNotify*_CombatVFX.*`、`Components/VFX/ADCombatVFXPreview.*` | Game/PIE 把 Montage 的瞬态和持续窗口时机转发给 VFX Component；EditorPreview 从 ActionData 或 Notify 覆盖 Profile 创建可调试的非池化 Niagara 实例 | 特效资产内容与战斗规则 |
| `AbilitySystem/Abilities/ADGameplayAbility.*`、`ADAbilityMechanicTypes.*` | Ability 基类与通用角色机制：InputTag/AbilityTag、重复输入取消、是否需要取消规则、Commit 前只读预检；统一评估 Tag/Attribute/Active GE 激活条件，并在 Commit 成功或正常结束时按冻结资格、有序执行自身 GE 规则 | StateTree 路由、角色专属资源定义与具体规则配置 |
| `AbilitySystem/Abilities/ADGameplayAbility_AttackBase.*` | 通用攻击生命周期：Commit、动作 Serial、Montage、完成事件、中断与锁敌 Warp；可配置每次有效命中的机制规则，并以 Avatar、精确 ActionTag、Action Serial 隔离迟到/串线命中；保留启动/异步运行故障供 StateTree 任务追踪 | 空战入口、特殊 Section 协议、连段跳转 |
| `AbilitySystem/Abilities/ADGameplayAbility_AerialAttackBase.*` | 空战 EntryPolicy/连段族、Cycle/Action 双 Serial、普通空攻下降通知与落地清理 | 下落攻击三阶段协议、段数与跳转 |
| `AbilitySystem/Abilities/ADGameplayAbility_LandingAttack.*` | 专用三阶段协议；自持可配置的 Start/Loop/End Section 名，Start 先以 Flying 消费升空根运动，下降通知后切 Falling，落地进入 End | 任意段数协议 |
| `AbilitySystem/Abilities/ADGameplayAbility_Jump.*` | 自持 JumpHeight 的固定高度点按跳跃并打开一次空连机会；按角色 ASC 精确持有的可配置标签选择原地/前跳 Montage（默认 `State.Sprint`） | 空中攻击段与连段规则 |
| `AbilitySystem/Abilities/ADGameplayAbility_Sprint.*` | 按住式疾跑：应用/移除疾跑 GE 常驻，数值经 SetByCaller 注入 | 移动速度数值与动画表现 |
| `AbilitySystem/Abilities/ADGameplayAbility_StyleSwitch.*` | 形态切换攻击基类：`AD Attack Finished` 正常完成后清空全部形态 GE 并应用 `TargetStyleEffectClass`，其余沿用通用攻击生命周期 | 形态 GE 资产与取消规则配置 |
| `AbilitySystem/Abilities/ADGameplayAbility_ReceiveHit.*` | 伤害接收：构造 `FADDamageRequest`、应用明确结算结果、回传 `FADDamageResult`，并向实现 Hit Receiver 的非致死目标提交 `FADResolvedCombatHit` | 伤害公式、硬直/Montage 表现；未实现接口目标不另发兼容反应事件 |
| `AbilitySystem/Abilities/ADGameplayAbility_Dodge.*` | 闪避：操作时预测并选择普通/完美前后 Montage、方向转向、普通无敌计时、DodgeFinished 后的移动/站定衔接与任务清理 | Montage 资产配置、攻击威胁预测与取消关系数据 |
| `AbilitySystem/Abilities/ADGA_Target_Lock.*` | 锁敌开关；目标事实委托 TargetingComponent | 目标选择逻辑 |
| `AbilitySystem/Attributes/ADBaseAttributeSet.*`（+Player/Enemy 派生） | Health/MaxHealth/AttackPower/Defense/Toughness/MoveSpeed；Player 加 Stamina/Energy（当前无消费者，占位） | 具体角色专属资源 |
| `AbilitySystem/Attributes/ADFeixueAttributeSet.*` | Feixue 专属心念、寒意、预备重击能量与重击能量；默认分别为 `0/300`、`0/300`、`0/3`、`0/3`，统一限制在各自范围内 | 资源获得/消耗时机与技能资格 |
| `AbilitySystem/Effects/ADGameplayEffect_Damage.*`、`ADDamageExecutionCalculation.*` | 默认即时伤害 GE、无状态 Request→Result 公式边界；GE 消费明确数值 | 受击表现、Health 差值推断 |
| `AbilitySystem/Effects/ADGameplayEffect_Sprint.*` | 无限时长 MoveSpeed 加法加速 GE，数值经 `Data.SprintSpeedBonus` SetByCaller 注入 | 速度数值配置 |
| `AbilitySystem/Effects/ADGameplayEffect_CombatStyle.*` | 常规/爆发形态 GE：无限时长授予 `State.Combat.CommonStyle` / `State.Combat.BurstStyle` | 属性数值修正 |
| `AbilitySystem/Effects/ADGameplayEffect_FeixueMechanics.*` | Feixue 心念、寒意、预备重击/重击能量的即时增减 GE，以及最大一层的普攻三段加成/Liberation 解锁无限时长窗口 GE | 哪个 Ability 在何时应用或消费资源与窗口 |
| `AbilitySystem/Data/ADCombatActionData.*`、`Components/Combat/ADCombatCancelTypes.*` | 动作主数据：Montage/时长/伤害/攻击目标选择/CancelRules（含 OwnerConditions）/共享战斗音频 Profile；无状态取消规则解析 | 单个 MotionWarping 窗口的 Target 名与落点偏移、空战身份与连段跳转 |
| `Components/Combat/ADCombatComponent.*` | 动作上下文、Serial 与 Montage 播放身份、命名窗口（通知按标签+Action Serial+Notify Instance ID，手工窗口独立计数）、`FADCombatSnapshot`、条件化取消执行边界、命中确认入口与伤害上下文补全、完整命中 Payload、残留 Montage 清理 | 扣血、StateTree 规则解析 |
| `Components/Combat/ADEnemyHitReactionComponent.*` | 敌人 Ground/Air 流程、地面计数、Reaction Serial、双 Montage Section、倒计时、落地/移动切换与动作冻结恢复 | 伤害结算、宏观 AI 分支选择 |
| `Components/Combat/ADActionFreezableInterface.h` | 可复用的当前动作定时冻结入口 | 具体冻结恢复状态 |
| `Components/Combat/ADMotionWarpingCollisionScopeComponent.*` | 以 Root Motion Modifier 为键的敌人 MoveIgnore 双向引用计数、动态敌人加入与异常路径回收 | Root Motion Warp 算法、场景落点校验、镜头锁定或攻击目标选择 |
| `Components/Combat/ADAerialCombatComponent.*` | 一次离地空连机会、入口解析、连段族、阶段与周期 Serial；Handoff、普通空攻 Flying 落地，以及下落攻击 Flying 起手到 Falling 的切换 | 具体段数、动作跳转、特殊动画协议 |
| `Components/Combat/ADHitDetectionProfile.*` | 独立命中资产：体积/投射物模式、形状、锚点、采样、遮挡及目标挑飞配置 | 窗口时机、伤害数值 |
| `Components/Combat/ADCombatHitTypes.h`、`ADCombatHitReceiverInterface.h` | 冻结的命中上下文、标准命中数据、事件 Payload、`FADResolvedCombatHit` 与同步目标接收协议 | 伤害公式和具体敌人反应规则 |
| `Components/Combat/ADHitDetectionComponent.*`、`ADCombatProjectile.*` | 按 Notify Instance ID 持有窗口，按 Action Serial、通知对象和出现次数隔离同步回调。负责连续多体积 Sweep、真实快照与启用状态、投射物对冻结攻击目标的 Homing、同窗口去重、起始重叠的表现接触点与标准命中数据构造 | 伤害计算与命中后广播语义、飞行中重新选敌 |
| `Components/Combat/ADCombatCancelTypes.*` | 取消规则/请求/决策、战斗快照与无状态 `FADCombatCancelResolver` | 运行时组件写入 |
| `Components/Audio/ADCombatAudioProfile.*` | 战斗音频事件映射：EventId → SoundBase 随机变体、播放模式、音量/音调随机与衰减/并发配置；多变体排除上次选中项 | Montage 时机、播放触发与运行时状态 |
| `Components/Input/ADAbilityQueueComponent.*` | StateTree 单槽最新意图：单调真实时间有效期、高优先级与 Revision 精确消费，并在消费成功时广播供 UI 观察 | DirectAbility 分发与失败重试 |
| `Components/Audio/ADCombatAudioComponent.*` | 播放攻击瞬态音、条件防御成功音和命中音，按 Profile 与事件分别记录上次选择。命中音使用冻结的 Profile 和强度。专用服务器不播放 | Montage 时机校验（归 AnimNotify）、音频资产内容 |
| `Components/Camera/ADCombatCameraComponent.*`、`ADCameraParameterProvider.*` | 动作相机运行态：按 Notify Instance ID 持有强制独立创建的 Global Modifier Rig、逐帧参数 Provider 与重叠视角锁；按 Montage 进度和 OrderKey 选取参数写入者，退出时恢复剩余实例或默认参数，隔离迟到 NotifyEnd | Montage 时机、Rig 图内容、具体参数算法 |
| `Components/Camera/ADCombatSequenceComponent.*` | 大招 Level Sequence 运行态：Montage 时钟驱动、Spawnable Camera 挂接 Character Actor Root 原点、可选 Hero/Target 绑定、世界慢放下角色时间补偿、Camera/HUD/输入恢复及四项实例上下文隔离 | Montage/Sequence 资产内容、GAS 结算、伤害与特效 |
| `Components/Camera/ADLockOnFramingCameraNode.*`、`ADLockOnFramingMath.h` | 锁敌安全区与玩家后方构图：按玩家—目标连线渐进换侧并硬限后方 75°，再将目标投影钳入安全区；保持本次锁定的自动 Pitch ±20° 限幅且不新增 Roll | 目标选择、角色朝向、Rig 生命周期 |
| `Input/Data/ADInputConfigData.h` | MappingContext 与战斗输入绑定数据结构 | 输入执行与重试 |
| `Components/Target/ADTargetingComponent.*` | 候选搜索/评分/切换、镜头锁定 `CurrentTarget` 唯一事实、目标死亡自动解锁（EndPlay 解绑）；提供不写锁定状态的附近攻击选敌查询 | 镜头/移动控制 |
| `Components/Target/ADLockOnControlComponent.*` | 无 Montage 的 Walk Locomotion 锁定朝向、Montage 完整播放期朝向让渡、Sprint 输入朝向、锁敌安全区 Global Modifier Rig 启停、目标中心 Camera Variable 写入、独立 Look 输入锁与移动模式切换协调 | 目标事实、Rig 内构图算法 |
| `Components/State/ADCharacterStateTagComponent.*` | 稳定事实标签（`State.Dead/InAir/OnGround`）随 MovementMode 同步；有效空战 Flying 也映射为 InAir | Ability 临时标签、空连机会 |
| `Tree/StateTree/*` | 玩家/敌人条件、Fresh 输入快照 Evaluator、声明 `ActionTag` 与输入驱动时 `ConsumedInputTag` 的 `PlayCombatAbility`、敌人 HitReact Air/Ground 等待状态、空战条件、移动/通用 Montage Task | 伤害结算、输入缓冲所有权、敌人受击内部步骤与 Montage |
| `Animation/Notifies/*` | 动画时机通知：Combo / Cancel / Hit / Attack Finished / Dodge Finished / Aerial Descent / Camera Frame / Combat Sequence / AD MotionWarping / Combat Audio；Combat Sequence 由 Montage Position 驱动 Level Sequence，Camera Frame 的 Tick 驱动动态参数 Provider | 业务规则与运行时实例所有权 |
| `Tests/ADCombatRulesTests.cpp` | 纯逻辑自动化测试（Serial/窗口隔离/取消矩阵/输入缓冲/命中轨迹采样/敌人双模式受击/相机相对锁敌移动/锁敌构图/Combat Sequence 上下文、原点和时间补偿） | — |
| `Tests/ADAbilitySetTests.cpp` | AbilitySet/Definition 装配与角色机制条件测试，包括比较运算、资源边界、Active GE 条件、失败标签、Commit/正常结束规则，以及命中来源 Tag/Serial 隔离 | 资产接线与 PIE 表现验收 |
| `Tests/ADCombatAudioTests.cpp` | 音频纯逻辑测试：变体选择不连续重复、EventId 查找与缺失配置安全失败、命中强度→事件名映射、音量/音调随机解析 | 资产接线与 PIE 听感验收 |

## Editor 模块 `Source/ActionDemoEditor`

| 目录/类 | 职责 |
|---|---|
| `RuntimeData/*` | `Window > ActionDemo > Runtime Data Panel`：PIE/SIE 中反射查看任意 ASC Actor 的 Attribute/Tag/Ability/GameplayEffect，10Hz 刷新；按 Actor 名称与类恢复跨 PIE 会话的上次选择 |
| `Validation/ADCombatAssetValidators.*` | 资产校验器（HitProfile/ActionData/CombatAudioProfile/InputConfig/GameplayAbility Blueprint/CharacterDefinition），规则见 [testing.md](testing.md) |
| `Audio/ADAudioWiringLibrary.*` | 编辑器接线工具：导出 Montage 通知数据 JSON、放置/清理 `AD Combat Audio` 通知、接线 ActionData 音频 Profile 与 HitProfile 命中强度（供 Editor Python/Commandlet 调用；不内置事件映射决策与时机选择） |
| `Hit/ADHitWiringCommands.cpp` | 编辑器命令 `ad.Editor.AddHitDetectionWindow`：按 Montage、Profile、起点和时长幂等放置 `AD Hit Detection` 窗口 |

## 近战防御边界

- `Components/Combat/ADAttackPredictionData.*` 与 `ADAttackPredictionComponent.*`：生成轨迹缓存、来源指纹与活动攻击的只读预测。`Query` 向结果数组追加接触事件，返回本次模拟步数。是否成功防御由防御组件判定。
- `Components/Combat/ADDefenseComponent.*`：防御查询结果和按目标隔离的抵消登记；`ADHitWindowIdentity.h` 区分连续窗口与循环。
- `Components/Combat/ADHitGeometry.*`：真实检测与预测共用形状、旋转子步与插值计算。起始重叠另解析表现用的接触点与法线，保留原始命中结果。
- `ADGameplayAbility_HoldParryAttack`：单动作内 Start/Loop/End 的松手协议；Sp 连段复用 AttackBase 的启动防御配置。
- Editor `Hit/ADPredictionBakingLibrary.*`：生成缓存；`ADSetupDefenseCommandlet` 提供本次 Feixue 资产接线入口。

## 角色时间

`UADCombatTimeComponent`（`Components/Combat`）持有角色基础倍率、Sequence 补偿句柄、卡肉请求与角色有效游戏时钟；`AADCharacterBase` 装配并在死亡时清理。`FADHitStopSpec` 是 HitProfile 内嵌配置，随命中上下文按值传递。`UADCombatComponent` 消费角色时间生成 `ActionElapsedTime`，在动作结束/重置时释放攻击者请求。

## EliteSwordsman 实现入口

- `UADEnemyCombatBehaviorComponent`：敌人局部时钟、招式冷却、上一成功招式、导航重试，以及选招权重与攻击距离的静态判定。
- `UADStateTreeTask_EnemyTactics` / `UADStateTreeCondition_EnemyTactics`：战术选择、移动、对准与事实条件；攻击仍走 `PlayCombatAbility`。
- `UADAnimNotifyState_AttackArmor` / `UADEnemyAnimInstance`：霸体窗口声明与只读动画快照；霸体窗口、动作冻结与局部反馈事实由 `UADEnemyHitReactionComponent` 保存。
- `UADCombatTimeComponent::RequestTimedSlow` 与 `UADDefenseComponent::CommitPerfectDodge`：完美闪避双方独立到期的限时慢放句柄；`TryResolveDefense` 的第二个参数配置弹刀来源冻结时长。
- `UADSetupEliteSwordsmanCommandlet`：独立配置、GAS、StateTree、动画和预测缓存的可重复装配，支持 Inspect、InspectDefense、RewardsOnly、RebakeOnly。
- `UADAssetValidator_EliteSwordsman`：禁止局部反馈修改头颈以外骨骼，禁止武器预测锚点受头颈混合影响。
