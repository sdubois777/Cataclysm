// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"

/**
 * WHAT WAR'S DAGGER AND WHIP SHOW AS MODELS, 2026-12-24: the clay pot in the hand and the smoke that lies at knee height, the lash wound round an enemy,
 * the blades along the whirling lash, the hook a user swings round, and signs on whoever was struck. The models are `tools/models/war_cunning_gear.py`'s
 * and what moves them is `tools/war_cunning_moves.py`'s; the effects beside them are in `CataclysmSkillVisualsWarCunning.cpp`. `docs/Skill_Looks.md`,
 * "War", says what each means.
 */
struct CATACLYSM_API FCataclysmWarCunningLooks
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	/** WHEN THE POT BREAKS, in seconds of the clip it is smashed down with (`Dagger_Smash` in `tools/own_movements_war_cunning.py`). */
	static constexpr float PotBreaksAtSeconds = 0.24f;

	/** IN HOW MANY SECONDS FROM NOW THAT IS on this body: sooner for one that attacks faster. */
	static float PotBreaksIn(const AActor& User);

	/** A second hole is torn no sooner than this after the first, so that many misses at once are one. */
	static constexpr float HoleEverySeconds = 0.65f;

	/**
	 * A BLOW HAS MISSED THIS ONE IN THE SMOKE IT LAID: a hole is torn in the cloud from it toward whoever struck. Nothing for one who stands in no cloud of
	 * its own. Answers whether one was torn.
	 */
	static bool TearTheSmoke(const AActor& User, const AActor& Attacker);

	/** HOW THE BLADED LASH STANDS, for the ruts it cuts: which way it points, in degrees, so many seconds after it began to turn at `BeganAtYaw`. */
	static float BladesPointAt(float BeganAtYaw, float TurnSeconds, float AfterSeconds) { return BeganAtYaw - 360.0f * AfterSeconds / FMath::Max(TurnSeconds, 0.1f); }
};
