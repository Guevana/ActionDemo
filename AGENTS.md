# AGENTS.md

面向所有 AI 编码代理（Claude Code、Codex 等）的权威协作规范。人类贡献者同样适用。

## 项目一句话

ActionDemo：UE 5.8 高机动 ARPG 战斗 Demo，GAS 执行动作、StateTree 宏观决策、组件持有事实、动画通知提供时机；主验证角色 Feixue。

## 动手前读什么

1. `README.md` → 文档地图。
2. 改战斗逻辑：`docs/architecture/combat-runtime.md` + `docs/reference/modules.md` 对应条目。
3. 改/加资产：`docs/reference/assets.md` + `docs/guides/add-combat-action.md`。
4. 拿不准"为什么这么设计"：`docs/decisions/`（ADR 索引）。

事实源优先级：**代码/资产 > docs/reference > 其他**。发现文档与代码不符：以代码为准，并在同一提交修正文档。

## 规则（完整版见 docs/guides/conventions.md）

- 不得虚构模块/类/函数/GameplayTag/资产路径；不确定先查源码。
- 关键函数与不直观逻辑用中文注释；未定事项 `//TODO`。
- UObject 成员用 `TObjectPtr<T>`；日志只用 `LogActionDemo`；异步回调必须做动作 Serial/来源校验。
- 取消/连段关系只允许配在 `ActionData.CancelRules` 与 StateTree 资产，不写死在代码。
- 资产操作只在编辑器内（Redirector 纪律）；资产移动与逻辑修改不混提交。
- 状态词汇（已验收/待验证/C++ 首版/资产待配/计划中/已废弃）只写在 `docs/plans/roadmap.md` 和 reference 状态列。

## 验收

任何代码改动合入前跑 `docs/guides/build-and-verify.md` 的清单：Editor 编译 → `CompileAllBlueprints`（0 errors / 0 failed loads）→ `Automation RunTests ActionDemo` 全绿 → 涉及资产时校验器无 Error → 关键链路 PIE 冒烟。

## 文档义务

改动影响到的 `docs/` 文件在**同一提交**内更新（最小改动，不做全量巡检）；新的架构级决策新增一个 ADR；**不要**创建手写变更日志或恢复已废弃的 ProjectWiki/ProjectContext 体系（背景见 [ADR-0009](docs/decisions/0009-refactor-in-copy-and-docs-rebuild.md)）。

## Unreal Engine MCP（可用时）

涉及编辑器状态、关卡、Actor、蓝图、资产注册表、日志或自动化测试时，优先使用 UE MCP 服务器 `ue-editor`（仓库根 `.mcp.json`，`http://localhost:8000/mcp`，需编辑器打开本项目并启动 MCP 服务）：先 `list_toolsets` 确认可用性，按需 `load_toolset`（SceneTools/ActorTools/AssetTools/BlueprintTools/ObjectTools/LogsToolset）。MCP 不可用时明确说明并回退到本地文件；**做资产操作前先确认编辑器打开的是本仓库的 uproject**。
