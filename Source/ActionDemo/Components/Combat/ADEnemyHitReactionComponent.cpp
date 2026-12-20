#include "Components/Combat/ADEnemyHitReactionComponent.h"

#include "AbilitySystem/ADAbilitySystemComponent.h"
#include "AI/ADEnemyAIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyHitReactionConfigData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeComponent.h"
#include "Core/ADLog.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Engine/SkeletalMesh.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/Combat/ADCombatComponent.h"

UADEnemyHitReactionComponent::UADEnemyHitReactionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UADEnemyHitReactionComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		Enemy->LandedDelegate.AddUniqueDynamic(this, &UADEnemyHitReactionComponent::HandleOwnerLanded);
	}
}

void UADEnemyHitReactionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		Enemy->LandedDelegate.RemoveDynamic(this, &UADEnemyHitReactionComponent::HandleOwnerLanded);
	}
	ResetReactionState();
	Super::EndPlay(EndPlayReason);
}

void UADEnemyHitReactionComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr || Enemy->IsDead())
	{
		ResetReactionState();
		return;
	}

	if (bActionFrozen)
	{
		FreezeRemaining = FMath::Max(0.0f, FreezeRemaining - FMath::Max(0.0f, GetWorld()->GetDeltaSeconds()));
		if (FreezeRemaining <= 0.0f)
		{
			EndActionFreeze(true);
		}
		return;
	}

	ArmorHitTime = FMath::Min(0.2f, ArmorHitTime + FMath::Max(0.f, DeltaTime));
	TickGroundCountWindow(DeltaTime);
	if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Ground)
	{
		TickGroundReaction(DeltaTime);
	}
	else if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Air)
	{
		TickAirReaction(DeltaTime);
	}
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::ApplyResolvedHit(const FADResolvedCombatHit& ResolvedHit)
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr || Enemy->IsDead() || !ResolvedHit.DamageResult.bApplied || ResolvedHit.DamageResult.bKillingBlow)
	{
		return;
	}

	if (HasAttackArmor())
	{
		// 伤害已由 GAS 结算；霸体只改变反应，不改变攻击或武器轨迹。
		ArmorHitTime = 0.f;
		++ArmorFeedbackSerial;
		UpdateTickEnabled();
		return;
	}
	const bool bGroundProtected = Snapshot.ActiveMode == EADEnemyHitReactionMode::Ground
		&& Snapshot.ActiveStep != EADEnemyHitReactionStep::GroundHit;
	const bool bAirProtected = Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		&& (Snapshot.ActiveStep == EADEnemyHitReactionStep::AirLanding
			|| Snapshot.ActiveStep == EADEnemyHitReactionStep::AirGroundedWait
			|| Snapshot.ActiveStep == EADEnemyHitReactionStep::AirGetUp);
	if (bGroundProtected || bAirProtected)
	{
		return;
	}

	const UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement();
	const bool bAlreadyInAir = Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		|| (Movement != nullptr && Movement->IsFalling());
	const bool bLaunch = ResolvedHit.HitData.TargetReaction.bLaunchTarget;

	if (bAlreadyInAir)
	{
		StartAirHit(ResolvedHit, false);
	}
	else if (bLaunch)
	{
		Snapshot.GroundHitCount = 0;
		GroundCountRemaining = 0.0f;
		StartAirHit(ResolvedHit, true);
	}
	else
	{
		const UADEnemyHitReactionConfigData* Config = ResolveConfig();
		++Snapshot.GroundHitCount;
		GroundCountRemaining = FMath::Max(0.0f, Config->GroundHitCountWindow);
		const bool bKnockDown = Snapshot.GroundHitCount >= FMath::Max(1, Config->GroundHitsToKnockDown);
		if (bKnockDown)
		{
			Snapshot.GroundHitCount = 0;
			GroundCountRemaining = 0.0f;
		}
		StartGroundHit(bKnockDown);
	}

	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::StartGroundHit(const bool bWillKnockDown)
{
	StopCombatAndMovement();
	++NextReactionSerial;
	Snapshot.ActiveMode = EADEnemyHitReactionMode::Ground;
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundHit;
	Snapshot.ReactionSerial = NextReactionSerial;
	bGroundHitWillKnockDown = bWillKnockDown;
	bLoggedAnimationFailure = false;

	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (bActionFrozen)
	{
		// 冻结中只更新最新事实，解冻后才创建新的 Montage Instance。
		StopReactionMontage(0.0f);
		bReactionChangedDuringFreeze = true;
		return;
	}
	if (!PlayReactionSection(Config->GroundReactionMontage, Config->GroundHitSection))
	{
		if (bGroundHitWillKnockDown)
		{
			EnterGroundLanding();
		}
		else
		{
			CompleteReaction();
		}
		return;
	}

	if (bGroundHitWillKnockDown)
	{
		if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && Enemy->GetMesh() != nullptr)
		{
			if (UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance())
			{
				AnimInstance->Montage_SetNextSection(
					Config->GroundHitSection, Config->LandingDownSection, Config->GroundReactionMontage);
			}
		}
	}
}

void UADEnemyHitReactionComponent::StartAirHit(
	const FADResolvedCombatHit& ResolvedHit,
	const bool bInitialLaunch)
{
	StopCombatAndMovement();
	++NextReactionSerial;
	Snapshot.ActiveMode = EADEnemyHitReactionMode::Air;
	// 初次上挑先做恒速竖直上升，再归零速度滞空；后续空中命中直接刷新滞空。
	Snapshot.ActiveStep = bInitialLaunch
		? EADEnemyHitReactionStep::AirRising
		: EADEnemyHitReactionStep::AirHit;
	Snapshot.ReactionSerial = NextReactionSerial;
	StepRemaining = FMath::Max(0.0f, bInitialLaunch
		? ResolveConfig()->AirLaunchRiseDuration
		: ResolveConfig()->AirHitHoldDuration);
	bGroundHitWillKnockDown = false;
	bLoggedAnimationFailure = false;

	FVector AirVelocity = FVector::ZeroVector;
	if (bInitialLaunch)
	{
		// 敌人上挑轨迹固定为直上直下，Profile 的水平分量不参与位移。
		AirVelocity = FVector(0.0f, 0.0f, ResolvedHit.HitData.TargetReaction.LaunchVelocity.Z);
	}
	if (bActionFrozen)
	{
		StopReactionMontage(0.0f);
		bReactionChangedDuringFreeze = true;
		FrozenAirVelocity = AirVelocity;
		return;
	}

	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Flying);
			Movement->Velocity = bInitialLaunch ? AirVelocity : FVector::ZeroVector;
		}
	}

	PlayAirHitSection();
}

void UADEnemyHitReactionComponent::TickGroundReaction(const float DeltaTime)
{
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	switch (Snapshot.ActiveStep)
	{
	case EADEnemyHitReactionStep::GroundHit:
		if (bGroundHitWillKnockDown)
		{
			if (IsMontageSessionValid())
			{
				const FName Current = GetEnemyOwner()->GetMesh()->GetAnimInstance()->Montage_GetCurrentSection(ActiveReactionMontage);
				if (Current == Config->LandingDownSection)
				{
					Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundLanding;
					ActiveSection = Config->LandingDownSection;
				}
				else if (Current == Config->DownHoldSection)
				{
					EnterGroundDown();
				}
				else if (HasActiveSectionReachedEnd(Config->GroundHitSection))
				{
					EnterGroundLanding();
				}
			}
			else
			{
				EnterGroundLanding();
			}
		}
		else if (!IsMontageSessionValid() || HasActiveSectionReachedEnd(Config->GroundHitSection))
		{
			CompleteReaction();
		}
		break;

	case EADEnemyHitReactionStep::GroundLanding:
		if (IsMontageSessionValid())
		{
			const FName Current = GetEnemyOwner()->GetMesh()->GetAnimInstance()->Montage_GetCurrentSection(ActiveReactionMontage);
			if (Current == Config->DownHoldSection)
			{
				EnterGroundDown();
			}
			else if (HasActiveSectionReachedEnd(Config->LandingDownSection))
			{
				EnterGroundDown();
			}
		}
		else
		{
			EnterGroundDown();
		}
		break;

	case EADEnemyHitReactionStep::GroundDown:
		StepRemaining = FMath::Max(0.0f, StepRemaining - FMath::Max(0.0f, DeltaTime));
		if (StepRemaining <= 0.0f)
		{
			EnterGroundGetUp();
		}
		break;

	case EADEnemyHitReactionStep::GroundGetUp:
		if (!IsMontageSessionValid() || HasActiveSectionReachedEnd(Config->GroundGetUpSection))
		{
			CompleteReaction();
		}
		break;

	default:
		CompleteReaction();
		break;
	}
}

void UADEnemyHitReactionComponent::TickAirReaction(const float DeltaTime)
{
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	switch (Snapshot.ActiveStep)
	{
	case EADEnemyHitReactionStep::AirRising:
		StepRemaining = FMath::Max(0.0f, StepRemaining - FMath::Max(0.0f, DeltaTime));
		if (StepRemaining <= 0.0f)
		{
			EnterAirSuspended();
		}
		break;

	case EADEnemyHitReactionStep::AirHit:
		// AirHit 动作自然结束后会进入 AirHold，但物理仍保持 Flying，直到续击窗口真正超时。
		if (IsCurrentReactionSection(Config->AirHoldSection))
		{
			ActiveSection = Config->AirHoldSection;
		}
		StepRemaining = FMath::Max(0.0f, StepRemaining - FMath::Max(0.0f, DeltaTime));
		if (StepRemaining <= 0.0f)
		{
			EnterAirFalling();
		}
		break;

	case EADEnemyHitReactionStep::AirGroundedWait:
		StepRemaining = FMath::Max(0.0f, StepRemaining - FMath::Max(0.0f, DeltaTime));
		if (StepRemaining <= 0.0f)
		{
			EnterAirGetUp();
		}
		break;

	case EADEnemyHitReactionStep::AirGetUp:
		if (!IsMontageSessionValid() || HasActiveSectionReachedEnd(Config->AirGetUpSection))
		{
			CompleteReaction();
		}
		break;

	case EADEnemyHitReactionStep::AirFalling:
		break;

	case EADEnemyHitReactionStep::AirLanding:
		if (IsCurrentReactionSection(Config->DownHoldSection))
		{
			EnterAirGroundedWait();
		}
		else if (IsCurrentReactionSection(Config->LandingDownSection))
		{
			if (HasActiveSectionReachedEnd(Config->LandingDownSection))
			{
				EnterAirGroundedWait();
			}
		}
		else if (!EnsureReactionSection(Config->AirReactionMontage, Config->LandingDownSection))
		{
			// 表现资产不可用时仍按逻辑进入落地等待，禁止永久持有 Hit.React。
			EnterAirGroundedWait();
		}
		break;

	default:
		CompleteReaction();
		break;
	}
}

void UADEnemyHitReactionComponent::EnterGroundLanding()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundLanding;
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (!JumpReactionSection(Config->LandingDownSection))
	{
		EnterGroundDown();
	}
}

void UADEnemyHitReactionComponent::EnterGroundDown()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundDown;
	StepRemaining = FMath::Max(0.0f, ResolveConfig()->GroundDownDuration);
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	if (IsMontageSessionValid() && AnimInstance != nullptr
		&& AnimInstance->Montage_GetCurrentSection(ActiveReactionMontage) == Config->DownHoldSection)
	{
		// LandingDown 自然进入 Hold 时保留当前位置，避免重新跳段造成首帧抽动。
		ActiveSection = Config->DownHoldSection;
	}
	else
	{
		JumpReactionSection(Config->DownHoldSection);
	}
}

void UADEnemyHitReactionComponent::EnterGroundGetUp()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::GroundGetUp;
	if (!JumpReactionSection(ResolveConfig()->GroundGetUpSection))
	{
		CompleteReaction();
	}
}

void UADEnemyHitReactionComponent::EnterAirFalling()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirFalling;
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (IsCurrentReactionSection(Config->AirHoldSection))
	{
		// 已由 AirHit 自然进入 Hold 时保留循环播放位置，避免再次跳段造成姿势闪变。
		ActiveSection = Config->AirHoldSection;
	}
	else
	{
		EnsureReactionSection(Config->AirReactionMontage, Config->AirHoldSection);
	}
	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
}

void UADEnemyHitReactionComponent::EnterAirSuspended()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirHit;
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	StepRemaining = FMath::Max(0.0f, Config->AirHitHoldDuration);
	EnsureReactionSection(Config->AirReactionMontage, Config->AirHoldSection);
	if (AADEnemyCharacter* Enemy = GetEnemyOwner())
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Flying);
			Movement->Velocity = FVector::ZeroVector;
		}
	}
}

void UADEnemyHitReactionComponent::EnterAirGroundedWait()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirGroundedWait;
	StepRemaining = FMath::Max(0.0f, ResolveConfig()->AirLandedGetUpDelay);
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	if (IsMontageSessionValid() && AnimInstance != nullptr
		&& AnimInstance->Montage_GetCurrentSection(ActiveReactionMontage) == Config->DownHoldSection)
	{
		ActiveSection = Config->DownHoldSection;
	}
	else
	{
		EnsureReactionSection(Config->AirReactionMontage, Config->DownHoldSection);
	}
}

void UADEnemyHitReactionComponent::EnterAirLanding()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirLanding;
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (!EnsureReactionSection(Config->AirReactionMontage, Config->LandingDownSection))
	{
		EnterAirGroundedWait();
	}
}

void UADEnemyHitReactionComponent::EnterAirGetUp()
{
	Snapshot.ActiveStep = EADEnemyHitReactionStep::AirGetUp;
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (!EnsureReactionSection(Config->AirReactionMontage, Config->AirGetUpSection))
	{
		CompleteReaction();
	}
}

void UADEnemyHitReactionComponent::CompleteReaction()
{
	StopReactionMontage(0.05f);
	Snapshot.ActiveMode = EADEnemyHitReactionMode::None;
	Snapshot.ActiveStep = EADEnemyHitReactionStep::None;
	Snapshot.ReactionSerial = 0;
	StepRemaining = 0.0f;
	bGroundHitWillKnockDown = false;
	bLoggedAnimationFailure = false;
	UpdateHitReactTag();
	UpdateTickEnabled();
}

bool UADEnemyHitReactionComponent::PlayAirHitSection()
{
	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;

	bool bEnteredAirHit = false;
	const int32 AirHitSectionIndex = Config->AirReactionMontage != nullptr
		? Config->AirReactionMontage->GetSectionIndex(Config->AirHitSection)
		: INDEX_NONE;
	if (AnimInstance != nullptr && ActiveReactionMontage == Config->AirReactionMontage
		&& ActiveMontageInstanceId != INDEX_NONE && AirHitSectionIndex != INDEX_NONE)
	{
		FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(Config->AirReactionMontage);
		if (Instance != nullptr && Instance->GetInstanceID() == ActiveMontageInstanceId)
		{
			// 空中续击复用当前满权重 Montage 实例，避免 Stop/Play 的 BlendIn 首帧采样到底层 Idle。
			ActiveMontageSerial = Snapshot.ReactionSerial;
			AnimInstance->Montage_JumpToSection(Config->AirHitSection, Config->AirReactionMontage);
			AnimInstance->Montage_SetPosition(
				Config->AirReactionMontage,
				Config->AirReactionMontage->CompositeSections[AirHitSectionIndex].GetTime());
			AnimInstance->Montage_Resume(Config->AirReactionMontage);
			ActiveSection = Config->AirHitSection;
			bEnteredAirHit = IsMontageSessionValid() && IsCurrentReactionSection(Config->AirHitSection);
		}
	}

	if (!bEnteredAirHit
		&& !PlayReactionSection(Config->AirReactionMontage, Config->AirHitSection))
	{
		return false;
	}

	if (AnimInstance == nullptr)
	{
		return false;
	}

	// 动作表现先自然落入 Hold；是否开始下坠仍只由组件的滞空倒计时决定。
	AnimInstance->Montage_SetNextSection(
		Config->AirHitSection, Config->AirHoldSection, Config->AirReactionMontage);
	return true;
}

bool UADEnemyHitReactionComponent::PlayReactionSection(
	UAnimMontage* Montage,
	const FName Section)
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	const int32 SectionIndex = Montage != nullptr ? Montage->GetSectionIndex(Section) : INDEX_NONE;
	const USkeletalMesh* Mesh = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetSkeletalMeshAsset()
		: nullptr;
	if (Montage == nullptr || AnimInstance == nullptr || Section.IsNone() || SectionIndex == INDEX_NONE
		|| Mesh == nullptr || Montage->GetSkeleton() == nullptr || Mesh->GetSkeleton() != Montage->GetSkeleton())
	{
		LogAnimationFailureOnce(TEXT("invalid Montage, Section, AnimInstance, or Skeleton"), Montage, Section);
		return false;
	}

	// 首次进入、跨 Montage 抢占或失效 Session 恢复时建立新实例；同一空中流程的续击会复用实例。
	StopReactionMontage(0.0f);
	if (AnimInstance->Montage_Play(Montage) <= 0.0f)
	{
		LogAnimationFailureOnce(TEXT("AnimInstance rejected Montage_Play"), Montage, Section);
		return false;
	}
	ActiveReactionMontage = Montage;
	ActiveMontageSerial = Snapshot.ReactionSerial;
	if (FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(Montage))
	{
		ActiveMontageInstanceId = Instance->GetInstanceID();
	}
	AnimInstance->Montage_JumpToSection(Section, Montage);
	AnimInstance->Montage_SetPosition(Montage, Montage->CompositeSections[SectionIndex].GetTime());
	// 动作 Section 与逻辑计时可能同帧结束；关闭 Auto Blend Out 时实例仍存在但已停止推进。
	AnimInstance->Montage_Resume(Montage);
	ActiveSection = Section;
	if (!IsMontageSessionValid() || !IsCurrentReactionSection(Section))
	{
		LogAnimationFailureOnce(TEXT("Montage Session did not enter requested Section"), Montage, Section);
		return false;
	}
	return true;
}

bool UADEnemyHitReactionComponent::EnsureReactionSection(UAnimMontage* Montage, const FName Section)
{
	if (ActiveReactionMontage == Montage && IsMontageSessionValid() && !Section.IsNone()
		&& Montage->GetSectionIndex(Section) != INDEX_NONE)
	{
		AADEnemyCharacter* Enemy = GetEnemyOwner();
		UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
			? Enemy->GetMesh()->GetAnimInstance()
			: nullptr;
		if (AnimInstance != nullptr)
		{
			const int32 SectionIndex = Montage->GetSectionIndex(Section);
			AnimInstance->Montage_JumpToSection(Section, Montage);
			AnimInstance->Montage_SetPosition(Montage, Montage->CompositeSections[SectionIndex].GetTime());
			AnimInstance->Montage_Resume(Montage);
			ActiveSection = Section;
			if (IsCurrentReactionSection(Section))
			{
				return true;
			}
		}
	}

	// Auto Blend Out 关闭时，动作段末帧可能仍残留一个无法跳段的实例；重建实例后再进入目标段。
	return PlayReactionSection(Montage, Section);
}

bool UADEnemyHitReactionComponent::JumpReactionSection(const FName Section)
{
	if (!IsMontageSessionValid() || Section.IsNone()
		|| ActiveReactionMontage->GetSectionIndex(Section) == INDEX_NONE)
	{
		LogAnimationFailureOnce(TEXT("could not enter configured Montage Section"), ActiveReactionMontage, Section);
		return false;
	}
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance();
	const int32 SectionIndex = ActiveReactionMontage->GetSectionIndex(Section);
	AnimInstance->Montage_JumpToSection(Section, ActiveReactionMontage);
	AnimInstance->Montage_SetPosition(
		ActiveReactionMontage, ActiveReactionMontage->CompositeSections[SectionIndex].GetTime());
	AnimInstance->Montage_Resume(ActiveReactionMontage);
	ActiveSection = Section;
	if (!IsCurrentReactionSection(Section))
	{
		LogAnimationFailureOnce(TEXT("Montage instance ignored Section jump"), ActiveReactionMontage, Section);
		return false;
	}
	return true;
}

bool UADEnemyHitReactionComponent::IsCurrentReactionSection(const FName Section) const
{
	if (!IsMontageSessionValid() || Section.IsNone())
	{
		return false;
	}
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	return AnimInstance != nullptr
		&& AnimInstance->Montage_GetCurrentSection(ActiveReactionMontage) == Section;
}

bool UADEnemyHitReactionComponent::HasActiveSectionReachedEnd(const FName Section) const
{
	if (!IsCurrentReactionSection(Section) || ActiveSection != Section)
	{
		return false;
	}
	const int32 SectionIndex = ActiveReactionMontage->GetSectionIndex(Section);
	if (SectionIndex == INDEX_NONE)
	{
		return true;
	}
	float Start = 0.0f;
	float End = 0.0f;
	ActiveReactionMontage->GetSectionStartAndEndTime(SectionIndex, Start, End);
	const UAnimInstance* AnimInstance = GetEnemyOwner()->GetMesh()->GetAnimInstance();
	return AnimInstance->Montage_GetPosition(ActiveReactionMontage) >= End - (1.0f / 120.0f);
}

bool UADEnemyHitReactionComponent::IsMontageSessionValid() const
{
	const AADEnemyCharacter* Enemy = GetEnemyOwner();
	const UAnimInstance* AnimInstance = Enemy != nullptr && Enemy->GetMesh() != nullptr
		? Enemy->GetMesh()->GetAnimInstance()
		: nullptr;
	if (AnimInstance == nullptr || ActiveReactionMontage == nullptr
		|| ActiveMontageSerial != Snapshot.ReactionSerial)
	{
		return false;
	}
	const FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(ActiveReactionMontage);
	return Instance != nullptr && Instance->GetInstanceID() == ActiveMontageInstanceId;
}

void UADEnemyHitReactionComponent::StopReactionMontage(const float BlendOutTime)
{
	if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && Enemy->GetMesh() != nullptr)
	{
		if (UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance();
			AnimInstance != nullptr && ActiveReactionMontage != nullptr)
		{
			AnimInstance->Montage_Stop(FMath::Max(0.0f, BlendOutTime), ActiveReactionMontage);
		}
	}
	ActiveReactionMontage = nullptr;
	ActiveMontageInstanceId = INDEX_NONE;
	ActiveMontageSerial = 0;
	ActiveSection = NAME_None;
}

void UADEnemyHitReactionComponent::LogAnimationFailureOnce(
	const TCHAR* Reason,
	UAnimMontage* Montage,
	const FName Section)
{
	if (bLoggedAnimationFailure)
	{
		return;
	}
	bLoggedAnimationFailure = true;
	UE_LOG(LogActionDemo, Error,
		TEXT("[ActionDemo] Enemy hit reaction animation degraded without blocking logic. Owner=%s Mode=%d Step=%d Serial=%d Montage=%s Section=%s Reason=%s"),
		*GetNameSafe(GetOwner()), static_cast<int32>(Snapshot.ActiveMode), static_cast<int32>(Snapshot.ActiveStep),
		Snapshot.ReactionSerial, *GetNameSafe(Montage), *Section.ToString(), Reason);
}

void UADEnemyHitReactionComponent::HandleOwnerLanded(const FHitResult& Hit)
{
	if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		&& Snapshot.ActiveStep == EADEnemyHitReactionStep::AirFalling)
	{
		EnterAirLanding();
		UpdateTickEnabled();
	}
}

void UADEnemyHitReactionComponent::StopCombatAndMovement()
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr)
	{
		return;
	}
	if (UADAbilitySystemComponent* ASC = Enemy->GetADAbilitySystemComponent())
	{
		ASC->CancelActiveAttackAbilities();
	}
	if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}
	if (AController* Controller = Enemy->GetController())
	{
		Controller->StopMovement();
	}
}

void UADEnemyHitReactionComponent::TickGroundCountWindow(const float DeltaTime)
{
	if (Snapshot.GroundHitCount <= 0)
	{
		return;
	}
	GroundCountRemaining = FMath::Max(0.0f, GroundCountRemaining - FMath::Max(0.0f, DeltaTime));
	if (GroundCountRemaining <= 0.0f)
	{
		Snapshot.GroundHitCount = 0;
	}
}

void UADEnemyHitReactionComponent::FreezeCurrentAction(const float Duration)
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	if (Enemy == nullptr || Enemy->IsDead() || !FMath::IsFinite(Duration) || Duration <= 0.0f)
	{
		return;
	}
	if (bActionFrozen)
	{
		FreezeRemaining = ResolveExtendedFreezeRemaining(FreezeRemaining, Duration);
		return;
	}

	bActionFrozen = true;
	Snapshot.bActionFrozen = true;
	FreezeRemaining = Duration;
	FrozenMoveRequest = FAIRequestID::InvalidRequest;
	if (auto* Mesh = Enemy->GetMesh())
	{
		bMeshWasPaused = Mesh->bPauseAnims;
		// 只 Pause Montage 会让 UE 把活动 NotifyState 当作已离开并派发 End，
		// 从而丢失霸体、命中窗口身份与已抵消记录。冻结整个动画更新保留这些窗口。
		Mesh->bPauseAnims = true;
	}
	if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
	{
		SavedMovementMode = Movement->MovementMode;
		SavedCustomMovementMode = Movement->CustomMovementMode;
		SavedVelocity = Movement->Velocity;
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	if (UAnimInstance* AnimInstance = Enemy->GetMesh() != nullptr ? Enemy->GetMesh()->GetAnimInstance() : nullptr)
	{
		PausedMontage = AnimInstance->GetCurrentActiveMontage();
		if (PausedMontage != nullptr)
		{
			AnimInstance->Montage_Pause(PausedMontage);
		}
	}
	if (AADEnemyAIController* Controller = Cast<AADEnemyAIController>(Enemy->GetController()))
	{
		if (UStateTreeComponent* StateTree = Controller->GetCombatStateTreeComponent())
		{
			bStateTreeTickWasEnabled = StateTree->IsComponentTickEnabled();
			StateTree->SetComponentTickEnabled(false);
		}
		if (UPathFollowingComponent* Path = Controller->GetPathFollowingComponent())
		{
			bPathFollowingPaused = Path->GetStatus() == EPathFollowingStatus::Moving;
			if (bPathFollowingPaused)
			{
				FrozenMoveRequest = Path->GetCurrentRequestId();
				Path->PauseMove(FrozenMoveRequest, EPathFollowingVelocityMode::Keep);
			}
		}
	}
	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::EndActionFreeze(const bool bRestoreState)
{
	if (!bActionFrozen)
	{
		return;
	}
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	bActionFrozen = false;
	Snapshot.bActionFrozen = false;
	FreezeRemaining = 0.0f;
	if (Enemy && Enemy->GetMesh()) Enemy->GetMesh()->bPauseAnims = bMeshWasPaused;
	if (bRestoreState && Enemy != nullptr && !Enemy->IsDead())
	{
		if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
		{
			Movement->SetMovementMode(SavedMovementMode, SavedCustomMovementMode);
			Movement->Velocity = SavedVelocity;
		}
		if (!bReactionChangedDuringFreeze)
		{
			if (UAnimInstance* AnimInstance = Enemy->GetMesh() != nullptr ? Enemy->GetMesh()->GetAnimInstance() : nullptr;
			AnimInstance != nullptr && PausedMontage != nullptr && AnimInstance->Montage_IsActive(PausedMontage))
			{
				AnimInstance->Montage_Resume(PausedMontage);
			}
		}
		if (AADEnemyAIController* Controller = Cast<AADEnemyAIController>(Enemy->GetController()))
		{
			if (UStateTreeComponent* StateTree = Controller->GetCombatStateTreeComponent();
				StateTree != nullptr && bStateTreeTickWasEnabled)
			{
				StateTree->SetComponentTickEnabled(true);
			}
			if (bPathFollowingPaused)
			{
				if (UPathFollowingComponent* Path = Controller->GetPathFollowingComponent())
				{
					if (FrozenMoveRequest.IsValid() && Path->GetCurrentRequestId() == FrozenMoveRequest)
						Path->ResumeMove(FrozenMoveRequest);
				}
			}
		}
		ResumeReactionChangedDuringFreeze();
	}
	PausedMontage = nullptr;
	bStateTreeTickWasEnabled = false;
	bPathFollowingPaused = false;
	FrozenMoveRequest = FAIRequestID::InvalidRequest;
	bReactionChangedDuringFreeze = false;
	FrozenAirVelocity = FVector::ZeroVector;
	UpdateHitReactTag();
	UpdateTickEnabled();
}

void UADEnemyHitReactionComponent::ResetReactionState()
{
	ArmorWindows.Reset();
	ArmorHitTime = 0.2f;
	EndActionFreeze(false);
	StopReactionMontage(0.0f);
	Snapshot = FADEnemyHitReactionSnapshot();
	StepRemaining = 0.0f;
	GroundCountRemaining = 0.0f;
	bGroundHitWillKnockDown = false;
	bLoggedAnimationFailure = false;
	bReactionChangedDuringFreeze = false;
	FrozenAirVelocity = FVector::ZeroVector;
	UpdateHitReactTag();
	SetComponentTickEnabled(false);
}

void UADEnemyHitReactionComponent::Configure(UADEnemyHitReactionConfigData* InConfig)
{
	ReactionConfig = InConfig;
}

const UADEnemyHitReactionConfigData* UADEnemyHitReactionComponent::ResolveConfig() const
{
	return ReactionConfig != nullptr ? ReactionConfig.Get() : GetDefault<UADEnemyHitReactionConfigData>();
}

AADEnemyCharacter* UADEnemyHitReactionComponent::GetEnemyOwner() const
{
	return Cast<AADEnemyCharacter>(GetOwner());
}

void UADEnemyHitReactionComponent::UpdateHitReactTag()
{
	AADEnemyCharacter* Enemy = GetEnemyOwner();
	UADAbilitySystemComponent* ASC = Enemy != nullptr ? Enemy->GetADAbilitySystemComponent() : nullptr;
	if (ASC == nullptr)
	{
		return;
	}
	const bool bShouldHaveTag = Snapshot.IsActive() || bActionFrozen;
	if (bShouldHaveTag && !bHitReactTagApplied)
	{
		ASC->AddLooseGameplayTag(ADGameplayTags::State_Hit_React);
		bHitReactTagApplied = true;
	}
	else if (!bShouldHaveTag && bHitReactTagApplied)
	{
		ASC->RemoveLooseGameplayTag(ADGameplayTags::State_Hit_React);
		bHitReactTagApplied = false;
	}
}

void UADEnemyHitReactionComponent::UpdateTickEnabled()
{
	SetComponentTickEnabled(bActionFrozen || Snapshot.IsActive() || Snapshot.GroundHitCount > 0 || ArmorHitTime < 0.2f);
}

void UADEnemyHitReactionComponent::ReleaseForUnpossess()
{
	const bool bWasFrozen = bActionFrozen;
	const auto MovementMode = SavedMovementMode;
	const uint8 CustomMode = SavedCustomMovementMode;
	StopCombatAndMovement();
	ResetReactionState();
	// 解除占有不续招、不恢复路径，但不能把活着的 Pawn 永久留在 MOVE_None。
	if (auto* Enemy = GetEnemyOwner(); bWasFrozen && Enemy && !Enemy->IsDead())
		Enemy->GetCharacterMovement()->SetMovementMode(MovementMode, CustomMode);
}

bool UADEnemyHitReactionComponent::HasAttackArmor() const
{
	const auto* Enemy = GetEnemyOwner();
	if (!Enemy || Enemy->IsDead()) return false;
	const auto Combat = Enemy->GetCombatComponent()->GetCombatSnapshot();
	if (!Combat.bHasActiveAction) return false;
	for (const auto& Window : ArmorWindows)
		if (Window.Value.Serial == Combat.CurrentActionSerial && Window.Value.Animation.IsValid()) return true;
	return false;
}

void UADEnemyHitReactionComponent::BeginArmorWindow(UAnimSequenceBase* Animation, int32 NotifyInstanceId, int32 MontageInstanceId)
{
	auto* Enemy = GetEnemyOwner();
	auto* Anim = Enemy && Enemy->GetMesh() ? Enemy->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || Anim->GetCurrentActiveMontage() != Animation || Enemy->IsDead()) return;
	const auto* Instance = Anim->GetActiveInstanceForMontage(Cast<UAnimMontage>(Animation));
	if (!Instance || Instance->GetInstanceID() != MontageInstanceId || NotifyInstanceId == INDEX_NONE) return;
	const auto* Combat = Enemy->GetCombatComponent();
	if (!Combat || !Combat->IsCurrentActionPlayback(Animation, MontageInstanceId)) return;
	ArmorWindows.Add(NotifyInstanceId, {Combat->GetCombatSnapshot().CurrentActionSerial, Animation});
}

void UADEnemyHitReactionComponent::EndArmorWindow(UAnimSequenceBase* Animation, int32 NotifyInstanceId)
{
	const auto* Window = ArmorWindows.Find(NotifyInstanceId);
	if (Window && Window->Animation == Animation) ArmorWindows.Remove(NotifyInstanceId);
}

void UADEnemyHitReactionComponent::ClearArmorForAction(int32 Serial)
{
	bool bRemoved = false;
	for (auto It = ArmorWindows.CreateIterator(); It; ++It)
		if (It.Value().Serial == Serial) { It.RemoveCurrent(); bRemoved = true; }
	// 迟到的旧动作清理不能擦掉新动作刚记录的局部反馈。
	if (bRemoved && !HasAttackArmor()) ArmorHitTime = 0.2f;
	UpdateTickEnabled();
}

float UADEnemyHitReactionComponent::GetArmorHitWeight() const
{
	if (!HasAttackArmor() || ArmorHitTime >= 0.2f) return 0.f;
	return 0.35f * FMath::Min(FMath::Clamp(ArmorHitTime / 0.04f, 0.f, 1.f),
		FMath::Clamp((0.2f - ArmorHitTime) / 0.06f, 0.f, 1.f));
}

FADEnemyArmorFeedbackSnapshot UADEnemyHitReactionComponent::GetArmorFeedbackSnapshot() const
{
	FADEnemyArmorFeedbackSnapshot Result;
	Result.FeedbackSerial = ArmorFeedbackSerial; Result.Time = ArmorHitTime; Result.Weight = GetArmorHitWeight();
	return Result;
}

void UADEnemyHitReactionComponent::ResumeReactionChangedDuringFreeze()
{
	if (!bReactionChangedDuringFreeze || !Snapshot.IsActive())
	{
		return;
	}

	const UADEnemyHitReactionConfigData* Config = ResolveConfig();
	if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Ground
		&& Snapshot.ActiveStep == EADEnemyHitReactionStep::GroundHit)
	{
		if (!PlayReactionSection(Config->GroundReactionMontage, Config->GroundHitSection))
		{
			bGroundHitWillKnockDown ? EnterGroundLanding() : CompleteReaction();
			return;
		}
		if (bGroundHitWillKnockDown)
		{
			if (AADEnemyCharacter* Enemy = GetEnemyOwner(); Enemy != nullptr && Enemy->GetMesh() != nullptr)
			{
				if (UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance())
				{
					AnimInstance->Montage_SetNextSection(
						Config->GroundHitSection, Config->LandingDownSection, Config->GroundReactionMontage);
				}
			}
		}
	}
	else if (Snapshot.ActiveMode == EADEnemyHitReactionMode::Air
		&& (Snapshot.ActiveStep == EADEnemyHitReactionStep::AirRising
			|| Snapshot.ActiveStep == EADEnemyHitReactionStep::AirHit))
	{
		if (AADEnemyCharacter* Enemy = GetEnemyOwner())
		{
			if (UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement())
			{
				if (Snapshot.ActiveStep == EADEnemyHitReactionStep::AirRising)
				{
					Movement->SetMovementMode(MOVE_Flying);
					Movement->Velocity = FrozenAirVelocity;
				}
				else
				{
					Movement->SetMovementMode(MOVE_Flying);
					Movement->Velocity = FVector::ZeroVector;
				}
			}
		}
		PlayAirHitSection();
	}
}
