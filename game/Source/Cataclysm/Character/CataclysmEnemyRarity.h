// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmEnemyRarity.generated.h"

class UDataTable;

/**
 * Which rarity a spawned enemy is.
 *
 * WHAT THIS ANSWERS, AND WHY IT DID NOT EXIST BEFORE. Every creature in the game
 * spawned Common unless a step was typed into `game/Config/DefaultGame.ini` by
 * hand, because nothing anywhere drew a rarity. The eight rarity colours, the
 * varying drop counts and the magic find a rarer enemy adds to its own drops
 * were therefore almost never seen in play. Issue #508.
 *
 * THE WEIGHTS WERE NOT INVENTED HERE AND THEY WERE NOT MISSING. Issue #508 was
 * filed saying the spawn weights "do not exist anywhere". They already did, as
 * `scoring.DUNGEON_SCORE_MIX` in `sim/cataclysm_sim/scoring.py`; what was missing
 * was any way for the engine to read them. That is the SpawnWeight column on
 * `game/Data/EnemyRarities.csv`, generated from the model. SINCE ISSUE #3047
 * (2026-12-02) THEY ARE THEIR OWN TABLE, `enemy_stats.SPAWN_WEIGHTS`: a Boss is
 * placed at a floor's exit and never rolled, and the score keeps its mix.
 *
 * A STATIC OVER A TABLE AND A STREAM, so it can be tested. The automation test
 * command in `tools/unreal_build.py` passes -nullrhi and spawning an actor needs
 * a world, so a roll that lived on the game mode could only be checked by
 * playing. This takes a table and a random stream and answers a number.
 *
 * ONE ENEMY AT A TIME, INDEPENDENTLY. Each creature draws its own rarity from
 * the spawn weights rather than a floor being given an exact count of each. That
 * is what "how common each rarity is" means and it is the simplest thing that
 * matches the sentence. Diablo II does it the other way: its `Levels.txt` gives
 * each area a `MonUMin` and `MonUMax`, "Minimum - Maximum Unique and Champion
 * Monsters Spawned in this Level", which guarantees a spread rather than leaving
 * it to chance. That guarantee is worth having when a floor holds dozens of
 * creatures and the variance would show; it is not worth having yet, because
 * there are no dungeon floors -- procedural generation is issue #40 and the
 * dungeon runtime is issue #41 -- and over the handful the sandbox places, five
 * independent draws come up all-Common about 8% of the time. `docs/DECISIONS.md`
 * records the comparison and where a minimum would go if it is ever wanted.
 */
UCLASS()
class CATACLYSM_API UCataclysmEnemyRarity : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The enemy rarity table, loaded once. Null when it cannot be read. */
	static const UDataTable* LoadEnemyRarityTable();

	/**
	 * Draws one enemy's rarity, as a step from 0 for Common.
	 *
	 * @return the step drawn, or 0 when the table is missing or holds no weight
	 *         at all. Common is the right answer to "something went wrong": it
	 *         is what every creature spawned as before this existed, and it is
	 *         the rung that gives the least, so a fault cannot quietly make the
	 *         game more generous.
	 *
	 * NEVER A CATACLYSM BOSS, because its weight is 0 and a weight of 0 cannot
	 * be drawn. That is the design's rule rather than a special case here: the
	 * Dungeon Score Formula section says a Cataclysm Boss "does not appear on an
	 * ordinary floor", so it is placed and not rolled.
	 */
	static int32 RollRarityStep(const UDataTable* EnemyRarityTable,
								FRandomStream& Stream, float CommonsRaised = 0.0f);

	/**
	 * The steps `RollRarityStep` draws from, lowest first, and the weight each carries once `CommonsRaised` of the
	 * Common weight has gone to the higher ranks in their own proportion. HUNTING GROUNDS, the empire tree's node, the
	 * owner, 2026-12-30: "changing those to something like increasing enemy rarities? So the player could "juice" their
	 * dungeons by ramping the number of stronger enemies". Its text: "2.5% of a dungeon's ordinary enemies per point
	 * become Elites, Legendaries or Heralds instead."
	 *
	 * @param CommonsRaised the share of the Commons that become a higher rank, held between 0 and 1. At 0 the weights
	 *        are the table's own. At 0.5, the node's 20 points, 0.59 / 0.20 / 0.15 / 0.06 become 0.295 / 0.344 / 0.258 /
	 *        0.103.
	 *
	 * THE SUM IS UNCHANGED, and a rank the table weights 0 (the two boss ranks) stays at 0 and is never drawn.
	 */
	static void SpawnWeightsWithCommonsRaised(const UDataTable* EnemyRarityTable, float CommonsRaised,
											  TArray<int32>& OutSteps, TArray<float>& OutWeights);

	/**
	 * The weight a step carries, for a caller that wants to reason about the mix
	 * rather than draw from it.
	 *
	 * @return 0 for a step the table does not hold, and 0 for Cataclysm Boss
	 */
	static float SpawnWeightForStep(const UDataTable* EnemyRarityTable,
									int32 Step);

	/**
	 * What a step is called, as a person reads it.
	 *
	 * WHY A NAME IS NEEDED AT ALL. Nothing in the game shows an enemy's rarity:
	 * there is no name plate, no colour and no size difference, and the three
	 * things rarity changes -- how many items a kill drops, the magic find it
	 * adds to its own drops, and whether it can be stunned -- are all invisible
	 * until the creature is dead. So the only way to know what spawned is the
	 * log, and a log line reading "step 3" tells a person much less than one
	 * reading "Herald". Issue #740 is the screen work that would make this
	 * unnecessary.
	 *
	 * @return an empty string for a step the table does not hold
	 */
	static FString RarityNameForStep(const UDataTable* EnemyRarityTable,
									 int32 Step);

	/**
	 * Every step the table carries a positive weight for, lowest first.
	 *
	 * SORTED, BECAUSE A DataTable IS A MAP. Its rows come back in whatever order
	 * the container happens to hold them, so a draw that walked them unsorted
	 * would give a different answer from the same stream on a different run.
	 * `UCataclysmDropRoll::RollMaterial` gathers and sorts for the same reason.
	 */
	static void SpawnableSteps(const UDataTable* EnemyRarityTable,
							   TArray<int32>& OutSteps);

	/**
	 * What a Common enemy's stats are multiplied by at this rarity step.
	 *
	 * WHY A RATIO RATHER THAN THE FIGURE ITSELF. `game/Data/EnemyRarities.csv`
	 * states each stat as a share of an encounter's Power Score, and the game
	 * has no Power Score at run time -- the creature stats it spawns with are
	 * designed figures taken from `sim/cataclysm_sim/enemy_stats.py` at Common.
	 * Dividing the step's share by Common's gives the multiplier that turns one
	 * into the other, so the existing tuning is preserved exactly at Common and
	 * every rung above it follows the model.
	 *
	 * THE THREE STATS CLIMB AT DIFFERENT RATES, which is the whole point of the
	 * table having three columns. From the shipped data: health multiplies by
	 * 1.85 a step, damage by 1.4 and armour by 1.35. So a Legendary has 3.42
	 * times a Common's health but only 1.96 times its damage -- it takes much
	 * longer to kill and hits somewhat harder, rather than both together.
	 *
	 * COMMON ITSELF ANSWERS ONE, ONE, ONE, which is what makes this safe to
	 * apply unconditionally.
	 *
	 * @return false when the table is missing or holds no row for the step or
	 *         for Common, in which case the three outputs are left at one
	 */
	static bool ScalingFromCommon(const UDataTable* EnemyRarityTable, int32 Step,
								  float& OutHealth, float& OutDamage,
								  float& OutArmour);

	/**
	 * How much bigger a creature at this rarity step is than a Common one.
	 *
	 * SO A PLAYER CAN TELL WHAT THEY ARE FACING BEFORE IT HITS THEM, which is
	 * what issue #849 asked for. A fifth bigger each step, so a Cataclysm
	 * Boss is 2.49 times a Common. It was half as big again a step until the
	 * project owner played it and said that was far too much; issue #885.
	 *
	 * READ DIRECTLY AND NOT DIVIDED BY COMMON'S, unlike ScalingFromCommon
	 * above. The three stats there are shares of an encounter's Power Score
	 * and only become a multiplier once divided; this column already is one,
	 * and Common's entry is 1.
	 *
	 * @return 1 when the table is missing or holds no row for the step, which
	 *         leaves the creature its own size rather than shrinking it away
	 */
	static float BodyScaleForStep(const UDataTable* EnemyRarityTable,
								  int32 Step);

	/**
	 * How big a creature is drawn for a health multiple of a Common's, on the
	 * same ladder the rarity steps make: each step's health multiple (its
	 * `HealthPerScore` over Common's) drawn at that step's `BodyScale`.
	 *
	 * THE OWNER, 2026-11-27, of the Bone Colossus: "it should start larger, and
	 * grow with the same scale as enemies". So a body with an Elite's health
	 * multiple is drawn at an Elite's size, and so on up the steps.
	 *
	 * BETWEEN TWO STEPS, interpolated in log-log space, which on today's table is
	 * exact: health climbs by 1.85 and size by 1.2 a step, so size is the health
	 * multiple to the power ln 1.2 / ln 1.85, about 0.296, at every step and
	 * between them.
	 * BELOW COMMON, the first pair's power carried on down, since no enemy is
	 * smaller than Common and a hurt body still has to shrink.
	 * ABOVE THE LAST STEP, the last step's size: nothing in the game is drawn
	 * bigger than a Cataclysm Boss.
	 *
	 * @return 1 when the table is missing or holds fewer than two usable steps
	 */
	static float BodyScaleForHealthMultiple(const UDataTable* EnemyRarityTable,
											float HealthMultiple);

	/**
	 * The value a sandbox setting carries to mean "draw one" rather than "use
	 * this rung".
	 *
	 * NEGATIVE, so it cannot collide with a rung. The steps are 0 to 5 and every
	 * one of them is a rarity somebody might want to force.
	 */
	static constexpr int32 RollTheRarity = -1;
};
