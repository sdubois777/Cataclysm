// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmWarSign.h"

/**
 * WHAT WAR'S SKILLS SHOW AS MODELS: signs on the enemies they struck, a shield on the fist, a sword in the air, earth before a shield. Which skill shows
 * what stands in `docs/Skill_Looks.md`, "War"; where a sign sits on a body, in `CataclysmWarSign.h`; the effects beside them, in
 * `CataclysmSkillVisualsWar.cpp`.
 */
struct CATACLYSM_API FCataclysmWarLooks
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	/** Bladestorm breaks one plate loose with each blow, up to so many. */
	static constexpr int32 MostPlatesOfBladestorm = 5;

	/**
	 * THE SIGNS ONE MOMENT OF A SKILL PUTS ON A BODY.
	 *
	 * @param Plates  how many of this skill's plates hang there already, from the blow before; afterwards, how many hang then.
	 * @param bAgain  whether the same skill struck it before and that still lasted. What hung then is asked for as settled: it does not tear loose anew.
	 */
	static TArray<FCataclysmWarSignAsk> SignsFor(FName SkillRow, ECataclysmVisualMoment Moment, bool bAgain, int32& Plates);
};
