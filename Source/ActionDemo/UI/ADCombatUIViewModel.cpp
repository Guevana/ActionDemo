#include "UI/ADCombatUIViewModel.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Input/ADAbilityQueueComponent.h"
#include "Engine/World.h"
#include "Game/ADPlayerController.h"
#include "GameplayAbilitySpec.h"
#include "GameplayEffect.h"
#include "HAL/PlatformTime.h"
#include "TimerManager.h"

namespace
{
constexpr float AbilityRefreshIntervalSeconds = 0.1f;
}

void UADCombatUIViewModel::BindToCharacter(
	AADPlayerController* Controller,
	AADPlayerCharacter* Character,
	UADCombatUIConfigData* Config)
{
	// SetPawn、OnPossess 和装配完成可在同一帧通知同一个绑定。
	if (HasSnapshot() && BoundCharacter == Character && BoundController == Controller && BoundConfig == Config
		&& BoundAbilitySystem == Character->GetADAbilitySystemComponent())
	{
		return;
	}
	Unbind();
	if (!IsValid(Character) || Config == nullptr)
	{
		return;
	}

	UADAbilitySystemComponent* AbilitySystem = Character->GetADAbilitySystemComponent();
	if (AbilitySystem == nullptr)
	{
		return;
	}

	BoundCharacter = Character;
	BoundAbilitySystem = AbilitySystem;
	BoundConfig = Config;
	BindInputObservation(Controller);
	BuildInitialSnapshots();
	BindRuntimeDelegates();
	StartRefreshTimer();
	OnFullSnapshotReady.Broadcast();
}

void UADCombatUIViewModel::BindInputObservation(AADPlayerController* Controller)
{
	BoundController = Controller;
	if (Controller != nullptr)
	{
		// 输入意图由 Controller 广播；ViewModel 只订阅，不参与分发决策。
		Controller->OnCombatInputObserved.AddUniqueDynamic(
			this, &UADCombatUIViewModel::HandleCombatInputObserved);
	}

	if (UADAbilityQueueComponent* Queue = GetBoundQueueComponent())
	{
		// 消费发生在 CombatComponent 内部，Controller 看不到，因此订阅缓冲组件自身。
		BufferedInputConsumedHandle = Queue->OnBufferedInputConsumed.AddUObject(
			this, &UADCombatUIViewModel::HandleBufferedInputConsumed);
	}
}

UADAbilityQueueComponent* UADCombatUIViewModel::GetBoundQueueComponent() const
{
	const AADPlayerCharacter* Character = BoundCharacter.Get();
	return Character != nullptr ? Character->GetAbilityQueueComponent() : nullptr;
}

void UADCombatUIViewModel::HandleCombatInputObserved(
	const FGameplayTag InputTag,
	const EADInputDispatchMode DispatchMode,
	const bool bAccepted)
{
	FADUIInputObservation Observation;
	Observation.InputTag = InputTag;
	Observation.DispatchMode = DispatchMode;
	Observation.bAccepted = bAccepted;
	OnInputObserved.Broadcast(Observation);

	// 入队会立刻改变槽位，不必等下一次定时刷新。
	RefreshBufferedInputState();
}

void UADCombatUIViewModel::HandleBufferedInputConsumed(const FADBufferedInputSnapshot& Snapshot)
{
	RefreshBufferedInputState();
}

void UADCombatUIViewModel::RefreshBufferedInputState()
{
	FADUIBufferedInputState NewState;
	if (const UADAbilityQueueComponent* Queue = GetBoundQueueComponent())
	{
		FADBufferedInputSnapshot Snapshot;
		if (Queue->PeekFreshBufferedInput(Snapshot))
		{
			NewState.bHasBufferedInput = true;
			NewState.InputTag = Snapshot.InputTag;
			NewState.Revision = static_cast<int64>(Snapshot.Revision);

			const double ElapsedSeconds =
				FPlatformTime::Seconds() - Snapshot.BufferedAtSeconds;
			const double LifetimeSeconds = Queue->BufferedInputLifetime;
			if (LifetimeSeconds > 0.0)
			{
				NewState.RemainingSeconds = FMath::Max(
					static_cast<float>(LifetimeSeconds - ElapsedSeconds), 0.0f);
				NewState.NormalizedRemaining = FMath::Clamp(
					static_cast<float>((LifetimeSeconds - ElapsedSeconds) / LifetimeSeconds),
					0.0f,
					1.0f);
			}
			else
			{
				// 生命周期非正表示不过期，倒计时条保持满格。
				NewState.NormalizedRemaining = 1.0f;
			}
		}
	}

	if (AreBufferedInputStatesEqual(BufferedInputState, NewState))
	{
		return;
	}

	BufferedInputState = NewState;
	OnBufferedInputChanged.Broadcast(BufferedInputState);
}

void UADCombatUIViewModel::Unbind()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AbilityRefreshTimerHandle);
	}

	if (UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get())
	{
		for (const FAttributeDelegateBinding& Binding : AttributeDelegateBindings)
		{
			AbilitySystem->GetGameplayAttributeValueChangeDelegate(Binding.Attribute).Remove(Binding.Handle);
		}
		AbilitySystem->AbilityCommittedCallbacks.Remove(AbilityCommittedHandle);
		AbilitySystem->OnAbilityEnded.Remove(AbilityEndedHandle);
		AbilitySystem->OnActiveGameplayEffectAddedDelegateToSelf.Remove(ActiveEffectAddedHandle);
		AbilitySystem->OnAnyGameplayEffectRemovedDelegate().Remove(ActiveEffectRemovedHandle);
	}

	// 输入观察必须在 BoundCharacter 复位之前摘除：GetBoundQueueComponent 依赖它。
	if (AADPlayerController* Controller = BoundController.Get())
	{
		Controller->OnCombatInputObserved.RemoveDynamic(
			this, &UADCombatUIViewModel::HandleCombatInputObserved);
	}
	if (UADAbilityQueueComponent* Queue = GetBoundQueueComponent())
	{
		Queue->OnBufferedInputConsumed.Remove(BufferedInputConsumedHandle);
	}

	AttributeDelegateBindings.Reset();
	AbilityCommittedHandle.Reset();
	AbilityEndedHandle.Reset();
	ActiveEffectAddedHandle.Reset();
	ActiveEffectRemovedHandle.Reset();
	BufferedInputConsumedHandle.Reset();
	AbilityRefreshTimerHandle.Invalidate();
	BoundCharacter.Reset();
	BoundController.Reset();
	BoundAbilitySystem.Reset();
	BoundConfig = nullptr;
	AttributeStates.Reset();
	AbilityStates.Reset();
	BufferedInputState = FADUIBufferedInputState();

	// 解绑必须让监听方知道快照已失效：换 Pawn 或装配失败时 HUD 否则会停留在旧数值。
	OnSnapshotCleared.Broadcast();
}

UWorld* UADCombatUIViewModel::GetWorld() const
{
	if (const AADPlayerCharacter* Character = BoundCharacter.Get())
	{
		return Character->GetWorld();
	}
	return GetOuter() != nullptr ? GetOuter()->GetWorld() : nullptr;
}

void UADCombatUIViewModel::BuildInitialSnapshots()
{
	AttributeStates.SetNum(BoundConfig->Attributes.Num());
	for (int32 Index = 0; Index < AttributeStates.Num(); ++Index)
	{
		RefreshAttributeState(Index, false);
	}

	AbilityStates.SetNum(BoundConfig->Abilities.Num());
	RefreshAbilityStates(false);
}

void UADCombatUIViewModel::BindRuntimeDelegates()
{
	UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get();
	if (AbilitySystem == nullptr || BoundConfig == nullptr)
	{
		return;
	}

	TSet<FGameplayAttribute> UniqueAttributes;
	for (const FADUIAttributeBinding& Binding : BoundConfig->Attributes)
	{
		if (Binding.CurrentAttribute.IsValid())
		{
			UniqueAttributes.Add(Binding.CurrentAttribute);
		}
		if (Binding.MaxAttribute.IsValid())
		{
			UniqueAttributes.Add(Binding.MaxAttribute);
		}
	}

	for (const FGameplayAttribute& Attribute : UniqueAttributes)
	{
		FAttributeDelegateBinding& Binding = AttributeDelegateBindings.AddDefaulted_GetRef();
		Binding.Attribute = Attribute;
		Binding.Handle = AbilitySystem->GetGameplayAttributeValueChangeDelegate(Attribute)
			.AddUObject(this, &UADCombatUIViewModel::HandleAttributeChanged);
	}

	AbilityCommittedHandle = AbilitySystem->AbilityCommittedCallbacks.AddUObject(
		this, &UADCombatUIViewModel::HandleAbilityCommitted);
	AbilityEndedHandle = AbilitySystem->OnAbilityEnded.AddUObject(
		this, &UADCombatUIViewModel::HandleAbilityEnded);
	ActiveEffectAddedHandle = AbilitySystem->OnActiveGameplayEffectAddedDelegateToSelf.AddUObject(
		this, &UADCombatUIViewModel::HandleActiveEffectAdded);
	ActiveEffectRemovedHandle = AbilitySystem->OnAnyGameplayEffectRemovedDelegate().AddUObject(
		this, &UADCombatUIViewModel::HandleActiveEffectRemoved);
}

void UADCombatUIViewModel::RefreshRuntimeState()
{
	// 机制资格与预输入窗口都是限时状态：事件负责即时变化，定时器负责推进倒计时与过期。
	RefreshAbilityStates();
	RefreshBufferedInputState();
}

void UADCombatUIViewModel::StartRefreshTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			AbilityRefreshTimerHandle,
			this,
			&UADCombatUIViewModel::RefreshRuntimeState,
			AbilityRefreshIntervalSeconds,
			true);
	}
}

void UADCombatUIViewModel::RefreshAttributeState(const int32 Index, const bool bBroadcastChanges)
{
	if (BoundConfig == nullptr || !BoundConfig->Attributes.IsValidIndex(Index) || !AttributeStates.IsValidIndex(Index))
	{
		return;
	}

	const FADUIAttributeBinding& Binding = BoundConfig->Attributes[Index];
	FADUIAttributeState NewState;
	NewState.ViewId = Binding.ViewId;
	NewState.DisplayName = Binding.DisplayName;

	if (const UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get())
	{
		NewState.bIsValid = Binding.CurrentAttribute.IsValid()
			&& Binding.MaxAttribute.IsValid()
			&& AbilitySystem->HasAttributeSetForAttribute(Binding.CurrentAttribute)
			&& AbilitySystem->HasAttributeSetForAttribute(Binding.MaxAttribute);
		if (NewState.bIsValid)
		{
			NewState.CurrentValue = AbilitySystem->GetNumericAttribute(Binding.CurrentAttribute);
			NewState.MaxValue = AbilitySystem->GetNumericAttribute(Binding.MaxAttribute);
			NewState.NormalizedValue = NewState.MaxValue > 0.0f
				? FMath::Clamp(NewState.CurrentValue / NewState.MaxValue, 0.0f, 1.0f)
				: 0.0f;
		}
	}

	const bool bChanged = !AreAttributeStatesEqual(AttributeStates[Index], NewState);
	AttributeStates[Index] = NewState;
	if (bBroadcastChanges && bChanged)
	{
		OnAttributeStateChanged.Broadcast(NewState.ViewId, NewState);
	}
}

void UADCombatUIViewModel::RefreshAbilityStates(bool bBroadcastChanges)
{
	if (BoundConfig == nullptr)
	{
		return;
	}

	if (AbilityStates.Num() != BoundConfig->Abilities.Num())
	{
		AbilityStates.SetNum(BoundConfig->Abilities.Num());
	}

	const UADAbilitySystemComponent* AbilitySystem = BoundAbilitySystem.Get();
	for (int32 Index = 0; Index < BoundConfig->Abilities.Num(); ++Index)
	{
		const FADUIAbilityBinding& Binding = BoundConfig->Abilities[Index];
		FADUIAbilityState NewState;
		NewState.ViewId = Binding.ViewId;
		NewState.DisplayName = Binding.DisplayName;
		NewState.ActionTag = Binding.ActionTag;
		if (AbilitySystem != nullptr)
		{
			const FADAbilityAvailabilityResult Availability =
				AbilitySystem->QueryAbilityAvailabilityByActionTag(Binding.ActionTag);
			NewState.bIsGranted = Availability.bIsGranted;
			NewState.bIsActive = Availability.bIsActive;
			NewState.bMechanicallyAvailable = Availability.bMechanicallyAvailable;
			NewState.FailureStage = Availability.FailureStage;
		}

		const bool bChanged = !AreAbilityStatesEqual(AbilityStates[Index], NewState);
		AbilityStates[Index] = NewState;
		if (bBroadcastChanges && bChanged)
		{
			OnAbilityStateChanged.Broadcast(NewState.ViewId, NewState);
		}
	}
}

void UADCombatUIViewModel::HandleAttributeChanged(const FOnAttributeChangeData& ChangeData)
{
	if (BoundConfig == nullptr)
	{
		return;
	}

	for (int32 Index = 0; Index < BoundConfig->Attributes.Num(); ++Index)
	{
		const FADUIAttributeBinding& Binding = BoundConfig->Attributes[Index];
		if (Binding.CurrentAttribute == ChangeData.Attribute || Binding.MaxAttribute == ChangeData.Attribute)
		{
			RefreshAttributeState(Index, true);
		}
	}
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleAbilityCommitted(UGameplayAbility* Ability)
{
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleAbilityEnded(const FAbilityEndedData& EndedData)
{
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleActiveEffectAdded(
	UAbilitySystemComponent* TargetASC,
	const FGameplayEffectSpec& EffectSpec,
	FActiveGameplayEffectHandle EffectHandle)
{
	RefreshAbilityStates();
}

void UADCombatUIViewModel::HandleActiveEffectRemoved(const FActiveGameplayEffect& ActiveEffect)
{
	RefreshAbilityStates();
}

bool UADCombatUIViewModel::AreAttributeStatesEqual(
	const FADUIAttributeState& Left,
	const FADUIAttributeState& Right)
{
	return Left.ViewId == Right.ViewId
		&& Left.DisplayName.EqualTo(Right.DisplayName)
		&& Left.bIsValid == Right.bIsValid
		&& FMath::IsNearlyEqual(Left.CurrentValue, Right.CurrentValue)
		&& FMath::IsNearlyEqual(Left.MaxValue, Right.MaxValue)
		&& FMath::IsNearlyEqual(Left.NormalizedValue, Right.NormalizedValue);
}

bool UADCombatUIViewModel::AreAbilityStatesEqual(
	const FADUIAbilityState& Left,
	const FADUIAbilityState& Right)
{
	return Left.ViewId == Right.ViewId
		&& Left.DisplayName.EqualTo(Right.DisplayName)
		&& Left.ActionTag == Right.ActionTag
		&& Left.bIsGranted == Right.bIsGranted
		&& Left.bIsActive == Right.bIsActive
		&& Left.bMechanicallyAvailable == Right.bMechanicallyAvailable
		&& Left.FailureStage == Right.FailureStage;
}

bool UADCombatUIViewModel::AreBufferedInputStatesEqual(
	const FADUIBufferedInputState& Left,
	const FADUIBufferedInputState& Right)
{
	// 剩余时间参与比较：缓冲窗口只有零点几秒，倒计时条必须跟着定时刷新推进，
	// 不能只靠入队/消费两个离散事件。容差用于吸收浮点噪声，不代表可以放宽到不刷新。
	return Left.InputTag == Right.InputTag
		&& Left.bHasBufferedInput == Right.bHasBufferedInput
		&& Left.Revision == Right.Revision
		&& FMath::IsNearlyEqual(Left.RemainingSeconds, Right.RemainingSeconds, 0.001f)
		&& FMath::IsNearlyEqual(Left.NormalizedRemaining, Right.NormalizedRemaining, 0.001f);
}
