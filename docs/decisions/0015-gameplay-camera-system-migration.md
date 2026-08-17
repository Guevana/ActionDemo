# ADR-0015: 镜头系统迁移到 Gameplay Camera System

> 机制细节（锁敌方式、特写载体、相机激活方式）已由 [ADR-0016](0016-gameplay-camera-final-mechanism.md) 取代。

- 状态：已接受
- 背景：现有相机由 `USpringArmComponent` + `UCameraComponent` 表达，朝向权威是 `Controller` 的 ControlRotation，锁敌相机在 `UADLockOnControlComponent::UpdateCameraRotation` 中直接 `SetControlRotation`。连段镜头缩放/转向/抖动与大招特写需要"可混合、可平滑打断、随攻击 Ability 生命周期释放"的镜头层，自建会逐步重造引擎 Gameplay Camera System（GCS）的 rig 栈与激活混合能力。
- 决策：迁移到 `GameplayCameras` 插件的 GCS。移动朝向读取玩家意图 ControlRotation（`HandleFreeMoveInput` 逻辑不变），相机朝向改由 CameraMode/rig 栈产出；锁敌相机全交 GCS 的 LockOn CameraMode，删除 `UADLockOnControlComponent` 的相机写入与相机参数，保留角色朝向与移动模式；大招特写用 `UCameraAnimationSequence`。连段与特写相机模式经 GameplayTag 激活，生命周期与 `AbilityTag + RegisteredActionSerial` 绑定，攻击取消/受击/死亡时随 Ability 结束统一停用。
- 后果：相机获得引擎级可组合、可预览、可打断的位姿混合能力，枢轴变换与后处理等大胆镜头无需再改组件代码。代价是启用插件并新增模块依赖、替换 SpringArm/FollowCamera 为 `UGameplayCameraComponent`、重写锁敌相机与移动朝向语义、迁移相机资产并更新受影响的参考文档。
