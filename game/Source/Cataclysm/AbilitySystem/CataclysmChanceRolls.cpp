// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmPercentDraw.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "HAL/IConsoleManager.h"

const TCHAR* const CataclysmChanceRolls::NonCriticalHitsInflictNoAilmentsStat =
	TEXT("non_critical_hits_inflict_no_ailments");
const TCHAR* const CataclysmChanceRolls::HitChanceRollsTwiceWorseKeptStat = TEXT("hit_chance_rolls_twice_worse_kept");

/**
 * THE SECOND DRAW'S OWN PIN. With only a site's first draw pinned, a test cannot see the doubling, so the second draw
 * has its own. -1, the default, draws at random.
 */
static TAutoConsoleVariable<float> CVarSecondRoll(
	TEXT("Cataclysm.SecondRoll"), -1.0f,
	TEXT("Pin the second draw a chance roll makes for a holder of hit_chance_rolls_twice_worse_kept, 0 to 100. -1 draws "
		 "at random."),
	ECVF_Default);

namespace
{
	/**
	 * Whether `Who` holds a flag with no gameplay attribute. Read with no skill tags: these rules are of the hit, not of
	 * one skill, and the rows that grant them name no skill.
	 */
	bool HoldsFlag(const AActor* Who, const TCHAR* RuleStat)
	{
		const UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
		return Cataclysm && Cataclysm->StatForSkill(FName(RuleStat), FGameplayTagContainer(), 0.0f) > 0.0f;
	}
}

bool CataclysmChanceRolls::HitMayInflictAilments(const AActor* Attacker, bool bCritical)
{
	return bCritical || !HoldsFlag(Attacker, NonCriticalHitsInflictNoAilmentsStat);
}

bool CataclysmChanceRolls::RollsTwiceWorseKept(const AActor* Roller)
{
	return HoldsFlag(Roller, HitChanceRollsTwiceWorseKeptStat);
}

float CataclysmChanceRolls::WorseOfTwo(const AActor* Roller, float FirstRoll, bool bSuccessIsGoodForTheRoller)
{
	if (!RollsTwiceWorseKept(Roller))
	{
		return FirstRoll;
	}
	const float Pinned = CVarSecondRoll.GetValueOnAnyThread();
	const float SecondRoll = Pinned >= 0.0f ? Pinned : CataclysmPercentDraw::Draw();
	return bSuccessIsGoodForTheRoller ? FMath::Max(FirstRoll, SecondRoll) : FMath::Min(FirstRoll, SecondRoll);
}
