# ActionDemo 重构总体计划

> **执行状态（2026-07-26）**：R0-R5 已在本副本 `refactor` 分支完成（每阶段独立提交，编译/蓝图/自动化测试通过）；R2 编辑器部分见 [r2-editor-asset-checklist.md](r2-editor-asset-checklist.md)；R6-R9 未开始，进度看 [roadmap.md](roadmap.md)。
> **阅读须知**：本文写于旧文档体系时期。文中对 `ProjectContext.md` / `ProjectWiki.md` 的引用是审计证据（两文件已随文档体系重建删除，见 [ADR-0009](../decisions/0009-refactor-in-copy-and-docs-rebuild.md)，内容在 git 历史）；阶段工作项里"更新 Wiki 条目"应理解为"更新 `docs/` 对应文件"。
> 生成日期：2026-07-26
> 证据基线：当前 main 分支（HEAD `c9b20ea`，工作树干净）。全量 C++ 源码逐文件审计（约 10,000 行 / 103 个文件）、Content 与 Config 目录清查、`ProjectContext.md` / `ProjectWiki.md` / `README.md` 与源码交叉核对。文中所有问题均附 `文件:行号` 或路径证据；执行到具体条目时以当时源码为准复核。

---

## 1. 结论摘要

架构方向不需要推翻。GAS 执行动作、StateTree 宏观决策、组件持有可查询事实、动画通知提供时机、动作 Serial 防迟到回调——这套骨架是对的，值得保留。当前"乱"的根源是五类可治理的问题：

1. **文档与代码/资产脱节（P0）**：Wiki 的 GameplayTag 表、资产表与当前源码和 Content 明显不符；BaseMan/Feixue 双角色拆分（6 月以来最大的一次变更）在 Wiki 中几乎没有记录。文档失真会让后续所有人工决策和 AI 协作建立在错误事实上，必须最先修。
2. **角色内容组织失控（P0/P1）**：同一角色的美术与逻辑分布在两套互不对应的目录轴上；两角色各自复制了一套 Ability/ActionData/StateTree 且命名规则互不相同；272 个动画序列平铺在单一目录（1.16 GB，其中约 150 MB 是重复导入）；被 gitignore 的内容根目录仍被已提交资产硬引用（新克隆必然丢引用）。
3. **运行时职责聚合 + 大量重复/死代码（P1）**：CombatComponent 26 个公共入口横跨 8 类职责；取消策略实际由 ASC 裁决；死亡清理是角色基类里横跨 7 个系统的 god method；"死目标过滤"等逻辑重复了 8 份；一批从未被引用的类、函数、标签和字段仍在编译。
4. **一批真实缺陷潜伏在异步回调与初始化次序里（P1）**：迟到的 WaitDelay 可以结束错误的 Ability 激活、`InitializeAbilityActorInfo` 双调用、属性委托绑定晚于启动 GE 等，共 12 项（§3.6）。
5. **配置/构建残留（P2）**：明文提交的 Android SecurityToken、58 KB 编辑器预览噪声、VR 轴映射、失效 CoreRedirect、5 个开发插件会进打包目标、Build.cs 全 Public 依赖且模块根目录整体暴露为公共 include 路径。

**执行主线：先对齐事实（文档、死代码、配置——低风险高收益），再修资产边界与目录，再做正确性加固与重复收敛；在建立测试与资产校验安全网之后，才进入架构收敛（角色装配统一 → 决策/执行解耦 → 伤害/反应分离），物理模块拆分放在最后且可选。**

---

## 2. 目标架构（重构的"收敛方向"）

本节定义各阶段共同瞄准的终态。它不是第一步要做的事，而是每次改动"应当靠近而不是远离"的方向。

### 2.1 单向数据流

```text
意图来源（玩家输入 / AI）
  → 动作意图（ActionTag + 输入标签 + 目标 + 时间）
  → 决策（StateTree：只回答"现在想做什么"）
  → 解析（取消规则判定 + ActionTag→已授予 Ability 映射：纯函数，可单测）
  → 执行（Gameplay Ability：只回答"动作如何执行"，登记动作上下文）
  → 结算（命中查询 → 伤害请求 → 伤害结果 → 反应选择）
  → 表现（动画/特效/镜头/UI：只消费事件与标签）
```

表现层不得反向持有业务状态；StateTree 任务不得直接编排移动、Montage 或组件清理；任何异步回调（Notify、Task、Delay）必须携带或校验动作 Serial。

### 2.2 事实只有一个所有者

| 事实 | 唯一所有者 | 当前违规（证据见 §3.3） |
|---|---|---|
| 当前动作、Serial、窗口 | CombatComponent（收敛后：动作状态组件） | StateTree/ReceiveHit/HitDetection 直读公共字段 |
| 取消规则裁决 | 无状态解析器（从 CombatComponent 抽出） | 实际裁决逻辑在 ASC（R1） |
| 锁定目标 | TargetingComponent.CurrentTarget | GA_Target_Lock、LockOnControl、敌人 AIController 共 3-4 个写入方 |
| 角色状态标签（Dead/InAir/Hit.React/Invincible/Window.*） | CharacterStateTagComponent | 4 个文件各自加减 Loose Tag，死亡清理再删一遍 |
| 启动 Ability/GE 授予 | 单一装配入口（角色定义资产 + AbilitySet） | 玩家走基类、敌人复制了一份自己的管线 |
| 伤害数值 | 伤害结算（GE 执行计算 + 显式结果结构） | 目前用 Health 前后差值反推，且由目标侧回调攻击方委托 |

### 2.3 角色装配的数据模型（终态）

新增一个"角色定义"资产作为一个角色运行时装配的唯一入口，玩家与敌人使用同一初始化协议：

```text
UADCharacterDefinition（DataAsset）
├─ AttributeSetClass + 启动属性 GE
├─ AbilitySets[]（可复用能力包：授予的 Ability/GE + ActionTag→AbilityClass 映射，带授予句柄可回收）
├─ InputConfig（玩家可选）
├─ StateTree（玩家/AI 可选）
├─ 武器生成配置
└─ 感知/锁定参数（敌人可选，替代 AIController 里的硬编码）
```

- 共享动作（闪避、锁敌等）进 Shared AbilitySet；角色专属动作只存在于角色包内部；敌人不得引用 `Characters/<玩家角色>/` 下的具体资产。
- Controller 不再拥有授予职责（当前 `bStartupAbilitiesGranted` 死标志正是职责迁移未清理干净的残留，见 §3.5-X4）。
- StateTree 只保存 ActionTag，由 ASC/解析器在已授予 Ability 中映射（当前 `PlayCombatAbility` 已按此方向改造，保持并推广）。

### 2.4 伤害与反应分离（终态）

一次命中未来可能产生：无硬直伤害、格挡、弹刀、完美闪避、击退、击飞、倒地、死亡。这些不应继续以布尔开关塞进 `ReceiveHit`。目标管线：

```text
命中确认 → FADDamageRequest（来源/目标/GE 类/系数/上下文标签）
  → 伤害结算（执行计算返回显式 FADDamageResult：原始/实际伤害、bKillingBlow、防御判定位）
  → 反应选择（按 DamageResult + 目标反应配置选择具体 Reaction Ability）
  → 普通硬直 / 击退 / 死亡等各自独立 Ability
```

防御判定链的优先级显式化：目标有效性 → 无敌 → 完美闪避 → （未来：弹刀/格挡）→ 伤害计算 → 反应选择 → 死亡覆盖。当前完美闪避判定住在 `CombatComponent::HandleHitConfirmed` 里（§3.3-R4），届时迁入该链。

---

## 3. 证据地图（现状问题清单）

### 3.1 文档漂移（P0）

| # | 文档断言 | 实际情况 |
|---|---|---|
| D1 | Wiki GameplayTag Database：动作标签为 `Ability.Combat.CommonStyle.Attack.Ground.CommonAttack.1/2/3`、`Ability.Target.Lock`、`Input.Target.Lock` 等 | `ADGameplayTags.h` 实际声明 `Ability.CommonAttack.1/2/3`、`Ability.BurstAttack.1-5`、`Ability.BurstAirAttack.1-3`、`Ability.BurstSpAttack.1-3`、`Ability.LockTarget`、`Input.LockTarget` 等，全套命名已改，Wiki 未同步 |
| D2 | Wiki：`Config/DefaultGameplayTags.ini` 将旧标签重定向到新动作标签 | 该文件无任何 `GameplayTagRedirects`/`GameplayTagList` 条目，只有引擎设置 |
| D3 | Wiki/README：验证入口为 `BP_PlayerCharacter`、`BP_PlayerController`、`DA_PlayerConfig`、`ABP_PlayerCharacter` | 四个资产已在提交 `2f03409`（2026-06-11）删除，替代物为 BaseMan/Feixue 两套蓝图（`Content/ActionDemo/Character/Player/{BaseMan,Feixue}/`） |
| D4 | Wiki：`MCP_CombatTestArena` 已生成（2026-06-20），含 PlayerStart、3 个敌人、NavMesh | 该地图从未进入任何提交；仓库只剩 `Map/TestMapMaterials/` 5 个材质；全项目唯一地图是 `DevelopMap_1.umap` |
| D5 | Wiki Module/Logic Chain：只描述单一 `ADPlayerCharacter` 玩家链路 | BaseMan/Feixue 双角色内容拆分、`Config/Tags/Feixue.ini`、双套 GAS 资产结构均无条目 |
| D6 | Wiki LC-Combo：StateTree 使用 `LastCompletedActionMatches` 条件 | 该条件类在三个 StateTree 资产与全部 C++ 中均无引用（§3.5-X1） |
| D7 | 根目录 7 份 markdown 互相重叠：`CLAUDE.md`、`AGENTS.md`、`README.md`、`ProjectContext.md`、`ProjectWiki.md`、`UE_MCP_Notes.md`（已 ignore）及 `Docs/` 下一份历史架构评审稿 | README 与 Wiki 各自维护一份（已失真的）资产表；AGENTS/CLAUDE 内容重叠 |

### 3.2 Content 目录、资产组织与命名（P0/P1）

**目录结构：**

| # | 问题 | 证据 |
|---|---|---|
| A1 | 同一角色两套目录轴且名字对不上：美术在 `Asset/Player`（=BaseMan）与 `Asset/Player_Feixue`，逻辑在 `Character/Player/BaseMan` 与 `Character/Player/Feixue`；敌人同样分裂（`Asset/Enemy` vs `Character/Enemy`）。路径完全看不出 `Asset/Player` 属于 BaseMan | Content 目录清单 |
| A2 | `Asset/Player_Feixue/Sequence/` 272 个文件平铺，1165.81 MB，约占已跟踪内容 80% 体积 | 目录统计 |
| A3 | 同一动作重复导入 2-4 份：`Anim_Blended_BaseAnim_*` / `Anim_Blended_TaiDaoNv_CommonAnim_*` / `..._CommonAnim_AM_*` / `Anim_AM_*_SEQ1` 四族并存（如 `Stand1_Action01` 有 4 份），合计约 150+ MB 冗余 | 文件名/尺寸比对 |
| A4 | 两角色结构不对称：BaseMan 用 `GAS/` 平铺，Feixue 多出一层 `GAS/GA/`；BaseMan 的动画序列散落在 `Asset/Player` 根目录而 Feixue 有 `Sequence/` 子目录；BaseMan 有 `ST_Common`+`ST_PlayerCombat` 两棵树、Feixue 只有一棵 | 目录清单 |
| A5 | 双角色重复建设一整套资产：两个玩家控制器蓝图、两套输入/属性配置（`DA_BaseManConfig` vs `DA_Feixue_InputConfig`、`GE_BaseMan_InitialAttributes` vs `GE_Feixue_StartupAttribute`）、两套闪避（`GA_Dodge` vs `GA_Feixue_Dodge`）、两套轻攻击+ActionData、两棵战斗 StateTree；另有游离的 `BP_BasePlayerCharacter` 与二者并存 | 资产清单 |
| A6 | 垃圾/空目录：`Content/Model/1`（空）、`Content/Wuwa/Feixue`（空但未 ignore）、`Asset/Player_Feixue/FX`（内容物删除后遗留空目录）、`Content/Collections`、`Content/Developers/徐伟`、`Asset/Deadman`（Maya 原始导出 `blinn1/blinn2/pPlane1..9/pTorus6`，无 gameplay 引用）；`Content/Debug.utrace`（16.5 MB profiler 抓帧躺在 Content 里） | 目录清单 |
| A7 | **已提交资产硬引用被 ignore 的内容根**：`BS_EightDirect_Walk` 引用 `/Game/ARPG_Samurai/Animations/...`（1 GB 包被 ignore）；31 个 Deadman 资产引用 `/Game/Model`（被 ignore 且为空）；14 个 Feixue 材质/贴图引用 `/Game/Wuwa/Feixue`（磁盘为空、未 ignore）——**新克隆必然出现断引用** | 资产字符串扫描 + `.gitignore:36-38` |
| A8 | 跨角色/跨阵营资产引用状况不明：本次审计无法解析二进制 uasset 的全部引用关系（仅字符串抽查），敌人配置、Feixue 输入配置是否引用了对方目录下的 Ability 需要在编辑器里用 Reference Viewer 全面审计；`IA_Skill`/`GA_CommonSkill`/`Input.Skill` 标签三者是否构成授予闭环同样待查（`Input.Skill` 在 C++ 零引用，无任何 Ability 设置该 InputTag） | `ADGameplayTags` 引用计数；待编辑器确认 |

**命名**（项目没有任何成文的资产命名规范；`ProjectContext.md:64` 只有一句"沿用现有命名"）：

| # | 问题 | 例子 |
|---|---|---|
| N1 | 拼写错误进入资产名 | `ST_Fexue_Combat`（少 i）、`GA_Enemy_ReciveHit`、`WBP_TargetLockMaker`（应为 Marker）、`UE4_Mannequin__normals` |
| N2 | 同类资产两套命名法 | Montage：`AM_Feixue_Attack_1` vs `Anim_ARPGSamurai_Attack_Combo1_Montage`；GE：`GE_BaseMan_InitialAttributes` vs `GE_Feixue_StartupAttribute`；Controller：`BP_BaseManController` vs `BP_Feixue_Controller` |
| N3 | 前缀混乱 | `Anim_AM_*_SEQ1` 三重标记；`SK_`/`SKM_`/无前缀并存（`SK_pTorus6`+`SKM_pTorus6`+`pTorus6`）；小写 `feixueWeapon`、`BP_Feixue_weapon`、`BP_Gamemode_dev`；`BS_Feixue_Walk` 被放在 `Montage/` 目录 |
| N4 | 拼音/英文/供应商代号混用 | `TaiDaoNv`/`Taidaonv` 两种大小写、`Zhuxian`、SKU 名 `R2T1TaidaonvMd10011`、`R5Sword508Md20001` |

### 3.3 运行时代码：职责错位（P1）

| # | 问题 | 证据 |
|---|---|---|
| R1 | 取消策略的真正裁决者是 ASC 而非 CombatComponent：构造取消请求、解释结果、设置淡出覆盖、取消旧攻击全在 ASC；CombatComponent 只是谓词求值器 | `ADAbilitySystemComponent.cpp:92-130` |
| R2 | CombatComponent 直接驱动表现层：`StopResidualActionMontage` 走 Owner→Mesh→AnimInstance→`Montage_Stop`，并经 Ability CDO 挖 `ActionData->AttackMontage` | `ADCombatComponent.cpp:249-278` |
| R3 | CombatComponent 依赖具体 Ability 子类：三处 `Cast<UADGameplayAbility_AttackBase>(CDO)` 读取取消规则；非 AttackBase 动作（如 Dodge）静默拿不到规则 | `ADCombatComponent.cpp:187-197,256,323` |
| R4 | 完美闪避的 gameplay 规则住在命中确认管线里，而不是防御判定链 | `ADCombatComponent.cpp:454-476` |
| R5 | 死亡清理是角色基类里的跨 7 系统 god method（ASC 标签×3、CancelAllAbilities、Combat、输入缓冲、命中窗口、锁定、移动、Controller），手工维护清理列表，新增窗口标签/组件必须记得来这里加一行 | `ADCharacterBase.cpp:250-308` |
| R6 | 敌人角色复制了基类的授予/GE 管线而不是复用：`ApplyStartupAttributeEffectsFromConfig` 与基类逐字相同；且父子类各有一个同名 `bStartupAbilitiesGranted` 标志互相遮蔽 | `ADEnemyCharacter.cpp:76-133` vs `ADCharacterBase.cpp:149-193`；`ADEnemyCharacter.h:62` vs `ADCharacterBase.h:181` |
| R7 | StateTree 任务越界执行：`PlayCombatAbility` 消费输入缓冲并直接激活 Ability；`MoveToEnemyTarget` 每帧重新 `MoveToActor`（Enter/Tick 两段代码几乎逐行相同）；`PlayMontage` 任务在决策层播放/停止 Montage——它唯一的使用者是 `ST_Enemy` 用来播死亡动画 | `ADStateTreeTask_PlayCombatAbility.cpp:39-48`、`ADStateTreeTask_MoveToEnemyTarget.cpp:31-104`、`ADStateTreeTask_PlayMontage.cpp:37-60` |
| R8 | 锁定目标事实 3-4 个所有者：TargetingComponent.CurrentTarget、GA_Target_Lock（切换/清空）、LockOnControlComponent（独立订阅并驱动 Controller）、敌人侧 AIController.CombatTarget（手工双向同步 `SyncCombatTargetToPawn`） | `ADEnemyAIController.cpp:287-296` 等 |
| R9 | AIController 运行时改写 TargetingComponent 的 EditAnywhere 调参字段（`SearchRadius`、`MaxViewAngleDegrees=180`、`bRequireLineOfSight=false` 硬编码在调用点） | `ADEnemyAIController.cpp:275-284` |
| R10 | `ADCharacterStateTagComponent` 名义上是状态标签收口点，实际只管 3 个标签，被 4 个文件绕过各自加减 Loose Tag（`State.Hit.React`、`Status.Invincible`、`State.Dodge.Perfect`、`Window.*` 各有独立加/删点，死亡清理再删一遍） | `ADCombatComponent.cpp:336-362`、`ADGameplayAbility_ReceiveHit.cpp:227/99`、`ADGameplayAbility_Dodge.cpp:120-181`、`ADCharacterBase.cpp:269-272` |
| R11 | 命中确认双通道：HitDetection 先广播 `OnHitConfirmed` 再调 `CombatComponent->HandleHitConfirmed`（后者再广播一次）；`FillHitDataFromCurrentAction` 对同一份数据调两次 | `ADHitDetectionComponent.cpp:349-374`、`ADCombatComponent.cpp:282-283` |
| R12 | ReceiveHit 一个 `ActivateAbility` 混合：应用伤害 GE、Health 差值取样、构造伤害结果、**回调攻击方的委托**、两个 BP 事件、硬直进入决策 | `ADGameplayAbility_ReceiveHit.cpp:29-86` |
| R13 | 输入配置里 Move/Look 归 Controller、战斗输入归数据资产，但连段窗口预输入重发在 PlayerCharacter 里又实现了一份分发 switch（与 Controller 的分发语义平行演进） | `ADPlayerCharacter.cpp:63-101` vs `ADPlayerController.cpp:155-188` |

### 3.4 重复逻辑（P1，收敛清单）

| # | 重复内容 | 份数 | 位置 |
|---|---|---|---|
| C1 | "IsValid && 非自身 && 是 AADCharacterBase && 未死亡"目标校验 | **8** | Targeting(×2)、LockOnControl、EnemyAIController、HitDetection、CombatComponent、AttackBase、ReceiveHit、PlayerController |
| C2 | StateTree 节点各自解析 Character/Controller + 判空链 | 10 | 全部 Condition/Evaluator/Task；`ADStateTreeContextHelpers.h:9-37` 本身是 const/非 const 两份相同函数体 |
| C3 | 启动 Ability 授予 + 启动 GE 应用 | 2 | `ADCharacterBase.cpp:149-193` vs `ADEnemyCharacter.cpp:76-133` |
| C4 | Montage 停止（含淡出覆盖） | 2 | `ADCombatComponent.cpp:249-278` vs `ADGameplayAbility_AttackBase.cpp:232-253` |
| C5 | GameplayEvent 构造块（命中 vs 完美闪避，~90% 相同） | 2 | `ADCombatComponent.cpp:421-452` vs `:478-506` |
| C6 | ASC 三个几乎相同的 `GetActivatableAbilities()` 匹配循环 | 3 | `ADAbilitySystemComponent.cpp:16-34,49-60,75-87` |
| C7 | 属性 Clamp 的 PreAttributeChange/PostGameplayEffectExecute 平行 if 链 | 4 | `ADBaseAttributeSet.cpp:14-65`、`ADPlayerAttributeSet.cpp:13-57` |
| C8 | 输入分发决策（缓冲→StateTree 事件 / ASC 激活→失败缓冲） | 2 | R13 同源 |
| C9 | 编辑器面板：`GetAbilitySystemComponent` 4 份、Rebuild/Search/Row 骨架 3 份 | 4/3 | `Source/ActionDemoEditor/Private/RuntimeData/*` |
| C10 | 其他成对重复：移动停止（`StopMovementImmediately`+`Controller->StopMovement`）、Dodge 两个只差一个标签的 17 行 RemoveTag 函数、两对字节级相同的 Montage 中断处理器、武器装备回退块、快照求值器与条件重复读同一批字段 | 2 each | `ADCharacterBase.cpp:295-304` vs `ADGameplayAbility_ReceiveHit.cpp:249-266`；`ADGameplayAbility_Dodge.cpp:147-181`；`ADWeaponManagerComponent.cpp:29-35` vs `:115-121` 等 |

### 3.5 死代码 / 遗留兼容（P1，删除候选清单）

| # | 项 | 证据 |
|---|---|---|
| X1 | `ADStateTreeCondition_LastCompletedActionMatches` 整类：C++ 与三个 StateTree 资产均零引用 | `Conditions/ADStateTreeCondition_LastCompletedActionMatches.*` |
| X2 | `UADHitDetectionComponent::BeginHitWindow()`：只打 Warning 的 BlueprintCallable 残桩 | `ADHitDetectionComponent.cpp:23-28` |
| X3 | 无调用者 API：`ASC::TryActivateGrantedAbilityByClass`、`AbilityQueue::BufferInputTag(1 参)`、`IsHitWindowActive`、`GetADAttributeSet`（与 `GetADBaseAttributeSet` 字节级相同）、武器组件整套切换 API（`EquipNext/Previous`、`GetWeaponInstanceCount` 等，C++ 零调用，蓝图是否使用待查） | 各文件 |
| X4 | 死字段：`ADPlayerController::bStartupAbilitiesGranted`（写不读，控制器早已不授予）、`ADEnemyCharacter::LastReceivedHit`（写不读）、`FADDamageDealtResult::DamageEffectClass`（填而不消费）、`GetResolvedInputConfig()` 退化为无操作包装 | `ADPlayerController.h:102`、`ADEnemyCharacter.h:60`、`ADCombatHitTypes.h:82`、`ADPlayerController.cpp:338-346` |
| X5 | 遗留枚举兼容：`EADCombatCurrentActionCheck` 四值映射两义（值名叫 Cancel、显示名叫 Combo、两个 Hidden 值对付旧资产），全部折叠到 `bInComboWindow` | `ADStateTreeCondition_CombatCurrentAction.h:14-17`、`.cpp:25-30` |
| X6 | 弃用属性仍在编译：`bCancelActiveAttackOnDodge`（DeprecatedProperty，无读取方） | `ADGameplayAbility_Dodge.h:45-47` |
| X7 | **标签头/源漂移**：`Ability_BurstSpAttack_2/3` 只在 .cpp 定义、头文件无 EXTERN 声明，其他翻译单元不可达 | `ADGameplayTags.cpp:31-32` vs `.h:37` |
| X8 | 24/42 个原生标签在 C++ 零引用。其中 `Ability.*` 系列可能被资产用作 AbilityTag——删除前必须扫描资产引用；`Event.Target.Locked/Unlocked`（已被 delegate 替代）、`Input.Skill`、`State.Idle`、`State.Combat.*` 疑似声明先行或已废弃 | `ADGameplayTags.*` 引用计数 |
| X9 | 无消费者的属性：`ADPlayerAttributeSet` 的 Stamina/MaxStamina/Energy/MaxEnergy 完整实现了初始化+Clamp 却无任何 Ability/GE 使用；`ADBaseAttributeSet::Toughness` 不进伤害公式；`ADEnemyAttributeSet` 是空壳。保留与否取决于规划，至少应在 Wiki 标注占位状态 | `Attributes/*`、`ADDamageExecutionCalculation.cpp:52-71` |
| X10 | 空的 `Config/Tags/Feixue.ini`；`DefaultEngine.ini:266` 指向已不存在属性的 `CharacterRef` CoreRedirect | 各文件 |
| X11 | `ActionDemo.Build.cs:32-40` 模板注释残留 + 空 PrivateDependency 数组 | Build.cs |

### 3.6 正确性缺陷 / 脆弱点（P1，加固清单——每项独立提交）

| # | 缺陷 | 证据 |
|---|---|---|
| B1 | `HandleAttackFinished`（WaitDelay 回调）无 `bIsAbilityEnding` 守卫（同类四个兄弟处理器都有）：过期 Delay 可无条件结束当前 Ability | `ADGameplayAbility_AttackBase.cpp:266-271` vs `:300,319,331` |
| B2 | ReceiveHit `bRetriggerInstancedAbility=true` + WaitDelay 仅有 `bIsAbilityEnding` 守卫：硬直中再次受击后，旧 Delay 可提前结束新一次激活的硬直 | `ADGameplayAbility_ReceiveHit.cpp:19,293-301` |
| B3 | Dodge 两个窗口回调无动作序号守卫（InstancedPerActor 下上次激活的 WaitDelay 可摘掉本次激活的无敌/极限窗口标签）；Montage 任务是无 UPROPERTY 的裸成员、无中断处理；`ActiveDodge` 四个参数全部未用且任务名是从攻击类复制的 `"AttackMontage"` | `ADGameplayAbility_Dodge.cpp:191-211,224-242` |
| B4 | `InitializeAbilityActorInfo` 双调用（PossessedBy + BeginPlay 各一次，重复 `InitStats`），玩家、敌人同病 | `ADPlayerCharacter.cpp:46-51`、`ADEnemyCharacter.cpp:19-32`、`ADCharacterBase.cpp:43` |
| B5 | `BindAttributeDelegates` 在 `ApplyStartupAttributeEffects` **之后**执行：启动 GE 的 Health 变化无人监听；启动 GE 直接扣到 0 不会触发死亡入口 | `ADCharacterBase.cpp:43-51` |
| B6 | PlayerController 重绑定闩锁只在 `InputConfig == nullptr` 时重置（条件写反：有配置可绑时反而不重置） | `ADPlayerController.cpp:47-51` |
| B7 | `CancelWindowNotifyCounts` 引用计数无序号保护：被打断 Montage 的迟到 NotifyEnd 会递减新动作的计数 | `ADCombatComponent.cpp:106-132` |
| B8 | TargetingComponent 在目标身上绑了 `OnDestroyed`/`OnCharacterDeath` 却没有 `EndPlay` 解绑路径 | `ADTargetingComponent.cpp:139-142`，`.h:78-92` |
| B9 | `SwitchTarget`：候选正前方时 `FMath::Sign(0)==0` 永不匹配任一方向，正中目标不可切换 | `ADTargetingComponent.cpp:87` |
| B10 | 敌人 `bCombatLogicStoppedForDeath` 只在 `OnPossess` 重置：绕过 OnPossess 的重生路径会让 AI 永久停机 | `ADEnemyAIController.cpp:51,315-322` |
| B11 | 漏配 `AD Attack Finished` 通知时 Ability 故意永久持有动作所有权（保动作所有权的设计合理），但没有任何资产校验兜底，内容生产事故只能在 PIE 里发现。对策：R5 资产校验器 | `ADGameplayAbility_AttackBase.cpp:298-315` |
| B12 | 伤害用 Health 前后差值推断，仅在 GE 保持 Instant 且同帧无他者改 Health 时正确（现状成立，改 GE 类型即坏）。对策：R8 显式伤害结果 | `ADGameplayAbility_ReceiveHit.cpp:172-177` |

### 3.7 规范与观测性（P2）

- **命名**：`ADGA_Target_Lock` vs `ADGameplayAbility_*` 两套 Ability 类命名；`ActiveDodge`（形容词）；`Ability_HandleMoveInput/LookInput` 前缀名不副实（从不触碰 Ability）；接口文件 `ADCombatHitReceiverInterface.h` vs `IADRuntimeDataPage.h` 两种风格；`Components/Equipment/ADWeaponManagerComponent` 与 `Equipment/ADWeaponBase` 分居两个根目录；`Tree/StateTree/` 冗余一层；`Base` 前后缀混用（`ADBaseAttributeSet` vs `ADCharacterBase`）。
- **注释语言**：中文注释规则（`ProjectContext.md:61`）执行不一致——`ADLockOnControlComponent.h` 全英文而同目录 `ADTargetingComponent.h` 全中文；全项目最不直观的 `EvaluateCancelRequest`（69 行）零注释；全项目 `//TODO` 零条（与规则相悖）。
- **日志/断言**：全项目 0 个 `check/ensure`；16+ 处 `UE_LOG` 全部 `LogTemp`、无自定义日志类别（`ProjectContext.md:27` 把日志约定划给 Core 但从未落地）；`BufferedInputMatchesTag.cpp:22` 每次条件求值无条件打 Log（StateTree 每 tick 刷屏）；同类失败有的 Warning、有的 Error、有的静默。
- **封装**：CombatComponent 10 个公共运行态字段、TargetingComponent 的 `CurrentTarget` 与 6 个调参字段、`ADGameplayAbility` 的 4 个配置字段全部被外部按裸字段读写（`BlueprintReadOnly` 不约束 C++）；多处 `const` 方法返回非 const 指针或在 `const` 中改别的对象；`ADGameplayAbility_ReceiveHit` 一个文件 4 处 `const_cast`。
- **魔法数**：锁定最小距离 `80.0f` 三份（`ADLockOnControlComponent.h:72`、`ADPlayerController.h:29,56`）；敌人感知参数 `1800/2200/75/220/2400` 在 EnemyConfigData、AIController 头/源、TargetingComponent 三处重复硬编码；Dodge/HitReact 时长在 Ability 类上而攻击同类参数已迁入 ActionData（数据源不一致）。
- **性能小项**：EnemyAIController 每帧 Cast+距离校验（已有事件路径可替代）；Targeting 每候选一次 LineTrace + ViewPoint 查询、SwitchTarget 失败时二次全量搜集；编辑器面板 0.1s 定时器不看可见性全量刷新。

### 3.8 配置、构建与 Git 卫生（P2）

| # | 问题 | 证据 |
|---|---|---|
| G1 | `DefaultEditor.ini` 58 KB：3 个引擎默认预览场景 Profile 序列化进版本库 | `Config/DefaultEditor.ini` |
| G2 | `DefaultInput.ini` 9 KB：Vive/Oculus/Index VR 轴映射全套死重量（项目用 Enhanced Input） | `Config/DefaultInput.ini` |
| G3 | `DefaultEngine.ini`：**Android FileServer `SecurityToken` 明文提交**；`r.AntiAliasingMethod=0` 与 `r.MSAACount=4`+TAA Upsampling 矛盾；Substrate+HW Lumen+RayTracing+PathTracing+Nanite 代理全开（战斗原型不必要的开销）；`DefaultGraphicsRHI` 重复行；TP_Blank 模板重定向残留；失效 `CharacterRef` CoreRedirect | `Config/DefaultEngine.ini` |
| G4 | `DefaultGame.ini`：CommonUI 设置块但插件未启用；`PrimaryAssetTypesToScan` 指向不存在的 `/Game/Maps`；GameFeatureData 类型注册但插件未启用；全局 GameMode（C++ `ADGameModeBase`）与 dev 地图 GameMode（`BP_Gamemode_dev`）指向不同物 | `Config/DefaultGame.ini` |
| G5 | `.uproject`：`MCPClientToolset`/`ModelContextProtocol`/`AllToolsets`/`LiveCodingToolset`/`AIAssistant` 5 个开发插件无 `TargetAllowList`，会进打包目标（对照 `ModelingToolsEditorMode` 已正确限定 Editor） | `ActionDemo.uproject` |
| G6 | `ActionDemo.Build.cs`：模块根目录整体 `PublicIncludePaths`（无 Public/Private 拆分，所有头文件都是公共 API）；11 个依赖全 Public；`InputCore`/`GameplayTasks` 未直接使用；编辑器模块的 `LevelEditor`/`InputCore` 同样未用 | `Source/ActionDemo/ActionDemo.Build.cs:12-32`、`ActionDemoEditor.Build.cs:17-18` |
| G7 | Git：`Content/Wuwa/` 未 ignore（同类 `Model/`、`ARPG_Samurai/` 已 ignore）；A7 断引用；`Content/Debug.utrace`。LFS 本身健康：434 个资产全部入 LFS，无漏网大文件 | `.gitignore`、`.gitattributes` |

---

## 4. 需要用户先决策的事项

以下决策影响多个阶段的工作量，建议动手前确认（括号内为推荐）：

1. **主角色归属**：Feixue 是当前主验证角色吗？BaseMan 保留为第二可玩角色、降级为共享系统测试替身、还是移除？游离的 `BP_BasePlayerCharacter` 是否还有存在意义？（推荐：Feixue 为主，BaseMan 降级为测试替身；这决定 R2 目录树以谁为范式。）
2. **第三方源资产包处理**：`ARPG_Samurai`（1 GB，被 ignore 但被 `BS_EightDirect_Walk` 引用）、`/Game/Wuwa/Feixue`（空、被 14 个材质引用）、`/Game/Model`（空、被 31 个 Deadman 资产引用）。选项：a) 把仍被引用的最小子集迁入 `Content/ActionDemo` 后修引用；b) 整包入 LFS；c) 删除引用方资产。（推荐 a，Deadman 走删除。）
3. **Deadman / BusterSwordFF7 / Model/1 / Debug.utrace**：是否直接删除？（推荐删除；Deadman 无 gameplay 引用。）
4. **未消费的属性与标签**（X8/X9）：Stamina/Energy/Toughness、`Ability.Burst*` 系列标签是"规划中占位"还是可删？（推荐：与空中连段/爆发风格规划挂钩的保留并在 Wiki 标注占位；`Event.Target.Locked/Unlocked` 这类已被 delegate 替代的删除。）
5. **重复动画序列**（A3，约 150 MB）：四个命名族中哪一族是权威版本？需要在编辑器里核对引用后删除其余。

---

## 5. 分阶段执行计划

原则：**每阶段独立提交、独立可验收；资产移动与逻辑修改绝不混在同一提交；每阶段结束跑一遍统一验收（§7）。** 各阶段内部条目可并行，阶段之间有依赖（R5 的安全网是 R6-R8 的前置）。

### R0 事实对齐（文档），约 0.5-1 天，零代码风险

1. 重写 `ProjectWiki.md` GameplayTag Database 为 `ADGameplayTags.h` 当前事实（D1/D2）。
2. 重写 Asset/Editor Database：删除幽灵资产条目（D3/D4），补 BaseMan/Feixue 双角色结构与输入配置现状（D5）。
3. Module/Logic Chain Database 补双角色拆分后的实际链路；LC-Combo 移除对 `LastCompletedActionMatches` 的引用（D6）。
4. 文档收口（D7）：README 删除资产表、改为指向 Wiki；`AGENTS.md` 与 `CLAUDE.md` 合并口径；本计划确认后在 Wiki Planning Database 增加指向本文件的规划条目。
5. `ProjectContext.md` 增补两条长期规则：资产命名规范（§6）与"每次重构提交必须同步 Wiki 对应条目"。

**验收**：文档中每一个资产名、标签名、类名能在仓库中找到对应物。

### R1 死代码与配置清理，约 1 天，低风险

1. 删除 §3.5 清单 X1-X6、X10、X11。X3 的武器切换 API 与 X8 的 `Ability.*` 标签删除前先做资产引用扫描（Reference Viewer / 字符串扫描）。
2. 修 X7：为 `Ability_BurstSpAttack_2/3` 补头文件 EXTERN 声明，或与 X8 一并裁剪。
3. 配置清理（G1-G5）：重置 `DefaultEditor.ini`；清空 `DefaultInput.ini` 遗留轴映射；DefaultEngine 撤掉 Android 块并**作废已泄露的 SecurityToken（按泄露处理，重新生成，不是只删行）**、删模板重定向与失效 CoreRedirect、按用户确认收敛渲染实验开关；DefaultGame 删 CommonUI/GameFeatureData 孤儿块、修正或删除 `/Game/Maps` 扫描项、统一 GameMode 口径；5 个开发插件加 `TargetAllowList: ["Editor"]`。
4. Git 卫生（G7）：ignore `Content/Wuwa/`，移走 `Content/Debug.utrace`。
5. Build.cs：删模板注释；仅实现细节用的依赖降为 Private；移除未用依赖。（Public/Private 目录拆分留到 R9，不在此做。）
6. 顺手项：删除每 tick 刷屏日志（`BufferedInputMatchesTag.cpp:22`）与调试残留（`bCombatStateRegistered=false` 空日志等）。

**验收**：统一验收 + 确认开发插件不再进 Game 打包目标。

### R2 资产边界、目录与命名重组，约 2-4 天，中风险（全程编辑器内操作 + Redirector）

前置：§4 决策 1/2/3/5 已确认。

1. **引用审计**（A8）：在编辑器里用 Reference Viewer 全面梳理跨角色、跨阵营资产引用，输出清单；验证 `IA_Skill → GA_CommonSkill` 授予闭环，缺则补授予或摘绑定。
2. **修断引用**（A7）：按决策 2 迁移或删除，使新克隆零丢引用。
3. **共享层建立**：审计确认的跨角色共享动作（如闪避、锁敌）上提到 `Characters/Shared/`；敌人如引用玩家 Ability，建立独立的敌人 Ability/ActionData；此后规则固定为"敌人不得引用玩家角色目录"。
4. **目录重组**（A1/A4/A6）：统一为单轴目录树（§6），消灭 `Asset/` 与 `Character/` 双轴，删除空目录与垃圾目录。
5. **重命名**（N1-N4）：先落 §6 命名规范，再批量改名（拼写错误、双前缀、小写蓝图名、`GAS/GA/` 冗余层）。
6. **去重动画**（A3）：按决策 5 删冗余序列；`Sequence` 平铺目录按动作类别分子目录。
7. 每完成一批移动立即 Fix Up Redirectors 并跑 `CompileAllBlueprints`。

**验收**：统一验收 + Reference Viewer 抽查 + 干净克隆（或 `git clean -xdf` 后）打开工程零丢引用。

### R3 正确性加固，约 1-2 天，中风险（每项独立提交，附触发场景说明）

按 §3.6 清单逐项修复 B1-B10：

- B1-B3：迟到回调统一用**动作 Serial 守卫**方案（对齐 `ProjectContext.md:48` 已有规则），不再依赖各自为政的布尔标志；Dodge 的 Montage 任务补 UPROPERTY 与中断处理，修正复制粘贴的任务名。
- B4-B5：初始化收敛为单次 `InitializeAbilityActorInfo`（统一在 Possess 侧或 BeginPlay 侧，写明约定）；委托绑定先于启动 GE 应用。
- B6 闩锁条件修正；B7 窗口计数按动作 Serial 隔离；B8 补 EndPlay 解绑；B9 处理 Sign(0) 边界；B10 补重生路径重置。

B11（资产校验兜底）在 R5 实现；B12（伤害推断）在 R8 消除。

**验收**：统一验收 + 每项写出修复前后的触发场景并在编辑器复现（形成手动回归清单，R5 起逐步自动化）。

### R4 重复收敛与规范落地，约 2-3 天，中风险（纯代码重构，不改行为）

1. C1 → 单一目标校验工具（静态谓词或 `ADCombatTargetUtils`）；C2 → 收敛进 `ADStateTreeContextHelpers`，条件改读 CombatSnapshot 而非直查组件字段。
2. C3 → 授予/GE 应用统一走基类单一管线（这是 R6 AbilitySet 的铺垫）；C4-C7、C10 → 各自抽函数合并。
3. C8/R13 → 预输入重发复用 Controller 的分发实现，消除 PlayerCharacter 里的第二份 switch。
4. C9 → 编辑器面板抽公共基类/工具（低优先，可放最后）。
5. 规范落地（§3.7）：Core 新建项目日志类别（`DECLARE_LOG_CATEGORY_EXTERN(LogActionDemo, …)`）并全量替换 `LogTemp`，统一失败路径的日志级别口径；`ADGA_Target_Lock` 改名 `ADGameplayAbility_TargetLock`（走 CoreRedirect）；`ActiveDodge`、`Ability_HandleMoveInput` 等误导命名修正；CombatComponent/Targeting 的公共运行态字段转私有+访问器（StateTree 侧同步改读 Snapshot）；魔法数收编（锁定距离、感知参数进各自唯一数据源；Dodge/HitReact 时长迁入对应数据资产，与攻击参数同源）；关键函数补中文注释。

**验收**：统一验收 + 以 R3 的手动场景清单回归，行为零变化。

### R5 安全网：自动化测试 + 资产校验器，约 2-3 天

后续架构阶段（R6-R8）的前置条件。

1. **纯逻辑测试**（Automation Spec，不依赖 PIE）：取消规则匹配矩阵（InputTag/AbilityTag/AbilityClass/时间窗/窗口标签/高优先级绕过/空规则数据错误）；输入缓冲（过期、覆盖、消费、Direct/StateTree 来源）；动作 Serial 迟到回调（旧 Notify/Task 不得污染新动作）；伤害公式边界（`AttackPower*Scale-Defense`、最小 1 点规则）。
2. **资产校验器**（EditorValidator）：Error 级——DirectAbility 输入绑定无对应授予 Ability、攻击 Montage 缺 `AD Attack Finished`（B11）、敌人引用玩家角色目录；Warning 级——ActionData 无 CancelRules、CancelRule 无任何匹配字段（当前是静默失败，`ADCombatComponent.cpp:376-408`）、Motion Warping Target 名与 Montage Notify 不一致。
3. 校验器接入命令行（配合 `CompileAllBlueprints` 一起跑），作为统一验收第 3 步。

**验收**：故意注入上述每类错误各一例，校验器全部报出；测试在无编辑器环境可运行。

### R6 角色装配统一（AbilitySet + CharacterDefinition），约 3-5 天

1. 引入 `UADAbilitySet`（授予的 Ability/GE + ActionTag→AbilityClass 映射），授予返回句柄、支持回收，替代 InputConfig/EnemyConfig 里的裸数组。
2. 引入 `UADCharacterDefinition`（§2.3），玩家与敌人统一初始化协议：`创建 AttributeSet → InitAbilityActorInfo（单次）→ 应用 AbilitySets → 应用启动 GE → 配置 StateTree/输入/武器 → Ready`。
3. 删除敌人侧复制的授予管线（R6 完成 C3 的最终形态）；Controller 侧残留的授予痕迹清除。
4. 敌人感知/锁定参数从 AIController 硬编码迁入定义资产（消除 R9）。
5. 处理 Possess/UnPossess/重生的幂等性（利用 R3-B4/B10 的修复）。

**验收**：统一验收 + 玩家与敌人各只剩一条授予路径；新建一个测试角色只需一个 Definition + 复用 AbilitySet 即可进场。

### R7 决策与执行解耦，约 3-5 天

1. 取消规则解析从 CombatComponent 抽成**无状态解析器**（输入：当前动作上下文快照 + 取消请求；输出：允许/拒绝 + 淡出覆盖），ASC 只负责执行解析结果（消除 R1/R3）；解析器直接复用 R5 的测试矩阵。
2. StateTree 全部节点改为只读 CombatSnapshot/EnemyCombatSnapshot（Evaluator 成为唯一数据入口），CombatComponent 公共字段全部私有化（完成 §3.7 封装项）。
3. StateTree 任务收窄为"发出意图"：`PlayCombatAbility` 不再消费输入缓冲（消费动作移到解析/执行侧）；`MoveToEnemyTarget` 改为事件驱动的移动请求（不再每帧 MoveToActor）；`PlayMontage` 任务废弃，`ST_Enemy` 的死亡表现改为消费 `K2_OnDeath`/GameplayCue（消除 R7）。
4. 命中确认单通道化：HitDetection 只产出标准命中数据，事件路由（含完美闪避分流）collapse 到一个出口（消除 R4/R11 的双通道与二次填充）。
5. 状态标签收口：Loose Tag 的加减统一经 CharacterStateTagComponent 的接口（消除 R10），死亡清理从手工列表改为各组件订阅死亡事件自清理（拆解 R5 god method）。

**验收**：统一验收 + 全项目对 CombatComponent 运行态的直接字段读取为 0；`ST_Enemy` 不再引用 PlayMontage 任务。

### R8 伤害与反应分离，约 3-4 天

1. 定义 `FADDamageRequest` / `FADDamageResult` 值类型；执行计算把实际伤害写入显式输出，废除 Health 前后差值推断（消除 B12）。
2. `ReceiveHit` 拆为：伤害接收入口（应用 GE、产出 DamageResult）→ 反应选择（按 DamageResult 选择 Reaction Ability）→ 普通硬直 Ability（现有硬直逻辑迁入）；攻击方伤害回传改为消费 DamageResult 事件，不再由目标侧 Ability 直接广播攻击方委托（消除 R12）。
3. 完美闪避判定迁入防御判定链（§2.4 优先级），CombatComponent 不再持有该规则（消除 R4 残余）。
4. 为后续弹刀/格挡/击飞预留反应映射位，但**不在本阶段实现新机制**。

**验收**：统一验收 + 新增一种受击反应（如击退占位）只需新增 Reaction Ability 与映射，不改伤害主流程。

### R9（可选/远期）物理模块拆分

前置：R5 测试稳定、R6/R7 完成、源码层面的双向 include 已消除。目标形态：`ADCore`（标签/日志/值类型）← `ADCombatCore`（动作上下文/取消规则/命中伤害类型）← `ADAbilityRuntime`（ASC/属性/Ability 基类）← 主模块（角色/输入/AI/表现），每层单向依赖，同步做 Public/Private 目录拆分。每拆一个模块全量编译 + 蓝图编译 + 校验器。**在依赖单向化之前不动手；这是收尾项，不是前置项。**

---

## 6. 命名与目录规范（提案，确认后写入 ProjectContext.md）

**C++**：类名 `AD` 前缀 + 完整单词，Ability 类统一 `UADGameplayAbility_<动作>`；接口统一 `ADXxxInterface.h`；数据资产统一 `...Data` 后缀；`Base` 统一为后缀（`ADAttributeSetBase` 对齐 `ADCharacterBase`，改名走 CoreRedirect）；UObject 成员一律 `UPROPERTY` + `TObjectPtr`；运行态字段私有 + 访问器；关键函数/不直观逻辑用中文注释，未定事项用 `//TODO`。

**资产前缀**（与 UE 社区惯例一致，全局唯一）：`BP_` / `ABP_` / `AM_`（Montage）/ `AS_`（AnimSequence，替代现存 `Anim_`/`Anim_AM_` 混用，二选一后全局统一）/ `BS_` / `SK_` / `SM_` / `PA_` / `M_` / `MI_` / `T_` / `NS_` / `GA_` / `GE_` / `DA_` / `ST_` / `IA_` / `IMC_` / `WBP_`。资产名格式 `<前缀>_<角色|Shared|Enemy>_<用途>[_<序号>]`；角色代号唯一拼写（`Feixue`、`BaseMan`）；禁止拼音大小写混拼、供应商 SKU 名、DCC 默认名（`blinn*`、`pPlane*`）入库。

**Content 目标树**：

```text
Content/ActionDemo/
├─ Characters/
│  ├─ Feixue/   {Blueprints, GAS, StateTree, Animations/{Sequences,Montages}, Meshes, Materials, FX}
│  ├─ BaseMan/  {同上}
│  └─ Shared/   {跨角色 Ability/ActionData/通用动画}
├─ Enemies/
│  └─ CommonMelee/ {Blueprints, GAS, StateTree, Animations}
├─ Core/        {GameMode、全局配置、CharacterDefinition}
├─ Input/
├─ Items/Weapons/
├─ Maps/        {DevelopMap_1、未来 CombatTestMap 及其专用材质}
├─ UI/
└─ VFX/
```

---

## 7. 统一验收（每阶段执行）

1. `E:\UE_5.8\Engine\Build\BatchFiles\Build.bat` 编译 `ActionDemoEditor Win64 Development`。
2. `UnrealEditor-Cmd.exe <uproject> -run=CompileAllBlueprints -ProjectOnly -Unattended -NullRHI -NoSound -NoSplash -NoLogTimes`：0 error、0 加载失败、无新增 ensure / invalid GameplayAttribute。
3. R5 之后追加：资产校验器 0 Error；自动化测试全绿。
4. `DevelopMap_1` PIE 手动回归：三段轻攻击连段、连段预输入、闪避取消、完美闪避、锁敌与切换、敌人追击/攻击、受击硬直、死亡清理（R3 起有书面场景清单）。
5. 资产阶段追加：Fix Up Redirectors 后 Reference Viewer 抽查 + 干净克隆开图零丢引用。
6. Wiki 对应条目同步为真实状态（沿用 `C++ 首版`/`待验证`/`已验收` 口径），短期历史进 Change Ledger。

## 8. 风险与红线

- 资产移动只在编辑器/AssetTools 内做，保留并统一清理 Redirector；**禁止文件系统直接挪 `.uasset`**。
- 大规模类移动、资产重定向、运行逻辑修改三者不同时出现在一个提交。
- StateTree 迁移按分支进行（先普攻、再闪避、再技能/爆发），每次只替换一处绑定，不一次性重做整棵树。
- 统一初始化（R6）落地时逐项核对 GAS 生命周期：ActorInfo 初始化次数、AttributeSet 是否重复创建、Ability 是否重复授予、启动 GE 是否重复应用、重生后旧 Spec 是否残留。
- 已泄露的 Android SecurityToken 按凭据泄露处理（作废重生成），不能只从 ini 删行了事。
- 联机复制与预测不在本轮范围；若未来立项多人，ASC 复制模式、属性 RepNotify、Ability 预测、服务端权威命中需单独设计，不让本轮重构提前背负。
- 本计划执行期间冻结新战斗机制开发（弹刀、空中连段等），避免在移动的地基上盖楼；R8 完成后这些机制有明确落点（反应链与 AbilitySet）。
