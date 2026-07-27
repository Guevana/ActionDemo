# GameplayTag 表

> 类型：Reference。**事实源是 `Source/ActionDemo/Core/Tags/ADGameplayTags.h/.cpp`**，全部标签为 Native 声明；`Config/DefaultGameplayTags.ini` 只含引擎设置，无标签定义、无重定向。
> 维护规则：增删核心标签 = 同一提交内改 `ADGameplayTags.*` + 本表。核对方式：`grep UE_DECLARE ADGameplayTags.h` 与本表逐行对照。
> 最后核对：2026-07-26

## 状态与窗口

| Tag | 用途 | 写入方 |
|---|---|---|
| `State.Dead` | 死亡 | CharacterStateTagComponent（死亡入口） |
| `State.InAir` / `State.OnGround` | 移动状态互斥对 | CharacterStateTagComponent（MovementMode 同步） |
| `State.Idle` / `State.Combat` / `State.Combat.CommonStyle` / `State.Combat.BurstStyle` | StateTree 宏观层级（C++ 未引用，供 StateTree 资产条件用） | StateTree 资产 |
| `State.Dodge.Perfect` | 极限闪避判定窗口 | Dodge Ability |
| `State.Hit.React` | 受击硬直 | ReceiveHit Ability |
| `Status.Invincible` | 无敌帧 | Dodge Ability |
| `Window.Combo` | 连段衔接窗口 | CombatComponent（由 AD Combo Window 通知驱动） |
| `Window.Cancel.Action` | 动作取消窗口 | CombatComponent（由 AD Action Cancel Window 通知驱动） |

## 动作身份（资产侧 AbilityTag 使用）

| Tag | 用途 |
|---|---|
| `Ability.CommonAttack.1/2/3` | 常规普攻三段 |
| `Ability.Enemy.CommonAttack.1` | 通用近战敌人第一段攻击；与玩家动作身份隔离 |
| `Ability.BurstAttack.1-5`、`Ability.BurstAirAttack.1-3`、`Ability.BurstSpAttack.1-3` | 爆发/空中/特殊攻击段（**占位**，系统未接入） |
| `Ability.CommonSkill`、`Ability.BurstSkill.1/2` | 技能段（**占位**，Skill 闭环未接入） |
| `Ability.Dodge` / `Ability.LockTarget` / `Ability.Hit.React` | 闪避 / 锁敌 / 受击 |

## 输入、事件与数据

| Tag | 用途 |
|---|---|
| `Input.Attack.Light` / `Input.Dodge` / `Input.LockTarget` | 按键语义 |
| `Input.Skill` | 技能输入（等待 Skill 闭环接入） |
| `Event.Attack.Finished` | 攻击完成通知事件 |
| `Event.Hit.Confirm` | 命中确认事件 |
| `Event.Defense.PerfectDodge` | 极限闪避成功事件 |
| `Event.Target.Locked` / `Event.Target.Unlocked` | **删除候选**：目标变更实际走组件委托，C++ 未使用 |
| `Data.DamageScale` | 动作伤害系数 SetByCaller |

## 已知遗留（待编辑器阶段清理）

以下**已删除的旧标签**仍序列化在资产里（失效数据，`CompileAllBlueprints` 会报 Invalid GameplayTag 警告），迁移清单见 [plans/r2-editor-asset-checklist.md](../plans/r2-editor-asset-checklist.md) §8：

- `Ability.Attack.Light.01` → `GA_Enemy_NormalAttack`、`GA_Player_LightAttack_1`
- `Input.Target.Lock` → `DA_BaseManConfig`（BaseMan 锁敌绑定当前为死配置）
