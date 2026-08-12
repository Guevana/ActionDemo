# ADR-0012: R9 保留组件化单体

- 状态：已接受（2026-08-12）
- 背景：R6–R8 已完成并通过 Editor 编译、全量蓝图编译、8 项自动化测试和 DataValidation。R9 以 `Source/ActionDemo` 的实际 `#include` 边审计物理模块拆分前提：`AbilitySystem ↔ Character`、`AbilitySystem ↔ Components`、`Character ↔ Components` 均为双向依赖，另有 `Character ↔ Game`、`Components ↔ Equipment` 等次级环。
- 决策：继续保持单一 Runtime 模块 `ActionDemo` 与 Editor 模块 `ActionDemoEditor` 的组件化单体结构，不创建 `ADCore`、`ADCombatCore` 或 `ADAbilityRuntime` 物理模块。现有目录边界继续表达职责，不视为可独立编译边界。
- 后果：避免把当前对象所有权、GAS 事件载荷和组件协作硬拆成循环 Build.cs 依赖或临时接口。未来若要重新立项拆分，必须先消除上述双向 include，并证明目标依赖方向能在 Public/Private 头文件和 Build.cs 中强制成立；届时新增 ADR，不修改本记录。
