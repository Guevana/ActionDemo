#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "Components/Combat/ADCombatHitTypes.h"
#include "ADCharacterBase.generated.h"

class UADGameplayAbility;
class UADAbilityQueueComponent;
class UADAbilitySystemComponent;
class UADBaseAttributeSet;
class UADCombatComponent;
class UADHitDetectionComponent;
class UADTargetingComponent;
class UADWeaponManagerComponent;
class UADCharacterStateTagComponent;
class UMotionWarpingComponent;
class AADWeaponBase;
class AADCharacterBase;
struct FOnAttributeChangeData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADCharacterDeathSignature, AADCharacterBase*, DeadCharacter);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FADAttributeChangedSignature, float, OldValue, float, NewValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FADDamageDealtSignature, const FADDamageDealtResult&, DamageResult);

/**
 * 所有战斗实体的统一角色基类。
 * 该类只负责组装战斗相关组件，并暴露统一访问接口。
 */
UCLASS()
class ACTIONDEMO_API AADCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AADCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADAbilitySystemComponent* GetADAbilitySystemComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADCombatComponent* GetCombatComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADAbilityQueueComponent* GetAbilityQueueComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADTargetingComponent* GetTargetingComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADHitDetectionComponent* GetHitDetectionComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADWeaponManagerComponent* GetWeaponManagerComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADCharacterStateTagComponent* GetCharacterStateTagComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UMotionWarpingComponent* GetMotionWarpingComponent() const;

	UFUNCTION(BlueprintPure, Category = "ActionDemo|Character")
	UADBaseAttributeSet* GetADBaseAttributeSet() const;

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

	/** 攻击方造成实际伤害时广播（在目标侧扣血完成后回传）。 */
	UPROPERTY(BlueprintAssignable, Category = "ActionDemo|Combat")
	FADDamageDealtSignature OnDamageDealt;

protected:
	virtual void BeginPlay() override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	/** 角色的 GAS 组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADAbilitySystemComponent> AbilitySystemComponent;

	/** 当前角色运行时使用的 AttributeSet 类型，可在蓝图子类中选择 Player/Enemy/其他派生属性集。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attributes")
	TSubclassOf<UADBaseAttributeSet> AttributeSetClass;

	/** 运行时由 ASC 创建并注册的属性集实例。 */
	UPROPERTY()
	TObjectPtr<UADBaseAttributeSet> AttributeSet;

	/** 战斗主控组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADCombatComponent> CombatComponent;

	/** 输入缓冲组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADAbilityQueueComponent> AbilityQueueComponent;

	/** 锁敌组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADTargetingComponent> TargetingComponent;

	/** 命中检测组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADHitDetectionComponent> HitDetectionComponent;

	/** 武器管理组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADWeaponManagerComponent> WeaponManagerComponent;

	/** 稳定角色状态标签同步组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UADCharacterStateTagComponent> CharacterStateTagComponent;

	/** Motion Warping 目标管理组件。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ActionDemo|Components")
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent;
	
	/** 角色启动时授予的 Ability 列表。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Ability")
	TArray<TSubclassOf<UADGameplayAbility>> StartupAbilities;
	
	/** 角色启动时应用到自身的属性 GameplayEffect。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionDemo|Attributes")
	TArray<TSubclassOf<UGameplayEffect>> StartupAttributeEffects;

	/** 初始化 GAS ActorInfo。 */
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Character")
	virtual void InitializeAbilityActorInfo();
	
	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Character")
	virtual void GrantStartupAbilities();

	UFUNCTION(BlueprintCallable, Category = "ActionDemo|Character")
	virtual void ApplyStartupAttributeEffects();

	/** 授予一组 Ability 类（同类去重）；玩家与敌人的启动授予统一走这里，不要各自复制授予循环。 */
	void GrantAbilityClasses(const TArray<TSubclassOf<UADGameplayAbility>>& AbilityClasses);

	/** 以自身为来源把一组 GE 应用到自身 ASC；启动属性配置统一走这里。 */
	void ApplyEffectClassesToSelf(const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses);

	void BindAttributeDelegates();

	void HandleHealthChanged(const FOnAttributeChangeData& ChangeData);
	void HandleMaxHealthChanged(const FOnAttributeChangeData& ChangeData);
	void HandleAttackPowerChanged(const FOnAttributeChangeData& ChangeData);
	void HandleDefenseChanged(const FOnAttributeChangeData& ChangeData);
	void HandleToughnessChanged(const FOnAttributeChangeData& ChangeData);

	UPROPERTY(BlueprintReadOnly, Category = "ActionDemo|Character")
	bool bIsDead = false;

	bool bAttributeDelegatesBound = false;
	
	bool bStartupAbilitiesGranted = false;
};
