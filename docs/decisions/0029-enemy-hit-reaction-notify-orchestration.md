# ADR-0029: StateTree 编排敌人受击，动画通知结束动作段

- 状态：已被 ADR-0030 取代（2026-08-29）
- 背景：ADR-0028 让组件内倒计时推进阶段，并按每次 Revision 同步 Montage。物理阶段变化会重复起播同一动画，StateTree 退出又会提前停止 Montage，导致空中抽搐和动作播放不完整。
- 决策：伤害边界仍由 GAS 提交已结算命中；受击组件改为请求收件箱，只保存计数、Serial、物理事件、严格动画信号和冻结恢复事实。StateTree 是阶段唯一编排者；动画动作段由带 Montage Instance ID 的通知结束，滞空/倒地等待由 StateTree Delay 控制，下降/落地由 CharacterMovement 事实控制。CommonMelee 使用专属 AnimBP 在 FullBodySlot 下保持空中与倒地 Pose。
- 后果：同一空中周期的纯阶段变化不再重播 Montage，起身等动作必须收到正确实例通知才会恢复 AI；漏配通知会显式卡住并记录 Error。资产必须同时满足通知、Slot、非循环和 Hold Sequence 契约，新的合法高优先级反应与死亡仍可覆盖旧流程。
