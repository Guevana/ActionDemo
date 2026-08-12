# AGENTS.md

面向所有 AI 编码代理和人类贡献者的权威协作规范。

## 项目一句话

ActionDemo：UE 5.8 高机动 ARPG 战斗 Demo，GAS 执行动作、StateTree 宏观决策、组件持有事实、动画通知提供时机；主验证角色 Feixue。

## 动手前读取

1. `README.md` 与 `docs/index.md`：入口和文档地图。
2. `docs/_meta/contracts.yml`：本次修改会影响哪些文档与检查。
3. 战斗逻辑：`docs/architecture/combat-runtime.md` + `docs/reference/modules.md`。
4. 资产或动作：`docs/reference/assets.md` + `docs/guides/add-combat-action.md`。
5. 设计原因：`docs/decisions/README.md`。

事实源优先级：**代码/资产 > docs/reference > 其他文档**。发现不符时以代码或资产为准，并在同一提交修正文档。

## 实现规则

- 不得虚构模块、类、函数、GameplayTag 或资产路径；不确定先查事实源。
- 关键函数和不直观逻辑用中文注释；未定事项使用 `//TODO`。
- UObject 成员使用 `TObjectPtr<T>`；日志只用 `LogActionDemo`。
- 异步回调必须校验动作 Serial 或来源。
- 取消和连段关系只配置在 `ActionData.CancelRules` 与 StateTree 资产，不写死在代码。
- 资产移动或改名只在编辑器内完成并处理 Redirector；资产移动与逻辑修改不混提交。

## 文档规则

- 文档分类、术语和状态位置以 `docs/guides/conventions.md` 与 `docs/_meta/terminology.yml` 为准。
- 修改前读取 contracts 中匹配的事实源；修改后只更新受影响文档。
- 可从源码或资产机械提取的事实不得复制成无人校验的手写清单。
- 当前进度只进入 roadmap；已完成计划从 plans 删除，历史交给 Git。
- 新的架构级决策新增 ADR；已接受 ADR 不直接重写，推翻时新增 ADR 并标记取代关系。
- 不恢复旧 Wiki、项目上下文或手写变更台账体系。

## 验证

文档或代码修改至少运行：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Fast
```

涉及 UE 资产、战斗链路或合入验收时运行 `docs/guides/build-and-verify.md` 的完整清单；可用统一入口：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Full
```

验证没有完成时，不得把对应事项写成完成状态。

## Unreal Engine MCP

涉及编辑器状态、关卡、Actor、蓝图、资产注册表、日志或自动化测试时，优先使用仓库根 `.mcp.json` 中的 `ue-editor`。先调用 `list_toolsets`，再按需使用 `describe_toolset` 与 `call_tool`。MCP 不可用时明确说明并回退到本地文件或 Commandlet；做资产操作前必须确认编辑器打开的是本仓库的 `ActionDemo.uproject`。
