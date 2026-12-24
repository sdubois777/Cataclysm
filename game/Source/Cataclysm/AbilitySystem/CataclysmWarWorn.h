// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmWarSign.h"

/**
 * THOSE OF WAR'S SIGNS THAT SAY WHAT AN ENEMY CARRIES NOW: plates (its armor is reduced), clods (it is slowed), an open cut (it bleeds), and the one that
 * belongs to a skill, Skirmish's sword. One entry for each ENEMY and not one for each skill, asked of the enemy itself five times a second
 * (the coordinating session's ruling, 2026-12-23):
 *
 * - A GENERAL SIGN stays as long as the enemy carries THAT condition, whoever laid it, and no other condition keeps it. Only War's skills put one on.
 * - PLATES are as many pieces as all of War's sources together still say, each for its own time. When no armor is left, all drop off at once, and none
 *   hangs until some is back.
 * - CLODS reach as high as the strongest slow that put them on.
 * - SKIRMISH'S SWORD stays for that skill's own seconds, and no longer than its slow.
 * - CLEAVING BLOW'S ONE LARGE PLATE, beside whatever plates hang, as long as that skill's own share of the armor is gone.
 */
struct CATACLYSM_API FCataclysmWarWorn
{
	/** So many pieces for each stack a skill has placed, and for the aura. `docs/Skill_Looks.md` states them. */
	static constexpr int32 PlatesOfRendingStrike = 3;
	static constexpr int32 PlatesOfOneBladestormBlow = 1;
	static constexpr int32 PlatesOfTheAura = 2;
	static constexpr int32 PlatesOfEarthquake = 1;
	static constexpr int32 PlatesOfCatapultStone = 3;
	static constexpr int32 PlatesOfOneAnnihilatorTurn = 1;
	static constexpr int32 MostPlates = 8;

	/** Skirmish's own time, where the caller does not say one. `game/Data/WeaponSkills.csv`, `EffectDuration`. */
	static constexpr float SwordSeconds = 4.0f;

	/** Whether this sign follows the enemy's state and is put on here. Every other sign is its skill's to begin and to end. */
	static bool Follows(ECataclysmWarSign Sign);

	/**
	 * One of War's skills has just laid what this sign says. It is shown once the enemy's state agrees, at once if it does already.
	 *
	 * @param Ask      which sign, how strong, and where the blow came from. How many plates hang is the state's to say and not `Steps`.
	 * @param Seconds  for the sword: how long the skill's own effect lasts. Nought is `SwordSeconds`.
	 */
	static void PutOn(AActor& Enemy, const FCataclysmWarSignAsk& Ask, float Seconds = 0.0f);

	/** Looks at the enemy's state now, as the five looks a second do. */
	static void Refresh(AActor& Enemy);

	/** How many plates its state says now. */
	static int32 PlatesSaid(const AActor& Enemy);

	/** What hangs on it now. */
	struct FHangs
	{
		int32 Plates = 0;
		int32 Clods = 0;
		int32 Cut = 0;
		bool bSword = false;
		bool bOnePlate = false;
	};
	static FHangs On(const AActor& Enemy);
};
