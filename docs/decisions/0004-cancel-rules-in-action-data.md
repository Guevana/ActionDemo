# ADR-0004: 取消关系由 ActionData.CancelRules 数据驱动

- 状态：已接受（2026-06-19）
- 背景：哪些输入/Ability 能在什么窗口取消当前动作，如果写死在角色类或 Ability 代码里，每加一个动作都要改代码，且不同动作无法差异化调手感。
- 决策：取消关系由**当前动作**的 `UADCombatActionData::CancelRules` 声明（匹配输入/目标 Ability + 时间范围 + 窗口要求 + 高优先级绕过 + 淡出覆盖）；ASC 激活前经 `CombatComponent::EvaluateCancelRequest()` 判定，通过后先取消旧攻击再激活新 Ability。连段跳转仍由 StateTree 配置——ActionData 只回答"我能被谁取消"，不回答"下一段是谁"。不提供默认规则：不配置即不可取消。
- 后果：手感调整全部落在资产层；"忘配规则"表现为输入被拒（静默），由资产校验器的 Warning/Error 与取消规则矩阵测试兜底。后续重构 R7 会把判定函数抽为无状态解析器，规则模型不变。
