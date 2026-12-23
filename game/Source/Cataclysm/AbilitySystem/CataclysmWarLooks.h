// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"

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

	/** How many plates of a skill's own hang on this enemy now. Read by tests. */
	static int32 PlatesOn(const AActor& Enemy, FName SkillRow);
};
