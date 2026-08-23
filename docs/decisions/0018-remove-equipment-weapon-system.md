# ADR-0018: 移除装备武器运行时系统

- 状态：已接受（2026-08-22；固定双插槽命中来源于同日被 ADR-0019 部分取代）
- 取代：ADR-0006；部分取代 ADR-0001 与 ADR-0011 中关于武器运行时事实和 Definition 武器配置的约束。
- 背景：当前进度没有库存、换装或多武器玩法，装备链只有生成、附着、显隐和预留切换 API；现有战斗资产的命中窗口可以直接使用角色 Mesh 插槽。保留这条没有实际消费者的链会让角色装配、命中检测、编辑器校验和专用内容持续产生无效耦合。角色仍可拥有随角色内容管理的刀剑网格等纯表现资源，但它们不代表可切换装备，也不参与命中事实。
- 决策：移除 `UADWeaponManagerComponent`、`AADWeaponBase`、Definition 武器配置和命中窗口的装备武器来源。`UADHitDetectionComponent` 固定从动画通知提供的角色 Mesh 读取双插槽；角色 Definition 只负责 AttributeSet、AbilitySet、启动 GE、StateTree 和输入配置。删除装备 Actor 蓝图和旧装备目录；仍被角色外观使用的网格、物理资产、纹理与材质迁入角色 `Meshes/Weapon/`，作为角色私有表现资源保留。资产重存后通过反向引用审计确认没有已移除类、字段、组件或旧目录引用残留。
- 依赖闭包：
  - `UADCharacterDefinition` → `WeaponSpawnConfigs` / `InitialWeaponIndex`；
  - `AADCharacterBase` → 武器管理组件的子对象创建、Definition 配置和装配收尾；
  - `UADWeaponManagerComponent` → `AADWeaponBase` 的生成、附着、装备状态和生命周期；
  - `UADHitDetectionComponent` → `SocketSource`、武器管理组件和武器 Mesh；
  - `UADAssetValidator_CharacterDefinition` → `InitialWeaponIndex` 范围校验；
  - `Content/ActionDemo` → 角色 Definition/基类蓝图、地图及 `Items/Weapons`、`Characters/Feixue/Weapons` 专用资产。
- 后果：当前命中链和角色装配链更短；角色自带武器外观不提供装备身份、切换 API 或命中判定。未来如果重新引入装备，必须以新的 ADR 重新定义资产所有权、装配时序、命中来源和迁移策略，不得恢复这些已删除字段或类名。
