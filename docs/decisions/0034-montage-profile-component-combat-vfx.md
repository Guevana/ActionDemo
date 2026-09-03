# ADR-0034: 攻击特效采用 Montage + Profile + Component

- 状态：已接受
- 背景：Feixue 普攻的旧蓝图通知固定引用单一 Niagara，无法统一管理双武器持续拖尾、动作取消清理和迟到通知。首期仍是单机验证，不需要 GameplayCue 的复制能力。
- 决策：Montage 的 `AD Combat VFX` / `AD Combat VFX Window` 只声明时机与 EventId，`UADCombatVFXProfile` 保存 Niagara 映射，`UADCombatVFXComponent` 校验 Action Serial、来源动画和通知实例并管理生成与回收。命中上下文冻结 VFX Profile，但首期不播放命中特效。
- 后果：表现资产与动作逻辑解耦，持续特效在取消、死亡和 EndPlay 时统一清理；代价是 ActionData、Profile 和 Montage EventId 必须同步，由资产校验器兜底。未来联网若采用 GameplayCue 需新增 ADR。
- 后续演进：[ADR-0036](0036-confirmed-hit-payload-combat-vfx.md) 激活了本决策中预留的命中 VFX Profile 链路，但不改变 Montage 通知特效的时序与生命周期责任。
