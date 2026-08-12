# ADR-0011: Definition 驱动统一角色装配

- 状态：已接受（2026-08-12）
- 背景：玩家的启动 Ability/GE 位于角色蓝图，敌人又从 `UADEnemyConfigData` 执行第二条授予管线；当前布尔闩锁不能撤销授予，也无法让输入配置验证 DirectAbility 是否实际获得。StateTree、输入和武器仍由各自持有者初始化，若只把字段搬进一个 DataAsset，会产生新的时序耦合。
- 决策：`UADCharacterDefinition` 是不可变的角色装配配方，引用可复用 `UADAbilitySet`、AttributeSet、启动 GE、StateTree、输入和武器配置；它不保存运行时状态。角色实例是装配生命周期所有者，保存 AbilitySet 返回的 AbilitySpec/ActiveEffect 句柄，并按“组件配置 → AttributeSet → ActorInfo → AbilitySet → 启动 GE → StateTree/输入/武器 → Ready”推进。ASC 仍是 Ability/Effect 运行时事实源，StateTree、PlayerController 和 WeaponManagerComponent 仍分别拥有决策、输入执行和武器实例；Definition 只向这些所有者提供配置。
- 后果：玩家与敌人共用一条可回收授予路径，DataValidation 可以在同一 Definition 内验证 DirectAbility 输入与 AbilitySet 的闭环。授予跟随角色实例而不是 Controller：重复 `PossessedBy` 只刷新 ActorInfo，`UnPossessed` 不撤销角色能力；显式反装配或 `EndPlay` 才按句柄回收，重生的新角色实例重新装配。迁移期间旧字段只作为单向兼容输入，全部资产迁移并通过反向引用审计后删除；`UADEnemyConfigData` 最终只保留 AI/感知参数。
