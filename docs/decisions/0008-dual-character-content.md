# ADR-0008: 双角色内容拆分，Feixue 为主验证角色

- 状态：已接受（2026-06-11 拆分；2026-07-26 确认主次）
- 背景：项目从单一 `BP_PlayerCharacter`（UE4 Mannequin + ARPG Samurai 动画）演进出正式角色飞霄（Feixue，自带完整动画库）；两套内容混在一个目录里互相污染。
- 决策：玩家内容拆为 BaseMan 与 Feixue 两套（蓝图/配置/GAS/StateTree 各自成套，共享 C++ 基类）；**Feixue 是主验证角色**，BaseMan 降级为共享系统的测试替身。角色间不得互相引用具体资产；真正共享的动作上提到 Shared 目录（资产边界由校验器把关）。
- 后果：删除了旧 `BP_PlayerCharacter` 一族资产。遗留代价：两套资产存在命名不一致与疑似交叉引用，由重构 R2 编辑器阶段清理（见 plans/r2-editor-asset-checklist.md）；长期方案是 R6 的 CharacterDefinition + AbilitySet 统一装配。
