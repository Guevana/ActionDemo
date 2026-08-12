# 维护文档系统

本文面向人类和 AI，说明一次代码、资产或文档修改应如何同步事实并通过检查。

## 修改前

1. 从 [文档中心](../index.md) 找到对应权威文档。
2. 在 [`contracts.yml`](../_meta/contracts.yml) 查找目标文件或源码目录。
3. 先读取代码或资产事实源，再判断文档是否需要变化。
4. 检查工作树，保留与任务无关的既有修改。

## 修改时

- 只在一个地方维护一份事实，其他位置使用链接。
- 可从源码机械提取的名称和路径必须能被契约检查。
- reference 写当前事实；architecture 写原因和协作关系；guides 写操作；plans 只写未完成工作。
- 新架构决策使用 ADR；日常历史不写进文档。
- 不为“顺便巡检”扩大当前提交范围。

## 修改后

运行快速检查：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Fast
```

需要检查外部链接时：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Network
```

涉及源码语义、UE 资产或合入验收时：

```powershell
.\Scripts\Docs\Verify-Docs.ps1 -Mode Full
```

最后对照 `git diff`，确认没有重复事实、无关格式化或意外资产修改。

## 新增文档

1. 选择正确分区。
2. 把文件加入 `mkdocs.yml` 导航。
3. 若文档依赖代码或资产事实，将其加入 contracts。
4. 若引入新项目术语，将其加入 terminology。
5. 运行 Fast，并故意制造一次目标错误确认新增检查有效。
