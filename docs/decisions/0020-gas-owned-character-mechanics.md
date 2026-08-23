# ADR-0020: GAS 持有角色机制事实，Ability 统一资格与成功结算

- 状态：已接受（2026-08-23）
- 背景：复杂角色需要资源、形态、派生技能和临时解锁窗口共同决定动作资格与结束结算。若把这些规则分别写进 StateTree、角色组件和具体 Ability，会出现事实重复、拒绝原因不统一，并可能在目标资格失败前错误取消当前动作或消费缓冲输入。
- 决策：角色数值资源使用角色专属 AttributeSet，形态、临时窗口和解锁使用 GameplayEffect 持有并按需授予 GameplayTag。`UADGameplayAbility` 统一评估 Tag、Attribute、Required/Blocked Active GE 激活条件，并提供 Commit 成功后立即执行与仅限正常结束执行的两类有序 GE 规则；攻击基类另提供按有效命中执行的规则，并用 Avatar、精确 ActionTag 与 Action Serial 校验来源。每类规则在触发点先冻结全部资格再修改 ASC。StateTree 只路由输入和 ActionTag 意图，不复制 Ability 资格、资源消耗或成功结算逻辑。
- 后果：各种角色机制可通过通用条件与 GE 组合扩展，运行时事实仍可由 GAS 复制、观察和调试，资格失败也能进入既有 `RelevantTags`/StateTree Trace。代价是角色 Definition 必须装配正确的专属 AttributeSet，Ability/GE/ActionBinding 资产需要完整校验；标准 Commit Cost、Commit 成功、正常结束与按命中规则必须明确区分，资产接线和表现仍需蓝图编译、DataValidation 与 PIE 验收。
