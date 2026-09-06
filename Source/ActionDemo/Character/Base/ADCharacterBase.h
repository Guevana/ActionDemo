#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADCharacterBase.generated.h"

class UADAbilityQueueComponent;
class UADAbilitySystemComponent;
class UADBaseAttributeSet;
class UADAerialCombatComponent;
class UADCombatComponent;
class UADCombatTimeComponent;
class UADHitDetectionComponent;
class UADAttackPredictionComponent;
class UADDefenseComponent;
class UADTargetingComponent;
class UADCombatAudioComponent;
class UADCombatVFXComponent;
class UADCharacterStateTagComponent;
class UADMotionWarpingCollisionScopeComponent;
class UADCharacterDefinition;
class UMotionWarpingComponent;
class UStateTreeComponent;
class AADCharacterBase;
struct FOnAttributeChangeData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADCharacterDeathSignature, AADCharacterBase*, DeadCharacter);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADAttributeChangedSignature, float, OldValue, float, NewValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADDamageResolvedSignature, const FADDamageResult&, DamageResult);

/**
 * 所有战斗实体的统一角色基类。
 * 该类只负责组装战斗相关组件，并暴露统一访问接口。
 */
UCLASS()
class ACTIONDEMO_API AADCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="ActionDemo|Character")
	UADCombatTimeComponent* GetCombatTimeComponent() const { return CombatTimeComponent; }
	UADAttackPredictionComponent* GetAttackPredictionComponent() const { return AttackPredictionComponent; }
	UADDefenseComponent* GetDefenseComponent() const { return DefenseComponent; }

	AADCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADAbilitySystemComponent* GetADAbilitySystemComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADCombatComponent* GetCombatComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADAerialCombatComponent* GetAerialCombatComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADAbilityQueueComponent* GetAbilityQueueComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADTargetingComponent* GetTargetingComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADHitDetectionComponent* GetHitDetectionComponent() const;

	/** 战斗音频组件：播放攻击瞬态音与命中音。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADCombatAudioComponent* GetCombatAudioComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADCombatVFXComponent* GetCombatVFXComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADCharacterStateTagComponent* GetCharacterStateTagComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UMotionWarpingComponent* GetMotionWarpingComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADMotionWarpingCollisionScopeComponent* GetMotionWarpingCollisionScopeComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADBaseAttributeSet* GetADBaseAttributeSet() const;

	/** 当前角色使用的不可变装配配方。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character|Definition")
	UADCharacterDefinition* GetCharacterDefinition() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character|Definition")
	bool IsCharacterDefinitionAssembled() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	bool IsDead() const;

	/** 通用战斗目标存活校验：目标有效、不是 IgnoredActor、是战斗角色且未死亡。全项目统一入口，不要再各自复制该判定。 */
	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	static bool IsAliveCombatTarget(const AActor* Candidate, const AActor* IgnoredActor = nullptr);

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	bool IsHitReacting() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ActionDemo|Character")
	void HandleDeath();
	virtual void HandleDeath_Implementation();

	UFUNCTION(BlueprintImplementableEvent, Category = "ActionDemo|Character", meta = (DisplayName = "On Death"))
	void K2_OnDeath();

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Character")
	FADCharacterDeathSignature OnCharacterDeath;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Attributes")
	FADAttributeChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Attributes")
	FADAttributeChangedSignature OnMaxHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Attributes")
	FADAttributeChangedSignature OnAttackPowerChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Attributes")
	FADAttributeChangedSignature OnDefenseChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Attributes")
	FADAttributeChangedSignature OnToughnessChanged;

	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Attributes")
	FADAttributeChangedSignature OnMoveSpeedChanged;

	/** 攻击方收到目标侧明确结算的完整伤害结果（不通过 Health 差值推断）。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Combat")
	FADDamageResolvedSignature OnDamageResolved;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="ActionDemo|Components")
	TObjectPtr<UADCombatTimeComponent> CombatTimeComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="ActionDemo|Components")
	TObjectPtr<UADAttackPredictionComponent> AttackPredictionComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="ActionDemo|Components")
	TObjectPtr<UADDefenseComponent> DefenseComponent;
	virtual void PreInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	/** 角色的 GAS 组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADAbilitySystemComponent> AbilitySystemComponent;

	/** 当前角色运行时使用的 AttributeSet 类型，可在蓝图子类中选择 Player/Enemy/其他派生属性集。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attributes")
	TSubclassOf<UADBaseAttributeSet> AttributeSetClass;

	/** 角色的统一装配配方，是 AttributeSet、Ability、GE、StateTree 和输入配置的唯一来源。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Character|Definition")
	TObjectPtr<UADCharacterDefinition> CharacterDefinition = nullptr;

	/** 运行时由 ASC 创建并注册的属性集实例。 */
	UPROPERTY()
	TObjectPtr<UADBaseAttributeSet> AttributeSet;

	/** 战斗主控组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADCombatComponent> CombatComponent;

	/** 空战周期、动作 Serial 与落地探测组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADAerialCombatComponent> AerialCombatComponent;

	/** 输入缓冲组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADAbilityQueueComponent> AbilityQueueComponent;

	/** 锁敌组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADTargetingComponent> TargetingComponent;

	/** 命中检测组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADHitDetectionComponent> HitDetectionComponent;

	/** 战斗音频组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADCombatAudioComponent> CombatAudioComponent;

	/** Montage 驱动的战斗特效生命周期组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADCombatVFXComponent> CombatVFXComponent;

	/** 稳定角色状态标签同步组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADCharacterStateTagComponent> CharacterStateTagComponent;

	/** Motion Warping 目标管理组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent;

	/** AD MotionWarping 窗口的敌人忽略碰撞和落点保护作用域。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADMotionWarpingCollisionScopeComponent> MotionWarpingCollisionScopeComponent;
	
	/** 初始化 GAS ActorInfo。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Character")
	virtual void InitializeAbilityActorInfo();

	/** Player 子类覆盖以让基类在统一时序内配置并启动其 StateTree。 */
	virtual UStateTreeComponent* GetDefinitionStateTreeComponent() const;

	/** PreInitializeComponents 阶段只写配置，不授予 Ability/GE，也不启动逻辑。 */
	void ConfigureCharacterDefinitionBeforeBeginPlay();

	/** 按 Definition 授予 AbilitySet 和专属启动 GE，并保存可回收句柄。 */
	void AssembleCharacterDefinition();

	/** 在 Ability/GE 就绪后启动 Definition 配置的 StateTree。 */
	void FinalizeCharacterDefinitionAssembly();

	/** Definition 装配就绪后由具体角色刷新其所属系统（例如 PlayerController 的输入映射）。 */
	virtual void HandleCharacterDefinitionAssemblyReady();

	/** 显式反装配或 EndPlay 时回收本实例由 Definition 创建的所有运行时句柄。 */
	void DeassembleCharacterDefinition();

	void BindAttributeDelegates();

	void HandleHealthChanged(const FOnAttributeChangeData& ChangeData);
	void HandleMaxHealthChanged(const FOnAttributeChangeData& ChangeData);
	void HandleAttackPowerChanged(const FOnAttributeChangeData& ChangeData);
	void HandleDefenseChanged(const FOnAttributeChangeData& ChangeData);
	void HandleToughnessChanged(const FOnAttributeChangeData& ChangeData);
	void HandleMoveSpeedChanged(const FOnAttributeChangeData& ChangeData);

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Character")
	bool bIsDead = false;

	bool bAttributeDelegatesBound = false;

	/** 每个 AbilitySet 的授予句柄必须随角色实例释放，不能跨重生复用。 */
	TArray<FADAbilitySetGrantedHandles> DefinitionAbilitySetGrantedHandles;

	/** Definition 专属 StartupGameplayEffects 的可回收句柄。 */
	FADAbilitySetGrantedHandles DefinitionStartupGameplayEffectGrantedHandles;

	bool bCharacterDefinitionConfigured = false;
	bool bCharacterDefinitionAssembled = false;

#if WITH_DEV_AUTOMATION_TESTS
	friend class FADCharacterDefinitionAssemblyTest;
#endif
};
