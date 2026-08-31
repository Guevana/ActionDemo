#include "Audio/ADAudioWiringLibrary.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Animation/Notifies/ADAnimNotify_CombatAudio.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Components/Audio/ADCombatAudioProfile.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Components/Combat/ADHitDetectionComponent.h"
#include "Core/ADLog.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

bool UADAudioWiringLibrary::DumpMontageData(const UAnimMontage* Montage, FString& OutJson, FString& OutError)
{
	OutJson.Reset();
	OutError.Reset();
	if (Montage == nullptr)
	{
		OutError = TEXT("Montage is null.");
		return false;
	}

	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("path"), Montage->GetPathName());
	Root->SetNumberField(TEXT("length"), Montage->GetPlayLength());
	Root->SetNumberField(TEXT("numSections"), Montage->GetNumSections());

	TArray<TSharedPtr<FJsonValue>> SectionArray;
	for (int32 Index = 0; Index < Montage->CompositeSections.Num(); ++Index)
	{
		const FCompositeSection& Section = Montage->CompositeSections[Index];
		const TSharedRef<FJsonObject> SectionObj = MakeShared<FJsonObject>();
		SectionObj->SetStringField(TEXT("name"), Section.SectionName.ToString());
		SectionObj->SetNumberField(TEXT("time"), Section.GetTime());
		SectionObj->SetStringField(TEXT("next"), Section.NextSectionName.ToString());
		SectionArray.Add(MakeShared<FJsonValueObject>(SectionObj));
	}
	Root->SetArrayField(TEXT("sections"), SectionArray);

	TArray<TSharedPtr<FJsonValue>> NotifyArray;
	for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
	{
		const TSharedRef<FJsonObject> NotifyObj = MakeShared<FJsonObject>();
		NotifyObj->SetNumberField(TEXT("time"), NotifyEvent.GetTime());
		NotifyObj->SetNumberField(TEXT("duration"), NotifyEvent.GetDuration());
		if (NotifyEvent.Notify != nullptr)
		{
			NotifyObj->SetStringField(TEXT("notifyClass"), NotifyEvent.Notify->GetClass()->GetName());
			NotifyObj->SetStringField(TEXT("notifyPath"), NotifyEvent.Notify->GetPathName());
			if (const UADAnimNotify_CombatAudio* AudioNotify = Cast<UADAnimNotify_CombatAudio>(NotifyEvent.Notify))
			{
				NotifyObj->SetStringField(TEXT("eventId"), AudioNotify->EventId.ToString());
			}
		}
		if (NotifyEvent.NotifyStateClass != nullptr)
		{
			NotifyObj->SetStringField(TEXT("stateClass"), NotifyEvent.NotifyStateClass->GetClass()->GetName());
			NotifyObj->SetStringField(TEXT("statePath"), NotifyEvent.NotifyStateClass->GetPathName());
			if (const UADAnimNotifyState_HitDetection* HitNotify = Cast<UADAnimNotifyState_HitDetection>(NotifyEvent.NotifyStateClass))
			{
				NotifyObj->SetStringField(TEXT("hitProfile"),
					HitNotify->HitProfile != nullptr ? HitNotify->HitProfile->GetPathName() : FString());
			}
		}
		NotifyArray.Add(MakeShared<FJsonValueObject>(NotifyObj));
	}
	Root->SetArrayField(TEXT("notifies"), NotifyArray);

	const FString JsonText = TEXT("montageData:");
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
	FJsonSerializer::Serialize(Root, Writer);
	return true;
}

bool UADAudioWiringLibrary::AddCombatAudioNotify(UAnimMontage* Montage, float Time, FName EventId, FString& OutError)
{
	OutError.Reset();
	if (Montage == nullptr || EventId == NAME_None)
	{
		OutError = TEXT("Montage is null or EventId is None.");
		return false;
	}

	// 幂等：同 EventId 同时间（±1ms）的通知视为已放置。
	for (const FAnimNotifyEvent& Existing : Montage->Notifies)
	{
		if (const UADAnimNotify_CombatAudio* AudioNotify = Cast<UADAnimNotify_CombatAudio>(Existing.Notify))
		{
			if (AudioNotify->EventId == EventId && FMath::Abs(Existing.GetTime() - Time) <= 0.001f)
			{
				return true;
			}
		}
	}

	if (Time < 0.0f || Time >= Montage->GetPlayLength())
	{
		OutError = FString::Printf(TEXT("Time %.3f out of montage range [0, %.3f]."), Time, Montage->GetPlayLength());
		return false;
	}

	UADAnimNotify_CombatAudio* AudioNotify = NewObject<UADAnimNotify_CombatAudio>(
		const_cast<UAnimMontage*>(Montage), NAME_None, RF_Transactional);
	AudioNotify->EventId = EventId;

	FAnimNotifyEvent NewEvent;
	NewEvent.Notify = AudioNotify;
	NewEvent.SetTime(Time);
	NewEvent.SetDuration(0.0f);
	NewEvent.TrackIndex = 0;
	NewEvent.bTriggerOnDedicatedServer = false;
	NewEvent.NotifyName = *AudioNotify->GetNotifyName();

	Montage->Modify();
	Montage->Notifies.Add(NewEvent);
	Montage->SortNotifies();
	Montage->RefreshCacheData();
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
	return true;
}

int32 UADAudioWiringLibrary::RemoveCombatAudioNotifies(UAnimMontage* Montage)
{
	if (Montage == nullptr)
	{
		return 0;
	}

	int32 Removed = 0;
	Montage->Modify();
	for (int32 Index = Montage->Notifies.Num() - 1; Index >= 0; --Index)
	{
		if (Cast<UADAnimNotify_CombatAudio>(Montage->Notifies[Index].Notify) != nullptr)
		{
			Montage->Notifies.RemoveAt(Index);
			++Removed;
		}
	}
	if (Removed > 0)
	{
		Montage->SortNotifies();
		Montage->RefreshCacheData();
		Montage->PostEditChange();
		Montage->MarkPackageDirty();
	}
	return Removed;
}

bool UADAudioWiringLibrary::SetActionDataAudioProfile(UADCombatActionData* ActionData, UADCombatAudioProfile* Profile, FString& OutError)
{
	OutError.Reset();
	if (ActionData == nullptr || Profile == nullptr)
	{
		OutError = TEXT("ActionData or Profile is null.");
		return false;
	}

	ActionData->Modify();
	ActionData->CombatAudioProfile = Profile;
	ActionData->PostEditChange();
	ActionData->MarkPackageDirty();
	return true;
}

bool UADAudioWiringLibrary::SetHitProfileImpactStrength(UADHitDetectionProfile* Profile, EADCombatImpactStrength Strength, FString& OutError)
{
	OutError.Reset();
	if (Profile == nullptr)
	{
		OutError = TEXT("HitProfile is null.");
		return false;
	}

	Profile->Modify();
	Profile->ImpactStrength = Strength;
	Profile->PostEditChange();
	Profile->MarkPackageDirty();
	return true;
}
