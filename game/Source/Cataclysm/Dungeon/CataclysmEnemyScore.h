// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "CataclysmEnemyScore.generated.h"

class ACataclysmGameMode;
class UCataclysmEmpireRun;

// `ECataclysmDungeonType` AND `ECataclysmDungeonSubType` USED TO BE DECLARED
// HERE, and are now in `Empire/CataclysmDungeonKind.h` in the `CataclysmEmpire`
// module, which is included above. Every file that includes this one still gets
// both, unchanged and with the same numbering.
//
// They moved because what kind a dungeon is, is decided by the surge scheduler
// in the empire layer, and `CataclysmEmpire` must not depend on `Cataclysm` --
// so the empire layer could not see them here. Declaring a second copy would
// have made one design fact into two numbers that could drift apart. That header
// says the rest. Issue #1083.

/**
 * Everything the Enemy Score model reads about where a fight is happening.
 *
 * NOTHING HERE IS ABOUT THE ENEMY except through its rarity, which is passed
 * separately, because one floor produces a score for every rarity at once and
 * the expensive part of the formula is shared between them.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmScoredFloor
{
	GENERATED_BODY()

	/** 1 to 8. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score")
	int32 DifficultyTier = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score")
	ECataclysmDungeonType Type = ECataclysmDungeonType::Basic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score")
	ECataclysmDungeonSubType SubType = ECataclysmDungeonSubType::None;

	/**
	 * How many floors the whole dungeon has.
	 *
	 * NOT OPTIONAL, AND NOT ONE TERM AMONG SEVERAL. The model's baseline is
	 * driven by `currentFloor / totalFloors`, so without a total there is no
	 * floor ratio and the formula has no value at all. That is why a dungeon
	 * needed a length before this port could be used, which is issue #926.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score",
			  meta = (ClampMin = "1"))
	int32 TotalFloors = 1;

	/** Which floor of it, counted from 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score",
			  meta = (ClampMin = "1"))
	int32 FloorNumber = 1;

	/**
	 * What the floor's modifiers add, as a flat number of points.
	 *
	 * ZERO UNTIL DUNGEON MODIFIERS EXIST. It is a flat addend in the model
	 * rather than a multiplier, so leaving it at zero is exactly "no modifiers"
	 * and not an approximation. Issue #41 is what fills it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score")
	float ModifierScore = 0.0f;

	/**
	 * How much stronger the empire tree makes this dungeon, in shares of its tier's width: Architect of Greed's 0.02 a
	 * point (`FCataclysmEmpireTreeBonuses::DungeonsStrongerByTierShare`), 2027-01-01. `ScoreFor` adds the share of the
	 * width as flat points to every rank, so the dungeon's shown power score, its enemies' strength and the experience
	 * they give all follow from this one field. NOT IN THE PYTHON MODEL, which is a port of another program and has no
	 * such term: nought, the default, is the model exactly.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score")
	float StrongerByTierShare = 0.0f;

	/**
	 * The ring the dungeon was rolled on: `FCataclysmDungeon::CityTier`, which also set its depth. Issue #2749's ring
	 * slice.
	 *
	 * READ BY THE STRENGTH PATH ALONE. At difficulty tier 1 it moves a creature's damage (`DamageScale`); `ScoreFor`
	 * does not read it, so the experience a kill grants is the same on every ring, as the ruling asked for damage only.
	 *
	 * AN OUTPOST WHEN NOTHING SAYS OTHERWISE, which is what every floor read before the ring existed: the sandbox, a
	 * world with no game mode, and a dungeon walked with no empire dungeon bound.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Score")
	ECataclysmCityTier CityTier = ECataclysmCityTier::Outpost;
};

/**
 * Enemy Score, ported from `enemy_scores` in `sim/cataclysm_sim/scoring.py`.
 *
 * WHAT IT IS FOR. Two things, and the second is why it was ported now.
 * Enemy Score is what the Overwhelm ladder in section IV of
 * `docs/Cataclysm_GDD_v2.md` is rated against, and since 2026-08-24 it is also
 * the experience a kill grants: "An enemy's Enemy Score IS the experience it
 * grants." `UCataclysmExperience` has the curve that spends it.
 *
 * THE CHAIN OF AUTHORITY THIS SITS AT THE END OF, and it is four links long:
 *
 *     src/utils/calculateScores.tsx        authoritative, another repository
 *       ^ checked by sim/verify_scoring_port.py
 *     sim/cataclysm_sim/scoring.py         a verified port, never hand-edited
 *       ^ checked by tools/tests/test_enemy_score_formula.py   (the document)
 *       ^ checked by tools/tests/test_enemy_score_port.py      (this file)
 *     docs/Cataclysm_GDD_v2.md section X   what a person reads
 *     THIS FILE                            what the game runs
 *
 * `CLAUDE.md` records that the Python port has silently drifted from its own
 * source twice. This is a third copy of the same numbers, so it is compared
 * against the second rather than trusted.
 *
 * DEPTH IS LENGTH, NOT DIFFICULTY, and this surprises people. Because the
 * baseline term is driven by `FloorNumber / TotalFloors`, a 150-floor dungeon
 * and a 20-floor dungeon at the same difficulty tier are nearly equally hard per
 * floor. The deep one just takes longer.
 *
 * NOTHING IN THE FORMULA MULTIPLIES. Every contribution is either a fraction of
 * the difficulty tier's width or a flat number of points, and they are added.
 * That is what makes a rarity's weight the share of mitigation Overwhelm strips,
 * which section X relies on.
 */
UCLASS()
class CATACLYSM_API UCataclysmEnemyScore : public UObject
{
	GENERATED_BODY()

public:
	static constexpr int32 LowestDifficultyTier = 1;
	static constexpr int32 HighestDifficultyTier = 8;

	/** Six rarities, Common through Cataclysm Boss, as Step 0 to 5 in
	 *  `game/Data/EnemyRarities.csv`. */
	static constexpr int32 RarityStepCount = 6;

	// The three bare numbers in the formula. Named rather than inlined so the
	// port test can read them back and compare them with the model, which is
	// how issue #6 happened in the first place.
	static constexpr double BaselineWeight = 0.9;
	static constexpr double ProceduralDivisor = 20.0;
	static constexpr double ProceduralPerFloor = 0.5;
	static constexpr double DepthTensionPerTier = 1.2;

	// CONTENT RELIEF AT TIER 2 AND UP, AND NOTHING IN THE GAME APPLIES IT YET.
	// The model lowers every enemy score by
	//
	//     ContentReliefTierWidths + ContentReliefPerTierWidths x (tier - 2)
	//
	// tier widths in its comparison with the player's power: 0.19 and 0.32 at
	// difficulty tiers 2 and 3, 0.45, 0.58, 0.71, 0.84 and 0.97 at tiers 4 to
	// 8, none at tier 1. The project owner, 2026-10-29, on issue #1425:
	// "Weaken tier content", then "Relief grows by tier"; and on 2026-10-30,
	// "Wins fall every tier", which moved its start from tier 4 down to tier 2
	// on the same line. These are the same three numbers as
	// `TuningConfig.content_relief_*` in `sim/cataclysm_sim/config.py`, and
	// `tools/tests/test_content_relief_port.py` holds them equal.
	//
	// THEY ARE NOT PART OF THE PORTED FORMULA and `ScoreFor` does not read
	// them: the score is also the experience a kill grants, and the owner's
	// ruling weakens creatures, not what they are worth. They are read on the
	// strength path only, by `ContentRelief` and `StrengthScoreFor` below,
	// which issue #1569 built: the conversion from enemy score to the health
	// and damage a creature on a dungeon floor is placed with.
	static constexpr double ContentReliefTierWidths = 0.19;
	static constexpr double ContentReliefPerTierWidths = 0.13;
	static constexpr int32 ContentReliefFromTier = 2;

	/**
	 * The maximum Power Score a player is expected to reach by the end of each
	 * difficulty tier. Index 0 is the floor of tier 1.
	 *
	 * THE SAME EIGHT ANCHORS `UCataclysmPowerScore` DERIVES ITS WEIGHTS FROM.
	 * They are duplicated rather than shared because the two classes are in
	 * different folders and neither owns the other; the port test compares both
	 * lists against `sim/cataclysm_sim/scoring.py`, so a drift in either fails.
	 */
	static const TArray<double>& TierAnchors();

	/** The bottom and top of a difficulty tier's Power Score band. */
	static void TierBounds(int32 Tier, double& OutMin, double& OutMax);

	/** How wide a difficulty tier's band is. Every fractional term is a share
	 *  of this. */
	static double TierWidth(int32 Tier);

	/** What a dungeon of this kind adds, as a fraction of the tier width. */
	static double TypeWeight(ECataclysmDungeonType Type);

	/** What its sub-type adds, as a fraction of the tier width. */
	static double SubTypeWeight(ECataclysmDungeonSubType SubType);

	/** What a rarity adds, as a fraction of the tier width. Step 0 to 5. */
	static double RarityWeight(int32 RarityStep);

	/** The per-dungeon-type constant the procedural term is built from. */
	static double FloorScalingBase(ECataclysmDungeonType Type);

	/**
	 * One rarity's score on one floor.
	 *
	 * ROUNDED WITH floor(x + 0.5), which is what JavaScript's `Math.round` does
	 * and what `_js_round` in `sim/cataclysm_sim/scoring.py` does. It is NOT
	 * `FMath::RoundToInt`: the reference model rounds every score it returns and
	 * exact halves are common here, because the formula is built from halves and
	 * fifths. Banker's rounding disagreed with the reference on about 2% of
	 * inputs, always by exactly one.
	 *
	 * A NONSENSE FLOOR IS CLAMPED RATHER THAN REFUSED. The difficulty tier is
	 * held inside 1 to 8, the total floors to at least 1, and the floor number
	 * to somewhere inside the dungeon. This is reached from a running game where
	 * a console variable can say anything, and a score of zero for a creature
	 * that should be worth something is worse than the nearest sensible answer.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Score")
	static int32 ScoreFor(const FCataclysmScoredFloor& Floor, int32 RarityStep);

	/**
	 * WHAT A KILL IS WORTH IN EXPERIENCE: its Enemy Score and a third more, since 2027-01-01, because a campaign of short
	 * dungeons walks fewer floors. The same third is in what a kill drops (`SHORT_DUNGEON_PAY` in
	 * tools/generate_datatables.py). Nought or less stays as it is: such a kill pays nothing.
	 */
	static int32 ExperienceForAKill(const FCataclysmScoredFloor& Floor, int32 RarityStep);
	static constexpr double ShortDungeonPay = 4.0 / 3.0;

	/** Every rarity's score on one floor, indexed by rarity step 0 to 5. */
	static TArray<int32> ScoresFor(const FCataclysmScoredFloor& Floor);

	// ---------------------------------------------------------------------
	// THE DUNGEON SCORE. Issue #2824, the owner's "Dungeons also need their power scores as well" (2026-11-22).
	// ---------------------------------------------------------------------

	/** A dungeon's middle floor: `ceil(total / 2)`, as the score model's `middle_floor`, and at least 1. */
	static int32 MiddleFloorOf(int32 TotalFloors);

	/**
	 * The design's Dungeon Score (`docs/Cataclysm_GDD_v2.md`, "Dungeon Score Formula"): "its middle floor, with that
	 * floor's six rarity scores collapsed into one number by how common each rarity is" --
	 * `round(Common x 0.6 + Elite x 0.2 + Legendary x 0.15 + Herald x 0.04 + Boss x 0.01)`.
	 *
	 * A PORT OF `sim/cataclysm_sim/scoring.py`'s `dungeon_score`, the same arithmetic in the same order: each rarity's
	 * `ScoreFor` on the middle floor of `Floor`'s dungeon (its tier, kind, sub-type, length, modifiers and ring), each
	 * already rounded, times its weight, summed from Common up, then rounded half up. The floor number `Floor` carries
	 * is ignored: any floor of a dungeon gives the same score.
	 *
	 * THE WEIGHTS ARE THE SCORE MODEL'S, `DungeonScoreWeightForStep`, AND NOT THE SPAWN WEIGHTS SINCE ISSUE #3047.
	 * Until then they were the rarity table's `SpawnWeight`, the same numbers. On 2026-12-02 the Boss rung stopped
	 * being rolled (its spawn weight went to 0, Herald's to 0.06 and Common's to 0.59), and the coordinating session
	 * ruled that the Dungeon Score keeps the upstream mix untouched, so the two are now separate.
	 */
	static int32 DungeonScoreFor(const FCataclysmScoredFloor& Floor);

	/**
	 * The Dungeon Score's weight for one rarity step: `sim/cataclysm_sim/scoring.py`'s `DUNGEON_SCORE_MIX`, which is a
	 * port of the private DungeonSimulator and is not edited here. Common 0.6, Elite 0.2, Legendary 0.15, Herald 0.04,
	 * Boss 0.01, Cataclysm Boss and anything else 0. `tools/tests/test_the_dungeon_score_is_the_simulations.py`
	 * compares the two. Issue #3047.
	 */
	static double DungeonScoreWeightForStep(int32 Step);

	/**
	 * A dungeon standing on the empire map as a scored floor, at its middle floor: the run's difficulty tier, the
	 * dungeon's kind, sub-type, length and ring, and the modifier score it carries (`ModifierScoreCarriedBy`), as
	 * `ACataclysmDungeonGameMode::EnterEmpireDungeon` reads them when it is walked.
	 *
	 * @return false, `Out` unchanged, when there is no run or no such dungeon
	 */
	static bool FloorOfDungeon(const UCataclysmEmpireRun* Run, int32 DungeonId, FCataclysmScoredFloor& Out);

	/** `DungeonScoreFor` of a dungeon on the map, or `INDEX_NONE` when there is no run or no such dungeon. */
	static int32 DungeonScoreOf(const UCataclysmEmpireRun* Run, int32 DungeonId);

	/**
	 * Where a fight is happening, read out of the world's game mode.
	 *
	 * SHAPED LIKE `ACataclysmGameMode::DifficultyTierIn`, and it answers with
	 * the defaults above when there is no world or no Cataclysm game mode. That
	 * matters: an automation test that kills a creature in a bare world still
	 * gets a real score rather than nothing.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Score",
			  meta = (WorldContext = "WorldContext"))
	static FCataclysmScoredFloor FloorIn(const UObject* WorldContext);

	/**
	 * The same, read off a game mode handed over rather than found in a world.
	 *
	 * **SPLIT OUT SO THE READING CAN BE TESTED AT ALL.** `FloorIn` finds its
	 * game mode with `UWorld::GetAuthGameMode`, and a world built by
	 * `UWorld::CreateWorld` has no authority game mode: `UWorld::
	 * AuthorityGameMode` is private and only a game instance sets it, and an
	 * automation world has no game instance. So a game mode spawned into a test
	 * world is never found, and every field this copies -- the floor number, the
	 * length, the kind, the sub-type and the modifier score -- was read by
	 * nothing any test could reach. A `nullptr` here gives the defaults, which
	 * is what `FloorIn` did for a world with no game mode and still does.
	 *
	 * THE DIFFICULTY TIER IS PASSED IN because it does not come from the game
	 * mode's virtuals: `ACataclysmGameMode::DifficultyTierFor` reads a console
	 * variable first and the mode's own setting second.
	 */
	static FCataclysmScoredFloor FloorFor(const ACataclysmGameMode* Mode,
										  int32 DifficultyTier);

	// ---------------------------------------------------------------------
	// THE STRENGTH THE GAME BUILDS A CREATURE WITH. Issue #1569.
	// ---------------------------------------------------------------------
	//
	// The project owner, 2026-09-11: creature health and damage come from the
	// design's enemy score on each floor. Three rulings of 2026-10-30 ease that
	// score before it becomes health and damage, and all three live here and in
	// `UCataclysmEnemyStrength`, never in `ScoreFor` above: `ScoreFor` is also
	// the experience a kill grants, and the rulings weaken creatures, not what
	// they are worth. `enemy_stats.strength_on_floor` in the simulation is the
	// same arithmetic, and `Cataclysm.EnemyStrength.EveryFigureIsTheModels`
	// holds the two equal through `game/Tests/EnemyStrength/ExpectedFigures.csv`.

	/**
	 * Damage is multiplied by this at difficulty tier 1. The owner: "Scale damage
	 * to a target", then "Approve" (issue #1569).
	 *
	 * 0.05 SINCE ISSUE #2749, FROM 0.20. 0.20 was fitted to a level 20 character,
	 * and a character starts at level 1 since issue #2744. The owner ruled on
	 * 2026-11-18 to "re-set tier 1 enemy damage so a character levelling at that
	 * pace survives". 0.05 is the largest step of 0.01 at which the starting
	 * Ravager, levelling as it kills half of each floor's creatures, wins every
	 * floor of every first-surge Outpost dungeon the simulation's seeds 0 to 299
	 * make, against 10 Common Imps, with at least 10% of its health left on the
	 * last floor: a judgement, approved by the coordinating session on
	 * 2026-11-19. `tools/tests/test_the_starting_character_survives_a_pack.py`
	 * is the guard; `docs/DECISIONS.md`, 2026-11-19, has the measurement.
	 *
	 * AN OUTPOST'S SINCE ISSUE #2749'S RING SLICE: the three constants below are the other rings'.
	 */
	static constexpr double DamageScaleAtFirstTier = 0.05;

	/**
	 * DAMAGE AT DIFFICULTY TIER 1 RISES BY THE RING THE DUNGEON WAS ROLLED ON. The project owner, 2026-11-19, chose
	 * "Rise by city ring" over a rise with character level and over leaving it flat: Outpost dungeons stay at 0.05,
	 * Bulwark and Sanctuary dungeons hit harder. Each figure is the coordinating session's ruling of the same day, by the
	 * rule that chose the Outpost's 0.05: the largest step of 0.01 at which every dungeon of that ring the simulation's
	 * tier 1 campaigns clear (seeds 0 to 59 of every policy), walked again from the level the character held when it
	 * entered, is won with at least 10% of its health left on the last floor, against 10 Common Imps. Checked on seeds
	 * 60 to 119. A judgement; `sim/analyse_opening.py` section 5 is the measurement and
	 * `tools/tests/test_the_starting_character_survives_a_pack.py` the guard.
	 *
	 * 0.10, FROM 0.11, SINCE ISSUE #2865 (2026-11-24): the surge rulings of 2026-11-23 and 2026-11-24 brought more waves,
	 * the campaigns reached the inner rings at lower levels, and the same rule, fitted on seeds 0 to 59 and checked on 60
	 * to 119, found 0.10. Ruled by the coordinating session as a consequence of the surge rulings, PROVISIONAL until the
	 * gear drop rarity fix (issue #2853) lands, when the sweep is run again.
	 */
	static constexpr double DamageScaleAtFirstTierOnABulwark = 0.10;

	/** A Sanctuary's, by the same rule. See `DamageScaleAtFirstTierOnABulwark`. 0.12, from 0.13, since issue #2865. */
	static constexpr double DamageScaleAtFirstTierOnASanctuary = 0.12;

	/**
	 * The Pillar's, by the same rule: BELOW THE BULWARK'S, THE ONE EXCEPTION TO "RISES BY RING", ruled by the
	 * coordinating session on 2026-11-19. Only the earned Cataclysm boss dungeon has this ring -- no surge targets the
	 * Pillar, and `UCataclysmSurgeScheduler::MakeCataclysmDungeon` labels the boss dungeon Pillar though it stands on
	 * no city -- and it is reached soonest, at the lowest levels, by the characters that win soonest, 100 to 197 floors
	 * deep. At 0.11 two of the 219 measured clears ended under 10% health.
	 *
	 * 0.07, FROM 0.10, SINCE ISSUE #2865, by the same rule: on seeds 0 to 59 0.10 lost 3 of the 85 clears and 0.08 left
	 * one under 10% health. See `DamageScaleAtFirstTierOnABulwark`.
	 */
	static constexpr double DamageScaleAtFirstTierOnThePillar = 0.07;

	/**
	 * TIER 2'S DAMAGE SCALE, ON EVERY RING, OFF THE LINE SINCE 2026-12-19: 0.0208, from the line's 0.314. The line rose
	 * evenly from 0.20 at tier 1 to 1.00 at tier 8, and tiers 3 to 8 stood on it until 2026-12-21
	 * (`DamageScaleFromThirdTier`). The owner,
	 * after beating tier 1's Cataclysm boss: "clearing the cataclysm boss and moving to the next tier shouldn't result in
	 * them getting wrecked every dungeon." The line's 0.314 lost all 127 of tier 2's opening dungeons in the simulation to
	 * the character that just beat tier 1's arena boss; 0.0208 is the largest scale at which it dies in 0.13 dungeons in
	 * each, the rate it dies at in tier 1's last surge, with the Herald and Legendary cut kept at a half at tier 2. Tiers 3
	 * to 8 stayed on the line then: their fit was measured and not adopted (`docs/DECISIONS.md`, 2026-12-19).
	 *
	 * AN OUTPOST'S SINCE LATER ON 2026-12-19, when tier 2 began to rise by ring as tier 1 does: 0.0157, with tier 1's
	 * ratios to an Outpost on the other three rings, each rounded to three significant figures. The owner, after tier
	 * 2's Cataclysm boss was raised: "same with normal mobs". At the flat 0.0208 a tier 2 Common hit about as hard at the
	 * tier's end as at its start; tier 1's rises about twice over, mostly from its ring figures. 0.0157 keeps tier 2's
	 * opening at 0.126 deaths per dungeon. This reverses for tier 2 the coordinating session's ruling of 2026-11-19 that
	 * tiers 2 to 8 are the same on every ring (`docs/DECISIONS.md`, 2026-12-19).
	 *
	 * 11.7 TIMES THAT ON EVERY RING SINCE 2026-12-20: 0.1842 on an Outpost, from 0.0157. The project owner chose it from
	 * the coordinating session's options, verbatim: "Flat 11.7x now". The figures are the owner-character fit's row at
	 * 1,497 damage per second, the owner's own character measured after their tier 2 play: one Horde sample, its
	 * defences assumed to be its dropped gear's and its energy shield estimated. The ring ratios are kept. A character
	 * entering tier 2 at level 18 may find it hard, and the owner chose it knowing that (`docs/DECISIONS.md`,
	 * 2026-12-20).
	 *
	 * The simulation's `enemy_stats.DAMAGE_SCALE_AT_SECOND_TIER_BY_RING`; `tools/tests/test_the_second_tier_curve.py`
	 * holds the four equal.
	 */
	static constexpr double DamageScaleAtSecondTierOnAnOutpost = 0.1842;

	/** A Bulwark's at tier 2: about an Outpost's times two, tier 1's ratio (0.0314 until 2026-12-20). See
	 *  `DamageScaleAtSecondTierOnAnOutpost`. */
	static constexpr double DamageScaleAtSecondTierOnABulwark = 0.368;

	/** A Sanctuary's at tier 2: about an Outpost's times 2.4 (0.0377 until 2026-12-20). See
	 *  `DamageScaleAtSecondTierOnAnOutpost`. */
	static constexpr double DamageScaleAtSecondTierOnASanctuary = 0.442;

	/** The Pillar's at tier 2: about an Outpost's times 1.4, below a Bulwark's as tier 1's is (0.0220 until 2026-12-20).
	 *  See `DamageScaleAtSecondTierOnAnOutpost`. */
	static constexpr double DamageScaleAtSecondTierOnThePillar = 0.258;

	/**
	 * TIERS 3 TO 8'S DAMAGE SCALE BY RING, RE-FITTED FROM THE OWNER'S PLAY SINCE 2026-12-30: rows Outpost, Bulwark,
	 * Sanctuary and Pillar, columns tiers 3 to 8. The figures of 2026-12-21 below, times 2.0 at tier 3 and 2.8 at tiers
	 * 4 to 8. The project owner, 2026-12-27: "Definitely need to fix the difficulty in tiers 3+. It feels like i'm just breezing
	 * through 3 and 4." The owner's logs: enemies dealt 26% and 14% of the character's pool a minute in tiers 3 and 4,
	 * against 48% in the good part of tier 2. Tiers 5 to 8 carry tier 4's step, a judgement: nobody has played them.
	 *
	 * THE FIGURES OF 2026-12-21, when the tiers were scaled from tier 2. The project owner, after playing tier 2: "the t2
	 * difficulty felt good. Probably good to scale it through the rest of the tiers". The owner's character grew x1.47
	 * in health and about x1.35 in damage a blow from tier 1's boss win to tier 2's middle floors, read from the
	 * owner's logs; that growth is carried to every later tier, a judgement, because nobody had played past tier 2. Against it each tier's Common hits x1.05 and has
	 * x1.10 the health of the tier before's (the coordinating session's rulings of 2026-12-21). Each Outpost figure is
	 * the scale at which the median Common's hit, over twelve floor positions in dungeons of 12, 25, 38 and 50 floors,
	 * is tier 2's Outpost hit times 1.5435 for each tier past 2; the other rings are tier 1's ratios to it, x2.0, x2.4
	 * and x1.4. NOT MONOTONIC, deliberately: the design's score grows unevenly between tiers, and the hit built from it
	 * rises every tier. The line from 0.429 at tier 3 to 1.00 at tier 8, on every ring, until then: it made tier 3's
	 * Common hit 5.9 times tier 2's. Each tier is to be re-fitted from the owner's play when the owner reaches it.
	 *
	 * The simulation's `enemy_stats.DAMAGE_SCALE_FROM_THIRD_TIER_BY_RING`; `tools/tests/test_tiers_scaled_from_tier_2.py`
	 * holds the two equal. `docs/DECISIONS.md`, 2026-12-30 and 2026-12-21.
	 */
	static constexpr double DamageScaleFromThirdTier[4][6] = {
		{ 0.2242, 0.2657, 0.2372, 0.2108, 0.2344, 0.2624 },
		{ 0.4484, 0.5314, 0.4743, 0.4217, 0.4687, 0.5247 },
		{ 0.5381, 0.6377, 0.5692, 0.5060, 0.5625, 0.6297 },
		{ 0.3139, 0.3720, 0.3320, 0.2952, 0.3281, 0.3673 },
	};

	/**
	 * WHAT A BUILT CREATURE'S HEALTH IS MULTIPLIED BY AT EACH DIFFICULTY TIER, tier 1 first: one at tiers 1 and 2, then
	 * the median Common's health at tier 2 times 1.485 for each tier past 2, by the same rulings as
	 * `DamageScaleFromThirdTier`, times 2.0 at tier 3 and 2.5 at tiers 4 to 8 since 2026-12-30, from the owner's play: the
	 * first blow killed 85% of tier 3's Commons, against 57% in the good part of tier 2. Tiers 3 to 8 were 0.7266, 0.6878,
	 * 0.7194, 0.7391, 0.8519 and 1.0121 from 2026-12-21. Energy shield follows, as a share of health.
	 *
	 * A TABLE OF ITS OWN AND NOT `HealthFactorByTier`, because the simulation's copy of that factor also builds the
	 * design's creature that every affix value is fitted to: moving it would move the player's damage with the
	 * creature's health. This multiplies the creature the game builds alone, as `DamageScale` does for damage.
	 *
	 * The simulation's `enemy_stats.HEALTH_SCALE_BY_TIER`, applied in its `strength_on_floor`;
	 * `tools/tests/test_tiers_scaled_from_tier_2.py` holds the two equal. Read by `StartingFiguresFor`.
	 */
	static constexpr double HealthScaleByTier[8] = { 1.0, 1.0, 1.453, 1.720, 1.799, 1.848, 2.130, 2.530 };

	/** The table's figure at this tier, held to tiers 1 to 8. */
	static double HealthScale(int32 Tier);

	/**
	 * WHAT EVERY CREATURE'S HEALTH AND DAMAGE ARE MULTIPLIED BY AT EACH DIFFICULTY TIER, tier 1 first, since issue
	 * #2884: the enemy rebalance that ships with the whole-number affix ranges of issue #2883.
	 *
	 * Health by the reference character's damage per hit under the new affixes over the old, so an average Common
	 * takes as many hits as before; damage by its effective health under the new affixes over the old, so every
	 * creature takes as many hits to kill it as before. Fitted to the re-fit with its 13 freed suffix slots empty, by
	 * the project owner's ruling on issue #2884, 2026-11-24: "A middle build (Recommended)". Tier 1 is 1.00 in both:
	 * it is fitted to the starting character, which carries no affixes, so the ring scales above stand.
	 *
	 * The simulation's `enemy_stats.HEALTH_FACTOR_BY_TIER` and `DAMAGE_FACTOR_BY_TIER`, applied in its `stats_for`;
	 * `tools/tests/test_enemy_rebalance_port.py` holds the two equal. Read by `StartingFiguresFor` alone, which is
	 * where the game builds every creature's health and damage from a score.
	 *
	 * TIER 2'S STAYS 1.16 AFTER 2026-12-19: no raise above it kept the deaths per dungeon behind
	 * tier 2's damage scale at 0.13.
	 */
	static constexpr double HealthFactorByTier[8] = { 1.00, 1.16, 1.28, 1.29, 1.31, 1.42, 1.42, 1.44 };
	static constexpr double DamageFactorByTier[8] = { 1.00, 1.84, 2.52, 2.95, 3.65, 4.75, 5.12, 5.73 };

	/**
	 * THE CATACLYSM BOSS RUNG'S DAMAGE CUT, tier 1 first: 1.00, then 0.82 at tier 2 rising by 0.03 a tier to 1.00 at tier 8.
	 * The project owner, 2026-12-12, chose "No cap, readable attacks" after the Death boss and the Warlord each killed their
	 * tier 2 character from full health; the option cut the Cataclysm boss's plain hit by x0.82 at tier 2. A PROTOTYPE FIGURE,
	 * fitted to one character's inferred landing share: the owner's level 24 character let about 34.5% of a blow through, so a
	 * plain Cataclysm Boss hit landed about 61% of its 3,164 health and energy shield, and 0.82 brings that to about half. The
	 * straight line to 1.00 at tier 8 is a judgement: no character was measured at tiers 3 to 7, and at tier 8 the reference
	 * character already takes 49% of its health from that hit, which the design's table of hits to kill was fitted to. Only
	 * the Cataclysm Boss rung, step 5: the Boss rung's plain hit already landed about 40%. `docs/DECISIONS.md`, 2026-12-12.
	 *
	 * The simulation's `enemy_stats.CATACLYSM_BOSS_DAMAGE_CUT_BY_TIER`, applied in its `strength_on_floor`;
	 * `tools/tests/test_the_cataclysm_boss_damage_cut.py` holds the two equal. Read by `StartingFiguresFor` alone.
	 */
	static constexpr double CataclysmBossDamageCutByTier[8] = { 1.00, 0.82, 0.85, 0.88, 0.91, 0.94, 0.97, 1.00 };

	/** The Cataclysm Boss rung's step, the only rung `CataclysmBossDamageCut` reads. */
	static constexpr int32 CataclysmBossRarityStep = 5;

	/** The table's figure at this tier, held to tiers 1 to 8, for the Cataclysm Boss rung; 1.0 for every other rung. */
	static double CataclysmBossDamageCut(int32 Tier, int32 RarityStep);

	/**
	 * THE BOSS RUNG'S DAMAGE CUT, tier 1 first, since 2026-12-30: nothing at tiers 1 and 2, 0.50 at tier 3 and 0.36 at
	 * tiers 4 to 8. It takes back what that day's re-fit put on `DamageScaleFromThirdTier`, 1 / 2.0 and 1 / 2.8, so a
	 * floor's own Boss gets the re-fit's health and strikes as it did: in the owner's logs one of its critical blows
	 * already took 35% of the owner's pool in tier 3.
	 *
	 * NOT READ IN A CATACLYSM BOSS DUNGEON, where the bosses of every arena but the last stand at the Boss rung: their
	 * blows are sized by the arena's own multiples (`ACataclysmDungeonGameMode::CataclysmArenaBossDamageMultiplierByTier`).
	 *
	 * The simulation's `enemy_stats.BOSS_DAMAGE_CUT_BY_TIER`, applied in its `strength_on_floor`;
	 * `tools/tests/test_the_boss_damage_cut.py` holds the two equal. Read by `StartingFiguresFor` alone.
	 * `docs/DECISIONS.md`, 2026-12-30.
	 */
	static constexpr double BossDamageCutByTier[8] = { 1.00, 1.00, 0.50, 0.36, 0.36, 0.36, 0.36, 0.36 };

	/** The Boss rung's step, the only rung `BossDamageCut` reads. */
	static constexpr int32 BossRarityStep = 4;

	/** The table's figure at this tier, held to tiers 1 to 8, for the Boss rung outside a Cataclysm boss dungeon; 1.0 for
	 *  every other creature. */
	static double BossDamageCut(int32 Tier, int32 RarityStep, ECataclysmDungeonType DungeonType);

	/**
	 * THE HERALD AND LEGENDARY CUT, tier 1 first: half at every tier since 2026-12-21, when tiers 3 to 8 were scaled from
	 * tier 2 (`DamageScaleFromThirdTier`) and the coordinating session ruled the half held through tier 8; nothing from
	 * tier 3 until then, which would have doubled those two rarities at tier 3 alone. Tier 2's half since
	 * 2026-12-19, ruled by the coordinating session with tier 2's damage scale; nothing at tier 2 until then. It multiplies a Legendary or
	 * Herald enemy's maximum health and its attack damage, and its energy shield through the health it is a share of.
	 * The project owner, 2026-12-16, chose "Halve Herald/Legendary (Recommended)" from four options, after the
	 * simulation's floor sequence found a Herald group the cause of about nine deaths in ten at tier 1. Spawn weights,
	 * drops, experience and armour are not moved, and neither is the rung's body size. `docs/DECISIONS.md`, 2026-12-16.
	 *
	 * READ WHERE THE RUNG'S RATIO IS APPLIED AND NOT IN `StartingFiguresFor`, unlike the Cataclysm Boss cut above: a
	 * creature raised to rung 2 or 3 after it was built (a Demon Prince, a Plague Lord) is a Herald under its bar like
	 * any other, and the coordinator ruled on 2026-12-16, for the owner's rule that players should not have to find
	 * exceptions by testing, that it is halved too. `ACataclysmEnemyCharacter::RarityScaling` reads it; a creature on
	 * the players' side does not take it.
	 *
	 * The simulation's `enemy_stats.HERALD_AND_LEGENDARY_CUT_BY_TIER`, applied in its `strength_on_floor`;
	 * `tools/tests/test_the_herald_and_legendary_cut.py` holds the two equal.
	 */
	static constexpr double HeraldAndLegendaryCutByTier[8] = { 0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50 };

	/** The rungs `HeraldAndLegendaryCut` reads: Legendary, step 2, and Herald, step 3. */
	static constexpr int32 HeraldAndLegendaryCutLowestStep = 2;
	static constexpr int32 HeraldAndLegendaryCutHighestStep = 3;

	/** The table's figure at this tier, held to tiers 1 to 8, for a Legendary or Herald; 1.0 for every other rung. */
	static double HeraldAndLegendaryCut(int32 Tier, int32 RarityStep);

	/** Issue #2884's health factor at this tier, held to tiers 1 to 8. */
	static double HealthFactor(int32 Tier);

	/** Issue #2884's damage factor at this tier, held to tiers 1 to 8. */
	static double DamageFactor(int32 Tier);

	/** The minimum strength is what the same creature scores on floor 1 of a
	 *  dungeon this many floors deep, of the same kind, after the relief. */
	static constexpr int32 MinimumStrengthReferenceFloors = 12;

	/** The tier widths taken off every score on the strength path at this tier:
	 *  the three `ContentRelief` constants above, 0 below their first tier. */
	static double ContentRelief(int32 Tier);

	/**
	 * What a creature's damage is multiplied by at this tier on a dungeon rolled on this ring: at tier 1 the ring's own
	 * figure (`FirstTierDamageScaleOn`), at tier 2 the ring's own figure (`SecondTierDamageScaleOn`), and at tiers 3 to
	 * 8 the ring's row of `DamageScaleFromThirdTier`.
	 *
	 * EVERY TIER RISES BY RING SINCE 2026-12-21. The coordinating session ruled on 2026-11-19 that tiers 2 to 8 were the
	 * same on every ring, reversed that for tier 2 on 2026-12-19 after the owner's "same with normal mobs", and for tiers
	 * 3 to 8 on 2026-12-21, when they were scaled from tier 2 with tier 1's ring ratios.
	 */
	static double DamageScale(int32 Tier, ECataclysmCityTier Ring = ECataclysmCityTier::Outpost);

	/** Tier 1's damage scale on a dungeon rolled on this ring: 0.05 on an Outpost, 0.11 on a Bulwark, 0.13 on a
	 *  Sanctuary, 0.10 on the Pillar. */
	static double FirstTierDamageScaleOn(ECataclysmCityTier Ring);

	/** Tier 2's damage scale on a dungeon rolled on this ring: 0.1842 on an Outpost, 0.368 on a Bulwark, 0.442 on a
	 *  Sanctuary, 0.258 on the Pillar, since 2026-12-20. */
	static double SecondTierDamageScaleOn(ECataclysmCityTier Ring);

	/**
	 * The score a creature on this floor is BUILT from: `ScoreFor` less the
	 * tier relief, never below the same creature on floor 1 of a
	 * `MinimumStrengthReferenceFloors`-floor dungeon of the same kind (which
	 * without it scores nothing on the first floors of a deep dungeon), and
	 * never below zero.
	 */
	static double StrengthScoreFor(const FCataclysmScoredFloor& Floor, int32 RarityStep);
};
