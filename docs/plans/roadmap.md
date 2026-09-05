# 路线图

本文件是未完成工作和实施状态的唯一计划入口。当前已经能够验证的能力见 [reference/capabilities.md](../reference/capabilities.md)；完成的阶段从本文件删除，历史由 Git 保存。

## 近期工作

| 事项 | 状态 | 完成条件 |
|---|---|---|
| `AM_Feixue_Burst02` Combat Sequence 时长校验 | 待验证 | 调整 `AD Combat Sequence` 通知窗口或 `LS_Feixue_Burst` 播放范围，使时长差不超过一个显示帧；当前 DataValidation 因该既有 Error 返回 1 |
| 近战预测、Burst06 与 Sp 弹刀、完美闪避迁移 | 待验证 | 用户 PIE 已确认招式逻辑正常；敌人 AI 问题阻碍弹刀效果完整验收，修复 AI 后补测弹刀与完美闪避效果；补齐 30/60/120 FPS 轨迹及多人性能验证。Editor／蓝图编译、非 PIE 自动化与文档 Fast 已通过，Full 仍受上述 Burst02 时长错误阻挡 |
| Feixue 普攻 1–3 正式刀光资产与最终接线 | 资产待配 | Niagara 播放系统已验收；待新建正式刀光 Niagara、配置三段 Montage/Profile 并完成视觉与 DataValidation 验收 |
| HitBox 命中 VFX 表现接触点 | 计划中 | 当 Sweep 以 `bStartPenetrating` 命中时，从检测形状与目标碰撞体解析稳定的表面接触点和法线，替代当前 Actor Root 回退；保留原始 `FHitResult` 与伤害语义，并增加起始重叠的 HitBox 集成测试 |
| 动作 Camera Frame 动态参数、连段/大招镜头资产与回归 | C++ 首版 | `ADAnimNotifyState_CameraFrame.NotifyTick` 驱动 `UADCameraParameterProvider`，通过 Camera Evaluation Data 动态写 Rig 参数；`ADCombatCameraComponent` 管理实例与重叠视角锁；待具体 Provider 资产、编辑器回归与自动化覆盖 |
| 锁敌 Locomotion 朝向门控 PIE 回归 | C++ 首版 | 锁敌下攻击收刀、闪避、跳跃等 Montage 完整播放期不覆盖角色朝向，Montage 结束且非 Sprint 后恢复面向目标；目标、镜头与移动映射不中断 |
| NiagaraMagicalSlashes 第三方包缺失软引用 | 待修复 | 修复 `M_CutSlash_01` 指向拼错目录的 `T_Slash1`，并补齐或移除 `MI_Rock` 对缺失 `T_Fire_Tiled_D` 的引用；当前 DataValidation 因这两项既有 Error 返回 1 |
| 已泄露 Android FileServer SecurityToken 处置 | 计划中 | 两个仓库历史中的令牌完成作废和重新生成 |

## 范围外

处决、Boss 阶段、完整数值成长以及联机复制与预测需要单独立项，不混入当前重构阶段。
