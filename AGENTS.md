# AGENTS.md

面向本仓库 AI 编码代理和人类贡献者的协作入口。这里只保留跨任务规则；具体实现、资产和验证约束按链接进入对应指南。

## 项目一句话

ActionDemo：UE 5.8 高机动 ARPG 战斗 Demo，GAS 执行动作、StateTree 宏观决策、组件持有事实、动画通知提供时机；主验证角色 Feixue。

## 动手前读取

1. `README.md` 与 `docs/index.md`：入口和文档地图。
2. `docs/_meta/contracts.yml`：本次修改会影响哪些文档与检查。
3. 按任务读取：战斗逻辑看 `docs/architecture/combat-runtime.md` 与 `docs/reference/modules.md`；资产看 `docs/reference/assets.md`，新增动作再看 `docs/guides/add-combat-action.md`。
4. 修改规范或设计边界时读取 `docs/guides/conventions.md` 与相关 ADR；无需为每个任务通读全部架构和决策。

当前行为的事实源优先级：**代码/资产 > docs/reference > 其他文档**。发现不符时先判断是实现缺陷还是文档过期，修正本次涉及的内容；代码现状不自动推翻设计约束。

## 实现规则

- 不得虚构模块、类、函数、GameplayTag 或资产路径；不确定先查事实源。
- C++、命名和提交规范见 [conventions](docs/guides/conventions.md)；战斗上下文与取消关系遵循对应架构文档。
- 资产移动或改名使用编辑器或 AssetTools 并处理 Redirector，不直接在文件系统移动 UE 资产；细则见 [构建与验收](docs/guides/build-and-verify.md)。
- 保留与任务无关的既有工作树修改。

## 文档规则

- 文档分类、事实同步、进度和 ADR 维护遵循 [文档维护指南](docs/guides/maintain-docs.md)；术语拼写见 `docs/_meta/terminology.yml`。
- 修改前读取 contracts 中与本次判断有关的事实源，修改后更新受影响文档；契约是影响面索引，不是整个来源目录的必读清单。

## 验证

文档或代码修改至少运行：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Fast
```

其余检查按 [构建与验收](docs/guides/build-and-verify.md) 的改动范围选择。完整功能验收的自动化部分可用：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Full
```

Full 不包含手动 PIE 和需要真实 RHI 的测试。报告实际执行的检查与未覆盖项；未验证的行为不能标为已验收。

## Unreal Engine MCP

涉及编辑器状态、关卡、Actor、蓝图、资产注册表、日志或自动化测试时，优先使用仓库根 `.mcp.json` 中的 `ue-editor`。先调用 `list_toolsets`，再按需使用 `describe_toolset` 与 `call_tool`。MCP 不可用时明确说明并回退到本地文件或 Commandlet；做资产操作前必须确认编辑器打开的是本仓库的 `ActionDemo.uproject`。
