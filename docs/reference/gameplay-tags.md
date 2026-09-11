# GameplayTag 表

事实源是 `Source/ActionDemo/Core/Tags/ADGameplayTags.h` 与 `ADGameplayTags.cpp`。核心标签全部使用 Native 声明；增删标签必须同步本表，并通过文档契约检查。

<!-- contract:gameplay-tags:start -->
## 状态、窗口与标记

| Tag | 用途 | 写入方 |
|---|---|---|
| `State.Dead` | 死亡事实 | CharacterStateTagComponent |
| `State.Idle` | StateTree 宏观空闲状态 | StateTree 资产 |
| `State.Combat` | StateTree 宏观战斗状态 | StateTree 资产 |
| `State.InAir` | 空中移动状态 | CharacterStateTagComponent |
| `State.OnGround` | 地面移动状态 | CharacterStateTagComponent |
| `State.Combat.CommonStyle` | 当前常规形态事实（ASC 持续持有） | 形态切换 GA（GE 授予）/启动 GE（默认） |
| `State.Combat.BurstStyle` | 当前爆发形态事实（ASC 持续持有） | 形态切换 GA（GE 授予） |
| `State.Dodge.Perfect` | 完美闪避成功状态 | Dodge Ability |
| `State.Hit.React` | 敌人处于 Ground/Air 受击流程，或当前动作冻结 | EnemyHitReactionComponent |
| `State.Sprint` | 疾跑状态 | Sprint Ability |
| `Status.Invincible` | 无敌帧 | Dodge Ability |
| `Status.Mechanic.Feixue.CommonAttack3BonusReady` | CommonSkill 已开启下一次 CommonAttack_3 额外心念窗口 | `UADGameplayEffect_FeixueCommonAttack3BonusWindow` GrantedTag |
| `Status.Mechanic.Feixue.LiberationReady` | CommonAttack_4 已解锁一次 Liberation 切换攻击 | `UADGameplayEffect_FeixueLiberationReady` GrantedTag |
| `Window.Combo` | 连段衔接窗口 | CombatComponent |
| `Window.Cancel.Action` | 动作取消窗口 | CombatComponent |

## 动作身份

| Tag | 用途 |
|---|---|
| `Ability.CommonAttack.1` | 常规普攻第一段 |
| `Ability.CommonAttack.2` | 常规普攻第二段 |
| `Ability.CommonAttack.3` | 常规普攻第三段 |
| `Ability.CommonAttack.4` | 常规普攻第四段 |
| `Ability.CommonAirAttack` | 常规空中攻击 |
| `Ability.Enemy.CommonAttack.1` | 通用近战敌人第一段攻击 |
| `Ability.BurstAttack.1` | 爆发攻击第一段预留语义 |
| `Ability.BurstAttack.2` | 爆发攻击第二段预留语义 |
| `Ability.BurstAttack.3` | 爆发攻击第三段预留语义 |
| `Ability.BurstAttack.4` | 爆发攻击第四段预留语义 |
| `Ability.BurstAttack.5` | 爆发攻击第五段预留语义 |
| `Ability.BurstAttack.6` | 爆发攻击第六段（Pro 资产） |
| `Ability.BurstAttack.HoldParry` | 爆发按住弹刀攻击 |
| `Ability.BurstAirAttack.1` | 爆发空中攻击第一段预留语义 |
| `Ability.BurstAirAttack.2` | 爆发空中攻击第二段预留语义 |
| `Ability.BurstAirAttack.3` | 爆发空中攻击第三段预留语义 |
| `Ability.BurstSpAttack.1` | 爆发特殊攻击第一段预留语义 |
| `Ability.BurstSpAttack.2` | 爆发特殊攻击第二段预留语义 |
| `Ability.BurstSpAttack.3` | 爆发特殊攻击第三段预留语义 |
| `Ability.BurstAirSpAttack.1` | 爆发空中特殊攻击第一段预留语义 |
| `Ability.BurstAirSpAttack.2` | 爆发空中特殊攻击第二段预留语义 |
| `Ability.BurstAirSpAttack.3` | 爆发空中特殊攻击第三段预留语义 |
| `Ability.CommonSkill` | Feixue 通用技能 |
| `Ability.BurstSkill.1` | 爆发技能第一段预留语义 |
| `Ability.BurstSkill.2` | 爆发技能第二段预留语义 |
| `Ability.Dodge` | 闪避 Ability 身份 |
| `Ability.LockTarget` | 锁敌 Ability 身份 |
| `Ability.Jump` | 固定高度跳跃 Ability 身份 |
| `Ability.Sprint` | 疾跑 Ability 身份 |
| `Ability.StyleSwitch.EnterCommon` | 进入常规形态的切换攻击身份 |
| `Ability.StyleSwitch.EnterBurst` | 进入爆发形态的切换攻击身份 |
| `Ability.Enemy.Elite.Probe` | 强敌精英剑士试探斩 |
| `Ability.Enemy.Elite.Combo2` | 强敌精英剑士二连斩 |
| `Ability.Enemy.Elite.Combo3` | 强敌精英剑士三连斩 |
| `Ability.Enemy.Elite.Heavy` | 强敌精英剑士重斩（带霸体窗口） |
| `Ability.Enemy.Elite.Dash` | 强敌精英剑士突进斩（带霸体窗口） |

## Ability 资格失败原因

| Tag | 用途 |
|---|---|
| `Ability.ActivateFail.Requirement.Tag` | Ability 的 Tag 条件不满足时写入 `RelevantTags` 的资格失败原因 |
| `Ability.ActivateFail.Requirement.Attribute` | Ability 的 Attribute 条件不满足或 ASC 缺少该 Attribute 时写入的资格失败原因 |
| `Ability.ActivateFail.Requirement.Effect` | Ability 的 Required/Blocked Active GE 条件不满足时写入的资格失败原因 |

## 输入、事件与数据

| Tag | 用途 |
|---|---|
| `Data.DamageAmount` | ReceiveHit 已结算的明确伤害 SetByCaller |
| `Data.SprintSpeedBonus` | 疾跑加速数值 SetByCaller 键 |
| `Event.Defense.PerfectDodge` | 保留的事件标识；预测闪避不再等待或发送此事件 |
| `Event.Attack.Finished` | 攻击完成通知事件 |
| `Event.Dodge.Finished` | 闪避段完成并进入移动/站定衔接的通知事件 |
| `Event.Aerial.Descent` | 空中攻击段结束并进入锁定下坠尾段 |
| `Event.Hit.Confirm` | 命中确认事件 |
| `Event.Target.Locked` | 目标锁定事件预留语义 |
| `Event.Target.Unlocked` | 目标解锁事件预留语义 |
| `Input.Attack.Light` | 轻攻击输入语义 |
| `Input.Attack.Trigger` | 攻击派生触发输入语义 |
| `Input.StartSpAttack` | 特殊攻击起始输入语义 |
| `Input.Dodge` | 闪避输入语义 |
| `Input.Skill` | 技能输入语义 |
| `Input.LockTarget` | 锁敌输入语义 |
| `Input.Jump` | 固定高度跳跃输入语义 |
| `Input.Sprint` | 疾跑输入语义 |
| `Input.Liberation` | 解放输入语义 |
<!-- contract:gameplay-tags:end -->

标签是否拥有运行时消费者以源码和资产为准；未接入的预留语义由 [roadmap](../plans/roadmap.md) 决定是否进入具体功能范围。
