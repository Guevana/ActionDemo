# ADR-0016: 镜头系统最终机制：通知驱动 rig 与 AimAtActor

> 参数传递与运行态所有权已由 [ADR-0017](0017-parameterized-combat-camera-runtime.md) 取代。

- 状态：已被 ADR-0017 取代（2026-08-18）
- 背景：ADR-0015 定了"迁移到 Gameplay Camera System"，但实现时发现其机制细节不成立：`USingleCameraDirector` 只能运行单个 rig，无法按 GameplayTag 切换；把相机 mode 标签混入 ASC loose tags 后，导演/StateTree 无法高效找出"当前相机标签"。此外大招用 `UCameraAnimationSequence` 需要旧式 `UCameraModifier` 旁路，偏离 GCS 原生 rig 栈。
- 决策：保持 GCS 独立组件模式，`USingleCameraDirector` 只跑默认第三人称 rig；锁敌相机用内置 `UAimAtActorCameraAction`（`KeepLock`）直接瞄准 `CurrentTarget`；连段/大招相机由 `ADAnimNotifyState_CameraFrame` 通知在 Montage 时间轴上驱动，`NotifyBegin` 以 `StartGlobalCameraModifierRig`（Modifier 层）叠加、`NotifyEnd` 停用；`bFreezeLookInput` 由通知持有时经 `AADPlayerCharacter::SetLookInputLocked` 冻结视角输入，不用 GameplayTag。移动朝向仍读 ControlRotation（决策①不变）。
- 后果：无需换导演、无需扫 tag、不引入 EngineCameras；连段/大招相机配置退化为"在 Montage 里摆放 `AD Camera Frame` 通知并指一个 rig 资产"。代价是每段动作的相机表现需在 Montage 内逐个摆放通知。PIE 实测确认 Base 层会被跟随相机占用，故动作相机固定走 Modifier 层（`StartGlobalCameraModifierRig`）叠加。
