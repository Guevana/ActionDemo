# ActionDemo

基于 Unreal Engine 5.8 的高机动 ARPG 战斗 Demo。GAS 执行动作，StateTree 负责宏观决策，组件持有运行时事实，动画通知提供动作时机；主验证角色为 Feixue。

## 快速开始

新环境从 [首次运行教程](docs/tutorials/first-run.md) 开始。已有环境可直接编译 Editor：

```powershell
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemoEditor Win64 Development "<repo>\ActionDemo.uproject" -WaitMutex
```

引擎不在默认路径时先探测本机 UE 5.8 安装，不要复制错误路径。完整编译、蓝图、测试与资产校验流程见 [构建与验收](docs/guides/build-and-verify.md)。

## 文档入口

- [文档中心](docs/index.md)：架构、参考、指南、决策与计划的统一导航。
- [当前能力](docs/reference/capabilities.md)：当前可用能力与验证入口。
- [路线图](docs/plans/roadmap.md)：只记录尚未完成的工作。
- [AI 协作规则](AGENTS.md)：所有编码代理的权威规则。

## 仓库布局

```text
Source/ActionDemo/        Runtime 模块
Source/ActionDemoEditor/  Editor 工具与资产校验器
Content/ActionDemo/       项目资产
Config/                   项目配置
docs/                     仓库内唯一文档事实源
Scripts/Docs/             文档验证入口
```

文档与代码一同版本化；历史由 Git 保存，不维护外部 Wiki 或手写变更台账。
