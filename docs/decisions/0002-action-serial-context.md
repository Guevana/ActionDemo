# ADR-0002: 动作实例 Serial 防迟到回调

- 状态：已接受（2026-04-28；2026-07-26 R3 扩展到窗口计数与 Ability 内部任务）
- 背景：高频取消下，旧 Ability、旧动画通知、旧异步 Task 的迟到回调会污染新动作的状态（误结束、误关窗口、误摘标签）。
- 决策：`CombatComponent` 为每次动作开始生成递增 Serial；动作结束必须携带 (ActionTag, Serial) 校验，过期回调一律忽略。同一原则延伸到：窗口计数按"标签+来源动画"隔离、Ability 内部 WaitDelay/Montage 任务在重激活时显式终止旧任务。
- 后果：异步安全成为硬约束——任何新的通知/Task/Delay 回调必须能证明自己属于当前动作实例，代码评审与自动化测试（`ActionDemo.Combat.ActionSerial`、`CancelWindowAnimIsolation`）按此把关。后续重构 R7 会把 Serial 机制升级为显式 ActionContext。
