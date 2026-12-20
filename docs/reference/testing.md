# 测试与资产校验

运行方式和通过标准见 [构建与验收](../guides/build-and-verify.md)。本文件只记录当前存在的测试与校验规则。

## 自动化测试

用例位于 `Source/ActionDemo/Tests/` 和 `Source/ActionDemoEditor/Private/Tests/`。纯逻辑与瞬态 World 用例可以使用 NullRHI。标有 `NonNullRHI` 的用例需要真实渲染设备。

<!-- contract:automation-tests:start -->
| 测试路径 | 覆盖 |
|---|---|
| `ActionDemo.AbilitySystem.AbilitySetGrantAndRevoke` | AbilitySet 授予、句柄回收与重复回收幂等性 |
| `ActionDemo.AbilitySystem.CharacterMechanicConditions` | Tag 精确条件、Attribute 五种比较与资源边界、Required GE All/Any、Blocked GE、失败标签、无效配置；Feixue 心念/寒意/双重击资源钳制与 Cost GE、Sp 第一段 `Chill >= 100` 边界、BurstAttack Dodge 的 `Chill < 100` 边界、Pre→Heavy 转换、窗口规则、命中来源 Tag/Serial 隔离及同一 Action Serial 仅结算一次命中规则 |
| `ActionDemo.AbilitySystem.AbilityAvailabilityQuery` | 精确 ActionTag 的已授予、激活条件、Cost 与无副作用资格查询；明确不包含取消规则、空战入口和输入缓冲 |
| `ActionDemo.UI.CombatUIViewModel` | Feixue 资源快照、归一化边界、Ability 观察清单与失败阶段上浮、Attribute 即时刷新、预输入消费广播与 Revision 校验、解绑清理 |
| `ActionDemo.AbilitySystem.DodgeMontageSelection` | Pending/Last 移动输入回退、有/无输入 × 普通/完美的四类 Montage 选择矩阵，以及完美事件的目标、来源和窗口校验 |
| `ActionDemo.AbilitySystem.JumpMontageSelection` | 默认 `State.Sprint`、未持有所需标签、可配置标签与空标签时的原地/前跳 Montage 选择 |
| `ActionDemo.Character.CharacterDefinitionAssembly` | Definition 通过复用 AbilitySet 装配、反装配和重装不得累计 Ability |
| `ActionDemo.Combat.ActionSerial` | 过期 Serial 或错误 ActionTag 的结束通知不得污染当前动作；动作冻结的攻击目标在结束后必须清空 |
| `ActionDemo.Combat.MotionWarpingCollisionScope` | 穿敌碰撞作用域的重叠引用计数、已有 Ignore 保留、窗口内动态敌人加入、动作中断、复位与迟到的结束回调 |
| `ActionDemo.Combat.DamageFormulaBoundary` | 攻防公式、倍率、最低伤害、零值/负值输入，以及 Request→Result 结果边界 |
| `ActionDemo.Combat.PerfectDodgeRouting` | 旧 Perfect 标签不能触发成功事件或独立免伤，普通命中进入 ReceiveHit |
| `ActionDemo.Combat.CancelWindowAnimIsolation` | 同 Montage 不同 Action Serial、同动作多 Notify Instance、旧 NotifyEnd、Reset 后迟到回调与手工窗口独立计数 |
| `ActionDemo.Combat.CancelRuleMatrix` | 窗口、高优先级、时间范围、输入匹配、OwnerConditions 不满足、空规则、硬中断及无状态解析器一致性 |
| `ActionDemo.Combat.HitDetectionSampling` | 静止、连续平移、旋转、尺寸变化、带偏移与缩放的挂点插值和子步硬上限 |
| `ActionDemo.Combat.EnemyHitReaction.Protocol` | 双模式快照语义、默认上升/滞空/计数/等待配置、AirHold/LandingDown/DownHold Section 名与冻结最晚截止时间；直线上挑、空中续击滞空、重复起播与落地流程由组件/PIE 验收覆盖 |
| `ActionDemo.Camera.LockOnFraming` | 安全区边界、Pitch ±20° 与无 Roll，以及后方软跟随、左右硬边界和 ±180° 稳定换侧 |
| `ActionDemo.Camera.CombatSequence.RuntimeRules` | Notify/来源动画/ActionTag/Serial 四项上下文匹配、过期回调隔离、Actor Root 原点跟随策略、世界慢放角色补偿及重复清理幂等 |
| `ActionDemo.Movement.LockOnCameraRelative` | LockOn+Walk 使用锁定移动/朝向、Sprint 使用最终输出镜头移动/输入朝向，以及镜头 Yaw 移动轴和贴身分量约束 |
| `ActionDemo.Combat.Aerial.StateTransition` | 三种 EntryPolicy、StartOrContinue 双入口、同族 Handoff、跨族/下降拒绝、落地与显式重置、过期双 Serial |
| `ActionDemo.Input.AbilityQueueBuffer` | 单槽最新意图覆盖、单调时间过期边界、高优先级、Revision 精确消费，以及旧 Revision 不得误清重入写入 |
| `ActionDemo.Validation.PIE.NiagaraDemo` | 独立演示关卡 29 个展示台、24 个交互区，检查移动、跳跃、逐区 E/V 按键后新生成的 Niagara 系统和位置，以及重新占有时的输入映射（NonNullRHI） |
| `ActionDemo.Validation.ProjectDependencies` | 检查项目目录的重定向器，核对 `/Game` 下所有非源包目录的磁盘软硬引用，含独立演示地图，拒绝缺包和指向 Git 忽略源包的引用 |
| `ActionDemo.Validation.DeliberateMisconfiguration` | ActionData、InputConfig、StateTree、Ability 与 Definition 校验器的 Error/Warning 故意注错样例 |
| `ActionDemo.Audio.CombatAudioProfile.VariantSelection` | 零/单/多变体的变体选择：零变体失败、多变体不连续重复且下标在界内 |
| `ActionDemo.Audio.CombatAudioProfile.EventLookup` | EventId 查找命中、未配置与 None 安全返回 nullptr |
| `ActionDemo.Audio.CombatAudioProfile.MissingConfigurationSafeFailure` | 空 Profile、空变体和无 Owner 的防御播放请求安全跳过 |
| `ActionDemo.Audio.CombatAudioComponent.ImpactStrengthMapping` | 命中强度 Light/Medium/Heavy/Burst 到 Hit_* 事件名映射，None 返回 None |
| `ActionDemo.Audio.CombatAudioComponent.VolumePitchResolve` | 零随机幅度返回中心值、满幅度音量采样不越界 |
| `ActionDemo.Audio.CombatAudioChain` | 瞬态世界端到端链路：Montage 通知放置与事件解析、当前动作/来源动画/Montage 活跃校验、首播无历史、跨 Profile 隔离、多变体不连续重复、缺失配置与骨骼挂接、挥空无命中音、旧动作迟到通知拒绝、极限闪避无普通命中音、命中音强度映射（Hit_Light） |
| `ActionDemo.Audio.CombatAudioCoverage` | 爆发攻击/技能/形态切换（起手音+挥击音）瞬态音事件、死亡目标无命中音、命中事件 AtLocation+衰减+并发与攻击事件 2D 配置 |
| `ActionDemo.VFX.Profile.EventLookup` | VFX Profile 的 EventId 命中与未知事件安全返回空 |
| `ActionDemo.VFX.Profile.Validation` | VFX Profile 的重复 EventId、空 Niagara、Socket 快照、脚下贴花禁用 Socket、用户参数与非法生成模式校验 |
| `ActionDemo.VFX.Attachment.ComponentResolution` | Attached/Socket Snapshot VFX 的子网格体搜索、快照 Transform、歧义拒绝与组件 Tag 定向，角色中心、缩放胶囊底部与台阶贴地的相对变换 |
| `ActionDemo.VFX.Hit.Transform` | 命中强度到 `Hit.*` 的映射、法线/表面攻击方向坐标系、无效法线回退及 Profile 相对变换叠加 |
| `ActionDemo.VFX.Hit.ConfirmedChain` | VFX Component 命中委托订阅/解绑、冻结 Profile、普通命中、动作切换、极限闪避、死亡与缺失配置安全路径 |
| `ActionDemo.Defense.WindowIsolation` | 来源、目标、通知、循环及取消的抵消隔离 |
| `ActionDemo.Defense.HeldInputLifecycle` | 按住与预输入分离、释放去重、异常清理 |
| `ActionDemo.Defense.SharedGeometry` | 根／快照／骨骼锚点与形状解析 |
| `ActionDemo.Defense.PredictionIntegration` | 实际敌人动画、同 Montage 重播的窗口与位移来源、附属网格转发霸体与连段通知的隔离、预测缓存逐刀完整性与插值、时间窗口、挥空、高度、暂停、移动碰撞与视线遮挡、定位目标销毁及开窗后补选时的快照一致性、查询无副作用及提交复核 |
| `ActionDemo.Defense.MultiSourcePrediction` | 5 个起播位置的模拟步数与播放位置、4 种播放速度和 2 种角色时间倍率下的开窗前与末端接触边界、1/3/8 个来袭者的查询耗时、批量提交前取消一个来源与剩余目标隔离 |
| `ActionDemo.Defense.PIE` | DevelopMap_1 的合格 Trigger 意图路由、提前释放、Loop 成功弹刀、音效与 Pro 优先；需要真实 RHI |
| `ActionDemo.Camera.CameraFrame.RigIsolation` | 真实 GCS 栈中相同 Rig 重叠启动、淡出期间重触发与按旧句柄清理的新实例隔离 |
| `ActionDemo.Time.Profile.Validation` | 卡肉默认关闭、倍率与时长边界及非有限值拒绝 |
| `ActionDemo.Time.Runtime.Requests` | 真实角色组件的群攻去重、交叠请求、Sequence 合成、取消、抵消和死亡清理（NonNullRHI） |
| `ActionDemo.Time.Runtime.Clocks` | 暂停安全计时、无 World 清理、倍率切换前动作时间结算、30/60/120 FPS 到期边界（NonNullRHI，确定性时钟） |
| `ActionDemo.Time.PIE.Samples` | DevelopMap_1 的飞雪地面/空中/投射物样例，30/60/120 FPS、无敌与挥空，真实 Montage 命中、四档音效和特效事件、实际生成的组件缩放递增与倍率恢复（NonNullRHI） |
| `ActionDemo.Enemy.Elite.Selection` | 强敌权重、禁止立即重复、无候选、配置距离和重复标签校验 |
| `ActionDemo.Enemy.Elite.PIE.Lifecycle` | 五招在选招距离内逐刀比较实际姿态与预测刀刃、接触次数和表面位置、冻结续招、局部慢放、霸体内 GAS 扣血、连续反馈与对照组持刀轨迹、蓄力提示落地与回收、迟到通知、解除占有和死亡（NonNullRHI） |
| `ActionDemo.Enemy.Elite.PIE.Endurance` | 三分钟自主攻击与选招，在 30、60、120 FPS 上限各记录一分钟实际帧率、帧间隔 p95、最大值和目标 GAS 收到的命中次数。每档必须有实际接触，飞雪保留无敌，接触数不代表扣血次数（NonNullRHI） |
| `ActionDemo.Enemy.Elite.PIE.DefenseMatrix` | 五招分帧率上限检查时机、逐刀身份、背后、高差、障碍、冻结、双方慢放、重放拒绝和奖励到期（NonNullRHI） |
| `ActionDemo.Combat.PIE.ProjectileWindow` | 贴身生成的真实投射物、非扫掠重叠接触点、扣血、生成和销毁回调重开同编号窗口、复位清理和冻结目标失效（NonNullRHI） |
| `ActionDemo.Combat.PIE.BaseMan` | 共享测试替身的实际装配、输入、三段衔接、无方向后撤取消与有方向前闪自然收尾（NonNullRHI） |
| `ActionDemo.Feixue.PIE.Defense` | 普通和完美闪避、同键分流、特殊攻击弹刀、冻结及对应音频事件（NonNullRHI） |
| `ActionDemo.Feixue.PIE.Cinematic` | 同 Rig 共享参数写入与恢复、锁敌特写、四向坐标、取消、换 Pawn 和死亡（NonNullRHI） |
| `ActionDemo.Combat.InitialOverlapContact` | 真实 Box 起始重叠、胶囊表面和端盖法线、原始物理数据、同窗口去重与扣血、连续平移扫掠、偏心旋转弧线与直线弦段的命中区别、命中回调重开同编号窗口时丢弃旧接触 |
| `ActionDemo.Feixue.PIE.Ground` | 执行拒绝原因、Enhanced Input 预输入与三段连击、技能加成、重击镜头与参数恢复、双向形态切换、特写中断重试、爆发连段、地面 Sp 二段与三段弹刀、HUD 资源及动作槽（NonNullRHI） |
| `ActionDemo.Feixue.PIE.Aerial` | 升空接三段空攻、跳跃接空中技能、特殊空连二段与三段弹刀、落地资源结算（NonNullRHI） |
| `ActionDemo.Feixue.PIE.TargetSwitch` | CombatTestMap 三敌场景，模拟中键、Q、F 键事件并经过 IMC，检查相邻选择与边缘、攻击冻结目标、自然收刀后转向和解锁（NonNullRHI） |
| `ActionDemo.Feixue.PIE.Control` | 锁敌下收刀、混出、闪避、跳跃与空攻，疾跑失焦及重新占有后的输入、镜头、HUD 恢复（NonNullRHI） |

<!-- contract:automation-tests:end -->

`ActionDemo.Enemy.Elite.Selection` 覆盖权重边界、无候选、禁止立即重复与唯一候选重复、无效索引及 Config 距离/重复标签校验。`ActionDemo.Time.Runtime.Clocks` 检查慢放独立到期、暂停、动作结束保留奖励及 Sequence 合成。各项结果以同次运行的测试日志为准。

改动动作上下文、窗口计数、取消规则或输入缓冲语义时，运行对应测试；现有断言未覆盖新行为或缺陷时补充测试，不要求为无行为变化的重构修改测试。当前覆盖缺口由 [roadmap](../plans/roadmap.md) 维护。

每个预期测试必须恰好有一条 `Test Completed. Result={Success}`。自动化只允许 `ActionBinding` Warning。Full 核对测试完成码与进程退出码，并拒绝采样截断。各通道的执行方式见[构建与验收](../guides/build-and-verify.md)。

## 资产校验器

位置：`Source/ActionDemoEditor/Private/Validation/ADCombatAssetValidators.*`。保存资产时自动触发，也可运行 DataValidation Commandlet。

| 资产 | Error | Warning |
|---|---|---|
| `UADHitDetectionProfile` | 事件标签/采样预算无效；体积模式为空、形状尺寸或锚点无效；投射物模式缺正确派生类；挑飞速度非有限值或 Z 非正；飞雪目录下 `ImpactStrength=None` | — |
| `UADCombatActionData` | 配置取消规则时同时填写 `NoCancelReason`、自动播放 Montage 缺 `AD Attack Finished`，带特写的动作未在特写结束后唯一完成；`AD Hit Detection` 缺 Profile；取消规则无匹配字段、OwnerConditions 无效、时间范围倒置、窗口标签不属于 `Window.*`、输入/目标标签命名空间错误；启用自动选敌但半径无效；Montage 音频事件不在共享 CombatAudioProfile 中 | `CancelRules` 为空且未填写 `NoCancelReason` |
| `UADCombatAudioProfile` | EventId 为 None 或重复；变体列表为空或含空引用；音量/音调数值越界 | 2D 模式配置了不生效的衰减 |
| `/Game` 动画（`UAnimSequenceBase`） | 残留原生 `MotionWarping`；`AD MotionWarping` 缺 Modifier 或 Warp Target 无效；Combat Sequence 为空、播放范围无效、缺 Camera Cut、通知与 Sequence 时长相差超过一个显示帧、Slow Motion 非正、Combat Sequence 相互重叠或与 Camera Frame 重叠 | — |
| `UADInputConfigData` | 绑定缺 InputAction/InputTag；MappingContext 为空；InputAction 重复；Dispatch/Release 组合无效；`BufferedStateTree + Triggered` 无 OneShot 或按压去重；跟踪 Hold 时使用 Started 或 OneShot | InputTag 重复 |
| Feixue `UStateTree` | 输入驱动的 `PlayCombatAbility` 缺少 `ConsumedInputTag`，或与同状态 Required Event / `BufferedInputMatchesTag` 不匹配 | — |
| 玩家角色 Blueprint | 配置战斗 StateTree 时缺少主 Mesh 资产或动画类 | — |
| GameplayAbility Blueprint | `ActivationConditions` 含空 Attribute/GE 类；`SuccessfulCommitRules` / `SuccessfulEndRules` / 攻击 `SuccessfulHitRules` 条件无效、没有应用/移除结果或含空 GE 类；Dodge 缺四类 Montage、`AD Dodge Finished`、可播放序列或 Root Motion；JumpHeight 非正数、Jump 缺两类 Montage；空攻缺连段族/自动 Montage/`AD Aerial Descent`/Root Motion；下落攻击 Section 名为空或重名、缺已配置 Section、循环拓扑错误、Start 内下降通知不是恰好一个，或完成通知不在所配 End；疾跑缺 SprintEffectClass 或 SprintSpeedBonus 非正 | — |
| `UADCharacterDefinition` | 缺 AttributeSet、空/重复授予、敌人 Definition 引用玩家角色目录 Ability、DirectAbility 无授予闭环、AbilitySet 动作映射缺失/不一致、已授予 Ability 配置无效、空启动 GE | — |
| `UADCombatUIConfigData` | 同类条目 `ViewId` 为空或重复、显示名为空、资源 Attribute 无效或 Current/Max 相同、Ability ActionTag 无效或重复 | — |
| `UADEnemyHitReactionConfigData` | 缺 Air/Ground Montage、两者 Skeleton 不一致、非 FullBodySlot、开启 Auto Blend Out、配置 Section 缺失/重名、Hold 不自循环、未启用 Force Root Lock 或不是两帧稳定 Pose、LandingDown 未连接 DownHold、其他动作 Section 存在 Next | — |
| EliteSwordsman Montage / `AS_Elite_ArmorHit` | 通知 GUID 无效或允许并发窗口合并；反馈非参考 Pose 局部加法、开启根运动或修改 neck_01/head 以外骨骼；命中体积未跟随武器骨骼/Socket、锚点不存在、混合骨骼包含武器锚点祖先 | — |

新增“配错会静默失效”的资产字段时，应同步增加校验规则，并把规则写入本表和文档契约。

`ActionDemo.Validation.DeliberateMisconfiguration` 使用瞬态测试对象注错，不保存测试资产；测试结束后项目内容不需要人工撤销。

Full 在蓝图编译、自动化和 DataValidation 的完整日志中检查 Error、Fatal、`LoadErrors` 警告、ensure 和无效 GameplayAttribute。`LogLinker`、`LogStreaming` 和 `LogUObjectGlobals` 指向 `/Game/`、项目模块或 `Content/ActionDemo` 的加载警告也会失败。无论这些加载警告使用哪种语言、出现在汇总之前还是之后，都会使检查失败。蓝图编译与资产校验必须依次出现操作记录、成功汇总和退出标记。蓝图编译要求零警告。资产校验须检查至少一个资产，只允许 [`contracts.yml`](../_meta/contracts.yml) 按资产和原因登记的 AssetCheck 警告。汇总警告也必须有对应记录。允许项只规定上限，告警消失不会使验证失败。确认不再需要的允许项随相关修复移除。

`ActionDemo.AbilitySystem.CharacterMechanicConditions` 检查 C++ 条件组合。`ActionDemo.Feixue.PIE` 加载装配后的飞雪与实际 WBP，按 InputConfig 向 Enhanced Input 注入输入。它可验证从按键动作到战斗状态、资源和界面的数据传递。设备物理按键、手感、画面与听感另做人工验收。

`ActionDemo.VFX.Hit.ConfirmedChain` 实际生成 Niagara。`ActionDemo.Time.PIE.Samples` 在 DevelopMap_1 使用真实 Montage、命中窗口和伤害链检查卡肉反馈与恢复，含五个飞雪样例、四档命中反馈、音效与特效事件、30/60/120 FPS 上限、无敌接触和挥空。确定性时钟测试另检查一帧误差边界。帧率上限只规定最大值。

需要复核渲染帧时，自动化命令可加 `-ADCaptureCombat -ADWidePIE`。这两个选项分别启用 `Saved/Screenshots` 下的关键帧截图和独立 PIE 视口，可用于检查普攻刀光、命中、敌人提示、HUD 与相机。截图需要目视检查。

各 PIE 用例进入地图后等待导航构建，结束后等待 PlayWorld 释放。验收要求同一进程的完整结果，单项补测用于诊断。脚本按源码清单核对是否漏跑、重复、失败、进程异常或出现 `Hit sampling clamped`。
