# ADR-0024: AD MotionWarping 统一窗口级碰撞与落点校验

- 状态：已被 ADR-0025 取代（2026-08-29）
- 背景：攻击的 Motion Warping 目标是独立于镜头锁定的动作事实。部分攻击必须越过敌人，但原生 MotionWarping 不表达“此窗口忽略敌人”或“墙体前安全回退”，直接关 Pawn 碰撞会影响其他移动与重叠窗口。
- 决策：项目内容统一使用 `UADAnimNotifyState_MotionWarping`。它继承原生状态并保留 Root Motion Modifier 行为，只在 Modifier 生命周期旁挂接角色级碰撞作用域和胶囊 Sweep。每个窗口可选择忽略全部 `AADEnemyCharacter`，默认关闭；落点校验默认开启，墙体或其他非敌人阻挡时把该窗口的 Warp Target 暂时回退到命中前 `LandingClearance`，默认 2 cm。忽略敌人时允许最终位置与敌人胶囊重叠，窗口结束立即恢复原有移动碰撞。
- 后果：动作资产可为穿敌技显式开启 `bIgnoreEnemyCollision`，普通攻击仍保留敌人阻挡。作用域以 Modifier 引用计数管理，保留已有 MoveIgnore 关系，并在取消、死亡、EndPlay 和动态生成敌人路径下回收/维护；任何新的项目 MotionWarping 资产不得使用原生通知。动态/组件 Target 在回退结束时仅当未被外部更新才恢复，避免破坏 Follow Component。
