// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPlan.h"

/**
 * Which designed creature stands on a floor.
 *
 * ALL SEVEN THAT ARE BUILT. The Gatekeeper was left out until 2026-09-07 and
 * this comment said why: it is the boss, the design places one at the end of a
 * dungeon rather than around a floor, and nothing held a floor count for "the
 * end" to mean anything. `FCataclysmFloorBrief::bBossAtTheExit` is now what
 * holds it, so the Gatekeeper is placed on the floors that have an end and on
 * no others -- the last floor of any dungeon, and every floor of an Elite one.
 *
 * IT IS NOT ONE OF THE GROUPS THE DENSITY DRAWS. `PackKinds()` does not name
 * it, so nothing can put one on a floor except the boss rule, and a floor
 * holds at most one.
 *
 * NOT REFLECTED, unlike `ECataclysmFloorLayout` next door. That one is a
 * `UENUM` because `ACataclysmDungeonGameMode` carries a `UPROPERTY` of it, and
 * Unreal's header tool refuses an unreflected type there. Nothing holds one of
 * these in a `UPROPERTY`, so it stays a plain enum, which is what
 * `FCataclysmFloorPlan`'s own comment asks for: add reflection when something
 * actually needs it.
 */
enum class ECataclysmDungeonCreature : uint8
{
	Imp = 0,
	Hellhound,
	Brute,
	AbyssalWarden,
	CorruptedSentinel,
	Succubus,

	/** The boss. Placed at a floor's exit, never by the density. */
	Gatekeeper,

	/** Death's Wraith, 2026-11-26: Death's packs have it where the other Cataclysms have the Hellhound. AFTER THE
	 *  GATEKEEPER so no earlier creature's number moves. */
	Wraith,

	/**
	 * Death's caster, which raises what the player just killed. Death's escort in place of the Succubus
	 * (`FCataclysmFloorPopulator::EscortFor`); a creature of no other Cataclysm. The owner, 2026-11-26. LAST, AFTER THE
	 * WRAITH, so no earlier creature's number moves: the bundle (2026-11-26) moved it here from after the Succubus. No
	 * save stores this enum as a number (it is not reflected, and the saved echoes and escapees name the kind), but a
	 * number that does not move needs no such search the next time.
	 */
	Lich,

	/**
	 * War's first three creatures of its own, slice 1a of the War creatures plan (2026-12-10): the shield line, the
	 * ranged creature behind it and the flanker (`docs/Proposal_War_Creatures.md`). AFTER THE LICH so no earlier
	 * creature's number moves. PLACED IN WAR'S SQUADS since War creature squads slice S1 (2026-12-12):
	 * `FCataclysmFloorPopulator::WarSquadMembers`.
	 */
	Shieldbearer,
	Archer,
	Legionary,

	/**
	 * War's next three, slice 1b (2026-12-10): the gun behind the shield line, the winged diver and the squad's leader.
	 * After the first three, for the same reason, and placed in War's squads since slice S1, as they are.
	 */
	Gunner,
	Diver,
	Centurion,

	/**
	 * The Void's first creature of its own, step 5a of the Void plan (2026-12-21): Void packs have it where the Demonic
	 * ones have the Hellhound, as Death's have the Wraith (`FCataclysmFloorPopulator::PackKindsFor`). After the
	 * Centurion, so no earlier creature's number moves.
	 */
	RiftDuelist,

	/**
	 * The Void's second, step 5b of the Void plan (2026-12-21): the small thing that clings to the player. A sixth kind of
	 * group on a Void floor, three together, and what Void Parasite's kills leave. After the Rift Duelist, for the same
	 * reason.
	 */
	Voidling,

	/**
	 * The Void's caster, 2026-12-23, which pulls the player into company: the Void's escort in place of the Succubus
	 * (`FCataclysmFloorPopulator::EscortFor`). After the Voidling, for the same reason.
	 */
	Angler,

	/**
	 * The Void's heavy fighter and its far shooter, 2026-12-24; each has a switch
	 * (`FCataclysmFloorPopulator::bTheGorgeIsPlaced`, `bTheSplintererIsPlaced`). After the Angler, for the same reason.
	 */
	Gorge,
	Splinterer,

	/**
	 * Death's swarm, its heavy fighter, its far shooter and its large one, 2026-12-24; each has a switch
	 * (`FCataclysmFloorPopulator::bTheUnburiedIsPlaced`, `bThePallbearerIsPlaced`, `bTheNailerIsPlaced`,
	 * `bTheWalkingGraveIsPlaced`).
	 */
	Unburied,
	Pallbearer,
	Nailer,
	WalkingGrave,

	/** Not a creature. How many there are, for a test that must cover each. */
	Count
};

/** The creature's name, for a log line and a test failure that says which. */
CATACLYSM_API const TCHAR* CataclysmDungeonCreatureName(ECataclysmDungeonCreature Creature);

/** One creature, and the cell of the floor plan it stands on. */
struct CATACLYSM_API FCataclysmEnemyPlacement
{
	/** Which cell. Always a walkable one that can be reached from the entrance. */
	FIntPoint Cell = FIntPoint(-1, -1);

	/** Which creature stands there. */
	ECataclysmDungeonCreature Creature = ECataclysmDungeonCreature::Imp;

	/**
	 * Which group it belongs to, counted from 0.
	 *
	 * KEPT RATHER THAN DISCARDED because "the floor holds 60 creatures" and "the
	 * floor holds 18 groups of creatures" are different facts and a test needs
	 * both. Without it, ten Imps standing together and ten Imps scattered over a
	 * floor are the same list.
	 */
	int32 Pack = INDEX_NONE;

	/**
	 * Its rarity rung, when the population chose it: INDEX_NONE (`UCataclysmEnemyRarity::RollTheRarity`) means the
	 * creature draws its own as it spawns, as every creature did before War's squads.
	 *
	 * A WAR SQUAD DRAWS ONE RUNG FOR ALL ITS MEMBERS, and its leader stands one above it, held to Herald: the owner's
	 * ruling of 2026-12-06, "Rarity per squad, modifiers per creature" and "One rung up, capped at Herald". The rung is
	 * drawn here rather than at spawn because a squad's size depends on it (`FCataclysmFloorPopulator::WarSquadMembers`).
	 * `ACataclysmDungeonGameMode::PopulationRungFor` returns it. War creature squads slice S1, 2026-12-12.
	 */
	int32 Rung = INDEX_NONE;

	/**
	 * True for the one placement that is the floor's boss: the creature the population stands at the exit, or in the
	 * boss room, on a floor whose brief puts a boss there. The Gatekeeper on Death and the Void, on War the
	 * Champion, a Centurion at the Boss rung (War creature squads slice S2, 2026-12-12), and on the Demonic Cataclysm an
	 * Abyssal Warden at the Boss rung (2026-12-23). The game mode names the floor's
	 * boss by this rather than by its kind, since on War the boss is the same kind as its guard's leader.
	 */
	bool bFloorBoss = false;
};

/** Every creature one floor holds, and where each stands. */
struct CATACLYSM_API FCataclysmFloorPopulation
{
	/** Every creature, in the order they were placed. */
	TArray<FCataclysmEnemyPlacement> Enemies;

	/** How many groups they stand in. */
	int32 PackCount = 0;

	/**
	 * The middle of each group, indexed by `FCataclysmEnemyPlacement::Pack`.
	 *
	 * KEPT SO THE SPACING RULE CAN BE TESTED RATHER THAN ASSERTED. The guarantee
	 * `LeastCellsBetweenPacks` gives is about these cells and not about every
	 * creature: two groups four cells apart can each spread three cells, so
	 * members of neighbouring groups may stand side by side. That is a fact about
	 * the rule and it is measured rather than claimed away.
	 *
	 * A CREATURE IS ALWAYS STANDING ON THE MIDDLE. It is the nearest cell to
	 * itself, so it is the first one the group fills.
	 */
	TArray<FIntPoint> PackSites;

	/**
	 * How many creatures the density asked for, before placement.
	 *
	 * RECORDED RATHER THAN HIDDEN, because placement can fall short: the last
	 * group drawn may want ten cells and find six. A test that could not see the
	 * difference between "the density asked for 60" and "60 were placed" could
	 * not tell a floor that is genuinely full from one where placement quietly
	 * gave up.
	 */
	int32 Wanted = 0;

	/**
	 * How many creatures the groups placed would have held at their full size: the count placement REACHED, and
	 * never the goal it aimed at. Issue #3020.
	 *
	 * **THE COUNT REACHED, SO IT CAN FALL SHORT OF `Wanted`.** `Populate` adds each group's full size, and any
	 * escort's one, only after it has placed that group. It stops when this reaches `Wanted` or when it has tried
	 * every candidate cell. A floor that runs out of room tries every candidate and stops with this below
	 * `Wanted`. It may also end a little above `Wanted`, because the last group is added whole.
	 *
	 * **A HORDE WAVE IS WHY IT EXISTS.** A wave that walks in places half of each group
	 * (`FCataclysmFloorBrief::HordeWavePackShare`), so `Enemies` is about half of `Wanted` by design and cannot say
	 * whether the floor had room for what its density asked. This can, and
	 * `Cataclysm.DungeonEnemies.ABiggerFloorHoldsMoreCreatures` reads it for an arena's walk-in wave.
	 *
	 * ON EVERY OTHER FLOOR IT IS THE CREATURES PLACED, NOT COUNTING THE BOSS: a group's full size is what it placed.
	 * The boss is not one of the groups the density counts.
	 */
	int32 FullSize = 0;

	/**
	 * Where a GATHERED wave stands, or `(-1, -1)` when there is not one.
	 *
	 * **IT IS `(-1, -1)` FOR A HORDE FLOOR, WHICH IS NOT A MISSING VALUE.** A
	 * wave that walks in rings the outside of the floor and has no single point
	 * to stand at, so there is nothing for this to hold. Use
	 * `CataclysmFloorRimDistances` to measure where such a wave formed.
	 * `FCataclysmFloorBrief::bWaveWalksIn` is what tells the two apart, and
	 * reading this field to decide was the bug that turned the spacing rule back
	 * on for a walk-in wave.
	 *
	 * THE WALKABLE CELL FURTHEST FROM THE ENTRANCE, so a gathered wave forms at
	 * the far end of the arena and the player walks in to meet it rather than
	 * arriving inside it. It is the same measurement the floor generator makes
	 * to decide the walk to the stairs is worth taking, so on an Arena floor the
	 * wave stands at or near the way down.
	 *
	 * RECORDED SO THE CROWD CAN BE MEASURED RATHER THAN ASSERTED. "The floor's
	 * creatures are one body" is a statement about how far they stand from this
	 * cell, and a test that could not read it could only check that the pack
	 * spacing rule was off, which is not the same claim.
	 */
	FIntPoint WaveSite = FIntPoint(-1, -1);

	/** How many of one kind of creature stand on the floor. */
	int32 HowMany(ECataclysmDungeonCreature Creature) const;

	/** How many different kinds of creature stand on the floor. */
	int32 KindsPresent() const;
};

/**
 * Decides which creature stands on which cell of a floor.
 *
 * WHY IT IS A SEPARATE PASS FROM SPAWNING, and separate from the geometry. It is
 * the same order `FCataclysmFloorPlan` is built in and for the same stated
 * reason: **the automation tests run with `-nullrhi`**. A list of cells and
 * creature names can be swept over a thousand seeds in a headless test. Sixty
 * spawned characters with ability systems and animation cannot. Every property
 * worth having -- nothing inside rock, nothing waiting at the entrance, the same
 * seed places the same creatures, a bigger floor holds more of them -- is a
 * property of this list, and pinning them here costs a test each.
 *
 * DETERMINISTIC FROM THE FLOOR'S OWN SEED, which the plan already carries. So a
 * dungeon holds the same creatures when the player leaves and returns, and a
 * floor that goes wrong is reproducible from its seed alone -- the same two
 * requirements issue #40 puts on the layout.
 *
 * WHAT IT DOES NOT DO. It spawns nothing, sets no health, and draws no rarity.
 * `ACataclysmDungeonGameMode::PopulateFloor` turns this list into characters and
 * is where a rarity is rolled, because `UCataclysmEnemyRarity` needs an actor to
 * seed its own draw from.
 */
class CATACLYSM_API FCataclysmFloorPopulator
{
public:
	// ----------------------------------------------------------------------
	// How many
	// ----------------------------------------------------------------------

	/**
	 * How many creatures a floor holds per walkable cell.
	 *
	 * A DENSITY RATHER THAN A COUNT, AND THE GENRE SETTLES THAT MUCH. Diablo II
	 * gives every area a `MonDen` column, described by the Phrozen Keep's column
	 * reference as "a chance in 100000ths that a monster pack will spawn on a
	 * tile" -- a rate per unit of area, not a number per level. The reason to
	 * copy it here is concrete: floor size is rolled per floor between 32 and 48
	 * cells on each axis, so a fixed count would make a small floor crowded and a
	 * large one empty, with nothing saying so.
	 *
	 * THE NUMBER CAME FROM PLAYING IT. It was 0.08 until 2026-08-21, chosen
	 * before anybody had walked a floor. The project owner played one and said
	 * "mob density is way too low", and separately that a floor had "a ton of
	 * empty space" which they then explained was mostly the same complaint:
	 * the size and the layout of a floor were fine, there were simply not many
	 * creatures in a lot of it. They chose three times the old figure. Issue
	 * #809 has the report and #810 the explanation.
	 *
	 * WHAT HELD THE OLD FIGURE DOWN IS PART ANSWERED AND PART STILL OPEN. It
	 * was set below the genre figure because nothing here had measured what
	 * sixty characters with ability systems cost per frame, and an automation
	 * test running with `-nullrhi` still cannot measure it. The project owner
	 * played a floor at 0.08 and said it worked fine, so frame rate was not
	 * what made that floor read badly. **NOBODY HAS PLAYED 0.24 YET**, so the
	 * frame cost of three times as many creatures is unmeasured and #547 is
	 * still the missing written performance budget. `Cataclysm.DungeonEnemyScale`
	 * is how it gets walked back without a rebuild if it turns out to cost too
	 * much.
	 *
	 * WHAT IT PUTS ON A FLOOR, MEASURED over 1,000 seeds of each layout by
	 * `Cataclysm.DungeonEnemies.MeasureWhatAFloorIsPopulatedWith`:
	 *
	 *     Halls     108 to 420 creatures in  20 to 135 groups
	 *     Caverns    84 to 510 creatures in  15 to 155 groups
	 *     Arena      73 to 350 creatures in  16 to 102 groups
	 *
	 * At 0.08 the same sweep gave a third of those counts. For comparison,
	 * Diablo IV's own before-and-after for the Nostrava Deepwood dungeon,
	 * published when patch 1.1.1 raised monster density in answer to players
	 * saying there was too little, moved that dungeon from 120 creatures to
	 * 181. Sources are recorded on issue #40.
	 *
	 * THE TIGHTEST FLOORS NO LONGER QUITE REACH IT, which is new at this
	 * density and is a fact about the geometry rather than a fault. See
	 * `LeastCellsBetweenPacks` below.
	 *
	 * `Cataclysm.DungeonEnemyScale` still multiplies this without a rebuild,
	 * so 0.5 walks the old density and 2 walks twice the new one.
	 */
	static constexpr float EnemiesPerWalkableCell = 0.24f;

	// ----------------------------------------------------------------------
	// Where
	// ----------------------------------------------------------------------

	/**
	 * How far from the entrance, in cells walked, the nearest creature may be.
	 *
	 * EIGHT CELLS IS 32 METRES, and it is set from the creatures rather than
	 * chosen. The furthest any of them notices a target is 15 metres
	 * (`ACataclysmEnemyCharacter::NoticeRadiusCm`, 1,500 cm), and the six placed
	 * here reach 14 metres at most. Twice that means a player who has just
	 * arrived is not already being walked at, and can look at the room before
	 * anything happens.
	 *
	 * MEASURED BY WALKING, NOT BY STRAIGHT LINE. Two cells either side of a wall
	 * are two metres apart and a long way to walk. `CataclysmFloorDistancesFrom`
	 * already answers the walking question and is what decides this.
	 */
	static constexpr int32 LeastCellsFromEntrance = 8;

	/**
	 * The entrance keep-out on a floor of this layout, in cells walked: `LeastCellsFromEntrance`, and on an arena that
	 * times `FCataclysmFloorGenerator::ArenaSideShare`, rounded, which is 6 cells (24 metres).
	 *
	 * ISSUE #3020, RULED BY THE COORDINATING SESSION ON 2026-12-02 as its judgement: an arena's sides are 30% shorter,
	 * and a fixed eight-cell keep-out then holds a larger share of it clear, which pulled a walk-in wave off the middle
	 * of the smallest arenas. Six cells is still more than the 16 metres the Corrupted Sentinel notices from, the
	 * furthest any placed creature does; `Cataclysm.DungeonEnemies.NothingIsWaitingWhereThePlayerArrives` asserts both
	 * keep-outs against it. Every other layout keeps eight.
	 */
	static int32 LeastCellsFromEntranceOn(ECataclysmFloorLayout Layout);

	/**
	 * How far apart, in cells walked, two groups of creatures must stand.
	 *
	 * FOUR CELLS IS 16 METRES, which is further than any of these creatures can
	 * see. So walking into one group does not, by itself, pull the next one --
	 * a floor reads as a series of encounters rather than as one crowd that
	 * arrives together.
	 *
	 * IT ALSO BOUNDS HOW MANY GROUPS FIT, which is why it is not larger, and at
	 * the density above that bound is now close enough to matter. Each accepted
	 * group claims the cells within this distance of it, so no two groups stand
	 * closer than four cells and the floor can only hold so many of them.
	 *
	 * MEASURED RATHER THAN ESTIMATED, over 1,000 seeds of each layout by
	 * `Cataclysm.DungeonEnemies.MeasureWhatAFloorIsPopulatedWith`: a floor holds
	 * 20 to 135 groups on Halls, 15 to 155 on Caverns and 16 to 102 on Arena.
	 * The comment here used to guess "at most about 25 groups on 800 walkable
	 * cells", which was four times too low because it assumed the claimed
	 * regions do not overlap, and neighbouring groups' claims overlap heavily.
	 *
	 * THE BOUND IS REACHED ON THE TIGHTEST FLOORS. Ten floors in the 360-floor
	 * sweep no longer hold quite the number the density asks for; the worst of
	 * those held 0.850 of it, and over the wider 1,000-seed measurement the
	 * worst was 0.837. That is measured and asserted in
	 * `Cataclysm.DungeonEnemies.ABiggerFloorHoldsMoreCreatures`, which is where
	 * to look first if this constant or the density above is changed again.
	 */
	static constexpr int32 LeastCellsBetweenPacks = 4;

	/**
	 * The most creatures one group has where a floor with an open edge has no free circle of 12 metres: a street of a town,
	 * a way over a trench. 2026-12-23. A War squad keeps its own size.
	 */
	static constexpr int32 MostInANarrowPlace = 3;

	/**
	 * How much closer creatures stand on lava islands, so that such a floor holds as many as halls: a floor of halls has 968 walked cells and one of islands 877, both the
	 * mean of 200 seeds (`Cataclysm.LavaIslands.AFloorHoldsAsManyCreaturesAsAFloorOfHalls`). Ordered 2026-12-25.
	 */
	static constexpr float LavaIslandsCrowding = 968.0f / 877.0f;

	/**
	 * The same for Death's village, so that a floor of it is PLANNED with as many creatures as a floor of halls: its baked
	 * floors have 680 cells of ground to the rules on average (`tools/tests/test_village_floors.py` holds the figure to
	 * the files). The order of 2026-12-31: "the numbers a Death floor has today". WHAT A FLOOR THEN HOLDS is measured by
	 * `Cataclysm.DeathVillage.EveryBakedFloorIsAFloorOfTheGameAndHoldsMostOfTheCreaturesPlannedForIt`: 0.80 of the planned on average and 0.70 at least.
	 */
	static constexpr float DeathVillageCrowding = 968.0f / 680.0f;

	/**
	 * The same for War's battlefield, which has 876 walked cells on average: 60 fields were planned 12,610 creatures at
	 * `EnemiesPerWalkableCell` (the engine's run of 2027-01-01). `Cataclysm.WarField.SixtyFloorsHoldTheirSquadsOnWalkedGroundAndReachTheWayDown`
	 * measures what a floor then holds.
	 */
	static constexpr float WarFieldCrowding = 968.0f / 876.0f;

	/**
	 * How far from its own group's middle, in cells walked, a creature may stand.
	 *
	 * THREE CELLS IS 12 METRES. A group of ten Imps needs ten walkable cells and
	 * there are at most 25 within three steps, so a group in a room stands
	 * together while one in a corridor spreads along it. Fewer cells than the
	 * group wants means a smaller group rather than a creature placed in rock --
	 * `FCataclysmFloorPopulation::Wanted` is what makes that visible.
	 */
	static constexpr int32 MostCellsFromPackSite = 3;

	/**
	 * One group in this many is joined by a Succubus.
	 *
	 * A SUCCUBUS IS NOT A GROUP OF ITS OWN, AND THAT IS THE DESIGN RATHER THAN A
	 * TIDINESS CHOICE. Its aura Dominion reaches 8 metres and makes every other
	 * creature inside that radius stronger; it is the only thing in the game that
	 * does. One standing on its own in a room buffs nothing and is a 150-health
	 * creature by itself. So it is placed beside a group that already exists.
	 *
	 * ONE IN FOUR IS A JUDGEMENT. The design says nothing about how often the
	 * creature that strengthens others should appear. Roughly 18 groups on a
	 * typical floor gives four or five of them, so killing the right one first is
	 * a decision the player makes several times a floor rather than once.
	 */
	static constexpr int32 SuccubusEscortsOnePackIn = 4;

	/**
	 * The creature that escorts one group in `SuccubusEscortsOnePackIn` on a floor of this Cataclysm's dungeon: the
	 * Lich for Death, which raises what the player kills beside the group it escorts, the Angler for the Void
	 * (2026-12-23), and the Succubus for every other Cataclysm. The owner's ruling of 2026-11-26: "the Lich replaces the Succubus as the escort that joins one group in
	 * four". The escort is placed inside the same cells either way (`CataclysmPopulationSuccubusAuraCells`, 8 m), which
	 * a raiser needs as much as a buffer: the deaths it raises are the group's.
	 */
	static ECataclysmDungeonCreature EscortFor(ECataclysmType Cataclysm);

	// ----------------------------------------------------------------------
	// War's squads (War creature squads slice S1, 2026-12-12)
	// ----------------------------------------------------------------------

	/**
	 * EVERY GROUP ON A WAR FLOOR IS A SQUAD: five kinds of member and a Centurion leading them
	 * (`docs/Proposal_War_Creatures.md`, "The recommendation: squads of five roles, led by a sixth"). It draws its
	 * rarity once (`DrawWarSquadRung`), and its size and make-up follow from that rung, smaller as the rarity rises
	 * (the owner, 2026-12-06). A War floor draws no `FPackKind` and has no escort: the Centurion is in every squad.
	 * THE FORMATION AND THE ORDERS ARE THE SQUAD'S OWN, built in `ACataclysmWarCreatureCharacter`: the leader steps the
	 * squad's formation facing its target (`StepFormation`), and each member asks `FormationPlaceFor` for its place,
	 * while the squad has a living leader and a living Shieldbearer; on the same step its order clock calls a volley, an
	 * advance, a hold or a focus (`StepOrders`, slices S4a and S4b). This placement only builds the squad. This said "NO FORMATION AND NO ORDERS YET ... until slices
	 * S3 and S4" until 2026-12-16, after both were built.
	 */
	struct FWarSquadShape
	{
		int32 Shieldbearers = 0;
		int32 Archers = 0;
		int32 Gunners = 0;
		int32 Legionaries = 0;
		int32 Divers = 0;

		/** The members, not counting the leader. */
		int32 Members() const { return Shieldbearers + Archers + Gunners + Legionaries + Divers; }
	};

	/** The proposal's table: Common 3/2/1/2/1, Elite 2/2/1/1/0, Legendary 2/1/1/1/0, Herald 1/1/1/1/0. */
	static FWarSquadShape WarSquadShapeFor(int32 SquadRung);

	/**
	 * The squad, leader first, in the order its members are kept when fewer cells are free than it wants: the
	 * Centurion, the Shieldbearers, the Archers, the Gunner, the Legionaries, the Diver (ruling Q7). A wave takes the
	 * front of the same list (`WarSquadInAWave`).
	 */
	static TArray<ECataclysmDungeonCreature> WarSquadMembers(int32 SquadRung);

	/** The leader's rung: one above its squad's, and never above Herald (the owner, 2026-12-06). */
	static int32 WarSquadLeaderRung(int32 SquadRung);

	/** The highest rung a squad or its leader can stand on: Herald, the rung below the first boss rung. */
	static int32 HighestWarSquadRung();

	/**
	 * Draws a squad's rung from the floor's seed and the squad's index, at the rarity table's own weights
	 * (`UCataclysmEnemyRarity::RollRarityStep`), so a boss rung, weighted 0, is never drawn. A stream of its own
	 * (`WarSquadRaritySalt`), so the floor's layout does not move when the rarity weights do. `CommonsRaised` is the
	 * floor's `FCataclysmFloorBrief::CommonEnemiesRaised` (Hunting Grounds): the same one draw, at the raised weights.
	 */
	static int32 DrawWarSquadRung(int32 FloorSeed, int32 Squad, float CommonsRaised = 0.0f);
	static constexpr int32 WarSquadRaritySalt = 0x737164;

	/**
	 * How many of a squad of `FullHere` a Horde wave places: its leader and half its members, rounded up (ruling Q9;
	 * the proposal's patrol size). A wave halves every other group too (`FCataclysmFloorBrief::HordeWavePackShare`).
	 */
	static int32 WarSquadInAWave(int32 FullHere);

	// ----------------------------------------------------------------------
	// What
	// ----------------------------------------------------------------------

	/** One kind of group: which creature, how many of it, and how likely. */
	struct FPackKind
	{
		ECataclysmDungeonCreature Creature = ECataclysmDungeonCreature::Imp;
		int32 Count = 1;
		float Weight = 1.0f;

		/** The LAST of its `Count` is one of these; `Count`, the enumerator, is none and all are alike. 2026-12-24. */
		ECataclysmDungeonCreature LastOne = ECataclysmDungeonCreature::Count;

		/** 2 for a kind that stands as TWO groups of `Count`, at two spots of one room (`FindsASecondSpot`). 2026-12-24. */
		int32 Groups = 1;
	};

	/**
	 * THE SECOND SPOT OF A KIND THAT STANDS AS TWO GROUPS, or `INDEX_NONE`: in the same room, which is open floor all the way
	 * in a straight line, from `LeastCellsBetweenPacks` to `MostCellsToTheSecondSpot` cells from the first. Of those the
	 * one whose way from the entrance differs most from the first's, so that the two groups notice the player one after the
	 * other. `FromSite` and `FromEntrance` are walking distances. IT DRAWS NO NUMBERS.
	 */
	static int32 FindsASecondSpot(const FCataclysmFloorPlan& Plan, int32 Site, const TArray<int32>& FromSite,
								  const TArray<int32>& FromEntrance, TFunctionRef<bool(int32)> MayHoldAGroup);

	/** Whether every cell a straight line between two cells crosses is floor. */
	static bool IsOpenFloorBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To);

	static constexpr int32 MostCellsToTheSecondSpot = 6;

	/**
	 * WHICH OF THE SIX CREATURES OF 2026-12-24 A FLOOR MAY HOLD: those whose own body is made, which is all of them. With every one false each floor holds exactly the groups it held before. Constants in play: only a test writes them.
	 *
	 * On a Void floor the Gorge alone takes the two Brutes' group, one of it; the Splinterer alone the Corrupted Sentinel's.
	 * With both, one of each takes the Abyssal Warden's, and two groups of three Voidlings the ten Imps', so that no
	 * Demonic creature is left. The owner agreed to these groups on 2026-12-24.
	 */
	static bool bTheGorgeIsPlaced;
	static bool bTheSplintererIsPlaced;

	/** On a Death floor ten Unburied take the ten Imps' group, two Pallbearers the two Brutes', a Nailer the Corrupted Sentinel's. */
	static bool bTheUnburiedIsPlaced;
	static bool bThePallbearerIsPlaced;
	static bool bTheNailerIsPlaced;

	/**
	 * A Walking Grave takes the Abyssal Warden's, FROM THE SECOND FLOOR DOWN, so that a player meets the Unburied before what
	 * carries them. NOT WITHOUT THE UNBURIED: they climb out of it. ONLY WHERE THERE IS ROOM FOR IT: on a cell whose eight
	 * neighbours are floor, and where its group has none a Pallbearer stands there alone. Its width never passes what the things a
	 * floor sets down leave free (`ACataclysmWalkingGraveCharacter::MostBodyScale`).
	 */
	static bool bTheWalkingGraveIsPlaced;
	static constexpr int32 WalkingGraveFromFloor = 2;

	/**
	 * Every kind of group a floor draws from.
	 *
	 * GROUPS RATHER THAN CREATURES, WHICH IS BOTH THE GENRE AND THIS PROJECT'S
	 * OWN DESIGN. Diablo II's density column spawns "a monster pack" on a tile
	 * rather than a monster, and `docs/Cataclysm_GDD_v2.md` says of the Imp that
	 * "a single Common enemy is not the threat. A pack is", with a pack being
	 * ten: one Imp takes 54 seconds to kill a geared character and ten take 5.4.
	 * A floor that drew ten separate Imps and scattered them would be a floor of
	 * ten harmless creatures.
	 *
	 * THE COUNTS COME FROM THE CREATURES. Ten Imps because the document names ten
	 * as the pack. One Abyssal Warden because it is the hardest thing in the
	 * roster, at 873 health against an Imp's 87. One Corrupted Sentinel because
	 * it cannot move at all and a second beside it adds a second immobile gun
	 * rather than a second problem. Three Hellhounds and two Brutes are
	 * judgements between those two ends and are the numbers most likely to move
	 * once somebody plays a floor.
	 *
	 * EQUAL WEIGHTS, AND THAT IS A STARTING POINT RATHER THAN A RESULT. Every
	 * kind of encounter is equally likely because nothing in the design yet says
	 * one should be rarer than another. It is not the same as every creature
	 * being equally likely: a group is ten Imps or one Warden, so Imps come out
	 * as roughly three creatures in five and the Warden as one in seventeen.
	 *
	 * WHAT IS DELIBERATELY NOT DECIDED HERE: which creature belongs to which
	 * Cataclysm. All seven designed creatures are Demonic, there is one
	 * Cataclysm's worth of roster, and per-Cataclysm theming is still open on
	 * issue #40. `PackKindsFor` is where a dungeon's Cataclysm chooses among
	 * rosters once there is more than one.
	 */
	static const TArray<FPackKind>& PackKinds();

	/**
	 * The kinds of group a floor of a dungeon sent by this Cataclysm draws from. Slice B3 of the Death and War plan,
	 * 2026-11-25; `FCataclysmFloorBrief::Cataclysm` is what `Populate` passes.
	 *
	 * DEATH'S HAS THE WRAITH WHERE THE OTHERS HAVE THE HELLHOUND, since 2026-11-26 (the owner: "for 4. yes use the
	 * wraith"), AND THE VOID'S HAS THE RIFT DUELIST THERE, since 2026-12-21 (the Void plan the owner approved that day:
	 * its own creatures, "and Demonic creatures fill the rest"): each a copy of `PackKinds()` with that one kind changed,
	 * the same weights and order. THE VOID'S HAS A SIXTH KIND AFTER THEM, THREE VOIDLINGS, at the weight every kind has, so
	 * about one group in six is theirs and each other kind comes a sixth less often (step 5b, the coordinating session's
	 * ruling of 2026-12-21). War's is empty, because its floors place squads. Every other Cataclysm's, and `None`'s, is
	 * still `PackKinds()` itself, the Demonic seven as stand-ins until their own rosters exist (the plan's slices B35 and
	 * B36; the owner accepted the stand-ins on 2026-11-24, Q16).
	 *
	 * THE SAME ARRAY FOR EVERY OTHER CATACLYSM, AND THE SAME DRAWS FOR DEATH: the same seed builds the same floor whoever
	 * sent the dungeon, a Death floor holding a Wraith wherever another holds a Hellhound. NOT FOR THE VOID, whose sixth
	 * kind moves every draw after it.
	 * `Cataclysm.CreatureCataclysm.TheBriefCarriesTheSenderAndDeathHasTheWraithWhereTheOthersHaveTheHellhound` holds
	 * it for Death and
	 * `Cataclysm.VoidDungeon.AVoidFloorDrawsTheOthersGroupsWithTheRiftDuelistsAndASixthOfThreeVoidlings` for the Void.
	 * What the Cataclysm also changes is what each creature IS once placed: see `FCataclysmDungeonIdentity::Cataclysm`.
	 *
	 * THE BOSS AND THE ESCORT ARE NOT IN IT, as they are not in `PackKinds()`: `Populate` places them by their own
	 * rules.
	 */
	static const TArray<FPackKind>& PackKindsFor(ECataclysmType Cataclysm, int32 FloorNumber = 1);

	// ----------------------------------------------------------------------

	/**
	 * Mixed into the floor's seed so the creatures are not drawn from the same
	 * numbers the carve used.
	 *
	 * NOT A CORRECTNESS REQUIREMENT AND WORTH SAYING SO. Reusing the floor's seed
	 * directly would still be deterministic, which is the property that matters.
	 * It would also mean the first number this pass draws is a number the carve
	 * already used, and a room's size and the group standing in it would be
	 * related for no reason anybody chose.
	 */
	static constexpr int32 PopulationSalt = 0x706F70;

	/**
	 * Decides what stands where on a floor.
	 *
	 * IT TOOK NO BRIEF UNTIL 2026-09-07, so nothing it decided could depend on
	 * which dungeon the floor belonged to. Two of the seven dungeon sub-types
	 * are rules about what a floor holds and neither could be written here.
	 * Issue #41.
	 *
	 * A DEFAULT BRIEF IS AN ORDINARY FLOOR, and every caller that does not name
	 * a dungeon gets exactly the behaviour there was before: creatures in
	 * separated groups spread over the floor, and no boss.
	 *
	 * @param Plan  a built floor. An unbuilt one gives an empty population.
	 * @param Scale multiplies the density. 0 empties the floor, which is what
	 *              `Cataclysm.DungeonEnemyScale 0` is for. Negative is clamped
	 *              to 0, because a negative count is not a floor with anything
	 *              on it.
	 * @param Brief what this floor of this dungeon is. Its `bOneWave` gathers
	 *              the creatures into one crowd instead of spreading them, its
	 *              `bWaveWalksIn` forms that crowd around the outside of the
	 *              floor instead of at its far end, and its `bBossAtTheExit`
	 *              stands a Gatekeeper on the way down. The density is not
	 *              touched by any of them: a boss is one creature beyond what
	 *              the density asked for, not one of them.
	 * @param NoCreatureOn cells no creature may be placed on, for a barrier that
	 *              will stand there. Issues #1820 and #41. The cells stay
	 *              walkable: the count wanted still comes from every walkable
	 *              cell and a creature may still stand beyond them. A group's
	 *              middle is not put on one and no member stands on one. The
	 *              boss is not moved by it. Empty, which is the default, changes
	 *              nothing, draw for draw.
	 */
	static FCataclysmFloorPopulation Populate(
		const FCataclysmFloorPlan& Plan, float Scale = 1.0f,
		const FCataclysmFloorBrief& Brief = FCataclysmFloorBrief(),
		const TSet<FIntPoint>& NoCreatureOn = TSet<FIntPoint>());
};
