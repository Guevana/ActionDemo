# 路线图

本文件是未完成工作和实施状态的唯一计划入口。当前已经能够验证的能力见 [reference/capabilities.md](../reference/capabilities.md)；完成的阶段从本文件删除，历史由 Git 保存。

## 近期工作

| 事项 | 状态 | 完成条件 |
|---|---|---|
| 闪避与极限闪避内容配置、表现验收 | 资产待配 | Feixue 资产配置完成并通过 PIE 回归 |
| Skill 输入闭环表现验收 | 待验证 | `IA_Skill → Input.Skill → GA_CommonSkill → DA_Feixue_CommonSkill` 在 PIE 中通过 |
| 资产校验器故意注错验收 | 待验证 | 为每类 Error/Warning 注入样例并确认规则命中 |
| 伤害公式边界自动化测试 | 计划中 | 覆盖公式、最低伤害及无效输入边界 |
| DirectAbility 授予闭环校验 | 计划中 | 输入绑定缺少已授予 Ability 时 DataValidation 报 Error |
| 已泄露 Android FileServer SecurityToken 处置 | 计划中 | 两个仓库历史中的令牌完成作废和重新生成 |

## 架构收敛顺序

1. R6：AbilitySet + CharacterDefinition，统一角色装配。
2. R7：取消解析无状态化、StateTree 快照化、命中与状态写入口收口。
3. R8：显式 DamageRequest/Result，伤害接收与反应选择分离。
4. R9：依赖方向稳定后再评估物理模块拆分。

详细范围和验收条件见 [refactoring-plan.md](refactoring-plan.md)。

## 范围外

弹刀、空中连段、处决、Boss 阶段、完整数值成长以及联机复制与预测需要单独立项，不混入当前重构阶段。
