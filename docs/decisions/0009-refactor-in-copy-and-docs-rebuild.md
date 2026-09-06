# ADR-0009: 重构在项目副本执行；文档系统重建

- 状态：已接受（2026-07-26；阶段提交与验收流程部分已被 [ADR-0038](0038-scoped-project-constraints.md) 取代）
- 背景：全面审计（`docs/plans/refactoring-plan.md`）确认项目存在文档失真、死代码、正确性缺陷、资产组织失控与配置残留；直接在原仓库重构风险高。旧文档系统（ProjectContext + 60KB 单体 ProjectWiki + 手写决策/变更台账 + 多份重叠入口）维护成本高且已系统性失真。
- 决策：重构在完整副本 `ActionDemo_Refactor` 的 `refactor` 分支上按阶段执行（R0-R5 已完成，每阶段独立提交并通过编译/蓝图/测试验收），原仓库不动，合并时机由项目所有者决定。文档系统整体重建：按 Diátaxis 分区（architecture/reference/guides/plans）+ ADR 决策记录；**git log 是唯一变更历史**，不再维护手写台账；reference 文档标注核对方式与日期；旧 ProjectContext.md、ProjectWiki.md 与历史架构评审稿废弃删除（内容已提炼进新体系，git 历史可查）。
- 后果：文档维护从"每次改动更新巨型 Wiki 表"降为"改哪块更新哪个小文件 + 决策补一个 ADR"。代价：旧 Wiki 的逐条历史不再有单文件视图（需要时查 git 历史中的 `ProjectWiki.md`）。
