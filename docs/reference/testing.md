# 测试与资产校验

> 类型：Reference。运行方式见 [guides/build-and-verify.md](../guides/build-and-verify.md)。
> 最后核对：2026-07-26（4 项自动化测试全部通过）

## 纯逻辑自动化测试

位置：`Source/ActionDemo/Tests/ADCombatRulesTests.cpp`（`WITH_DEV_AUTOMATION_TESTS`，不依赖 PIE/世界）。

| 测试 | 覆盖 |
|---|---|
| `ActionDemo.Combat.ActionSerial` | 过期 Serial/错误 ActionTag 的结束通知不得影响当前或更新的动作 |
| `ActionDemo.Combat.CancelWindowAnimIsolation` | 迟到 NotifyEnd 不得关闭其他动画开启的窗口；同动画重叠计数；无来源与有来源互不干扰 |
| `ActionDemo.Combat.CancelRuleMatrix` | 窗口门槛、高优先级绕过、时间范围、输入不匹配、空规则数据错误、硬中断、无动作放行 |
| `ActionDemo.Input.AbilityQueueBuffer` | 缓冲/覆盖/消费与 DirectAbility、高优先级标记；无世界时钟时的保守过期行为 |

约定：改动取消规则、动作上下文、窗口计数或输入缓冲的语义时，必须同步补/改对应测试用例。依赖世界时钟或 PIE 的行为（缓冲过期、完整连段）由编辑器功能测试覆盖（战斗测试地图重建后补）。

## 资产校验器

位置：`Source/ActionDemoEditor/Private/Validation/ADCombatAssetValidators.*`，随资产保存自动触发，也可全量跑 DataValidation commandlet。

| 资产 | Error | Warning |
|---|---|---|
| `UADCombatActionData` | 自动播放 Montage 缺 `AD Attack Finished` 通知；取消规则无任何匹配字段 | 未配任何取消规则；MotionWarping Target 名与 `LockOnWarpTargetName` 不一致 |
| `UADInputConfigData` | 绑定缺 InputAction/InputTag；MappingContext 为空 | InputTag 重复绑定 |
| `UADEnemyConfigData` | StartupAbilities 引用玩家角色目录下的 Ability（资产边界规则） | 空条目 |

约定：新增"配错会静默失效"的资产字段时，同步给校验器加规则；校验器状态"C++ 首版已编译，待编辑器故意注错验证"。
