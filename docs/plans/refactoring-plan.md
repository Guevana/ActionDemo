# R6–R9 架构收敛计划

本文只保留尚未执行的架构工作。R0–R5 的审计与执行历史可从 Git 查看；当前进度由 [roadmap.md](roadmap.md) 维护。

## 前置安全网

进入 R6 前先完成 roadmap 中与 R5 有关的三项缺口：资产校验器故意注错、伤害公式边界测试、DirectAbility 授予闭环校验。每个阶段独立提交并执行 [完整验收](../guides/build-and-verify.md)。

## R6：角色装配统一

目标：玩家与敌人使用相同的初始化协议和可回收授予模型。

工作项：

1. 引入 `UADAbilitySet`，保存 Ability/GE 与动作映射，授予时返回可回收句柄。
2. 引入 `UADCharacterDefinition`，集中角色配置、AbilitySet、启动 GE、StateTree、输入和武器配置。
3. 统一初始化顺序：创建属性集 → 初始化 ActorInfo → 应用 AbilitySet → 应用启动 GE → 配置 StateTree/输入/武器 → Ready。
4. 删除玩家与敌人之间重复的授予管线。
5. 明确 Possess、UnPossess 与重生的幂等性。

验收：新建测试角色只需 Definition 与复用 AbilitySet；玩家和敌人各只剩一条授予路径；完整验证通过。

## R7：决策与执行解耦

目标：StateTree 只产生意图，规则解析和事实写入拥有单一入口。

工作项：

1. 将取消规则解析抽成无状态函数：输入当前动作快照与取消请求，输出允许/拒绝及淡出参数。
2. StateTree 条件和任务只读取 CombatSnapshot/EnemyCombatSnapshot。
3. `PlayCombatAbility` 不直接承担输入缓冲所有权；输入消费移到解析/执行边界。
4. 命中确认收敛为标准命中数据的单一通道。
5. 稳定状态标签统一经 CharacterStateTagComponent 写入。

验收：项目中没有对 CombatComponent 公共运行态字段的直接读取；StateTree 不直接修改战斗事实；取消规则测试复用同一解析器。

## R8：伤害与反应分离

目标：取消 Health 前后差值推断，把伤害结果作为显式数据传递。

工作项：

1. 定义 `FADDamageRequest` 与 `FADDamageResult`。
2. 执行计算输出实际伤害结果。
3. ReceiveHit 拆分为伤害接收、反应选择和具体 Reaction Ability。
4. 攻击方通过 DamageResult 事件获得结果。
5. 完美闪避进入防御判定链。

验收：新增一种受击反应只需新增 Reaction Ability 与映射，不修改伤害主流程；公式边界和结果传递有自动化覆盖。

## R9：物理模块拆分评估

前提：R6–R8 完成、测试稳定、源码 include 已形成单向依赖。

目标依赖方向：

```text
ADCore ← ADCombatCore ← ADAbilityRuntime ← ActionDemo
```

拆分同时处理 Public/Private 目录与 Build.cs 依赖；每拆一个模块执行完整编译、蓝图编译、测试和资产校验。若依赖仍有双向关系，保留组件化单体，不为目录整洁提前拆模块。

## 阶段红线

- 资产移动、类重定向和运行逻辑修改不在同一提交发生。
- StateTree 迁移按一条动作链逐步替换。
- 角色装配变更逐项核对 ActorInfo、AttributeSet、Ability、GE 与重生清理。
- 联机复制与预测不在本计划范围内。
