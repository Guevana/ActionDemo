# 当前能力

本表只描述当前能够验证的项目能力。实现原理见 [战斗运行时链路](../architecture/combat-runtime.md)，尚未完成的工作见 [路线图](../plans/roadmap.md)。

| 能力 | 状态 | 验证入口 |
|---|---|---|
| 三段轻攻击、连段窗口与预输入 | 已验收 | `DevelopMap_1` PIE；自动化测试覆盖输入缓冲与取消矩阵 |
| Feixue 普通闪避：有输入前闪、无输入后闪、攻击取消及移动/站定衔接 | 已验收 | `DevelopMap_1` PIE；`ActionDemo.AbilitySystem.DodgeMontageSelection` |
| 命中检测、伤害、受击硬直和死亡闭环 | 已验收 | `CombatTestMap` PIE |
| 锁敌、切换、朝向、镜头、移动模式与 Motion Warping | 已验收 | `DevelopMap_1` PIE |
| 通用近战敌人感知、追击、攻击和死亡停机 | 已验收 | `CombatTestMap` PIE |
| 动作 Serial、窗口动画来源隔离、取消规则与输入缓冲 | 已验收 | `Automation RunTests ActionDemo` |
| CombatTestMap 基础战斗场地 | 已验收 | 地图加载、NavMesh 与三名敌人 PIE 冒烟 |
| ActionData、InputConfig、CharacterDefinition 资产校验规则 | C++ 首版 | DataValidation；规则见 [testing.md](testing.md) |
| 通用空战会话、任意段数连段族、Jump 接入口与根运动落地 | C++ 首版 | `ActionDemo.Combat.Aerial.StateTransition`；编辑器资产接线后进行 PIE 验收 |

状态词的精确定义由 [`terminology.yml`](../_meta/terminology.yml) 维护。
