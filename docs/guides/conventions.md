# 编码、命名与文档维护规范

> 类型：How-to/规范。长期稳定规则；修改本文件需要 ADR 或明确共识。

## C++

- 类名 `AD` 前缀 + 完整单词；Ability 统一 `UADGameplayAbility_<动作>`；接口文件 `ADXxxInterface.h`；数据资产类 `...Data` 后缀；`Base` 统一后缀位。
- UObject 成员一律 `UPROPERTY` + `TObjectPtr<T>`；运行态字段私有并经访问器暴露（存量公共字段随 R7 收口）。
- 日志只用 `LogActionDemo`（`Core/ADLog.h`）；同类失败保持同级别。断言用 `check/ensure` 表达不变量，不用日志代替。
- 注释：关键函数、关键状态和不直观逻辑用中文注释；未定事项用 `//TODO`。
- 接口真实性：不得虚构模块/类/函数/标签/资产路径；不确定先查源码或 docs/reference。
- 迟到回调（通知/Task/Delay）必须用动作 Serial 或来源校验；新增可取消动作必须走 `ActionData.CancelRules`，不得在角色类堆战斗逻辑。

## 资产命名

前缀全局唯一：`BP_ ABP_ AM_(Montage) AS_(Sequence) BS_ SK_ SM_ PA_ M_ MI_ T_ NS_ GA_ GE_ DA_ ST_ IA_ IMC_ WBP_`。
格式 `<前缀>_<角色|Shared|Enemy>_<用途>[_<序号>]`；角色代号唯一拼写（`Feixue`、`BaseMan`）；禁止拼音大小写混拼、供应商 SKU 名、DCC 默认名入库；发现拼写错误资产名即在编辑器内改名并 Fix Up Redirectors。

## 提交纪律

- 每阶段/功能独立提交并跑 [build-and-verify.md](build-and-verify.md) 验收；资产移动与逻辑修改不混提交。
- 大规模类移动、资产重定向、运行逻辑修改三者不同时出现在一个提交。

## 文档维护规则（本文档系统的使用约定）

1. **事实源优先级：代码/资产 > 文档**。`docs/reference/*` 只记录从单个文件读不出来的约定与意图，每个文件头部标注核对方式与最后核对日期；发现不符，以代码为准并修文档。
2. **随代码更新，最小改动**：改动影响到哪个文档就在同一提交里更新哪个文档，不做全量巡检式更新。
3. **决策进 ADR**（`docs/decisions/`，一事一文，不可变；推翻旧决策时新建 ADR 并把旧文标记 `已被 XXXX 取代`）。**不再维护手写决策/变更台账——历史由 git log 承担。**
4. **状态词汇**（`已验收 / 待验证 / C++ 首版 / 资产待配 / 计划中 / 已废弃`）只出现在 [plans/roadmap.md](../plans/roadmap.md) 与 reference 表的状态列，不散落在正文。
5. **文档分区即用途**（Diátaxis）：`architecture/`=解释为什么，`reference/`=可核查事实，`guides/`=怎么做，`plans/`=还没做完的事，`decisions/`=为什么这么定。一份信息只放一处，其他地方用链接。
6. 临时探索、被放弃的分支、纯个人笔记不进 docs（个人笔记走 gitignore）。
