# ADR-0036: 命中特效消费冻结的确认命中 Payload

- 状态：已接受
- 背景：ADR-0034 已建立 Montage、Profile 与 VFX Component 链路，并在命中窗口冻结 VFX Profile，但真实命中特效仍未消费确认命中事件。命中位置、法线、方向和强度已经存在于标准 Payload，无需创建第二条目标侧表现链。
- 决策：所有角色的攻击者 VFX Component 监听自身 `OnCombatHitConfirmed`，只消费 Payload 中冻结的 Profile 与命中事实，按强度生成不附着目标的世界空间 Niagara；本地 +Z 对齐命中法线，+X 优先对齐表面投影攻击方向。命中特效不使用 GameplayCue，也不读取当前动作。
- 后果：异步或动作切换后的有效命中仍使用原始动作表现配置，极限闪避和无效命中沿用广播前拦截；Profile 必须以 `Hit.Light/Medium/Heavy/Burst` 配置 `Hit + AtHitLocation` 事件，未配置时安全无表现。
