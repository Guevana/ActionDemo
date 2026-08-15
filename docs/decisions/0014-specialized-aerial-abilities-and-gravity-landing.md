# ADR-0014: 专用空战 Ability 与重力下落攻击

- 状态：已接受
- 背景：统一 `AerialSettings` 和角色级空战配置把普通攻击、普通空攻、下落攻击与高度校准策略集中在 AttackBase，导致大量只服务单个动作的参数；Flying 下的手工下降补偿也无法可靠跨越高低平台。
- 决策：AttackBase 只保留通用攻击生命周期；普通空攻与固定三阶段下落攻击分别由 `UADGameplayAbility_AerialAttackBase`、`UADGameplayAbility_LandingAttack` 表达。空战组件只持有会话事实和入口解析；下落攻击切换 Falling，由 CharacterMovement 重力和碰撞权威落地。移除 ActionData 空战设置、角色级空战配置与 AerialAnchor 高度归一化。
- 后果：每个空攻只需配置入口策略与连段族，特殊动画协议通过子类扩展；下落攻击可跨任意高度使用原生落地。代价是现有 GA 必须重设父类，旧空战配置不提供兼容迁移，并且下落攻击动画的竖直根运动在 Falling 中不参与胶囊移动。
