#include "Components/Combat/ADCombatCancelTypes.h"

#include "Core/Tags/ADGameplayTags.h"

FADCombatCancelRule::FADCombatCancelRule()
{
	RequiredWindowTag = ADGameplayTags::Window_Combo;
}
