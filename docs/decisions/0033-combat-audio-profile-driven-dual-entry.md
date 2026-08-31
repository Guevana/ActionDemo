# ADR-0033: 战斗音效采用 Profile 数据驱动双入口

- 状态：已接受
- 背景：飞雪全部攻击动作缺少音效层。项目坚持"组件持有事实、动画通知提供时机"（ADR-0003、ADR-0002），音效需要同时覆盖"出招瞬态"（跟随动画时机）与"真实命中"（跟随结算事实，包括投射物和异步命中），且不允许迟到的旧动作通知或旧投射物命中读取后来切换的动作配置。引入 Wwise 或 GameplayCue 对首期单机原生音频需求过重。
- 决策：采用两个播放入口加一份数据映射。`AD Combat Audio` 单帧 AnimNotify 只声明 `EventId`，播放前校验当前动作、来源动画与 Montage 活跃状态，拒绝旧 Montage 的迟到通知；`UADCombatAudioComponent` 监听 `OnCombatHitConfirmed`，只消费命中事件数据中冻结的音频 Profile 与命中强度，在命中位置空间化播放。`UADCombatAudioProfile` 用 `EventId` 映射原生 `SoundBase` 随机变体（不连续重复）、播放模式（2D/Attached/AtLocation）、音量/音调随机幅度、衰减与并发；同帧多目标命中由并发配置限流。`UADCombatActionData` 持有共享 Profile，`UADHitDetectionProfile` 持有 `EADCombatImpactStrength`（None/Light/Medium/Heavy/Burst），两者随命中窗口在 `FADHitSourceContext`/`FADCombatHitEventData` 中冻结。挥空只播放攻击音；极限闪避在 `HandleHitConfirmed` 早退，天然不广播命中音。专用服务器不播放；首期不复制音频事件、不管理持续音与取消淡出。
- 后果：音频是纯表现层，GAS 与命中链路只多传递一份冻结数据，不影响战斗规则；新增动作只需在 Montage 放音频 Notify 并在 Profile 增加事件；DataValidation 拦截空事件、空音频、重复 EventId、非法数值、Montage 未知事件与飞雪 HitProfile 缺强度。代价是资产接线依赖 Profile 与 Montage 保持同步（校验器兜底），且未来联网需要另立 ADR 引入复制或 GameplayCue。
