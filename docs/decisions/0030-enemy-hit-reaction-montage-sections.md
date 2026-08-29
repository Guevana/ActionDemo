# ADR-0030: 统一 Montage Section 持有敌人受击 Pose

- 状态：已被 ADR-0031 取代（2026-08-30）
- 背景：ADR-0029 让专属 AnimBP 根据受击阶段切换 AirHold/DownedHold Sequence Evaluator。StateTree、AnimBP 与 Montage 三方同时观察阶段时，更新顺序会造成短暂站立闪回、持续 Pose 错位和动作段重复起播。
- 决策：保留 StateTree 作为阶段唯一编排者、AnimNotify 作为动作段唯一完成信号，并将 CommonMelee 的全部受击表现收口到关闭 Auto Blend Out 的 `AM_EnemyHit`。新请求创建带 Reaction Serial 的新 Montage Instance；同一流程的物理/等待阶段只跳转 Section。AirHold 与 DownedHold 由两帧相同 Pose 的自循环 Section 持有，共享 AnimBP 不再读取受击阶段。由于 UE 5.8 当前 Schema 不提供 Transition Reactivation，活动 Task 在 Tick 中直接消费同类型的新请求并强制从当前动作 Section 起点重播。
- 后果：一次反应流程只有一个 Montage Session；同一 Serial 的 Downed→GettingUp 等状态切换必须保留 Session，新请求才终止旧实例。通知必须同时匹配 Montage、Instance ID、Reaction Serial、Section 与 Signal。动作 Section 缺通知时停在末帧并记录 Error，Hold Section 必须自循环且不得含反应通知；死亡和新合法请求可显式终止旧 Session。旧 `Event.Hit.React`、HitReact Ability 与分体 Montage 不再保留兼容权威。
