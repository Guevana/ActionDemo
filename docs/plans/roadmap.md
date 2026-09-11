# 路线图

本文件是未完成工作和实施状态的唯一计划入口。当前已经能够验证的能力见 [reference/capabilities.md](../reference/capabilities.md)；完成的阶段从本文件删除，历史由 Git 保存。

## 近期工作

| 事项 | 状态 | 完成条件 |
|---|---|---|
| EliteSwordsman StateTree 攻防闭环 | 验证中 | 独立 57 个资产冷加载校验通过；Editor 构建、全量蓝图编译（0/0/0）、39 项 NullRHI 自动化通过（`Saved/Logs/DocsFull-Automation.log`）。47 项测试按脚本核对，每项的最新日志结果均为 Success：全量 46 项 RHI 运行中 `Defense.PIE` 失败（`EliteAcceptanceRHI.log`），修复后单独复测通过（`EliteDefenseFinalRHI.log`），另补测 DefenseMatrix（`EliteDefenseMatrixRHI.log`）；五招 30/60/120 FPS 生命周期、防御时机矩阵、霸体内 GAS 扣血、迟到通知和三分钟自主对战已覆盖。仍须处理部分招式低帧率下命中采样达到 16 次上限的 Warning（`EliteLifecycleFinalRHI.log`、`EliteDefenseMatrixRHI.log`），补齐刀刃/提示视觉校准、反馈前后武器轨迹对比及障碍物、背后、空中等手动 PIE。Full 已执行，最终全项目 DataValidation 仍因既有 Burst02 时长 Error 返回 1；不能标为完整验收 |
| CommonMelee 旧受击 Montage 引用 | 待核查 | 强敌依赖审计发现 `GA_Enemy_ReceiveHit` 的资产注册表仍含缺失 `Anim_ARPGSamurai_Hit2_Montage` 的硬包引用（`EliteAssetAuditFinal.log` 的 `hard=True`），而全项目 DataValidation 对该资产报告有效；确认序列化残留位置后通过编辑器修复，保留 CommonMelee 回归 |
| `AM_Feixue_Burst02` Combat Sequence 时长校验 | 待验证 | 调整 `AD Combat Sequence` 通知窗口或 `LS_Feixue_Burst` 播放范围，使时长差不超过一个显示帧；当前 DataValidation 因该既有 Error 返回 1 |
| 近战预测、Burst06 与 Sp 弹刀、完美闪避迁移 | 待验证 | 用户 PIE 已确认招式逻辑正常；本次强敌 AI 改造已解除此前阻挡弹刀的敌人 AI 问题，但 `Defense.PIE` 只覆盖通用近战敌人，弹刀与完美闪避的玩家实机手感仍待补测；补齐 30/60/120 FPS 轨迹及多人性能验证。Editor／蓝图编译、非 PIE 自动化与文档 Fast 已通过，Full 仍受上述 Burst02 时长错误阻挡 |
| Feixue 普攻 1–3 正式刀光资产与最终接线 | 资产待配 | Niagara 播放系统已验收；待新建正式刀光 Niagara、配置三段 Montage/Profile 并完成视觉与 DataValidation 验收 |
| HitBox 命中 VFX 表现接触点 | 计划中 | 当 Sweep 以 `bStartPenetrating` 命中时，从检测形状与目标碰撞体解析稳定的表面接触点和法线，替代当前 Actor Root 回退；保留原始 `FHitResult` 与伤害语义，并增加起始重叠的 HitBox 集成测试 |
| 动作 Camera Frame 动态参数、连段/大招镜头资产与回归 | C++ 首版 | `ADAnimNotifyState_CameraFrame.NotifyTick` 驱动 `UADCameraParameterProvider`，通过 Camera Evaluation Data 动态写 Rig 参数；`ADCombatCameraComponent` 管理实例与重叠视角锁；待具体 Provider 资产、编辑器回归与自动化覆盖 |
| 锁敌 Locomotion 朝向门控 PIE 回归 | C++ 首版 | 锁敌下攻击收刀、闪避、跳跃等 Montage 完整播放期不覆盖角色朝向，Montage 结束且非 Sprint 后恢复面向目标；目标、镜头与移动映射不中断 |
| NiagaraMagicalSlashes 第三方包缺失软引用 | 待修复 | 修复 `M_CutSlash_01` 指向拼错目录的 `T_Slash1`，并补齐或移除 `MI_Rock` 对缺失 `T_Fire_Tiled_D` 的引用；本次 ProjectOnly DataValidation 未报告这两项，不据此视为第三方源包已修复 |
| 已泄露 Android FileServer SecurityToken 处置 | 计划中 | 两个仓库历史中的令牌完成作废和重新生成 |

## 范围外

处决、Boss 阶段、完整数值成长以及联机复制与预测需要单独立项，不混入当前重构阶段。
