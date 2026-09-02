# ADR-0035: 玩家预输入采用真实时间最新意图与 Revision 消费

- 状态：已接受
- 背景：旧输入队列同时承载 StateTree 意图和 DirectAbility 失败重试，Tag、优先级与时间分开读取，激活期间的新输入可能被旧执行误清；窗口还曾借用占位标签表达角色机制条件。
- 决策：DirectAbility 继续即时分发但失败不缓冲；StateTree 只持有单槽最新意图，以单调真实时间判断有效期，并在激活成功后按执行前捕获的 Revision 精确消费。取消规则新增由当前动作所有者 ASC 评估的 `OwnerConditions`；动画取消窗口按窗口标签、Action Serial 与 Notify Instance ID 隔离，手工窗口独立计数。
- 后果：慢动作不改变预输入手感，重入输入不会被旧执行误清，资源阈值无需伪装成动画窗口；代价是输入驱动 StateTree Task 必须声明匹配的 `ConsumedInputTag`，持续 `Triggered` 缓冲输入必须使用 OneShot Trigger。Direct 激活失败不再自动补偿；联网复制与预测仍不在本决策范围内。
