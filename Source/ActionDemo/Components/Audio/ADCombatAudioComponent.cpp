#include "Components/Audio/ADCombatAudioComponent.h"

#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Character/Base/ADCharacterBase.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/ADLog.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	/** 连续变体去重的键：Profile 资产身份 + 事件名。 */
	TPair<FObjectKey, FName> MakeVariantKey(const UADCombatAudioProfile* Profile, FName EventId)
	{
		return TPair<FObjectKey, FName>(FObjectKey(Profile), EventId);
	}
}

UADCombatAudioComponent::UADCombatAudioComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADCombatAudioComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AADCharacterBase* Character = GetOwnerCharacter())
	{
		if (UADCombatComponent* CombatComponent = Character->GetCombatComponent())
		{
			CombatComponent->OnCombatHitConfirmed.AddUniqueDynamic(this, &UADCombatAudioComponent::HandleCombatHitConfirmed);
		}
	}
}

void UADCombatAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AADCharacterBase* Character = GetOwnerCharacter())
	{
		if (UADCombatComponent* CombatComponent = Character->GetCombatComponent())
		{
			CombatComponent->OnCombatHitConfirmed.RemoveDynamic(this, &UADCombatAudioComponent::HandleCombatHitConfirmed);
		}
	}

	Super::EndPlay(EndPlayReason);
}

FName UADCombatAudioComponent::ResolveImpactEventId(EADCombatImpactStrength Strength)
{
	switch (Strength)
	{
	case EADCombatImpactStrength::Light:
		return TEXT("Hit_Light");
	case EADCombatImpactStrength::Medium:
		return TEXT("Hit_Medium");
	case EADCombatImpactStrength::Heavy:
		return TEXT("Hit_Heavy");
	case EADCombatImpactStrength::Burst:
		return TEXT("Hit_Burst");
	case EADCombatImpactStrength::None:
	default:
		return NAME_None;
	}
}

void UADCombatAudioComponent::ResolveVolumeAndPitch(const FADCombatAudioEvent& Event, float& OutVolume, float& OutPitch)
{
	const float VolumeDeviation = FMath::Clamp(Event.VolumeRandomDeviation, 0.0f, 1.0f);
	const float PitchDeviation = FMath::Clamp(Event.PitchRandomDeviation, 0.0f, 1.0f);
	OutVolume = FMath::Max(0.0f, Event.VolumeScale * FMath::FRandRange(1.0f - VolumeDeviation, 1.0f + VolumeDeviation));
	OutPitch = FMath::Max(0.01f, Event.PitchScale * FMath::FRandRange(1.0f - PitchDeviation, 1.0f + PitchDeviation));
}

void UADCombatAudioComponent::PlayNotifyEvent(FName EventId, const UAnimSequenceBase* SourceAnimation)
{
	AADCharacterBase* Character = GetOwnerCharacter();
	if (Character == nullptr || EventId == NAME_None)
	{
		return;
	}

	if (Character->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	UADCombatComponent* CombatComponent = Character->GetCombatComponent();
	const FADCombatSnapshot Snapshot = CombatComponent != nullptr ? CombatComponent->GetCombatSnapshot() : FADCombatSnapshot();
	if (!Snapshot.bHasActiveAction || Snapshot.CurrentActionAbilityClass == nullptr)
	{
		UE_LOG(LogActionDemo, Warning,
			TEXT("[ActionDemo] Combat audio skipped: notify fired without an active action. Character=%s EventId=%s Animation=%s"),
			*Character->GetName(), *EventId.ToString(), *GetNameSafe(SourceAnimation));
		return;
	}

	const UADGameplayAbility_AttackBase* AttackCDO = Cast<UADGameplayAbility_AttackBase>(Snapshot.CurrentActionAbilityClass->GetDefaultObject());
	const UADCombatActionData* ActionData = AttackCDO != nullptr ? AttackCDO->ActionData.Get() : nullptr;
	if (!ActionData || !CombatComponent->IsCurrentActionAnimation(SourceAnimation))
	{
		return;
	}
	const UADCombatAudioProfile* AudioProfile = ActionData->CombatAudioProfile.Get();
	if (AudioProfile == nullptr)
	{
		UE_LOG(LogActionDemo, Warning,
			TEXT("[ActionDemo] Combat audio skipped: current action has no audio profile. Character=%s Action=%s EventId=%s"),
			*Character->GetName(), *Snapshot.CurrentActionTag.ToString(), *EventId.ToString());
		return;
	}

	const FADCombatAudioEvent* Event = AudioProfile->FindEvent(EventId);
	if (Event == nullptr)
	{
		UE_LOG(LogActionDemo, Warning,
			TEXT("[ActionDemo] Combat audio skipped: event missing in profile. Profile=%s EventId=%s"),
			*GetNameSafe(AudioProfile), *EventId.ToString());
		return;
	}

	if (PlayCombatSound(AudioProfile, *Event, Character->GetActorLocation()))
	{
		++DebugNotifyEventCount;
		DebugLastNotifyEventId = EventId;
	}
}

void UADCombatAudioComponent::PlayHitImpact(const FADCombatHitEventData& HitData)
{
	const AADCharacterBase* Character = GetOwnerCharacter();
	if (Character == nullptr || Character->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// 只消费事件数据里冻结的 Profile 与强度；迟到命中不允许读取后来切换的当前动作。
	if (HitData.CombatAudioProfile == nullptr || HitData.ImpactStrength == EADCombatImpactStrength::None)
	{
		return;
	}

	const FName ImpactEventId = ResolveImpactEventId(HitData.ImpactStrength);
	const FADCombatAudioEvent* Event = HitData.CombatAudioProfile->FindEvent(ImpactEventId);
	if (Event == nullptr)
	{
		UE_LOG(LogActionDemo, Warning,
			TEXT("[ActionDemo] Hit impact audio skipped: event missing in profile. Profile=%s EventId=%s"),
			*GetNameSafe(HitData.CombatAudioProfile), *ImpactEventId.ToString());
		return;
	}

	if (PlayCombatSound(HitData.CombatAudioProfile.Get(), *Event, HitData.HitLocation))
	{
		++DebugHitImpactCount;
		DebugLastImpactEventId = ImpactEventId;
		DebugLastImpactStrength = HitData.ImpactStrength;
	}
}

int32 UADCombatAudioComponent::GetLastSelectedVariantIndex(const UADCombatAudioProfile* Profile, FName EventId) const
{
	return LastSelectedVariantIndex.FindRef(MakeVariantKey(Profile, EventId), INDEX_NONE);
}

bool UADCombatAudioComponent::PlayCombatSound(const UADCombatAudioProfile* Profile, const FADCombatAudioEvent& Event, const FVector& Location)
{
	AADCharacterBase* Character = GetOwnerCharacter();
	if (!Character || !Character->GetWorld() || Character->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	int32 SelectedIndex = INDEX_NONE;
	const int32 LastIndex = GetLastSelectedVariantIndex(Profile, Event.EventId);
	if (!UADCombatAudioProfile::SelectVariantIndex(Event.Variants.Num(), LastIndex, SelectedIndex))
	{
		return false;
	}
	USoundBase* Sound = Event.Variants[SelectedIndex].Get();
	if (!Sound)
	{
		return false;
	}

	float Volume = 1.0f;
	float Pitch = 1.0f;
	ResolveVolumeAndPitch(Event, Volume, Pitch);

	switch (Event.PlayMode)
	{
	case EADCombatAudioPlayMode::Sound2D:
		UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch, 0.0f, Event.Concurrency, Character, /*bIsUISound=*/false);
		break;
	case EADCombatAudioPlayMode::Attached:
	{
		USceneComponent* Parent = Event.AttachSocketName.IsNone() ? Character->GetRootComponent() : Character->GetMesh();
		if (!Parent || (!Event.AttachSocketName.IsNone() && !Parent->DoesSocketExist(Event.AttachSocketName)))
		{
			return false;
		}
		UGameplayStatics::SpawnSoundAttached(
			Sound,
			Parent,
			Event.AttachSocketName,
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			EAttachLocation::SnapToTargetIncludingScale,
			/*bStopWhenAttachedToDestroyed=*/false,
			Volume,
			Pitch,
			0.0f,
			Event.Attenuation,
			Event.Concurrency);
		break;
	}
	case EADCombatAudioPlayMode::AtLocation:
	default:
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Volume, Pitch, 0.0f, Event.Attenuation, Event.Concurrency);
		break;
	}

	LastSelectedVariantIndex.Add(MakeVariantKey(Profile, Event.EventId), SelectedIndex);
	DebugLastVariantEventId = Event.EventId;
	DebugLastVariantIndex = SelectedIndex;
	return true;
}

void UADCombatAudioComponent::HandleCombatHitConfirmed(const FADCombatHitEventData& HitData)
{
	PlayHitImpact(HitData);
}

AADCharacterBase* UADCombatAudioComponent::GetOwnerCharacter() const
{
	return Cast<AADCharacterBase>(GetOwner());
}

void UADCombatAudioComponent::PlayDefenseSuccess(const UADCombatAudioProfile* Profile, FName EventId)
{
	const AADCharacterBase* Character = GetOwnerCharacter();
	if (!Profile || !Character)
	{
		return;
	}
	if (const FADCombatAudioEvent* Event = Profile->FindEvent(EventId))
	{
		PlayCombatSound(Profile, *Event, Character->GetActorLocation());
	}
}
