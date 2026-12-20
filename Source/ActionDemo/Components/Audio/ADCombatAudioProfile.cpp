#include "Components/Audio/ADCombatAudioProfile.h"

#include "Core/ADLog.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundBase.h"

UADCombatAudioProfile::UADCombatAudioProfile()
{
}

const FADCombatAudioEvent* UADCombatAudioProfile::FindEvent(FName EventId) const
{
	if (EventId == NAME_None)
	{
		return nullptr;
	}

	for (const FADCombatAudioEvent& Event : Events)
	{
		if (Event.EventId == EventId)
		{
			return &Event;
		}
	}
	return nullptr;
}

bool UADCombatAudioProfile::ContainsEvent(FName EventId) const
{
	return FindEvent(EventId) != nullptr;
}

bool UADCombatAudioProfile::SelectVariantIndex(int32 VariantCount, int32 LastSelectedIndex, int32& OutIndex)
{
	if (VariantCount <= 0)
	{
		OutIndex = INDEX_NONE;
		return false;
	}

	if (VariantCount == 1)
	{
		OutIndex = 0;
		return true;
	}

	// 多变体时排除上一次选中的下标，保证不连续重复同一变体。
	const bool bExcludeLast = LastSelectedIndex >= 0 && LastSelectedIndex < VariantCount;
	const int32 Candidate = FMath::RandRange(0, VariantCount - (bExcludeLast ? 2 : 1));
	OutIndex = bExcludeLast && Candidate >= LastSelectedIndex ? Candidate + 1 : Candidate;
	return true;
}

