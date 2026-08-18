# ADR-0017: 动态参数动作相机运行层

- 状态：已接受
- 背景：`AD Camera Frame` 直接把裸 `UCameraRigAsset` 传给 `StartGlobalCameraModifierRig`，该入口无法携带 Rig Interface 参数；Notify UObject 自持单个 Rig 句柄和布尔视角锁也无法正确表达重叠窗口或并发动画实例。复杂连段运镜因此只能复制 Rig 资产，且迟到 `NotifyEnd` 可能干扰新实例。
- 决策：保留 Montage 通知作为唯一时机源和 GCS Global Modifier Rig 作为表现载体，新增 `UADCombatCameraComponent` 持有运行态。每个通知可配置一个 `UADCameraParameterProvider` 类，组件在 NotifyTick 向其实例提供角色、窗口时间与 `FBlueprintCameraEvaluationDataRef`；Provider 使用引擎 `Set Camera Rig Parameters` 或直接写 VariableTable/ContextDataTable，逐帧向 Rig 的 Blendable/Data Interface 参数传值。Rig、Provider 与视角锁以 Notify Instance ID + 来源动画隔离。
- 后果：同一 Rig 可按距离、目标与窗口进度实时计算轨迹、偏移、FOV 等参数，重叠窗口与打断清理有唯一运行时所有者；锁敌 `AimAtActor` 保持正交。UE 5.8 的公开 Evaluation Data 是 Context 级而非 Rig Instance 级，同一 Rig 的并发实例会共享参数；需要逐实例不同值时必须拆 Evaluation Context 或实现自定义 Camera Node。
