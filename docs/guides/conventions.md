# 编码、命名与文档维护规范

本文件保存可复用的实现约定。规则应说明适用范围；一次任务的路径、阶段安排或素材保留策略留在任务上下文中。影响架构或文档治理的变化使用 ADR，普通规范修正可随评审更新。

## C++

- 项目 C++ 类型在 UE 类型前缀后使用 `AD` 与完整单词；动作 Ability 使用 `UADGameplayAbility_<动作>`；接口文件使用 `ADXxxInterface.h`。数据资产沿用所属类型族的命名（如 `Data`、`Profile`、`Definition`），不为统一后缀改名既有类型。
- 需要 GC 跟踪的 UObject 强引用成员使用 `UPROPERTY` 与 `TObjectPtr<T>`；观察引用使用 `TWeakObjectPtr<T>`，按需加载的资产引用可使用软引用。运行态字段优先封装；反射、StateTree 实例数据等按框架访问要求声明。
- 日志只用 `LogActionDemo`；断言使用 `check/ensure` 表达不变量。
- 用中文注释解释不直观的状态约束和设计原因，避免复述函数名；未定事项使用 `//TODO`。
- 可能跨动作生命周期到达的回调须证明所属动作仍有效，具体身份校验与旧任务清理遵循 [战斗架构](../architecture/overview.md)；其他异步回调按所属对象或请求的生命周期校验，不强行引入战斗动作身份。
- 新增可取消动作必须走 `ActionData.CancelRules`，不得在角色类硬编码取消关系。

## 资产命名

常用前缀示例（非封闭集合）：`BP_ ABP_ AM_ AS_ BS_ SK_ SM_ PA_ M_ MI_ T_ NS_ GA_ GE_ DA_ ST_ IA_ IMC_ WBP_ SC_ CN_ ATN_`。其他资产类型沿用同类项目资产的前缀。

新建项目 Gameplay 资产建议使用 `<前缀>_<角色|Shared|Enemy>_<用途>[_<序号>]`，共享基础设施按用途命名。角色代号统一为 `Feixue`、`BaseMan`。第三方包与导入源素材可保留原名；不因命名规范批量重命名既有资产。

音频混音资产：SoundClass 用 `SC_`，SoundConcurrency 用 `CN_`，SoundAttenuation 用 `ATN_`（例如 `SC_Shared_Combat`、`CN_Shared_CombatHit`、`ATN_Shared_CombatHit`）。SoundWave 不要求为满足上述格式而改名；确需整理时遵循资产引用与 Redirector 验证流程。

## 提交纪律

- 以可评审、可回退的完整改动组织提交，验证范围见 [构建与验收](build-and-verify.md)。
- 大规模纯移动与行为修改优先拆开；移动所必需的引用或配置修复应随迁移一起提交，避免中间版本失效。
- 保留与当前任务无关的既有工作树修改。

## 文档维护

文档分区职责见 [文档中心](../index.md)，事实同步、契约范围与 ADR 更新流程统一见 [维护文档系统](maintain-docs.md)。
