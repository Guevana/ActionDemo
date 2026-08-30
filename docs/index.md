# ActionDemo 文档中心

这里是项目文档的内部统一入口。根目录 README 负责最短上手，本页负责把问题路由到唯一权威文档。

## 从哪里开始

- 第一次运行项目：[首次运行](tutorials/first-run.md)。
- 理解整体设计：[架构总览](architecture/overview.md) 与 [战斗运行时链路](architecture/combat-runtime.md)。
- 查询当前事实：[当前能力](reference/capabilities.md)、[模块职责](reference/modules.md)、[GameplayTag](reference/gameplay-tags.md)、[资产约定](reference/assets.md)、[测试与校验](reference/testing.md)。
- 执行具体工作：[构建与验收](guides/build-and-verify.md)、[新增攻击动作](guides/add-combat-action.md)、[录制战斗特写 Sequence](guides/author-combat-sequence.md)、[文档维护](guides/maintain-docs.md)、[故障排查](guides/troubleshooting.md)。
- 理解设计取舍：[ADR 索引](decisions/README.md)。
- 查看未完成工作：[路线图](plans/roadmap.md)。

## 文档边界

| 分区 | 回答的问题 | 不应该包含 |
|---|---|---|
| `tutorials/` | 新人如何完成一次完整学习流程 | 零散参考表 |
| `guides/` | 如何完成一个明确任务 | 架构历史和当前进度 |
| `reference/` | 当前可核查事实是什么 | 未来计划和变更历史 |
| `architecture/` | 系统为什么这样设计、如何协作 | 可从源码直接生成的清单 |
| `decisions/` | 当时为什么做出架构决策 | 日常实现记录 |
| `plans/` | 接下来还需要做什么 | 已完成阶段的历史档案 |

事实源和自动检查映射见 [`_meta/contracts.yml`](_meta/contracts.yml)，项目术语见 [`_meta/terminology.yml`](_meta/terminology.yml)。
