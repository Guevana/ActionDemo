#include "Animation/AnimMontage.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Core/ADLog.h"
#include "HAL/IConsoleManager.h"

namespace
{
bool AddHitDetectionWindow(UAnimMontage* Montage, UADHitDetectionProfile* Profile, const float Time, const float Duration, FString& OutError)
{
	OutError.Reset();
	if (Montage == nullptr || Profile == nullptr || Time < 0.0f || Duration <= 0.0f || Time + Duration > Montage->GetPlayLength())
	{
		OutError = TEXT("Invalid montage, profile, time, or duration.");
		return false;
	}

	for (const FAnimNotifyEvent& Existing : Montage->Notifies)
	{
		const UADAnimNotifyState_HitDetection* ExistingNotify = Cast<UADAnimNotifyState_HitDetection>(Existing.NotifyStateClass);
		if (ExistingNotify != nullptr && ExistingNotify->HitProfile == Profile
			&& FMath::IsNearlyEqual(Existing.GetTime(), Time) && FMath::IsNearlyEqual(Existing.GetDuration(), Duration))
		{
			return true;
		}
	}

	UADAnimNotifyState_HitDetection* Notify = NewObject<UADAnimNotifyState_HitDetection>(Montage, NAME_None, RF_Transactional);
	Notify->HitProfile = Profile;
	FAnimNotifyEvent Event;
	Event.NotifyStateClass = Notify;
	Event.SetTime(Time);
	Event.SetDuration(Duration);
	Event.TrackIndex = 0;
	Event.bTriggerOnDedicatedServer = false;
	Event.NotifyName = *Notify->GetNotifyName();

	Montage->Modify();
	Montage->Notifies.Add(Event);
	Montage->SortNotifies();
	Montage->RefreshCacheData();
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
	return true;
}

void AddHitDetectionWindowCommand(const TArray<FString>& Args)
{
	if (Args.Num() != 4)
	{
		UE_LOG(LogActionDemo, Error, TEXT("Usage: ad.Editor.AddHitDetectionWindow <MontagePath> <ProfilePath> <Time> <Duration>"));
		return;
	}

	UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *Args[0]);
	UADHitDetectionProfile* Profile = LoadObject<UADHitDetectionProfile>(nullptr, *Args[1]);
	FString Error;
	if (!AddHitDetectionWindow(Montage, Profile, FCString::Atof(*Args[2]), FCString::Atof(*Args[3]), Error))
	{
		UE_LOG(LogActionDemo, Error, TEXT("[ActionDemo] Add hit detection window failed: %s"), *Error);
		return;
	}

	UE_LOG(LogActionDemo, Display, TEXT("[ActionDemo] Hit detection window wired. Montage=%s Profile=%s Time=%s Duration=%s"),
		*Args[0], *Args[1], *Args[2], *Args[3]);
}

FAutoConsoleCommand GADAddHitDetectionWindowCommand(
	TEXT("ad.Editor.AddHitDetectionWindow"),
	TEXT("Add an idempotent AD Hit Detection window: <MontagePath> <ProfilePath> <Time> <Duration>"),
	FConsoleCommandWithArgsDelegate::CreateStatic(&AddHitDetectionWindowCommand));
}
