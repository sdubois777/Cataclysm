// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBurntRing.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmFeedingDarkLook.h"
#include "AbilitySystem/CataclysmBladeEyes.h"
#include "AbilitySystem/CataclysmShardRainLook.h"
#include "AbilitySystem/CataclysmSkillModel.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidDaggerLook.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "AbilitySystem/CataclysmVoidSpearLook.h"
#include "AbilitySystem/CataclysmWarCloseLooks.h"
#include "AbilitySystem/CataclysmWarCunningLooks.h"
#include "AbilitySystem/CataclysmWarGreatswordLooks.h"
#include "AbilitySystem/CataclysmWarHeavyLooks.h"
#include "AbilitySystem/CataclysmWarLooks.h"
#include "AbilitySystem/CataclysmWarSpearLooks.h"

/** The kinds of look that are no particle effect. A damage type that has one adds its own here, each written in a file of its own. */
TConstArrayView<const FCataclysmOtherLook*> FCataclysmOtherLook::All()
{
	static const TArray<const FCataclysmOtherLook*> Kinds = {&ACataclysmSkillModel::Look, &FCataclysmVoidLooks::Look, &FCataclysmDeathLooks::Look, &FCataclysmWarLooks::Look(),
														   &FCataclysmWarHeavyLooks::Look(), &FCataclysmWarGreatswordLooks::Look(), &FCataclysmWarSpearLooks::Look(), &FCataclysmWarCloseLooks::Look(), &FCataclysmWarCunningLooks::Look(),
														   &FCataclysmFeedingDarkLook::Look, &FCataclysmBurntRing::Look(), &FCataclysmShardRainLook::Look,
														   &FCataclysmBladeEyes::Look, &FCataclysmVoidDaggerLook::Look, &FCataclysmVoidSpearLook::Look};
	return Kinds;
}
