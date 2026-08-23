# ADR-0006: 武器运行时事实收口 WeaponManagerComponent

- 状态：已被 ADR-0018 取代（2026-08-22）
- 背景：命中窗口需要从"当前装备武器"的 Mesh 读插槽；武器生成、附着、切换、显隐若散在角色类会重演"角色类堆逻辑"的问题。
- 决策：`UADWeaponManagerComponent` 是角色武器唯一事实源（生成配置、实例列表、当前装备索引、切换、owner 绑定、生命周期清理）；角色基类只装配转发；武器 Actor（`AADWeaponBase`）只承载 Mesh 与持有者引用。命中插槽来源可配：角色 Mesh 或当前装备武器 Mesh——武器只是插槽/表现载体，命中事实仍归角色的 HitDetection/Combat 组件。
- 后果：换武器/多武器扩展不触碰角色与命中逻辑。切换 API 目前无资产调用方，属于预留功能面（保留，等输入/Ability 接线）。
