# ActionDemo Gameplay 架构分析与重构规划

> 文档状态：架构评审稿  
> 分析基线：2026-07-12 当前工作树、UE 5.8 编辑器状态与资产注册表  
> 适用范围：ActionDemo 动作战斗 Gameplay、GAS、StateTree、输入、AI、命中、伤害、受击、锁敌、装备与表现边界  
> 本文只描述架构与迁移方案，不代表对应重构已经实施。

## 1. 文档目的

本文用于回答以下问题：

1. 当前项目的真实 Gameplay 架构是什么。
2. 输入、StateTree、GAS、动画、命中、伤害、受击和死亡如何连接。
3. 主要代码目录和资产之间存在哪些依赖。
4. 哪些设计可以保留，哪些位置会阻碍多角色、多敌人和复杂战斗扩展。
5. 推荐目标架构是什么，各模块应当拥有什么职责。
6. 如何在不中断当前 Demo 开发的前提下分阶段重构。
7. 每个阶段如何验收，以及何时应暂停继续拆分。

本文不是对 `ProjectContext.md` 或 `ProjectWiki.md` 的复述。结论同时基于：

- C++ 源码和 Build.cs；
- 项目配置与 GameplayTag 配置；
- UE MCP 返回的当前关卡、资产依赖、蓝图父类和蓝图图；
- UE MCP 返回的 StateTree 实际状态层级、条件和任务；
- 当前编辑器日志；
- 当前工作树中的实际资产状态。

## 2. 执行摘要

当前项目可定义为：

> 以 GAS 负责动作执行、以 StateTree 负责宏观决策、以 ActorComponent 保存运行时事实、以动画 Notify 提供动作时机的组件化单体架构。

现有方向总体正确，已经具备以下值得保留的基础：

- 原子化 Gameplay Ability；
- GameplayTag 驱动的输入、状态、事件和窗口；
- StateTree 选择动作、Ability 执行动作的基本分工；
- 动作实例 Serial，能够隔离旧 Ability、旧 Notify 和旧 Task 的迟到回调；
- 命中检测与伤害结算分离；
- 统一命中数据；
- 统一目标事实；
- 通过 DataAsset 配置 Montage、取消规则、伤害倍率和 Motion Warping 参数。

当前最需要处理的不是推翻 GAS 或 StateTree，而是以下四类结构性问题：

1. **资产定义不完整**：一个角色的输入、Ability、属性、StateTree、装备和表现分散在多个互不校验的资产中。
2. **角色资产串线**：飞雪、BaseMan 和敌人直接互相引用具体 Ability 资产，角色包无法独立演进。
3. **运行时职责聚合**：`CombatComponent` 和 `ReceiveHit Ability` 承担了过多规则与流程。
4. **边界无法验证**：所有 Gameplay 都位于单一 Runtime 模块，目录边界不能阻止双向依赖。

重构的首要目标应是让“角色定义、动作意图、动作执行、伤害结算、受击反应、表现消费”成为清晰且可验证的单向数据流。物理模块拆分应晚于职责收敛和自动化测试，不应作为第一步。

## 3. 分析范围与事实基线

### 3.1 当前物理模块

项目当前包含两个自有模块：

| 模块 | 类型 | 当前职责 |
|---|---|---|
| `ActionDemo` | Runtime | 所有 Gameplay、角色、AI、输入、GAS、StateTree、组件、装备和动画通知 |
| `ActionDemoEditor` | Editor | Runtime Data 面板等编辑器扩展 |

`ActionDemo` 直接依赖：

- Enhanced Input；
- Gameplay Ability System；
- Gameplay Tasks；
- Gameplay Tags；
- StateTree；
- Gameplay StateTree；
- Motion Warping；
- AI Module。

当前 `Core`、`Character`、`Components`、`AbilitySystem`、`Tree`、`Game`、`AI` 等是源码目录，不是 Unreal Build Tool 可以验证的模块边界。

### 3.2 当前资产事实

UE 资产注册表和对象属性检查确认：

- 当前加载关卡为 `/Game/ActionDemo/Map/DevelopMap_1`；
- 玩家存在 BaseMan 和 Feixue 两套角色内容；
- 飞雪角色蓝图最终继承 `AADPlayerCharacter`；
- 飞雪控制器蓝图继承 `AADPlayerController`；
- 敌人角色和 AIController 蓝图分别继承对应 C++ 类；
- 已检查的角色、控制器和 Ability EventGraph 没有额外业务节点；
- 主要业务真实位于 C++、StateTree 和数据资产中；
- 玩家和敌人均存在实际 StateTree 资产；
- Wiki 中记录的 `MCP_CombatTestArena` 当前未出现在资产注册表中，只保留了相关材质目录。

### 3.3 当前 StateTree 结构

玩家飞雪 StateTree：

```text
Root
├─ Dead
├─ bHit
├─ Idle
├─ Dodge
└─ Combat
   ├─ CommonStyleIdle
   │  └─ ...攻击派生状态
   └─ BurstStyleIdle
      └─ ...爆发派生状态
```

敌人 StateTree：

```text
Root
├─ bIsDead
├─ HitReact
├─ NoTarget
└─ Combat
   ├─ Chase
   ├─ Busy
   └─ Attack
```

敌人 `Chase` 使用 `ADStateTreeTask_MoveToEnemyTarget`，`Attack` 使用 `ADStateTreeTask_PlayCombatAbility`。玩家 StateTree 使用自有 GameplayTag 条件和具体 Ability 类选择动作。

### 3.4 当前配置偏差

当前飞雪输入资产中：

- Dodge 实际配置为 `BufferedStateTree`；
- LockTarget 配置为 `DirectAbility`；
- LightAttack 配置为 `BufferedStateTree`；
- Skill 配置为 `DirectAbility`，触发事件为 `Triggered`；
- Skill 对应的 `GA_CommonSkill` 未出现在当前启动 Ability 列表中；
- 飞雪直接复用 BaseMan 的 Dodge 和 LockTarget Ability；
- 敌人配置直接引用 BaseMan 的玩家轻攻击 Ability。

这些事实表明资产依赖已经开始跨越角色包边界，并且缺少自动一致性校验。

## 4. 当前总体架构

```mermaid
flowchart LR
    subgraph PlayerInput["玩家输入"]
        EI["Enhanced Input"]
        IC["ADInputConfigData"]
        PC["AADPlayerController"]
        IQ["AbilityQueueComponent"]
    end

    subgraph Decision["决策层"]
        PST["玩家 StateTree"]
        EST["敌人 StateTree"]
        PER["AI Perception"]
        AIC["AADEnemyAIController"]
    end

    subgraph Execution["动作执行"]
        ASC["ADAbilitySystemComponent"]
        GA["Gameplay Ability"]
        DATA["CombatActionData"]
        COMBAT["CombatComponent"]
    end

    subgraph Timing["动画时机"]
        MONTAGE["Montage"]
        COMBO["Combo Window Notify"]
        CANCEL["Action Cancel Window Notify"]
        HITN["Hit Detection Notify"]
        FINISH["Attack Finished Notify"]
    end

    subgraph Resolution["命中与结算"]
        HD["HitDetectionComponent"]
        HITDATA["FADCombatHitEventData"]
        RH["ReceiveHit Ability"]
        GE["Damage GameplayEffect"]
        EXEC["Damage ExecutionCalculation"]
        ATTR["AttributeSet"]
        DEATH["CharacterBase Death"]
    end

    EI --> PC
    IC --> PC
    PC -->|"BufferedStateTree"| IQ
    IQ --> PST
    PC -->|"DirectAbility"| ASC
    PST -->|"PlayCombatAbility Task"| ASC

    PER --> AIC
    AIC --> EST
    EST -->|"Move / PlayAbility Task"| ASC

    ASC --> GA
    DATA --> GA
    GA --> COMBAT
    GA --> MONTAGE
    MONTAGE --> COMBO
    MONTAGE --> CANCEL
    MONTAGE --> HITN
    MONTAGE --> FINISH

    COMBO --> COMBAT
    CANCEL --> COMBAT
    HITN --> HD
    FINISH --> GA
    HD --> HITDATA
    HITDATA --> COMBAT
    COMBAT -->|"Event.Hit.Confirm"| RH
    RH --> GE
    GE --> EXEC
    EXEC --> ATTR
    ATTR -->|"Health <= 0"| DEATH
```

## 5. 当前核心运行链

### 5.1 玩家输入链

```text
InputAction
  → PlayerController 查找 InputBinding
  → 按 DispatchMode 分流
      ├─ BufferedStateTree
      │    → AbilityQueue 缓冲 InputTag
      │    → StateTree Event
      │    → StateTree 选择状态
      │    → PlayCombatAbility Task 消费输入
      │    → ASC 激活具体 AbilityClass
      └─ DirectAbility
           → ASC 按 InputTag 查找已授予 Ability
           → 取消规则检查
           → 激活或按配置重新缓冲
```

优点：支持连段预输入和即时技能两类交互。

问题：两条路径具有不同的消费、失败、重试和取消语义；StateTree 又直接保存具体 AbilityClass，使输入意图和执行类绑定过紧。

### 5.2 敌人 AI 链

```text
AI Perception
  → EnemyAIController 维护 CombatTarget
  → TargetingComponent 同步目标事实
  → Enemy StateTree Evaluator 读取目标/距离/受击/死亡事实
  → Chase 或 Attack
  → StateTree Task 移动或激活具体 Ability
```

优点：感知、目标事实、宏观决策和动作执行已经初步分离。

问题：AIController 每帧验证目标，StateTree Task 直接依赖具体 Character、ASC、CombatComponent 和 AbilityClass；敌人攻击资产目前还直接引用玩家 Ability。

### 5.3 攻击生命周期

```text
Ability Activate
  → CommitAbility
  → 更新 Motion Warping Target
  → CombatComponent 登记 ActionTag + Serial
  → 创建 WaitGameplayEvent(Event.Attack.Finished)
  → 播放 Montage
  → Animation Notify 发送完成事件
  → Ability 校验事件来源 Montage
  → EndAbility
  → CombatComponent 按 ActionTag + Serial 结束动作
```

动作 Serial 是当前架构中最重要的稳定机制之一，应当保留并提升为正式的 `ActionContext`。

### 5.4 取消与连段链

当前动作的 `CombatActionData.CancelRules` 描述：

- 允许的 InputTag；
- 允许的目标 AbilityTag；
- 允许的目标 AbilityClass；
- 是否需要窗口；
- 需要的窗口标签；
- 动作时间范围；
- 高优先级是否绕过窗口；
- Montage 淡出覆盖值。

ASC 激活新 Ability 前调用 `CombatComponent::EvaluateCancelRequest()`。通过后先取消旧攻击，再激活目标 Ability。

该模型可保留，但取消规则解析不应长期留在 `CombatComponent`，应迁移为无状态、可单元测试的 `ActionTransitionResolver`。

### 5.5 命中与伤害链

```text
Hit Detection Notify Begin
  → HitDetectionComponent 开启 Sweep
  → Socket/Weapon Trace
  → 同窗口目标去重
  → 构造 FADCombatHitEventData
  → CombatComponent 补全 ActionData 的 DamageEffect/Scale
  → 完美闪避优先判断
  → 广播命中表现事件
  → 向目标发送 Event.Hit.Confirm
  → ReceiveHit Ability
  → 目标侧应用伤害 GE
  → ExecutionCalculation: AttackPower * Scale - Defense
  → Health 变化
  → 受击反应或死亡
```

优点：检测、标准命中数据和属性结算已经分层。

问题：伤害 GE 的应用、实际伤害回传、硬直选择、攻击取消、停止移动和 Montage 都集中在 ReceiveHit Ability。

## 6. 当前逻辑依赖关系

```mermaid
flowchart LR
    CORE["Core / Tags"]
    CHAR["Character"]
    COMP["Components"]
    ABILITY["AbilitySystem"]
    TREE["StateTree"]
    GAME["Game / Input"]
    AI["AI"]
    ANIM["Animation Notifies"]
    EQUIP["Equipment"]

    GAME --> CHAR
    GAME --> ABILITY
    GAME --> COMP

    TREE --> CHAR
    TREE --> ABILITY
    TREE --> COMP
    TREE --> AI

    AI --> CHAR
    AI --> COMP
    CHAR --> AI

    CHAR --> ABILITY
    CHAR --> COMP
    ABILITY --> CHAR
    ABILITY --> COMP
    COMP --> CHAR
    COMP --> ABILITY

    COMP --> EQUIP
    EQUIP --> CHAR

    ANIM --> CHAR
    ANIM --> COMP

    CORE --> CHAR
    CORE --> ABILITY
    CORE --> COMP
```

需要优先消除的循环：

1. `Character ↔ AbilitySystem`；
2. `Character ↔ Components`；
3. `AbilitySystem ↔ Components`；
4. `Character ↔ AI`。

消除循环不等于立即拆 Unreal 模块。第一阶段应通过公共结构体、接口和请求对象先让源码依赖单向化。

## 7. 架构问题与扩展风险

### 7.1 P0：角色资产依赖串线

当前飞雪依赖 BaseMan 的 Dodge/Lock Ability，敌人依赖 BaseMan 的玩家攻击 Ability。这会导致：

- 一个角色包无法独立迁移或删除；
- 修改通用动作时无法判断影响范围；
- 敌人行为被玩家资产目录控制；
- Cook、Asset Audit 和按角色分包困难；
- 新角色往往通过复制旧目录继续累积引用。

目标：通用动作进入共享 AbilitySet；角色专属动作只存在于角色包内部；敌人不得依赖 `/Character/Player/...` 下的具体内容。

### 7.2 P0：输入配置与 Ability 授予可能不一致

InputConfig 同时保存输入绑定和启动 Ability，但没有校验“每个 DirectAbility InputTag 是否存在可激活 Ability”。当前 Skill 已出现该风险。

目标：CharacterDefinition 聚合 InputConfig 和 AbilitySet，并在编辑器保存/验证时检查完整闭环。

### 7.3 P1：CombatComponent 职责过多

当前 CombatComponent 同时承担：

- Action Context；
- 窗口计数；
- CancelRule 解析；
- Montage 残留清理；
- 命中数据补全；
- 命中广播；
- 完美闪避；
- GameplayEvent 发送。

继续加入弹刀、处决、霸体、空战、Boss 阶段后，它会成为修改热点和测试瓶颈。

目标拆分：

- `ActionStateComponent`：只持有当前动作事实、Serial 和 Phase；
- `ActionTransitionResolver`：纯规则解析；
- `CombatEventRouter`：命中、闪避、格挡等事件路由；
- `MontagePresentationAdapter`：只负责残留表现清理；
- `HitQueryComponent`：只负责空间查询与窗口去重。

### 7.4 P1：ReceiveHit Ability 混合伤害与反应

未来一次命中可能产生以下不同结果：

- 伤害但无硬直；
- 护盾吸收；
- 格挡；
- 完美闪避；
- 弹刀；
- 普通受击；
- 击退；
- 击飞；
- 浮空；
- 倒地；
- 死亡。

这些结果不应由一个 ReceiveHit Ability 内部的布尔条件不断扩展。

目标：先进行 `DamageResolution`，得到标准结果，再由 `ReactionResolver` 选择具体 Reaction Ability。

### 7.5 P1：StateTree 保存具体 AbilityClass

具体类引用使 StateTree 同时成为决策图和角色动作表。后果包括：

- 每个角色需要复制 StateTree；
- 通用战斗状态无法复用；
- 替换 Ability 会修改决策资产；
- StateTree 资产形成跨角色硬引用。

目标：StateTree 产生 `FADActionRequest`，只描述 `ActionTag/Slot/Variant/Target`；`ActionResolver` 根据当前 CharacterDefinition/AbilitySet 映射到 Ability。

### 7.6 P1：Notify 是关键业务时机唯一来源

动画时机应当保留，但必须提供资产验证。当前缺少 Attack Finished Notify 时 Ability 会保持活跃，这对保证动作所有权是合理的失败策略，却对内容生产非常脆弱。

目标：

- Notify 继续发出 Phase Event；
- Event 必须携带或解析当前 Action Serial；
- Asset Validator 检查必需 Notify；
- 自动化测试验证迟到 Notify 不污染新动作；
- 开发构建提供超时诊断，但不静默改变正式逻辑。

### 7.7 P2：角色基类默认装配全部组件

所有角色都拥有输入缓冲、目标、命中、武器和 Motion Warping。未来召唤物、远程炮台、Boss 部位或不可锁定单位会携带无关组件。

目标：保留最小战斗实体基类，通过 Character Feature/Definition 决定可选组件或功能集。

### 7.8 P2：初始化入口不统一

玩家由 PlayerController 授予启动 Ability/GE，敌人由 EnemyCharacter 授予。切换 Pawn、重生、AI 接管和联机 Possession 时容易出现生命周期差异。

目标：由统一 `CharacterInitializationComponent` 或 `AbilitySet` 授予/回收接口处理，Controller 只负责本地输入和控制语义。

### 7.9 P2：自动化和资产校验不足

当前未发现 Gameplay 自动化测试或 Functional Test 闭环。没有测试时，模块拆分会把运行时错误推迟到手动 PIE。

目标：先建立纯规则测试和资产校验，再拆物理模块。

## 8. 目标架构原则

### 8.1 单向职责

目标数据流应为：

```text
Intent Source
  → Action Request
  → Decision / Resolution
  → GAS Execution
  → Combat Result
  → Reaction
  → Presentation
```

任何表现系统不得反向拥有业务状态；任何 StateTree Task 不应直接编排伤害、Montage 和组件清理。

### 8.2 请求与结果显式化

系统之间优先传递值类型：

- `FADActionRequest`；
- `FADActionContext`；
- `FADActionPhaseEvent`；
- `FADHitQueryResult`；
- `FADDamageRequest`；
- `FADDamageResult`；
- `FADReactionRequest`；
- `FADReactionResult`。

不要让下游系统反查多个组件来猜测本次事件的上下文。

### 8.3 事实只有一个所有者

建议的事实所有权：

| 事实 | 唯一所有者 |
|---|---|
| 当前动作、Serial、Phase | ActionStateComponent |
| 当前锁定目标 | TargetingComponent |
| 当前输入缓冲 | ActionBufferComponent |
| Health/Attack/Defense/Toughness | AttributeSet |
| 死亡业务状态 | GAS `State.Dead`，Character 缓存只作派生视图 |
| AI 感知目标 | AIController/Targeting 的明确同步策略 |
| 角色启动能力 | CharacterDefinition + AbilitySet |

### 8.4 决策与执行分离

- StateTree 回答“当前想做什么”；
- ActionResolver 回答“这个角色用哪个 Ability 执行”；
- Ability 回答“动作如何执行”；
- DamageResolver 回答“本次命中造成什么数值结果”；
- ReactionResolver 回答“目标如何反应”；
- Presentation 回答“画面和声音如何表现”。

## 9. 推荐目标运行时架构

```mermaid
flowchart LR
    subgraph Sources["意图来源"]
        PLAYER["Player Input"]
        AIST["AI StateTree"]
        SCRIPT["Scripted / Sequencer / Interaction"]
    end

    subgraph Intent["统一动作意图层"]
        ROUTER["Combat Intent Router"]
        BUFFER["Action Buffer"]
        REQUEST["FADActionRequest"]
    end

    subgraph Resolve["动作解析层"]
        AR["Action Resolver"]
        TR["Action Transition Resolver"]
        DEF["CharacterDefinition / AbilitySet"]
    end

    subgraph Execute["GAS 执行层"]
        ASC["AbilitySystemComponent"]
        ABILITY["Gameplay Ability"]
        STATE["ActionStateComponent"]
        PHASE["FADActionPhaseEvent"]
    end

    subgraph Combat["战斗结算层"]
        QUERY["Hit Query"]
        DREQ["FADDamageRequest"]
        DAMAGE["Damage Resolver / GE"]
        DRESULT["FADDamageResult"]
        REACT["Reaction Resolver"]
        RABILITY["Reaction Ability"]
    end

    subgraph View["表现层"]
        ANIM["Animation / Notify Adapter"]
        CUE["GameplayCue / VFX / Audio"]
        CAMERA["Camera / Hit Stop / Shake"]
        UI["UI"]
    end

    PLAYER --> ROUTER
    AIST --> ROUTER
    SCRIPT --> ROUTER
    ROUTER --> BUFFER
    BUFFER --> REQUEST
    REQUEST --> AR
    DEF --> AR
    AR --> TR
    TR --> ASC
    ASC --> ABILITY
    ABILITY --> STATE
    ABILITY --> PHASE

    PHASE --> QUERY
    QUERY --> DREQ
    DREQ --> DAMAGE
    DAMAGE --> DRESULT
    DRESULT --> REACT
    REACT --> RABILITY

    PHASE --> ANIM
    PHASE --> CUE
    DRESULT --> CUE
    DRESULT --> CAMERA
    DRESULT --> UI
    RABILITY --> ANIM
```

## 10. 目标数据模型

### 10.1 CharacterDefinition

建议新增统一角色定义资产，作为一个角色运行时装配的唯一入口。

```text
UADCharacterDefinition
├─ CharacterId / CharacterTags
├─ AttributeSetClass
├─ StartupAttributeEffects
├─ AbilitySets
├─ InputConfig（玩家可选）
├─ StateTree（玩家或 AI 可选）
├─ EquipmentDefinition
├─ TargetingProfile
├─ ReactionProfile
├─ MovementProfile
└─ PresentationDefinition
```

要求：

- 玩家和敌人使用同一初始化协议；
- Controller 不再拥有角色 Ability 授予职责；
- 角色专属资产只从 CharacterDefinition 向下引用；
- CharacterDefinition 不被角色内部动作反向引用；
- 支持编辑器验证完整依赖闭包。

### 10.2 AbilitySet

AbilitySet 表达可复用能力包：

```text
UADAbilitySet
├─ GrantedAbilities
├─ GrantedEffects
├─ GrantedAttributeSets（如需要）
└─ ActionMappings: ActionTag → AbilityClass
```

推荐的内容层次：

```text
Shared/CoreCombatAbilitySet
Shared/PlayerTraversalAbilitySet
Shared/EnemyReactionAbilitySet
Characters/Feixue/FeixueAbilitySet
Enemies/CommonMelee/CommonMeleeAbilitySet
```

敌人不得复用玩家目录下的具体攻击 Ability；若逻辑确实相同，应提升为 Shared Ability 或共享 C++ Ability + 各自 ActionData。

### 10.3 ActionRequest

建议的请求信息：

```text
FADActionRequest
├─ ActionTag
├─ SourceInputTag
├─ TargetActor
├─ OptionalVariantTag
├─ Priority
├─ RequestTime
├─ bAllowBuffer
└─ Source（Player / AI / Script）
```

StateTree 不再引用具体 AbilityClass，只发送 ActionTag。

### 10.4 ActionContext

将现有 Serial 机制正式化：

```text
FADActionContext
├─ ActionTag
├─ ActionSerial
├─ AbilitySpecHandle
├─ AbilityClass
├─ ActionData
├─ StartTime
├─ SourceInputTag
├─ TargetActor
└─ CurrentPhase
```

所有来自 Notify、异步 Task、命中、Motion Warping 和表现回调的事件必须能够关联该 Context，或在接收时验证当前 Serial。

### 10.5 DamageRequest 与 DamageResult

```text
FADDamageRequest
├─ SourceActor / SourceASC
├─ TargetActor / TargetASC
├─ ActionContextId
├─ HitResult
├─ DamageEffectClass
├─ DamageScale
├─ DamageTypeTags
└─ ContextTags

FADDamageResult
├─ RawDamage
├─ MitigatedDamage
├─ AppliedDamage
├─ bBlocked
├─ bParried
├─ bInvulnerable
├─ bShieldBroken
├─ bToughnessBroken
├─ bKillingBlow
└─ RecommendedReactionTag
```

ReactionResolver 只消费 DamageResult，不重新计算伤害。

### 10.6 ReactionProfile

ReactionProfile 将目标类型、韧性和命中类型映射为反应：

```text
UADReactionProfile
├─ DefaultHitReact
├─ HeavyHitReact
├─ LaunchReaction
├─ KnockbackReaction
├─ KnockdownReaction
├─ ParryReaction
├─ GuardBreakReaction
└─ DeathReaction
```

这样可以避免在 ReceiveHit Ability 内继续增加布尔开关。

## 11. 推荐物理模块架构

物理拆分的最终目标如下，但应在内部依赖单向化之后实施。

```mermaid
flowchart TD
    CORE["ADCore"]
    COMBAT["ADCombatCore"]
    ABILITY["ADAbilityRuntime"]
    GAMEPLAY["ADGameplayRuntime"]
    INPUT["ADInputRuntime"]
    AI["ADAIRuntime"]
    VIEW["ADPresentationRuntime"]
    GAME["ActionDemo"]
    EDITOR["ActionDemoEditor"]

    COMBAT --> CORE
    ABILITY --> COMBAT
    GAMEPLAY --> ABILITY
    GAMEPLAY --> COMBAT
    INPUT --> COMBAT
    AI --> COMBAT
    VIEW --> COMBAT
    GAME --> GAMEPLAY
    GAME --> INPUT
    GAME --> AI
    GAME --> VIEW
    EDITOR --> GAME
```

### 11.1 ADCore

允许包含：

- Native GameplayTags；
- 日志类别；
- 不依赖 Gameplay 实体的公共值类型；
- 通用 ID、枚举和轻量接口。

禁止包含：

- Character；
- ASC；
- Montage；
- StateTree Task；
- 具体角色资产。

### 11.2 ADCombatCore

允许包含：

- ActionRequest/Context/Phase；
- Hit/Damage/Reaction 请求和结果；
- Cancel/Transition 纯规则；
- 战斗查询接口；
- 与具体角色类无关的 DataAsset 基类。

此模块不应依赖 Character 或具体 Ability 类。

### 11.3 ADAbilityRuntime

允许包含：

- 自定义 ASC；
- AttributeSet；
- Gameplay Ability 基类；
- GameplayEffect；
- ExecutionCalculation；
- AbilitySet 授予逻辑；
- GAS 与 CombatCore 契约之间的适配。

### 11.4 ADGameplayRuntime

允许包含：

- Character 装配；
- CharacterDefinition；
- Targeting；
- Weapon/Equipment；
- Hit Query；
- Motion Warping 适配；
- 角色初始化组件。

### 11.5 ADInputRuntime

允许包含：

- Enhanced Input 配置；
- InputTag 转 ActionRequest；
- ActionBuffer；
- 本地玩家 MappingContext 生命周期。

不得授予角色 Ability 或属性。

### 11.6 ADAIRuntime

允许包含：

- AIController；
- Perception；
- AI Target Fact；
- StateTree Evaluator/Condition/Task；
- AI 意图到 ActionRequest 的适配。

StateTree Task 不应直接依赖具体角色蓝图类。

### 11.7 ADPresentationRuntime

允许包含：

- Anim Notify/NotifyState；
- GameplayCue；
- Hit Stop；
- Camera Shake；
- UI 消费接口；
- 动作 Phase 与动画事件适配。

表现层只能消费事实或发送带 Context 的时机事件，不得成为 Health、目标、死亡等业务事实的所有者。

## 12. 重构优先级

### 12.1 优先级定义

| 级别 | 含义 |
|---|---|
| P0 | 已存在配置错误或依赖串线，会直接阻碍当前功能和资产演进 |
| P1 | 短期仍可运行，但新战斗系统加入后成本会快速上升 |
| P2 | 生产化、多人化或内容规模扩大前需要处理 |
| P3 | 优化项，可在指标证明必要时实施 |

### 12.2 建议优先级总表

| 顺序 | 事项 | 级别 | 主要收益 | 风险 |
|---:|---|---|---|---|
| 1 | 修复跨角色 Ability 引用和 Skill 授予闭环 | P0 | 恢复资产边界与当前功能完整性 | 低 |
| 2 | 增加资产一致性 Validator | P0 | 防止同类错误再次出现 | 低 |
| 3 | 建立纯逻辑自动化测试基线 | P0/P1 | 为后续重构提供安全网 | 低 |
| 4 | 引入 AbilitySet 和统一角色初始化入口 | P1 | 消除玩家/敌人初始化分裂 | 中 |
| 5 | 引入 CharacterDefinition | P1 | 统一角色依赖闭包 | 中 |
| 6 | 将 StateTree 输出改为 ActionRequest | P1 | 决策资产与具体 Ability 解耦 | 中高 |
| 7 | 提取 ActionTransitionResolver | P1 | CancelRule 可测试、CombatComponent 减负 | 中 |
| 8 | 正式化 ActionContext/Phase Event | P1 | 支持复杂派生、异步安全和表现解耦 | 中 |
| 9 | 分离 DamageResolver 与 ReactionResolver | P1 | 为弹刀、霸体、空战和多反应铺路 | 中高 |
| 10 | 拆分 CombatComponent 剩余职责 | P2 | 降低修改热点 | 中 |
| 11 | 按依赖方向拆 Runtime 模块 | P2 | 编译期验证边界 | 高 |
| 12 | 联机复制和预测专项设计 | P2 | 支持多人 | 高，需独立立项 |

## 13. 分阶段迁移计划

### 阶段 0：冻结事实与建立验收基线

目标：在改变架构前，先确定哪些行为必须保持。

工作项：

1. 明确当前主验证角色是 Feixue 还是 BaseMan。
2. 明确敌人攻击是否仅临时借用玩家 Ability。
3. 确认 Skill 的预期激活方式、输入触发类型和取消规则。
4. 恢复或重新建立独立 Combat Test Map。
5. 记录当前可运行链路的视频、日志和属性变化。
6. 为以下场景定义验收步骤：
   - 三段轻攻击；
   - 连段预输入；
   - 闪避取消；
   - 完美闪避；
   - 锁敌切换；
   - 敌人追击与攻击；
   - 受击硬直；
   - 死亡清理。

退出条件：所有后续阶段都有明确的行为回归清单。

### 阶段 1：修复资产边界与校验

目标：不改变核心运行时设计，先消除当前内容依赖问题。

工作项：

1. 将通用 Dodge/Lock 能力提升至共享目录或 Shared AbilitySet。
2. 为敌人建立独立 CommonMelee Ability/ActionData，或提升真正共享的 C++ Ability 基类。
3. 补齐 Skill InputTag、授予、ActionData、取消规则和 StateTree/Direct 路径。
4. 增加 Editor Asset Validator：
   - InputBinding 对应 Ability 是否授予；
   - ActionData 是否配置 Montage；
   - 必需 Notify 是否存在；
   - CancelRule 是否至少有一个匹配字段；
   - RequiredWindowTag 是否有效；
   - MotionWarping Target 名是否一致；
   - 敌人资产是否引用玩家专属目录；
   - StateTree Action 是否存在映射。
5. 将资产审计接入命令行验证。

退出条件：

- Feixue 不再依赖 BaseMan 专属目录；
- Enemy 不再依赖 Player 专属攻击资产；
- Skill 输入闭环通过；
- Validator 能主动发现上述错误。

### 阶段 2：自动化测试与纯规则提取

目标：建立可重构安全网，并优先提取不依赖 UObject 世界状态的规则。

工作项：

1. 为 AbilityQueue 增加测试：过期、覆盖、消费、Direct/StateTree 来源。
2. 为 CancelRule 增加数据矩阵测试：
   - InputTag；
   - AbilityTag；
   - AbilityClass；
   - 时间范围；
   - 窗口；
   - 高优先级绕过。
3. 为 Action Serial 增加迟到回调测试。
4. 为 DamageExecution 增加边界测试。
5. 提取 `ActionTransitionResolver`，CombatComponent 只提供当前上下文和窗口快照。

退出条件：取消规则和 Action Serial 的核心行为不需要 PIE 即可验证。

### 阶段 3：统一角色定义与初始化

目标：让玩家和敌人使用同一个角色初始化协议。

工作项：

1. 引入 `AbilitySet`。
2. 引入统一 Ability 授予句柄，支持回收与重生。
3. 引入 `CharacterDefinition`。
4. PlayerController 移除 Ability/Attribute 授予职责。
5. EnemyCharacter 移除重复授予实现。
6. Character 初始化流程统一为：

```text
CharacterDefinition
  → 创建/确认 AttributeSet
  → InitAbilityActorInfo
  → Apply AbilitySets
  → Apply StartupEffects
  → 配置 StateTree/Input/Equipment/Reaction
  → Ready
```

7. 处理 Possess、UnPossess、Respawn 和 Pawn 切换的幂等性。

退出条件：玩家和敌人不再拥有两套启动 Ability 授予代码。

### 阶段 4：ActionRequest 与 StateTree 解耦

目标：StateTree 不再保存具体角色 AbilityClass。

工作项：

1. 定义 `FADActionRequest`。
2. ActionResolver 通过 AbilitySet 将 ActionTag 映射为 Ability。
3. Player Input 和 AI StateTree 都发送 ActionRequest。
4. 保留旧 PlayCombatAbility Task 作为迁移适配层。
5. 按 StateTree 分支逐步迁移，不一次性重做整棵树。
6. 迁移完成后移除具体 AbilityClass 绑定。

退出条件：同一 StateTree 可用于多个共享动作语义相同、Ability 实现不同的角色。

### 阶段 5：ActionContext 与动作阶段

目标：将当前 Serial 机制扩展为完整、显式的动作上下文。

工作项：

1. 引入 `FADActionContext`。
2. 定义标准 Phase：Started、Committed、Active、HitWindow、ComboWindow、CancelWindow、Recovery、Finished、Cancelled。
3. Notify 只发送 Phase Event。
4. Motion Warping、命中检测和表现事件都关联 Context。
5. 清理 CombatComponent 中 Montage 残留处理等表现职责。

退出条件：任何异步事件都能判断自己是否属于当前动作实例。

### 阶段 6：伤害与受击反应分离

目标：为弹刀、韧性、霸体、击飞、空战和 Boss 反应建立可组合管线。

工作项：

1. 定义 DamageRequest/Result。
2. 由 DamageResolver/GE 只负责数值和防御结果。
3. 引入 ReactionProfile 和 ReactionResolver。
4. 将当前 ReceiveHit Ability 拆为：
   - Damage Reception Adapter；
   - 普通 HitReact Ability；
   - Knockback/Launch/Down 等独立 Reaction Ability；
   - Death 入口。
5. 完美闪避、格挡、弹刀在 DamageResult 前后明确优先级。

建议顺序：

```text
Target Validity
  → Invulnerability
  → Perfect Dodge
  → Parry
  → Block / Shield
  → Damage Calculation
  → Toughness / Poise
  → Reaction Selection
  → Death Override
```

退出条件：增加一种新受击反应不需要修改基础伤害 Ability 的主流程。

### 阶段 7：物理模块拆分

目标：让 Unreal Build Tool 强制执行已经稳定的依赖方向。

前置条件：

- 阶段 2 测试稳定；
- 阶段 3 初始化统一；
- 阶段 4 不再由 StateTree 直接绑定具体角色 Ability；
- 主要双向 include 已消除。

拆分建议：

1. 先提取 ADCore；
2. 再提取 ADCombatCore；
3. 再拆 AbilityRuntime；
4. 最后拆 Input/AI/Presentation；
5. 每拆一个模块即执行全量编译、蓝图编译和资产验证。

不要在同一个提交中同时进行大规模类移动、资产重定向和运行逻辑修改。

## 14. 测试与验收体系

### 14.1 纯逻辑自动化测试

优先测试：

- CancelRule 匹配；
- ActionTransitionResolver；
- ActionBuffer；
- Action Serial；
- Damage Formula；
- ReactionResolver；
- CharacterDefinition 验证。

### 14.2 功能测试

建议建立稳定的 Combat Functional Test Map，至少包含：

- 固定出生点；
- 三个不同距离和角度的目标；
- NavMesh；
- 锁敌遮挡物；
- 闪避和取消测试标记；
- 空中状态测试平台；
- 可复位敌人；
- 属性和 Tag 调试 UI。

### 14.3 资产验证

建议 Validator 输出错误级别：

| 级别 | 示例 |
|---|---|
| Error | Direct Input 无已授予 Ability；攻击 Montage 缺少完成 Notify；敌人引用玩家专属 Ability |
| Warning | ActionData 无取消规则；Skill 使用 Triggered 但 Ability 不允许重复输入 |
| Info | Motion Warping 未配置；无命中窗口但动作标记为攻击 |

### 14.4 每阶段通用验收

1. `ActionDemoEditor Win64 Development` 编译通过。
2. `CompileAllBlueprints -ProjectOnly` 无加载失败和编译错误。
3. Asset Validator 无 Error。
4. 自动化测试通过。
5. Combat Test Map 关键场景通过。
6. UE 日志无新增 Gameplay Warning/Error。
7. 对应 Wiki 条目更新为真实状态。

## 15. 风险控制与回滚策略

### 15.1 避免大爆炸式重构

采用适配器迁移：

- 旧 StateTree Task 暂时转换为 ActionRequest；
- 旧 InputConfig 暂时由 CharacterDefinition 引用；
- 旧 ReceiveHit Ability 暂时作为 ReactionResolver 的默认反应；
- 旧 CombatComponent API 暂时委托到新 Resolver。

每个适配器都应标注移除条件，避免永久双轨。

### 15.2 资产移动风险

UE 资产移动必须通过编辑器或 AssetTools，保留 Redirector 并统一 Fix Up。避免直接在文件系统移动 `.uasset`。

### 15.3 StateTree 迁移风险

不要一次重做整棵玩家 StateTree。按分支迁移：

1. 普通攻击；
2. Dodge；
3. Skill；
4. Burst；
5. Air Combat。

每次只替换一个 ActionClass 引用为 ActionTag 请求。

### 15.4 GAS 生命周期风险

统一初始化时必须验证：

- ActorInfo 初始化次数；
- AttributeSet 是否重复创建；
- Ability 是否重复授予；
- Startup GE 是否重复应用；
- 重生后旧 AbilitySpec 是否残留；
- Controller 更换后 SourceObject 是否正确。

### 15.5 联机范围控制

当前架构可视为单机 Demo 基线。若决定支持多人，应单独立项设计：

- ASC Owner/Avatar 放置；
- ReplicationMode；
- 属性 RepNotify；
- Ability Prediction；
- Target 与 ActionContext 复制；
- 服务端权威命中；
- 客户端预测表现和回滚。

不要在未确认多人目标前让当前重构同时承担完整网络预测。

## 16. 建议的架构决策

建议确认以下决策：

1. 保留 GAS 作为动作执行与属性结算核心。
2. 保留 StateTree 作为玩家/AI 宏观决策工具。
3. StateTree 不再直接拥有具体角色 AbilityClass。
4. 现有 Action Serial 升级为正式 ActionContext。
5. CharacterDefinition 成为角色装配唯一入口。
6. AbilitySet 成为 Ability/GE 授予唯一数据源。
7. InputConfig 只描述输入，不再承担角色能力定义。
8. Damage 与 Reaction 分离。
9. 动画 Notify 继续提供时机，但必须经过 Context 校验和资产验证。
10. 先测试和职责收敛，再拆物理模块。

## 17. 暂不建议实施的事项

在当前阶段不建议：

- 推翻 GAS 自建完整技能系统；
- 用 StateTree 直接实现伤害和 Montage 细节；
- 为每个角色复制一套 C++ 组件；
- 在没有测试时一次性拆成大量模块；
- 为解决当前资产串线立即引入完整 GameFeature 插件体系；
- 在需求未确认时同时加入完整多人预测；
- 用更多 Loose GameplayTag 掩盖重复事实所有权。

## 18. 预期重构结果

完成目标架构后，应达到以下效果：

- 新角色通过一个 CharacterDefinition 和若干 AbilitySet 完成装配；
- 新敌人不依赖任何玩家专属目录；
- 同一 StateTree 可以驱动多个动作实现不同的角色；
- 新技能只需要新增 ActionData、Ability 和 Action 映射，不修改 PlayerController；
- 新受击反应不需要修改伤害主流程；
- CancelRule、Damage、Reaction 和 Action Serial 可以独立自动化测试；
- 动画漏配在资产保存或 CI 阶段被发现；
- CombatComponent 不再是所有战斗规则的聚合点；
- Runtime 模块依赖呈单向关系；
- 空中连段、弹刀、韧性、Boss 阶段和复杂技能演出有明确扩展位置。

## 19. 最终建议

当前项目不需要架构重写，需要的是一次有顺序的职责收敛：

1. **先处理 P0 资产串线和 Skill 闭环。**
2. **立即补 Validator 和纯规则测试。**
3. **用 AbilitySet + CharacterDefinition 统一角色装配。**
4. **让 Player/AI 统一产生 ActionRequest。**
5. **将 Serial 提升为 ActionContext。**
6. **分离 Damage 与 Reaction。**
7. **最后才拆 Unreal Runtime 模块。**

这个顺序可以最大程度保留当前已经工作的 GAS、StateTree、Notify 和组件资产，同时逐步消除真正阻碍扩展的依赖关系。
