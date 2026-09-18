# ADR-0042: UI 观察输入意图而非执行结果

- 状态：已接受
- 背景：玩家战斗输入统一经 `AADPlayerController::Ability_HandleConfiguredCombatInput` 按 `DispatchMode` 分发：`BufferedStateTree` 写入 `UADAbilityQueueComponent` 并发送 StateTree 事件，`DirectAbility` 立即交给 ASC。HUD 需要在玩家按下时给出表现，但两条路径都不保证产生 GAS 状态变化——缓冲从写入到被 StateTree 消费之间隔着最长 0.35 秒的窗口（ADR-0035），DirectAbility 激活失败按设计直接丢弃不重试。若 HUD 从 `bIsActive` 或机制资格反推，反馈会滞后一拍，且被拒绝的输入完全不可见；若在 UI 侧复制输入到动作的映射，会形成第二套输入事实，与 ADR-0021 反对复制机制条件同源。
- 决策：输入意图作为独立于 GAS 的事实，由持有分发入口的 `AADPlayerController` 广播 `OnCombatInputObserved(InputTag, DispatchMode, bAccepted)`；缓冲被精确消费的时点由 `UADAbilityQueueComponent::OnBufferedInputConsumed` 广播，因为消费发生在 `CombatComponent` 内部、Controller 看不到。`UADCombatUIViewModel` 只订阅这两处并转成只读快照，不参与分发决策，也不读取 ASC 的执行结果。预输入倒计时沿用 ADR-0021 已接受的“事件加定时刷新”折中，复用同一个 0.1 秒节拍。
- 后果：HUD 能在按下时立刻反馈，并按 `DispatchMode` 区分直接激活与预输入两种节奏；预输入槽位可以表现入队、被采纳与过期。代价是 UI 拿到的是意图而非结果——`bAccepted` 只表示分发被接受，不承诺动作执行完成，完整资格仍以 ASC 执行边界为准。被早退守卫（无绑定、Tag 无效、无角色、角色已死亡）拦下的输入不广播，避免死亡或按住不放时逐帧刷出无效反馈，因此死亡状态下的按键不会产生 UI 表现。
