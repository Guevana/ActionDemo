# ActionDemo

基于 Unreal Engine 5.8 的高机动 ARPG 战斗系统 Demo，手感方向对标《鸣潮》：连段与取消窗口、输入缓冲、锁敌与锁定运镜、近战命中反馈。以 GAS + StateTree + 组件化战斗框架实现逻辑与表现解耦，C++ 承载核心链路，蓝图负责配置与表现。

- 引擎：UE 5.8（本机默认 `E:\UE_5.8`）· 主 IDE：JetBrains Rider · 版本控制：Git + Git LFS
- 主验证角色：Feixue（BaseMan 为测试替身）· 验证地图：`DevelopMap_1`

## 快速开始

```powershell
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemoEditor Win64 Development "<repo>\ActionDemo.uproject" -WaitMutex
```

然后用 Rider 打开 `ActionDemo.sln` 或直接启动编辑器打开 `DevelopMap_1`。完整构建/蓝图编译/自动化测试/验收流程：[docs/guides/build-and-verify.md](docs/guides/build-and-verify.md)。

## 文档地图

| 想知道… | 去这里 |
|---|---|
| 架构为什么长这样、战斗链路怎么走 | [docs/architecture/](docs/architecture/overview.md)（总览 · [运行链路](docs/architecture/combat-runtime.md)） |
| 类职责 / GameplayTag / 资产约定 / 测试清单 | [docs/reference/](docs/reference/modules.md)（[模块](docs/reference/modules.md) · [标签](docs/reference/gameplay-tags.md) · [资产](docs/reference/assets.md) · [测试](docs/reference/testing.md)） |
| 怎么构建验收 / 怎么加一个攻击动作 / 规范 | [docs/guides/](docs/guides/build-and-verify.md)（[构建验收](docs/guides/build-and-verify.md) · [新增动作](docs/guides/add-combat-action.md) · [规范](docs/guides/conventions.md)) |
| 为什么这么设计（决策记录） | [docs/decisions/](docs/decisions/README.md) |
| 现在做到哪了、接下来做什么 | [docs/plans/roadmap.md](docs/plans/roadmap.md)（[重构计划](docs/plans/refactoring-plan.md)） |
| AI 代理协作规范 | [AGENTS.md](AGENTS.md)（Claude Code 入口：`CLAUDE.md`） |

维护约定（重要）：一份信息只放一处，其余用链接；`git log` 是唯一变更历史；决策进 ADR。详见 [docs/guides/conventions.md](docs/guides/conventions.md) 的文档维护规则。

## 仓库布局

```
Source/ActionDemo/        Runtime 模块（Core/Character/Components/AbilitySystem/Tree/Game/AI/Animation/Equipment/Tests）
Source/ActionDemoEditor/  Editor 模块（Runtime Data Panel、资产校验器）
Content/ActionDemo/       项目资产（双角色内容组织见 docs/reference/assets.md）
Config/                   项目配置（标签全部 Native 声明，ini 不含标签）
docs/                     本文档系统（architecture / reference / guides / decisions / plans）
```

## 当前状态

已验收的战斗基线（连段、命中-伤害-受击-死亡闭环、锁敌全链、敌人 AI 首版）与进行中事项见 [docs/plans/roadmap.md](docs/plans/roadmap.md)。
