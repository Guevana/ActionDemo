# 路线图

本文件是未完成工作和实施状态的唯一计划入口。当前已经能够验证的能力见 [reference/capabilities.md](../reference/capabilities.md)；完成的阶段从本文件删除，历史由 Git 保存。

## 近期工作

| 事项 | 状态 | 完成条件 |
|---|---|---|
| 闪避与极限闪避内容配置、表现验收 | 资产待配 | Feixue 资产配置完成并通过 PIE 回归 |
| Skill 输入闭环表现验收 | 待验证 | `IA_Skill → Input.Skill → GA_CommonSkill → DA_Feixue_CommonSkill` 在 PIE 中通过 |
| 已泄露 Android FileServer SecurityToken 处置 | 计划中 | 两个仓库历史中的令牌完成作废和重新生成 |

## 范围外

弹刀、空中连段、处决、Boss 阶段、完整数值成长以及联机复制与预测需要单独立项，不混入当前重构阶段。
