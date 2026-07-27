# 路线图与当前状态

> 类型：Plans。唯一维护状态词汇的地方（`已验收 / 待验证 / C++ 首版 / 资产待配 / 计划中 / 已废弃`）。完成的条目直接删除或并入 reference。
> 最后更新：2026-07-27

## 已验收的战斗基线

轻攻击三段连段与预输入、连段/动作取消双窗口、命中检测（角色与武器插槽双来源）、伤害-受击-硬直-死亡闭环、伤害结果回传、锁敌全链（反馈/朝向/镜头/移动模式/Motion Warping Combo1-4）、敌人近战 AI 首版、死亡表现清理。

## 进行中 / 待验证

| 事项 | 状态 | 备注 |
|---|---|---|
| 重构 R0-R5（副本 `refactor` 分支） | 已完成（编译/蓝图/4 项自动化测试通过） | 合并回原仓库的时机待定 |
| 重构 R2 编辑器阶段 | 待验证 | 标签/配置闭环与角色/敌人 Gameplay 边界已完成；Feixue 美术迁移、动画去重、StateTree/ABP、测试地图和最终验收仍按 [r2-editor-asset-checklist.md](r2-editor-asset-checklist.md) 执行 |
| 闪避/极限闪避 | C++ 已编译，资产待配/表现待验收 | 逻辑闭环已在 C++ 落地 |
| Skill 输入闭环 | 待验证 | `IA_Skill → Input.Skill → GA_CommonSkill → DA_Feixue_CommonSkill` 已接线，表现与 PIE 待验收 |
| 资产校验器 | C++ 首版已编译 | 待编辑器故意注错验证 |
| 战斗测试地图 | 计划中 | 旧 `MCP_CombatTestArena` 从未提交，需按验收场景重建 |

## 计划中（顺序执行）

1. **R6 角色装配统一**：AbilitySet（授予句柄可回收）+ CharacterDefinition，玩家/敌人同一初始化协议。
2. **R7 决策与执行解耦**：取消规则抽无状态解析器；StateTree 全走快照读；Combat 公共字段私有化；命中确认单通道；状态标签收口。
3. **R8 伤害与反应分离**：DamageRequest/Result 显式化（消除 Health-diff 假设），ReceiveHit 拆为接收+反应选择+具体反应 Ability，完美闪避入防御判定链。
4. **R9（可选）物理模块拆分**：依赖单向化后按 ADCore ← CombatCore ← AbilityRuntime ← 主模块分层。

详细工作项与验收条件：[refactoring-plan.md](refactoring-plan.md) §5。

## 明确暂缓

弹刀、空中连段（`State.InAir` 与 `Ability.BurstAirAttack.*` 占位已备）、处决、Boss 阶段、完整数值成长、联机复制与预测（需单独立项）。

## 已知风险

- 已泄露的 Android FileServer SecurityToken 存在于两个仓库的 git 历史中，需按凭据泄露处理（作废重生成）。
- R2 Data Validation 当前仍报告攻击 Montage 缺少 `AD Attack Finished`、两个 Feixue ActionData 存在空 CancelRule；须在动画批次修复后再做最终验收。
