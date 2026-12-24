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

	/**
	 * THE SIGNS ONE MOMENT OF A SKILL PUTS ON A BODY. Those that say what an enemy carries now, plates among them, are then kept by its state
	 * (`FCataclysmWarWorn`).
	 */
	static TArray<FCataclysmWarSignAsk> SignsFor(FName SkillRow, ECataclysmVisualMoment Moment);

	/** How often sparks were to jump from the rim of Combat Stance's shield. For a test, which draws none. */
	static int32 SparksAsked;
};
