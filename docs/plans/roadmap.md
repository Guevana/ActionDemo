# 路线图

本文件是未完成工作和实施状态的唯一计划入口。当前已经能够验证的能力见 [reference/capabilities.md](../reference/capabilities.md)；完成的阶段从本文件删除，历史由 Git 保存。

## 近期工作

| 事项 | 状态 | 完成条件 |
|---|---|---|
| Feixue 完美闪避判定与表现 | 计划中 | 接入可靠的受击前判定信号，配置前/后完美闪避 Montage，并通过完美闪避事件、免伤与动画表现 PIE 回归 |
| Skill 输入闭环表现验收 | 待验证 | `IA_Skill → Input.Skill → GA_CommonSkill → DA_Feixue_CommonSkill` 在 PIE 中通过 |
| 高低平台下落攻击悬停边界 | 计划中 | 当前暂缓：从高平台开始空中连段、朝低平台触发下落攻击时，角色仍可能卡在高平台高度且无法进入落地段；需定位 Flying、Montage 根运动与组件补充位移的实际结算关系，并通过同高度、高台到低台和强制取消 PIE 回归 |
| 已泄露 Android FileServer SecurityToken 处置 | 计划中 | 两个仓库历史中的令牌完成作废和重新生成 |

## 范围外

弹刀、处决、Boss 阶段、完整数值成长以及联机复制与预测需要单独立项，不混入当前重构阶段。
