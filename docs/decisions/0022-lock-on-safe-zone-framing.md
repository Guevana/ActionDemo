# ADR-0022: 锁敌安全区构图与 Pitch 限幅

- 状态：已接受
- 背景：锁敌复用 `UAimAtActorCameraAction(KeepLock)` 会把目标持续拉至画面中心；贴身目标或显著高低差时，它仍试图居中，导致自动 Pitch 持续转动、构图单一且可能翻转抖动。
- 决策：用独立的 GCS Global Modifier Rig `CR_LockOnFraming` 和 `UADLockOnFramingCameraNode` 替代锁敌 `AimAtActor`。节点将 `CV_LockOnTargetLocation` 投影到屏幕，只有离开 X=30%–70% / Y=32%–68% 安全区时才硬钳至最近边界；相对每次锁定起点限制自动 Pitch 累积偏移为 ±20°，Pitch 饱和后继续保留 Yaw 修正。相机位置与朝向围绕玩家 Pawn 的 `ActorLocation` 做轨道旋转，保持玩家相对构图，并且锁敌层不新增 Roll。锁敌 Look 输入锁与 `AD Camera Frame` 的特写输入锁分别持有并按或组合。
- 后果：锁敌镜头在安全区内不干预玩家构图，高低差不会无限累积 Pitch，自动跟随不会把玩家带出画面或引入 Roll；切换、解锁、死亡和 EndPlay 必须立即停 Rig 并清目标变量。动作镜头的更高 OrderKey 可暂时覆盖锁敌构图，这是有意的表现优先级。此 ADR 仅取代 ADR-0017 中“锁敌 AimAtActor 保持正交”的局部结论，动作镜头参数化运行层仍由 ADR-0017 规定。
