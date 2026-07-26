# ADR-0005: 属性集拆分与伤害公式

- 状态：已接受（2026-05-30 公式与拆分；2026-06-02 伤害回传方案）
- 背景：旧单一 `ADAttributeSet` 无法区分玩家/敌人专属属性；伤害需要从"事件带数值"过渡到属性驱动；攻击方需要拿到实际伤害结果（吸血、击杀判定等后续系统的输入）。
- 决策：属性集拆为 Base（Health/MaxHealth/AttackPower/Defense/Toughness）+ Player（Stamina/Energy，暂为占位）+ Enemy（预留），角色经 `SetDefaultSubobjectClass` 替换。默认伤害为 instant GE + 执行计算：`Source.AttackPower * Data.DamageScale - Target.Defense`，攻击力与系数大于 0 时至少 1 点；`DamageScale` 配在 ActionData 随命中事件下发。实际伤害用"应用 GE 前后 Health 差值"回传攻击方（instant GE 同步执行保证精度）。
- 后果：数值入口统一到属性与 GE；代价是 Health-diff 回传隐含"GE 必须保持 instant 且同帧无他者改 Health"的脆弱假设——重构 R8（伤害与反应分离，显式 DamageResult）负责消除该假设，公式本身保留。
