# 路线图

本文件是未完成工作和实施状态的唯一计划入口。当前已经能够验证的能力见 [reference/capabilities.md](../reference/capabilities.md)；完成的阶段从本文件删除，历史由 Git 保存。

## 近期工作

| 事项 | 状态 | 完成条件 |
|---|---|---|
| Feixue 完美闪避判定与表现 | 计划中 | 接入可靠的受击前判定信号，配置前/后完美闪避 Montage，并通过完美闪避事件、免伤与动画表现 PIE 回归 |
| Skill 输入闭环表现验收 | 待验证 | `IA_Skill → Input.Skill → GA_CommonSkill → DA_Feixue_CommonSkill` 在 PIE 中通过 |
| Feixue 形态切换（CommonStyle/BurstStyle） | 计划中 | 两个切换攻击 GA（进入 Common/Burst）蓝图与 ActionData 接线完成，默认形态为 CommonStyle，PIE 中 ASC 标签精确互斥切换且 StateTree 按形态分支 |
| 镜头系统迁移 C++ 端：Camera Frame 动态参数、锁敌 GCS、连段/大招生命周期、校验器与测试 | C++ 首版 | `ADAnimNotifyState_CameraFrame.NotifyTick` 驱动 `UADCameraParameterProvider`，通过 Camera Evaluation Data 动态写 Rig 参数；`ADCombatCameraComponent` 管理实例与重叠视角锁；待具体 Provider 资产、编辑器回归与自动化覆盖 |
| 镜头系统迁移编辑器侧：第三人称/锁敌/连段/大招相机 rig 资产与蓝图接线 | 计划中 | `CR_ThirdPerson` + `CA_PlayerFollow` 接入玩家蓝图；连段/大招 rig 配到 Montage 的 `AD Camera Frame` 通知；PIE 冒烟普通跟随与移动一致 |
| 已泄露 Android FileServer SecurityToken 处置 | 计划中 | 两个仓库历史中的令牌完成作废和重新生成 |

## 范围外

弹刀、处决、Boss 阶段、完整数值成长以及联机复制与预测需要单独立项，不混入当前重构阶段。
