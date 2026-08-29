# ADR-0025: AD MotionWarping 仅保留穿敌碰撞作用域

- 状态：已接受
- 背景：ADR-0024 在自定义 MotionWarping 通知中增加了 Warp Target 落点 Sweep 与回退。运行时回归表明该额外路径会干扰攻击的原生平移 Warp，无法接受。
- 决策：`UADAnimNotifyState_MotionWarping` 只保留通知窗口级 `bIgnoreEnemyCollision`。它继续继承并转发引擎 Root Motion Modifier 的全部行为，但不再 Sweep、校验或改写 Warp Target，也不提供落点回退配置。
- 后果：需要穿敌的攻击可显式开启 `bIgnoreEnemyCollision`，普通攻击仍由原生角色移动碰撞处理。窗口以 Modifier 引用计数维护已有与动态生成敌人的双向 `MoveIgnore`，并在取消、死亡、EndPlay 回收；场景阻挡和最终落点完全由引擎原生 Root Motion 与角色移动处理。
