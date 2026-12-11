// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmSurge.h"

/**
 * What the ordinary dungeons defeated do to the boss of one arena of the Cataclysm boss dungeon. Issue #3037, slice S4.
 *
 * THE DESIGN is `docs/Cataclysm_GDD_v2.md`, "What the player's clearing gives the bosses": each contribution is worth
 * +2% of the boss's danger, and the defeated dungeon's sub-type decides the form it takes:
 *
 *   Elite        +2% maximum health
 *   Sacrificial  +2% damage
 *   Timed        +2% attack speed (the time between attacks; wind-ups keep their length)
 *   Siege        +4% armour
 *   Horde        one more creature per call for every 4, and the cap of those alive with it; +2% health each for a
 *                boss that calls nothing
 *   Volatile     one more enemy modifier for every 4
 *   Cow Level    nothing here: its +10% item quantity is the hoard's, slice S6
 *   (none)       +1% health and +1% damage: an older save's contributions, converted with no sub-type
 *
 * THE COORDINATING SESSION'S JUDGEMENTS OF 2026-12-04, not the design's: the growths COMPOUND (1.02 to the power of
 * the count, as the simulation scores each arena at `contribution_growth` per contribution); a contribution with no
 * sub-type is the proposal's rule for the Last Stand's flat 25, "+1% each" to health and damage; a count is fractional,
 * and "every 4" is rounded down after the arena's own and its share are added; Horde raises the call and the cap
 * together; Timed shortens the interval only. `docs/DECISIONS.md` records them.
 *
 * THE ABILITY LEVEL, "Every 5 contributions to one boss, of any sub-type, raise it one ability level, up to 4", is
 * worked out here for every arena boss and given to each (`ACataclysmEnemyCharacter::ContributedAbilityLevel`). ONLY THE
 * DEATH BOSS READS IT, from `docs/Proposal_Death_Cataclysm_Boss.md`'s level table: the Gatekeeper's and the Psyker's
 * tables are not designed yet (the coordinating session's rulings C1 and C4 of 2026-12-11).
 */
struct CATACLYSM_API FCataclysmArenaBossStrength
{
	/** +2% of danger a contribution: Elite health, Sacrificial damage, Timed speed, a Horde's health with no call. */
	static constexpr float Growth = 1.02f;

	/** Siege: +4% armour, "judged about equal to +2% health against a player with no armour penetration". */
	static constexpr float SiegeArmourGrowth = 1.04f;

	/** A contribution with no sub-type: +1% health and +1% damage, half each of a 2%. */
	static constexpr float NoSubTypeGrowth = 1.01f;

	/** Horde contributions for one more creature per call. */
	static constexpr int32 HordePerCreature = 4;

	/** Volatile contributions for one more modifier. */
	static constexpr int32 VolatilePerModifier = 4;

	/** Contributions, of any sub-type, for one more ability level. */
	static constexpr int32 ContributionsPerAbilityLevel = 5;

	/** The highest ability level contributions raise a boss to. */
	static constexpr int32 MostAbilityLevel = 4;

	/**
	 * Below a whole number by no more than this still counts as it, because a share is a float: 12 unplaced over 3
	 * arenas sums twelve thirds, which can come out a hair under 4.
	 */
	static constexpr float WholeNumberTolerance = 1.0e-3f;

	float HealthMultiplier = 1.0f;
	float DamageMultiplier = 1.0f;
	float AttackSpeedMultiplier = 1.0f;
	float ArmourMultiplier = 1.0f;
	int32 ExtraCreaturesPerCall = 0;
	int32 ExtraModifiers = 0;
	/** One for every `ContributionsPerAbilityLevel` held, of any sub-type, up to `MostAbilityLevel`. */
	int32 AbilityLevel = 0;

	/** What `Held` does to a boss; `bTheBossCalls` when it has a Summon among its attacks. */
	static FCataclysmArenaBossStrength For(const FCataclysmArenaContributions& Held, bool bTheBossCalls);

	/** `Count` rounded down to a whole number of `Per`, with `WholeNumberTolerance`. */
	static int32 WholeStepsOf(float Count, int32 Per);

	/**
	 * Whether a boss with these attacks CALLS: has a Summon among them, whatever its class (the Gatekeeper's Call the
	 * Damned). What `bTheBossCalls` asks. Issue #3037, slice S7: ONE ANSWER for the fight, which asks it of the boss it
	 * placed (`ACataclysmDungeonGameMode::GiveTheArenaBossItsContributions`), and for the empire map, which asks it of the
	 * boss class's default object before the arena exists (`UCataclysmEmpireMapLayout::ArenaBossLine`).
	 */
	static bool Calls(const TArray<struct FCataclysmEnemyAbility>& Abilities);
};
