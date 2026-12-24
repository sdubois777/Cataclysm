// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillModel.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmWarLooks.h"

/** The kinds of look that are no particle effect. A damage type that has one adds its own here, each written in a file of its own. */
TConstArrayView<const FCataclysmOtherLook*> FCataclysmOtherLook::All()
{
	static const TArray<const FCataclysmOtherLook*> Kinds = {&ACataclysmSkillModel::Look, &FCataclysmWarLooks::Look()};
	return Kinds;
}
