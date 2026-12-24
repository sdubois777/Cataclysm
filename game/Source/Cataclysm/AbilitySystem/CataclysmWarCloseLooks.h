// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"

/**
 * WHAT WAR'S AXE AND FIST SHOW AS MODELS, 2026-12-24: the strip of cloth on the axe arm that comes undone, iron bands round the chest, the chain that
 * bursts and its loose ends, the bolas in the air and round two legs, and signs on whoever was struck. The models are `tools/models/war_close_gear.py`'s
 * and what moves them is `tools/war_close_moves.py`'s; the effects beside them are in `CataclysmSkillVisualsWarClose.cpp`. `docs/Skill_Looks.md`,
 * "War", says what each means.
 */
struct CATACLYSM_API FCataclysmWarCloseLooks
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	/** WHEN THE CHAIN BURSTS, in seconds of the clip the body strains it with (`Fist_Bursts` in `tools/own_movements_war_close.py`). */
	static constexpr float ChainBurstsAtSeconds = 0.54f;

	/** IN HOW MANY SECONDS FROM NOW THAT IS on this body: sooner for one that attacks faster. */
	static float ChainBurstsIn(const AActor& User);

	/** How many balls are round the legs of one that was struck at this strength: all three, or one for each enemy when they were thrown high. */
	static constexpr int32 AllBalls = 3;
	static constexpr float OneBallsStrength = 1.0f / AllBalls;
	static int32 BallsFor(float Strength);

	/** Whether the iron bands on this one were struck and still ring, for tests: they were begun again in the frame in which they ended. */
	static bool BandsWereStruck(const AActor& User);
};
