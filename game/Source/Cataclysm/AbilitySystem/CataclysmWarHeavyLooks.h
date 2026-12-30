// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"

/**
 * WHAT WAR'S WARHAMMER AND GREATAXE SHOW AS MODELS: the plates of the floor that a blow throws up, the boulder pried out of it, the trench a leap
 * ploughs, signs on whoever was struck, and cloth on the axe. The stones are `ACataclysmGroundLook`'s and the signs `CataclysmWarSign.h`'s; here stands
 * which skill shows which, and when. The effects beside them are in `CataclysmSkillVisualsWarHeavy.cpp`, and `docs/Skill_Looks.md`, "War", says what each means.
 */
struct CATACLYSM_API FCataclysmWarHeavyLooks
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	/** What is broken at one moment of a skill. */
	enum class EBreaks : uint8
	{
		Nothing,
		/** Plates rise and drop back, ring after ring. */
		Wave,
		/** A hole under the user's hammer, and one stone that jumps out of it as the shot leaves. */
		PriedOut,
		/** The stone breaks into pieces, which lie for a moment. */
		Pieces,
		/** A star of ruts, open for a moment. */
		Ruts,
		/** A trench along the whole way. */
		Trench,
		/** Slabs that grind on each other until the ground ends. */
		Slabs,
		/** Rubble that rolls in one heap until the ground ends. */
		Heap,
	};
	static EBreaks BreaksAt(FName SkillRow, ECataclysmVisualMoment Moment);

	/** THE WAVE of one of these two blows, over so wide a circle. A second blow of the same use throws it half as high. */
	static struct FCataclysmPlateWave WaveOf(FName SkillRow, float RadiusCm, bool bLaterBlow);

	/** BLOOD FRENZY: one bundle of soaked strips on the axe for each enemy that bleeds near, up to as many. */
	static constexpr int32 MostStrips = 8;
	static int32 StripsFor(float Strength);
	/** How many hang on this one's axe now, the dry one that says the buff is up not counted. For tests. */
	static int32 StripsOn(const AActor& User);
};
