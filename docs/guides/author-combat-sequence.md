# 录制战斗特写 Sequence

本指南适用于由 `UADCombatSequenceComponent` 播放的无角色 Level Sequence。运行时不会猜测录制角色的骨骼原点，也不会根据攻击目标修正镜头；制作端和播放端共同遵守以下唯一坐标契约。

## 坐标契约

| 项目 | 规则 |
|---|---|
| 原点位置 | `AADPlayerCharacter::GetActorLocation()`，即 Character Actor Root／胶囊中心 |
| 原点旋转 | 通知开始瞬间的 Character Actor Yaw；Pitch、Roll 固定为 0 |
| 正方向 | 制作场景世界 `+X` 对应运行时 Character Actor Forward |
| 比例 | 1，不支持用角色或参考根节点缩放镜头 |
| `FollowLocation` | 播放期间跟随 Actor Location，旋转保持通知开始值 |
| 摄像机关键帧 | 录制场景中相对上述原点的局部变换 |

目标方向不属于镜头系统的坐标输入。大招必须面向目标时，应由动作、Motion Warping 或角色朝向逻辑在 `AD Combat Sequence` 通知开始前完成对齐。

## 建立录制场景

1. 新建空关卡，把 `BP_Feixue` 的 Actor Transform 设置为 Location `(0,0,0)`、Rotation `(0,0,0)`、Scale `(1,1,1)`。
2. 使用 Blueprint 实例作为构图参考，不要把裸 SkeletalMeshActor 归零后当作原点。Blueprint 内 Mesh 相对胶囊通常带有 Z 和 Yaw 偏移，裸 Mesh 的零点与运行时 Character Root 不是同一空间。
3. 不要为了让脚底落在世界 Z=0 而移动 `BP_Feixue`。Actor Root 必须留在零点；角色 Mesh 出现在负 Z 是正确的制作基准。需要地面参考时，把地面放到胶囊底部，而不是改角色位置。
4. 确认角色 Actor 的红色 Forward Arrow 指向世界 `+X`。不要旋转 Mesh Component 来补偿镜头方向。
5. `BP_Feixue` 只作为构图参考，不要保留在最终 Sequence 的角色轨道中。Montage/GAS 仍是运行时角色动画的唯一所有者。

## 录制摄像机

1. 在 Level Sequence 中创建 Spawnable CineCameraActor；最终资产必须带 Spawn Track，不能引用录制关卡里的 Possessable Camera。
2. Camera 不得预先挂接到 Rail、Crane、角色或其他 Actor，也不要添加 Attach Track。运行时会把 Camera Root 挂到自己的 Origin Anchor。
3. Camera Transform Section 使用 Absolute，Scale 始终保持 `(1,1,1)`。
4. 在第 0 帧对准零点处的 `BP_Feixue` 并写入 Transform、焦距、光圈和聚焦距离关键帧，再继续制作后续轨迹。
5. 不设置 Level Sequence Actor Transform Origin；本系统不消费资产或关卡里的 Transform Origin 配置。
6. Camera Cut、Playback Range 和通知窗口保持同长，完成模式使用 Restore State。
7. 带特写的攻击 Montage 仅放一个 `AD Attack Finished`，时间严格晚于特写结束。飞雪两套切换动作留出两个 30 FPS 显示帧，避免过早结束或同帧竞争。

录制关卡里的 Camera 世界变换之所以可以直接写关键帧，是因为制作 Actor Root 为 Identity。运行时首次求值后，这些值会成为 Origin Anchor 下的相对变换。

## 动画预览

可以在录制关卡中让参考 `BP_Feixue` 预览同一段动画，但最终 Level Sequence 不应接管角色 Transform、动画或 Root Motion。若为了预览临时添加了角色绑定或动画轨道，交付前删除它们；最终 Common Liberation 原型只保留 Camera、Camera Component 属性、Camera Cut 和 Slow Motion Track。

## 方向与高度验收

在 PIE 中至少从以下初始 Actor Yaw 各释放一次：`0°`、`90°`、`180°`、`-90°`。四次画面应只是绕角色 Actor Root 的整体旋转，角色在构图中的高度和左右关系不应变化。

再选择两个明显不同的世界位置释放，确认镜头整体平移到角色处。若高度恒定偏差，检查录制时是否使用裸 SkeletalMeshActor；若不同 Yaw 下构图变化，检查通知开始前角色 Actor Yaw 是否已经稳定，以及 Camera 是否存在父级或 Attach Track。
