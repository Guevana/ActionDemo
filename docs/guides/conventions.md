# 编码、命名与文档维护规范

本文件保存长期稳定规则；改变规则需要明确共识，影响架构治理时新增 ADR。

## C++

- 类名使用 `AD` 前缀与完整单词；Ability 统一 `UADGameplayAbility_<动作>`；接口文件使用 `ADXxxInterface.h`；数据资产类以 `Data` 结尾。
- UObject 成员使用 `UPROPERTY` 与 `TObjectPtr<T>`；运行态字段私有并通过访问器暴露。
- 日志只用 `LogActionDemo`；断言使用 `check/ensure` 表达不变量。
- 关键函数、关键状态和不直观逻辑使用中文注释；未定事项使用 `//TODO`。
- 迟到回调必须使用动作 Serial 或来源校验。
- 新增可取消动作必须走 `ActionData.CancelRules`，不得在角色类硬编码取消关系。

## 资产命名

前缀集合：`BP_ ABP_ AM_ AS_ BS_ SK_ SM_ PA_ M_ MI_ T_ NS_ GA_ GE_ DA_ ST_ IA_ IMC_ WBP_ SC_ CN_ ATN_`。

格式：`<前缀>_<角色|Shared|Enemy>_<用途>[_<序号>]`。角色代号使用唯一拼写 `Feixue`、`BaseMan`；禁止供应商 SKU、DCC 默认名和大小写混乱的拼音进入项目命名。

音频混音资产：SoundClass 用 `SC_`，SoundConcurrency 用 `CN_`，SoundAttenuation 用 `ATN_`（例如 `SC_Shared_Combat`、`CN_Shared_CombatHit`、`ATN_Shared_CombatHit`）。已导入的 SoundWave 保持导入时命名，不再移动或重命名。

## 提交纪律

- 每个阶段或功能独立提交，并运行 [构建与验收](build-and-verify.md)。
- 资产移动与运行逻辑修改不混提交。
- 大规模类移动、资产重定向、运行逻辑修改不在同一提交发生。
- 保留与当前任务无关的既有工作树修改。

## 文档维护

1. 事实源优先级是代码/资产、reference、其他文档。
2. 文档分区职责见 [文档中心](../index.md)，一份事实只维护一处。
3. 文档与事实源映射由 [`contracts.yml`](../_meta/contracts.yml) 维护。
4. 状态词与允许位置由 [`terminology.yml`](../_meta/terminology.yml) 维护。
5. 已完成计划从 plans 删除；历史由 Git 保存。
6. 新架构决策新增 ADR；不维护手写变更日志。
7. 可机械提取的路径、标签、测试名和索引必须接受自动检查。
8. 提交前运行 `Scripts/Docs/Verify-Docs.ps1 -Mode Fast`。

完整操作流程见 [维护文档系统](maintain-docs.md)。
