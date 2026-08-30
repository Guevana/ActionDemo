# ADR-0032: 大招特写使用 Level Sequence

- 状态：已接受
- 背景：ADR-0017 的参数化 GCS Modifier Rig 适合普通攻击和程序化构图，但制作约五秒的大招镜头需要配置大量不直观参数，动画师难以直接编辑镜头轨迹、焦距、景深和节奏。
- 决策：大招特写改用运行时 Level Sequence，Montage 通知仍是唯一时机源。`UADCombatSequenceComponent` 以动作 Tag/Serial、Notify Instance ID 和来源动画持有实例，Montage Position 手动驱动 Sequence；Sequence 负责 Camera Cut、HUD 与慢动作，Montage/GAS 继续持有角色动作、Root Motion、命中和结算。普通攻击运镜、锁敌构图和震屏继续使用 GCS。本决策仅部分取代 ADR-0017 的“大招使用 GCS Modifier Rig”。
- 后果：镜头师可直接在 Sequencer 中编辑成熟动画轨道，镜头不会因 Montage PlayRate 或世界慢放漂移；运行时需要维护动态原点、角色时间补偿、输入/HUD 恢复和异常硬切。Combat Sequence 与 `AD Camera Frame` 不得重叠，资产保存和 DataValidation 会拦截缺 Camera Cut、时长不匹配、非法慢动作值与重叠窗口。
