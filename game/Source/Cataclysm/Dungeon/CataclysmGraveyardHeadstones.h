// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

/** Where one of the graveyard's headstones stands in the fight. Saved as its number. */
enum class ECataclysmHeadstoneState : uint8
{
	/** Not yet drawn: it cannot be hurt and is nobody's target. */
	Inactive = 0,
	/** Drawn: it can be hurt and holds 4% of the boss's maximum health. */
	Active = 1,
	/** Destroyed after it was active. Never active again. */
	Broken = 2,
};

/**
 * THE DEATH ARENA'S 24 HEADSTONES, AS A RULE WITH NO WORLD: where they stand, how many become active as the boss's
 * health falls, and which one each activation takes. `docs/Proposal_Death_Cataclysm_Boss.md`, "Where the 24 headstones
 * stand", "The phases" and "Which headstone is chosen". The dungeon game mode places them and calls `ActivateDue`.
 *
 * THE FIGURES ARE THE PROPOSAL'S. Sixteen and a random order are the owner's rulings of 2026-12-09 ("16 is great
 * actually"; random "so players can't memorize the order"). The two limits on the draw are the proposal's judgement,
 * kept for fairness, and accepted with the slice-2 plan by the coordinating session on 2026-12-10.
 */
struct CATACLYSM_API FCataclysmGraveyardHeadstones
{
	/** How many stand in the yard. */
	static constexpr int32 Count = 24;

	/** How many become active in a whole fight: the owner's 16. */
	static constexpr int32 MostActive = 16;

	/**
	 * THE HORDE'S EXTRA HEADSTONES, `docs/Proposal_Death_Cataclysm_Boss.md`, "What contributions raise": for every four
	 * Horde, "one more headstone active when the fight begins, drawn as the others are". `Extra` is the boss's
	 * `ContributedCreaturesPerCall`. They add to the schedule's first step and to the fight's whole count, and are HELD
	 * TO `MostExtraAtTheStart`, the outer headstones the schedule leaves (the coordinating session's ruling A,
	 * 2026-12-11).
	 */
	static int32 ExtraAtTheStart(int32 Extra);

	/**
	 * THE MOST EXTRA HEADSTONES THE YARD CAN DRAW, 6: its headstones outside the Harvest's reach (20 of 24) less those the
	 * schedule's own outer draws take (14 of its 16; the first draw of each phase change takes an inner one). An extra is
	 * drawn as the others are, from outside the Harvest's reach, so a 7th would find none left and activate nothing. The
	 * inner four stay for the phase changes. WORKED OUT FROM `Places` AND `Schedule`, so moving a headstone or a step
	 * moves it. This replaces a cap of `Count - MostActive`, 8, which counted the inner four: the contributions branch's
	 * first test window found that ten steps drew 22 and not 24.
	 */
	static int32 MostExtraAtTheStart();

	/** How many become active in a whole fight with `Extra` more at the start: `MostActive` and `ExtraAtTheStart`. */
	static int32 MostActiveWith(int32 Extra);

	/**
	 * An active headstone's health, as a share of the boss's maximum health. 10% SINCE 2026-12-11, from 4%: the owner
	 * asked for "some more" health and delegated the figure, and the coordinating session ruled 10%. A Herald Risen holds
	 * 3.17% of the boss (`FCataclysmGraveRisen::Rung`), so a headstone holds 3.2 times one, inside the 3 to 17 times that
	 * Diablo II's sarcophagus holds against its mummies (`docs/Proposal_Death_Cataclysm_Boss.md`).
	 */
	static constexpr float HealthShareOfTheBoss = 0.10f;

	/** How far the Harvest reaches from the bier. The four headstones nearer than this are drawn only at a phase change. */
	static constexpr float HarvestReachCm = 1000.0f;

	/** Limit 2: a headstone this far from an active one in its row or its column is left out while another remains. */
	static constexpr float NeighbourCm = 600.0f;

	/**
	 * Each headstone's place in centimetres from the bier: X along the yard's long axis (plus is the mausoleum, minus
	 * the gate), Y across it. Every pairing of X at 300, 900 and 1500 either way with Y at 600 and 1200 either way.
	 */
	static const TArray<FVector2D>& Places();

	/** Whether this headstone stands inside the Harvest's reach: the four at 3 m along and 6 m across. */
	static bool IsInsideTheHarvest(int32 Index);

	/** One step of the schedule: at or below this share of its maximum health, this many more become active. */
	struct FStep
	{
		float HealthShare = 1.0f;
		int32 Activations = 0;
		/** A phase change, at 70% and 35%: exactly one of its activations is one of the four inside the Harvest. */
		bool bPhaseChange = false;
	};

	/** The schedule, highest share first. Its activations add to `MostActive`. */
	static const TArray<FStep>& Schedule();

	/**
	 * How many activations are due in all when the boss has this share of its maximum health left, with `Extra` more at
	 * the start (`ExtraAtTheStart`).
	 */
	static int32 ActivationsDueAt(float HealthShare, int32 Extra = 0);

	/**
	 * Whether activation number `Activation` (0 for the fight's first) is the one at a phase change that takes one of the
	 * four inside the Harvest. It is the first activation of its step. `Extra` more at the start move every later
	 * activation's number on by as many.
	 */
	static bool IsAnInnerDraw(int32 Activation, int32 Extra = 0);

	/**
	 * Whether activation number `Activation` (0 for the fight's first) is one of the fight's first two, active from the
	 * start: the schedule's step at full health. Those open at once, with no soul ember and no mark (row 11's slice; the
	 * coordinating session's ruling D1, 2026-12-10). With `Extra` more at the start, they are as many more.
	 */
	static bool IsAStartingActivation(int32 Activation, int32 Extra = 0);

	/**
	 * Draws the headstone for activation number `Activation`, from those inactive, or `INDEX_NONE` when none is left.
	 *
	 * LIMIT 1: an inner draw takes one of the four inside the Harvest; every other draw takes one of the 20 outside it.
	 * LIMIT 2: it leaves out a headstone `NeighbourCm` from an active one in its row or its column, while another choice
	 * is left; when none is, it draws from all it may take.
	 */
	static int32 Draw(
		FRandomStream& Stream, const TArray<ECataclysmHeadstoneState>& States, int32 Activation, int32 Extra = 0);

	/** Whether this headstone stands `NeighbourCm` from an active one in its row or its column. */
	static bool IsBesideAnActiveOne(int32 Index, const TArray<ECataclysmHeadstoneState>& States);

	/**
	 * Makes every activation due at this share of health that is not yet made, one after another, so limit 2 applies
	 * between headstones made active at the same moment. Writes each into `States`, adds to `Made`, and returns the
	 * headstones made active, in order.
	 */
	static TArray<int32> ActivateDue(FRandomStream& Stream, TArray<ECataclysmHeadstoneState>& States, int32& Made,
		float HealthShare, int32 Extra = 0);
};

/**
 * THE RISEN, AS A RULE WITH NO WORLD: when each active headstone raises one, how many may stand, and what each is worth.
 * `docs/Proposal_Death_Cataclysm_Boss.md`, the Risen's row of the attack table: "Each active headstone raises one every
 * 8 s, the first 4 s after it becomes active. At most 12 stand at once; while 12 stand, no headstone raises one." Slice 2b
 * of the Death boss; the coordinating session accepted the plan on 2026-12-10. The dungeon game mode spawns them.
 *
 * THE FIGURES ARE THE PROPOSAL'S, set in code as the coordinating session ruled (no workbook row). TWO ARE JUDGEMENTS,
 * labelled where they stand: a clock that comes due while 12 stand waits and raises when one of them dies; and the grave
 * a Risen climbs from lies `GraveFromTheHeadstoneCm` from its headstone towards the bier.
 */
struct CATACLYSM_API FCataclysmGraveRisen
{
	/** Seconds from a headstone becoming active to its first Risen. */
	static constexpr float FirstRaiseSeconds = 4.0f;
	/** Seconds between an active headstone's Risen after its first. */
	static constexpr float RaiseEverySeconds = 8.0f;
	/** ...and from ability level 3, the proposal's level table: "An active headstone raises a Risen every 6 seconds". */
	static constexpr float RaiseEverySecondsAtLevelThree = 6.0f;
	/** The most Risen that stand at once. */
	static constexpr int32 MostStanding = 12;
	/**
	 * A Risen's rung on the rarity ladder: 3, Herald, the rung under Boss (`game/Data/EnemyRarities.csv`). The owner,
	 * 2026-12-11: the headstones "should spawn herald level enemies"; the coordinating session ruled the full rung, every
	 * multiplier. Common, 0, before then. The rung multiplies the two shares below as it does any creature's figures:
	 * health by 6.33 (3.165813 / 0.5) and the hit by 2.74 (1.7836 / 0.65), so a Risen holds 3.17% of the boss's maximum
	 * health and hits for about 55% of its ordinary hit (110% until 2026-12-12). It is also 1.728 times the size.
	 */
	static constexpr int32 Rung = 3;
	/** A Risen's health at Common, as a share of the boss's maximum health when it is raised. `Rung` multiplies it. */
	static constexpr float HealthShareOfTheBoss = 0.005f;
	/**
	 * A Risen's hit at Common, as a share of the boss's attack damage when it is raised. `Rung` multiplies it. 0.40 until
	 * the owner, 2026-12-12, after the Death boss fight was compared with the Psyker's: "Halve the Risen's hit".
	 */
	static constexpr float HitShareOfTheBoss = 0.20f;
	/** Seconds between a Risen's strikes. */
	static constexpr float SecondsBetweenStrikes = 1.5f;
	/** A Risen's walking speed, 4 m a second. */
	static constexpr float WalkCmPerSecond = 400.0f;
	/** A JUDGEMENT: how far from its headstone, towards the bier, the grave a Risen climbs from lies. */
	static constexpr float GraveFromTheHeadstoneCm = 250.0f;
	/** A headstone's clock when it is not counting: inactive, broken, or active and not yet started. */
	static constexpr float NotCounting = -1.0f;

	/** Where headstone `Index`'s grave lies, in centimetres from the bier, as `FCataclysmGraveyardHeadstones::Places`. */
	static FVector2D GravePlace(int32 Index);

	/** The seconds between Risen at the boss's ability level `Level`. */
	static float RaiseEverySecondsAt(int32 Level);

	/**
	 * The most that stand at once with `Extra` Horde steps, the boss's `ContributedCreaturesPerCall`: the proposal's
	 * "and one more Risen in the cap". Unheld, as the creatures per call are.
	 */
	static int32 MostStandingWith(int32 Extra);

	/**
	 * Steps every headstone's clock by `Seconds` and returns the headstones that raise a Risen now, in order.
	 *
	 * `Clocks` holds the seconds to each headstone's next Risen, one per headstone, `NotCounting` where none is due. A
	 * headstone not active is set to `NotCounting`. An active one found `NotCounting` has just become active: its clock is
	 * set to `FirstRaiseSeconds` and not stepped this time. A clock that reaches 0 raises one while fewer than
	 * `MostHere` stand, counting those this step raises, and starts again at `EverySeconds`; while `MostHere` stand it
	 * waits at 0 (THE JUDGEMENT) and raises on the first step after one of them dies. `EverySeconds` and `MostHere` are
	 * the boss's (`RaiseEverySecondsAt`, `MostStandingWith`); with none given they are the level-0 figures.
	 */
	static TArray<int32> StepClocks(TArray<float>& Clocks, const TArray<ECataclysmHeadstoneState>& States, float Seconds,
		int32 Standing, float EverySeconds = RaiseEverySeconds, int32 MostHere = MostStanding);
};

/**
 * THE OPEN GRAVE AT EACH ACTIVE HEADSTONE, AND THE RISEN'S GLOW AND CLIMB: "The graves" row of the room table and rows 10
 * and 11 of the attack table in `docs/Proposal_Death_Cataclysm_Boss.md`. Slice 3c of the Death boss; the coordinating
 * session ruled its judgements G1 to G11 on 2026-12-10. The dungeon game mode opens and closes the graves and steps the
 * glows (`ACataclysmDungeonGameMode::StepTheHeadstones`); a Risen steps its own climb.
 *
 * A grave is a round patch 3 m in radius at `FCataclysmGraveRisen::GravePlace`, open while its headstone is active. It
 * deals 40% of the boss's hit each second to the player's side standing in it, as damage over time with no on-hit
 * effects (G3, G4). When a headstone's clock comes due its grave glows for 1 s (a 1 m marker circle, G2), and then a Risen
 * climbs out over 1.5 s, taking no hostile action and open to blows (G5, G6).
 */
struct CATACLYSM_API FCataclysmOpenGrave
{
	/** A grave's radius. */
	static constexpr float RadiusCm = 300.0f;
	/** What a grave deals each second, as a share of one ordinary hit of the boss when it opens: its weapon damage (G3). */
	static constexpr float HitShareOfTheBossPerSecond = 0.40f;
	/** Seconds a grave glows before its Risen climbs out. */
	static constexpr float GlowSeconds = 1.0f;
	/**
	 * ROW 11, "Becoming active: a soul ember flies from the Gatekeeper to it over 1.5 s while its grave is marked", and
	 * "its grave is marked for 1.5 seconds before it opens": the seconds from an ordinary activation to its grave opening,
	 * which is also its soul ember's flight. Not the fight's first two, which are active from the start, and not a phase
	 * change's, whose graves open as its channel ends.
	 */
	static constexpr float BecomingActiveSeconds = 1.5f;
	/** A JUDGEMENT (G2): the glow's marker circle, 1 m in radius at the grave's centre. */
	static constexpr float GlowRadiusCm = 100.0f;
	/** Seconds a Risen takes to climb out. */
	static constexpr float ClimbSeconds = 1.5f;
	/** A JUDGEMENT (G6): how far below its standing height a Risen starts its climb. */
	static constexpr float ClimbDepthCm = 180.0f;
	/** The proposal's way in from the gate: at least this wide on the centre line, read as a gap's width (G1). */
	static constexpr float WayInCm = 300.0f;
	/** ...from the gate to within this distance of the bier. */
	static constexpr float WayInEndsShortOfTheBierCm = 500.0f;

	/**
	 * The narrowest gap the graves in `Graves` (centres, in centimetres from the bier as `FCataclysmGraveRisen::GravePlace`)
	 * leave on the yard's centre line (Y = 0), from the gate's end (-X) to `WayInEndsShortOfTheBierCm` from the bier,
	 * with every one of them open at once, the worst of every draw. Measured every 5 cm along the line. The gap at a
	 * point is the distance between the nearest grave edges either side of the line; a line no grave reaches is the
	 * yard's width, given as `TNumericLimits<float>::Max()`.
	 */
	static float NarrowestWayInCm(const TArray<FVector2D>& Graves);

	/** Every headstone's grave, in the order of `FCataclysmGraveyardHeadstones::Places`. */
	static TArray<FVector2D> EveryGrave();

	/** A climb's height below standing, `Seconds` into it: `ClimbDepthCm` at nought, falling evenly to nought. */
	static float ClimbDepthAt(float Seconds);
};

/**
 * THE DEATH ARENA'S BOSS'S SOULS AND ITS HARVEST: the figures of rows 4 and 7 of `docs/Proposal_Death_Cataclysm_Boss.md`'s
 * attack table, and the arithmetic that needs no world. Slice 3a of the Death boss. `ACataclysmGraveGatekeeperCharacter`
 * holds the Souls and casts the Harvest.
 */
struct CATACLYSM_API FCataclysmGraveHarvest
{
	/** The Souls it holds when the fight begins. */
	static constexpr int32 StartingSouls = 2;
	/** The most Souls it holds. */
	static constexpr int32 MostSouls = 4;
	/** ...and from ability level 2, the proposal's level table: "It holds at most five Souls: 75% less with five". */
	static constexpr int32 MostSoulsAtLevelTwo = 5;
	/** The "less damage taken" each Soul gives: 15%, so 30% with two and 60% with four. */
	static constexpr float LessDamageTakenPerSoul = 0.15f;
	static_assert(LessDamageTakenPerSoul * MostSouls < 1.0f, "Never fully immune: four Souls must leave some damage.");
	static_assert(LessDamageTakenPerSoul * MostSoulsAtLevelTwo < 1.0f,
		"Never fully immune: five Souls must leave some damage.");

	/** Seconds from one Harvest's start to the next's; the first comes this long into the fight. */
	static constexpr float IntervalSeconds = 22.0f;
	/**
	 * ...and from ability level 4, the proposal's level table: "The Harvest comes every 18 seconds". The first is also 18 s
	 * into the fight (the coordinating session's ruling, 2026-12-11).
	 */
	static constexpr float IntervalSecondsAtLevelFour = 18.0f;
	/** The most Souls it holds at the boss's ability level `Level`. */
	static int32 MostSoulsAt(int32 Level);
	/** The seconds between Harvests at the boss's ability level `Level`. */
	static float IntervalSecondsAt(int32 Level);
	/** A JUDGEMENT: the seconds it takes to move to the bier, in a straight line over the headstones, Travel_Mode_Start's. */
	static constexpr float TravelSeconds = 1.2f;
	/** The wind-up at the bier, with the reach marked: the pull, the draw, and no Risen raised. */
	static constexpr float WindUpSeconds = 3.1f;
	/** The blow's reach from the bier, 10 m. */
	static constexpr float ReachCm = 1000.0f;
	/** The blow, as a share of one ordinary hit. */
	static constexpr float DamagePercent = 1200.0f;
	/** How fast the wind-up pulls the player towards the bier, 3.5 m a second. */
	static constexpr float PullCmPerSecond = 350.0f;
	/** How fast the wind-up draws every Risen to the bier, 8 m a second. */
	static constexpr float DrawCmPerSecond = 800.0f;
	/** How many Risen the blow must kill for each Soul it gains. */
	static constexpr int32 RisenPerSoul = 4;
	/** The seconds it stands without attacking after a blow that struck no player and killed fewer than four Risen. */
	static constexpr float StandSeconds = 2.5f;

	// ITS CLIPS, measured from the pack on 2026-12-11 with `tools/measure_sevarog_clips.py`. The blow never moves; its
	// clip starts early enough that the hammer comes down on it, by the rule Dread Cleave's clip follows.

	/** `Travel_Mode_Start`, played at its made speed for the hover to the bier. */
	static constexpr float TravelClipSeconds = 1.2f;
	/** `Ultimate_Targeting_Loop`, held through the wind-up: played again each time it ends, until the swing starts. */
	static constexpr float WindUpLoopClipSeconds = 2.2333f;
	/**
	 * `Ultimate_Swing_120fps`, the blow's clip: 2.633 s long, striking about 0.801 s in (the three rules 0.8229, 0.8119
	 * and 0.7681 s, all within 0.1317 s; the coordinating session ruled 0.801 on 2026-12-11).
	 */
	static constexpr float SwingClipSeconds = 2.6333f;
	static constexpr float SwingClipStrikeSeconds = 0.801f;
	/** When the swing's clip starts, in seconds from the Harvest's start: the blow's second less the strike's. */
	static constexpr float SwingStartsAtSeconds = TravelSeconds + WindUpSeconds - SwingClipStrikeSeconds;

	static_assert(TravelClipSeconds <= TravelSeconds,
		"Travel_Mode_Start at its made speed must end within the hover to the bier.");
	static_assert(SwingClipStrikeSeconds < SwingClipSeconds && SwingClipStrikeSeconds < WindUpSeconds,
		"The swing must strike inside itself, and start inside the wind-up, so it plays at its made speed.");

	/** The share of a blow its Souls let through: 1 - 0.15 x Souls, with Souls held to 0 to `Most`. */
	static float DamageTakenShare(int32 Souls, int32 Most = MostSouls);

	/**
	 * Its Souls after a blow: one more for every `RisenPerSoul` Risen killed; one fewer when the blow struck no player and
	 * killed fewer than `RisenPerSoul`; held to 0 to `Most`, the boss's (`MostSoulsAt`).
	 */
	static int32 SoulsAfterTheBlow(int32 Souls, int32 RisenKilled, bool bStruckThePlayer, int32 Most = MostSouls);

	/** Whether that blow missed: it struck no player and killed fewer than `RisenPerSoul` Risen. It then stands. */
	static bool MissedWith(int32 RisenKilled, bool bStruckThePlayer);

	/**
	 * `From` moved towards `Centre` across the ground by `CmPerSecond` x `Seconds`, never past it; its height is kept.
	 */
	static FVector MovedTowards(const FVector& From, const FVector& Centre, float CmPerSecond, float Seconds);
};

/**
 * THE DEATH BOSS'S SOUL SHARDS, WITH NO WORLD: the figures of the proposal's row 5 and where a shard lands. Slice 3b,
 * accepted by the coordinating session on 2026-12-10. The shard itself is `ACataclysmSoulShard`; the boss knocks one
 * out of the player for each of its own direct blows that lands on the player.
 */
struct CATACLYSM_API FCataclysmSoulShard
{
	/** How far from the player it lands, towards the bier. */
	static constexpr float OutCm = 600.0f;
	/** How long its arc from the player to where it lands takes. */
	static constexpr float ArcSeconds = 0.4f;
	/** How high its arc rises above the line between the two, at its middle. A judgement: the proposal gives no height. */
	static constexpr float ArcPeakCm = 150.0f;
	/** How long it lies before it flies to the boss. */
	static constexpr float LieSeconds = 3.0f;
	/** How fast it flies to the boss. */
	static constexpr float FlyCmPerSecond = 1000.0f;
	/** How near along the floor the player must come to take it back, lying or flying. */
	static constexpr float ReachCm = 150.0f;
	/** How near the boss it must come to become a Soul: the Harvested Soul's arrival distance. */
	static constexpr float ArrivalCm = 50.0f;
	/** How wide its orb is drawn. */
	static constexpr float OrbCm = 50.0f;
	/** How much room it keeps from a headstone's edge: the orb's own half width, so it does not lie in the stone. */
	static constexpr float HeadstoneClearanceCm = OrbCm * 0.5f;

	/** The turns away from straight towards the bier it tries, in order, when that place is blocked. */
	static constexpr float TurnsDegrees[] = {0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f};
	/** The shorter distances straight towards the bier it tries after every turn is blocked. */
	static constexpr float ShorterCm[] = {400.0f, 200.0f};

	/**
	 * Where a shard knocked out of a player at `Player` lands: `OutCm` across the ground towards `Bier`, at the player's
	 * height. When `IsBlocked` says that place is on an open grave or a headstone, the same distance turned by each of
	 * `TurnsDegrees` in order; then each of `ShorterCm` straight towards the bier; then the player's own place. A player
	 * standing on the bier throws it along +X. The place towards the bier is always inside the yard's walls.
	 */
	static FVector LandingPointFor(const FVector& Player, const FVector& Bier,
								   TFunctionRef<bool(const FVector&)> IsBlocked);

	/** How far above the straight line from the player to its landing place its arc is, at `Alpha` from 0 to 1. */
	static float ArcHeightAt(float Alpha);
};

/**
 * THE DEATH BOSS'S DREAD CLEAVE AND SOULFALL, WITH NO WORLD: rows 1 and 2 of `docs/Proposal_Death_Cataclysm_Boss.md`'s
 * attack table, slice 3d, accepted by the coordinating session on 2026-12-10. `ACataclysmGraveGatekeeperCharacter`
 * casts them; every other Gatekeeper keeps its own two, unchanged.
 *
 * BOTH FOLLOW THE WALK-OUT RULE, the Psyker's of 2026-12-05: an area the player walks out of is warned 1.1 s and is no
 * wider than 5.92 m a second times (1.1 s - 0.3 s), 4.736 m. `CataclysmGraveGatekeeperCharacter.cpp` holds these figures
 * to the Psyker's own constants with static_asserts, so the two bosses cannot come to follow different rules.
 */
struct CATACLYSM_API FCataclysmDeathBossAttacks
{
	/** Every warning: the half-circle marker and the three circles, 1.1 s. */
	static constexpr float WarningSeconds = 1.1f;

	/** Dread Cleave: one sweep across a half circle 4.7 m out from the boss. */
	static constexpr float CleaveRadiusCm = 470.0f;
	static constexpr float CleaveAngleDegrees = 180.0f;
	/** A share of one ordinary hit. */
	static constexpr float CleaveDamagePercent = 300.0f;
	/** Its ordinary attack, every 2.5 s while the player is in reach: the boss's attack interval. */
	static constexpr float CleaveIntervalSeconds = 2.5f;
	/** `Swing1_Slow`: 1.700 s long, striking about 0.527 s in (measured 2026-12-10; three rules within 0.085 s). */
	static constexpr float CleaveClipSeconds = 1.700f;
	static constexpr float CleaveClipStrikeSeconds = 0.527f;

	/** Soulfall: three circles in a row, 3 m in radius, their centres 6 m apart. */
	static constexpr int32 SoulfallCircles = 3;
	static constexpr float SoulfallRadiusCm = 300.0f;
	static constexpr float SoulfallSpacingCm = 600.0f;
	/** A share of one ordinary hit, once a Soulfall however many circles a body stands in. */
	static constexpr float SoulfallDamagePercent = 300.0f;
	static constexpr float SoulfallCooldownSeconds = 10.0f;
	/** Each circle stays open-grave ground this long: the open graves' 3 m and 40% a second, and it raises no Risen. */
	static constexpr float SoulfallGroundSeconds = 10.0f;
	/** `Swing_In_Air`: 1.600 s long, striking about 0.287 s in (measured 2026-12-10; all three rules agree). */
	static constexpr float SoulfallClipSeconds = 1.600f;
	static constexpr float SoulfallClipStrikeSeconds = 0.287f;

	static_assert(CleaveClipStrikeSeconds < CleaveClipSeconds && CleaveClipStrikeSeconds < WarningSeconds,
		"Dread Cleave's clip must strike inside itself and before the warning ends, so it plays at its made speed.");
	static_assert(SoulfallClipStrikeSeconds < SoulfallClipSeconds && SoulfallClipStrikeSeconds < WarningSeconds,
		"Soulfall's clip must strike inside itself and before the warning ends, so it plays at its made speed.");
	static_assert(SoulfallSpacingCm >= 2.0f * SoulfallRadiusCm,
		"Soulfall's circles must not overlap: a player steps forward or back out of the row, not between two circles.");

	/**
	 * Where Soulfall's three circles fall: the middle one on `Player`, the row at right angles to the line from `Boss`
	 * to `Player` across the ground, its centres `SoulfallSpacingCm` apart, at the player's height. When the two stand
	 * within 1 cm of each other across the ground the row is at right angles to `BossForward` instead. The middle
	 * circle is first.
	 */
	static TArray<FVector> SoulfallCentres(const FVector& Boss, const FVector& Player, const FVector& BossForward);

	/**
	 * Grave Grasp (row 3, slice 3e): every 8 s while the player is further than 8 m, a ghost hand runs from the boss along
	 * a lane 3 m wide, fixed as its 1.1 s marker is drawn, to the yard's wall at 15 m a second, over the headstones. The
	 * first player it reaches takes 150% and is dragged to 3 m in front of the boss; the player's minions it passes take
	 * the 150% once each and do not stop it.
	 */
	static constexpr float GraspMinRangeCm = 800.0f;
	static constexpr float GraspCooldownSeconds = 8.0f;
	/** Half of the lane's 3 m: a body is in the lane when its centre is within this and its own radius of the line. */
	static constexpr float GraspHalfWidthCm = 150.0f;
	static constexpr float GraspSpeedCmPerSecond = 1500.0f;
	/** A share of one ordinary hit. */
	static constexpr float GraspDamagePercent = 150.0f;
	/** How far in front of the boss, along the lane, the drag takes the player it caught. */
	static constexpr float GraspLeavesAtCm = 300.0f;
	/** How long the lane is when no bier is known, so no yard: a judgement, ruled 2026-12-10 (G1). */
	static constexpr float GraspNoBierReachCm = 1500.0f;
	/**
	 * `Cast`: 1.300 s long, the hand thrown furthest out about 0.574 s in. Measured 2026-12-11: the hand bone's furthest
	 * reach is 0.5742 s, while its peak speed (0.0487 s) and lowest point (0.0433 s) mark it leaving its opening pose. The
	 * coordinating session ruled the furthest reach the release, a judgement, and frames of the clip posed at 0.05 s and
	 * 0.57 s agreed: a crouch, then the arm out with the hand open. Its clip waits so the release meets the hand's start.
	 */
	static constexpr float GraspClipSeconds = 1.300f;
	static constexpr float GraspClipReleaseSeconds = 0.574f;

	static_assert(GraspLeavesAtCm < GraspMinRangeCm,
		"The drag must leave the player nearer than the Grasp's least range, or it would bring them nowhere.");
	static_assert(GraspClipReleaseSeconds < GraspClipSeconds && GraspClipReleaseSeconds < WarningSeconds,
		"Grave Grasp's clip must release inside itself and before the warning ends, so it plays at its made speed.");

	// THE GRAVE, its two phase changes: row 8 of the attack table. "It drives its hammer down and channels for 2.9 s,
	// taking 90% less ... A soul ember flies from it to each of those headstones during the channel, and each grave is
	// marked; the graves open as the channel ends." The 90% less is every creature's phase change's
	// (`ACataclysmEnemyCharacter::PhaseChangeDamageTakenShare`) and is not set here.

	/** The channel's length, in seconds: the Death boss's phase change, where every other creature's is 2. */
	static constexpr float GraveChannelSeconds = 2.9f;
	/** Its clip, `Subjugation`, measured from the pack on 2026-12-09: played at its made speed from the channel's start. */
	static constexpr float GraveClipSeconds = 2.8667f;
	/** A JUDGEMENT (ruled 2026-12-10): a soul ember's orb, in centimetres across. */
	static constexpr float EmberOrbCm = 50.0f;

	static_assert(GraveClipSeconds <= GraveChannelSeconds,
		"A clip is never slowed down, so Subjugation at its made speed must end within the channel.");

	// SOUL SIPHON, ROW 6 of `docs/Proposal_Death_Cataclysm_Boss.md`: "Every 18 s. A channel of 4 s: a cone 20 degrees wide
	// and 14 m long that turns after the player at 45 degrees a second, 25% each half second. If it has held the player
	// for 2 s in all when it ends, the Gatekeeper gains a Soul." Each figure below is the row's, but the two marked as
	// judgements.

	/** How often it is cast, in seconds: its cooldown. */
	static constexpr float SiphonCooldownSeconds = 18.0f;
	/**
	 * How long the cone is drawn before it begins to hurt: the row's "for 1.1 s before it begins to hurt", the warning its
	 * other three attacks give. It was 0.4 s until 2026-12-12, when it killed the owner from full health 0.9 s after the
	 * cone appeared; the owner's rule for every boss is "you have a second or two to get out of it".
	 */
	static constexpr float SiphonWarningSeconds = 1.1f;
	/** The channel's length, in seconds, from the end of the warning. */
	static constexpr float SiphonChannelSeconds = 4.0f;
	/** ...and from ability level 1, the proposal's level table: "Soul Siphon lasts 5 seconds". */
	static constexpr float SiphonChannelSecondsAtLevelOne = 5.0f;
	/** The channel's length at the boss's ability level `Level`. */
	static float SiphonChannelSecondsAt(int32 Level);
	/** The cone's whole angle, in degrees, and its length, in centimetres. */
	static constexpr float SiphonAngleDegrees = 20.0f;
	static constexpr float SiphonLengthCm = 1400.0f;
	/** The fastest the cone turns after the player, in degrees a second. */
	static constexpr float SiphonTurnDegreesPerSecond = 45.0f;
	/**
	 * A blow each half second, of 25% of one of its ordinary hits. The first lands half a second in: a judgement. 25% IS A
	 * PROTOTYPE FIGURE, the coordinating session's of 2026-12-12 under the owner's ruling that day: "I think we need to
	 * lower the damage on that attack ... it hits you so hard so fast that you can't get out of it anyways". It was 80%,
	 * and with `Generic_Overpowered` (every blow a critical at 250%) one blow took 2,554 of the owner's 3,067 health.
	 */
	static constexpr float SiphonTickSeconds = 0.5f;
	static constexpr float SiphonDamagePercent = 25.0f;
	/**
	 * A blow strikes a body only once it has stood in the cone this long without leaving it, in seconds. A PROTOTYPE
	 * FIGURE, the coordinating session's of 2026-12-12 under the owner's "it hits you so hard so fast that you can't get out
	 * of it anyways": the owner was struck about 0.05 s after the cone's tip reached them. 0.3 s is the walk-out rule's
	 * allowance to react.
	 */
	static constexpr float SiphonGraceSeconds = 0.3f;
	/** The seconds the cone must have held the player, added up over the channel, for it to gain a Soul. */
	static constexpr float SiphonHoldSecondsForASoul = 2.0f;
	/** Its clips, measured from the pack on 2026-12-09, each played at its made speed. */
	static constexpr float SiphonTargetingClipSeconds = 0.367f;
	static constexpr float SiphonLoopClipSeconds = 1.533f;
	static constexpr float SiphonEndClipSeconds = 1.833f;

	static_assert(SiphonTickSeconds * 2.0f <= SiphonHoldSecondsForASoul,
		"A Soul is the reward for being held through several blows, not one.");
	static_assert(SiphonHoldSecondsForASoul < SiphonChannelSeconds,
		"The hold that earns a Soul must fit inside the channel.");
	static_assert(SiphonWarningSeconds >= WarningSeconds,
		"The owner's rule for every boss: a second or two to get out. The Siphon warns no less than its other attacks.");
	static_assert(SiphonTargetingClipSeconds <= SiphonWarningSeconds,
		"A clip is never slowed down, so Soul_Siphon_Targeting at its made speed must end within the warning.");

	// THE REAPING, ROW 9 of `docs/Proposal_Death_Cataclysm_Boss.md`, lead cells "3, at 15% health and every 20 s after":
	// "It hovers to the mausoleum's steps and the doorway lights. One blow for each Soul it holds as it begins, and never
	// fewer than one, 2.7 s apart, each striking everything within 23 m of the steps, 1200%. It pulls the player towards
	// the mausoleum from the moment the doorway lights. Each blow that strikes no player costs it a Soul. ... Then it
	// hovers back to the bier and stands for 2.5 s". Sees: "The doorway lit for 3.1 s before the first blow". Each figure
	// below is the row's, but those marked as judgements or rulings (the coordinating session, 2026-12-10, R1 to R7).

	/** It is due at or below this share of its health. */
	static constexpr float ReapingHealthFraction = 0.15f;
	/** And again every 20 s, counted from the start of the last one (R2, the Harvest's rule). */
	static constexpr float ReapingIntervalSeconds = 20.0f;
	/** A JUDGEMENT: the hover to the steps, and back to the bier, each the Harvest's 1.2 s. */
	static constexpr float ReapingTravelSeconds = 1.2f;
	/** The doorway lit before the first blow, the pull already on. */
	static constexpr float ReapingLightSeconds = 3.1f;
	/** Between one blow and the next. */
	static constexpr float ReapingBlowSeconds = 2.7f;
	/** Each blow strikes everything within this of the steps, measured across the ground. */
	static constexpr float ReapingReachCm = 2300.0f;
	static constexpr float ReapingDamagePercent = 1200.0f;
	/** R4: the pull towards the steps, the Harvest's 3.5 m a second, from the light to the last blow. */
	static constexpr float ReapingPullCmPerSecond = 350.0f;
	/** The stand on the bier after it, attacking nothing. */
	static constexpr float ReapingStandSeconds = 2.5f;
	/**
	 * R6: WHERE IT STANDS AND WHAT THE 23 M IS MEASURED FROM, the proposal's "(+15, 0)" from the bier, the front edge of the
	 * steps the proposal draws 3 m deep in front of the mausoleum. No steps are built; `CataclysmGraveGatekeeperCharacter.cpp`
	 * holds this to the mausoleum's face less those 3 m.
	 */
	static constexpr float ReapingPlaceFromTheBierCm = 1500.0f;
	static constexpr float ReapingStepsDepthCm = 300.0f;
	/** R6: the lit doorway, 2 m wide and 3 m tall, drawn on the mausoleum's face. */
	static constexpr float DoorwayWidthCm = 200.0f;
	static constexpr float DoorwayHeightCm = 300.0f;
	/**
	 * Its clips, measured from the pack (the proposal's clip table), each played at its made speed. The loop is
	 * `Ultimate_Targeting_Loop` (2.2333 s), the pack's name for the proposal's "Ultimate_Loop" (measured 2026-12-11).
	 */
	static constexpr float ReapingTravelClipSeconds = 1.200f;
	static constexpr float ReapingLoopClipSeconds = 2.233f;
	static constexpr float ReapingSwingClipSeconds = 2.633f;
	/** Each blow's swing strikes this far in: the Harvest's clip, so the Harvest's measured figure. */
	static constexpr float ReapingSwingClipStrikeSeconds = FCataclysmGraveHarvest::SwingClipStrikeSeconds;

	static_assert(ReapingSwingClipSeconds <= ReapingBlowSeconds,
		"A clip is never slowed down, so Ultimate_Swing_120fps at its made speed must end before the next blow.");
	static_assert(ReapingTravelClipSeconds <= ReapingTravelSeconds,
		"Travel_Mode_Start at its made speed must end within the hover to the steps.");
	static_assert(ReapingSwingClipStrikeSeconds < ReapingLightSeconds,
		"The first blow's swing must start after it reaches the steps, inside the light.");

	/**
	 * When blow `Blow`'s swing starts (the first is 0), in seconds from the Reaping's start: the blow's second less the
	 * strike's, so the hammer comes down on it. The blows never move.
	 */
	static float ReapingSwingStartsAtSeconds(int32 Blow)
	{
		return ReapingTravelSeconds + ReapingLightSeconds + ReapingBlowSeconds * static_cast<float>(Blow)
			- ReapingSwingClipStrikeSeconds;
	}

	/** The blows a Reaping begun with `Souls` strikes: one a Soul, and never fewer than one. */
	static int32 ReapingBlowsFor(int32 Souls) { return Souls > 1 ? Souls : 1; }

	/**
	 * Its seconds from its start to the end of its stand, for `Blows` blows: the hover, the light, the blows after the
	 * first, the hover back from the last blow, and the stand.
	 */
	static float ReapingSecondsFor(int32 Blows)
	{
		return ReapingTravelSeconds + ReapingLightSeconds + ReapingBlowSeconds * static_cast<float>(Blows - 1)
			+ ReapingTravelSeconds + ReapingStandSeconds;
	}

	/**
	 * Where Grave Grasp's lane ends: from `Boss` along the ground through `Aim` to where that ray meets the yard's wall,
	 * the rectangle `ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm` by `GraveyardInnerHalfWidthCm` round `Bier`, or
	 * the mausoleum's front face at plus X, whichever it meets first. The headstones are not walls to it. With no bier,
	 * or a boss outside the yard, the lane is `GraspNoBierReachCm` long. When `Aim` is within 1 cm of `Boss` across the
	 * ground the lane runs along `BossForward`. At `Aim`'s height, as the lane lies on the floor.
	 */
	static FVector GraspLaneEnd(const FVector& Boss, const FVector& Aim, const FVector& Bier, bool bHasBier,
								const FVector& BossForward);
};
