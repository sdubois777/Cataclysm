// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmDungeonModifier.h"
#include "Empire/CataclysmRoster.h"

/**
 * What a dungeon is, as much of it as building one of its floors needs.
 *
 * WHY THIS EXISTS. Nothing that generated a floor had ever asked what dungeon
 * the floor belonged to. `FCataclysmFloorRequest` carries a seed, a floor number
 * and a layout; `FCataclysmFloorPopulator::Populate` takes a plan and a density
 * multiplier. Neither can name the dungeon, so no rule that depends on the
 * dungeon could be written anywhere in the floor pipeline, and none was: seven
 * dungeon sub-types were rolled onto every dungeon a surge made and not one of
 * them changed a floor. Issue #41.
 *
 * IT IS THE INPUT SIDE OF THE SEAM AND `FCataclysmFloorBrief` IS THE OUTPUT.
 * `FCataclysmDungeonFloorRules::BriefFor` is the only thing that turns one into
 * the other, so every rule about what a dungeon does to its floors is in one
 * place and each is a function that can be called with a struct built by hand.
 *
 * A COPY RATHER THAN A POINTER TO `FCataclysmDungeon`. The dungeon record lives
 * in `CataclysmEmpire` and carries a city, a timer, resolution damage and a
 * spawn day, none of which a floor has any business reading. This carries the
 * eight fields that decide what a floor holds and nothing else, which is the
 * same reason `FCataclysmDungeonModifier` copies three columns of the modifier
 * table instead of taking the row.
 */
struct CATACLYSM_API FCataclysmDungeonIdentity
{
	/** Whether it is War's siege, whose floors each ask something of their own (`FCataclysmDungeon::IsTheSiege`). */
	bool bTheSiege = false;

	/** The dungeon's seed. Every floor of one dungeon is derived from it. */
	int32 DungeonSeed = 0;

	/** How many floors deep it is. The last one is its bottom. */
	int32 TotalFloors = 1;

	/**
	 * What it does differently.
	 *
	 * EVERY DUNGEON A SURGE MAKES HAS ONE. The project owner ruled on
	 * 2026-09-05 that no dungeon is plain, and `UCataclysmSurgeScheduler`'s
	 * spawn weights carry no entry for `None`. `None` is still reachable and
	 * still means "an ordinary floor": it is what a dungeon built by hand in a
	 * test carries, and what pressing Play in `L_Dungeon` gives you.
	 */
	ECataclysmDungeonSubType SubType = ECataclysmDungeonSubType::None;

	/** Which family carves an ordinary floor of it. */
	ECataclysmFloorLayout Layout = ECataclysmFloorLayout::Halls;

	/**
	 * Whether `Layout` is to be kept as it is: it was typed at the console (`Cataclysm.DungeonLayout`), or no empire
	 * dungeon is bound, so it is the sandbox's or a test's setting. Otherwise one dungeon in three is a cavern
	 * (`FCataclysmDungeonFloorRules::LayoutFor`). Issue #3036.
	 */
	bool bLayoutChosenByHand = false;

	/**
	 * Whether the dungeon carries a row that works only on a Halls floor: gated shortcuts (Warzone Control Points,
	 * Soul Chains, The Labrynth) or sections (Lightforged Walls, Fragmented Reality). Such a dungeon is never made a
	 * cavern. The game mode answers it from the dungeon's modifiers. Issue #3036.
	 */
	bool bNeedsHalls = false;

	/** The place every floor of it is, whatever `Layout` says (`FCataclysmDungeon::Place`), 2026-12-23. */
	ECataclysmDungeonPlace Place = ECataclysmDungeonPlace::Carved;

	/** The run's difficulty tier, 1 to 8. It sets how many modifiers a floor carries. */
	int32 DifficultyTier = 1;

	/**
	 * The modifiers the dungeon itself drew, as row keys of the modifier table.
	 *
	 * DRAWN ONCE FOR THE WHOLE DUNGEON BY `UCataclysmEmpireRun::GiveModifiers`,
	 * which is where they still belong. What this seam adds is that a floor's
	 * modifiers need not be these: see `FCataclysmFloorBrief::Modifiers`.
	 */
	TArray<FName> Modifiers;

	/** The sum of those modifiers' danger scores. */
	float ModifierScore = 0.0f;

	/**
	 * Every modifier a floor of this dungeon may draw, already narrowed to the
	 * Cataclysms the run is facing.
	 *
	 * NEEDED ONLY BY THE RULES THAT RE-DRAW. A dungeon whose floors all carry
	 * the dungeon's own modifiers never reads it, so leaving it empty is a real
	 * answer and not missing data -- it is what a headless test that never
	 * loaded the modifier DataTable has, and every rule here still works.
	 * `UCataclysmDungeonModifierRules::PoolFor` is what narrows it.
	 */
	TArray<FCataclysmDungeonModifier> ModifierPool;

	/**
	 * Every row of the modifier table that does something in play, built or partly built, whatever Cataclysm it is.
	 *
	 * READ ONLY BY REALITY TWISTER, whose row the owner decided on 2026-09-26 draws "one random dungeon modifier from
	 * any Cataclysm ... even one this dungeon could not otherwise draw". Filled by `EnterEmpireDungeon` from the whole
	 * table; empty is the same real answer `ModifierPool` gives, and a floor carrying Reality Twister then draws
	 * nothing more.
	 */
	TArray<FCataclysmDungeonModifier> EveryBuiltModifier;

	/**
	 * Rows the last floor does not have though the dungeon carries them, because nothing of theirs finds a place on it: the
	 * Siege Commander's field (`UCataclysmDungeonModifierRules::RowsTheCommandersFieldNeverHas`). Empty for every other dungeon.
	 */
	TArray<FName> NeverOnTheLastFloor;

	/**
	 * Whether the floor asked about is the dark floor a fall into a chasm leads to (`Void_Those_in_the_Dark`).
	 * Issues #1820 and #41, ruled 2026-10-09.
	 *
	 * FALSE FOR EVERY FLOOR BUT THAT ONE. `ACataclysmDungeonGameMode::DungeonIdentity` sets it from the one flag a
	 * fall sets, and nothing else does. READ ONLY BY `BossAtTheExit`, which answers no on the dark floor. The
	 * dark floor's own draws come from `DungeonSeed`, which the game mode hands over already mixed with
	 * `FCataclysmDungeonFloorRules::DarkFloorSalt` for that floor; this field mixes nothing.
	 */
	bool bTheDarkFloor = false;

	/**
	 * Whether the floor belongs to a dungeon of the empire. Set by `ACataclysmDungeonGameMode::DungeonIdentity`; false on a
	 * floor opened without one, whose stairs go down for ever. READ ONLY BY `BossAtTheExit`: a dungeon of the empire has
	 * its final boss although it is one floor deep. 2026-12-30.
	 */
	bool bOfTheEmpire = false;

	/**
	 * The seed of the dungeon as a whole, which an Ascendant's Edicts are drawn
	 * on, or nought for "the same as `DungeonSeed`". Since 2026-10-22.
	 *
	 * NOT THE FLOOR'S SEED AND NOT THE DARK FLOOR'S. The Edicts are drawn once
	 * for the whole dungeon, so floor N holds floor N-1's, and the empire draws
	 * the same order from `FCataclysmDungeon::WalkSeed` for the Edict an
	 * Ascendant leaves on its city. `ACataclysmDungeonGameMode::DungeonIdentity`
	 * sets it to the dungeon's own seed, which on the dark floor a fall leads
	 * to is not `DungeonSeed`. A struct built by hand leaves it at nought.
	 */
	int32 EdictSeed = 0;

	/**
	 * How many bosses the dungeon holds: `FCataclysmDungeon::Bosses`, copied across by
	 * `ACataclysmDungeonGameMode::EnterEmpireDungeon`. Issue #1466.
	 *
	 * ONE FOR EVERY DUNGEON BUT A FALLEN CITY, which holds one per dungeon that was standing on it when it fell (the
	 * owner, 2026-09-06, #1324). READ ONLY BY `BossAtTheExit`, which spreads them evenly down the floors. A struct
	 * built by hand, and a dungeon not entered from the empire, leaves it at one: a boss on the final floor alone.
	 */
	int32 Bosses = 1;

	/**
	 * Which Cataclysm sent the dungeon: `FCataclysmDungeon::Cataclysm`, copied across by
	 * `ACataclysmDungeonGameMode::BindEmpireDungeon` (as `DungeonCataclysm`). Slice B3 of the Death and War plan,
	 * 2026-11-25.
	 *
	 * EVERY CREATURE THE DUNGEON PLACES BELONGS TO IT: it deals this Cataclysm's damage type and draws its enemy
	 * modifiers from this Cataclysm's column and the Generic one, which is the design's rule ("drawn from its own
	 * Cataclysm's column and the Generic one", `docs/Cataclysm_GDD_v2.md`). The owner accepted it for the Demonic
	 * bodies standing in for Death's and War's on 2026-11-24 (the plan's Q16). `CreatureDamageTypeFor` turns it into
	 * the damage type; `FCataclysmFloorPopulator::PackKindsFor` reads it, through the brief, for the roster.
	 *
	 * `None` LEAVES EVERY CREATURE ITS CLASS'S OWN TYPE, which is Demonic: a dungeon built by hand in a test, and pressing
	 * Play in `L_Dungeon`. That is every creature the game placed before this field existed. A FALLEN CITY IS SENT BY
	 * NOBODY (`UCataclysmSurgeScheduler::MakeFallenCityDungeon`) and still carries one here: the Cataclysm that felled
	 * its city (`FCataclysmCity::FellTo`), or the run's newest active one when the city records nobody, which
	 * `ACataclysmDungeonGameMode::BindEmpireDungeon` gives it, ruled on 2026-11-25 and wired in bundle 4.
	 *
	 * NOT SAVED HERE OR ANYWHERE NEW: a resumed walk binds the saved empire dungeon again, and its `Cataclysm` is saved,
	 * the way `ACataclysmDungeonGameMode::DungeonCityTier` comes back.
	 */
	ECataclysmType Cataclysm = ECataclysmType::None;

	/**
	 * Whether every floor of the dungeon is an arena: a Cataclysm dungeon (`ECataclysmDungeonType::Cataclysm`), whose
	 * floors are one sealed room per active Cataclysm with that Cataclysm's boss in it. Slice S3 of
	 * `docs/Proposal_Cataclysm_Boss_Room.md`, 2026-12-04. Set by `ACataclysmDungeonGameMode::DungeonIdentity`.
	 *
	 * IT OVERRIDES THE SUB-TYPE AND THE MODIFIERS. An arena is its Cataclysm's room (`LayoutFor`: the graveyard for
	 * Death, the colosseum for War, the round black Nexus room for the Void, the round Cataclysm boss room for every
	 * other, issue #3037) with a boss at its exit, the stairs on its centre, with no wave and no modifier: the
	 * coordinating session's ruling of 2026-12-04 is that an arena holds no floor modifier and no floor object, and
	 * every floor object is placed by a modifier row. See `BriefFor`.
	 */
	bool bCataclysmArenas = false;

	/**
	 * Which Cataclysm's arena this floor is, on a floor of a Cataclysm dungeon: arena N belongs to the Nth Cataclysm of
	 * the dungeon's arena list, which may not be the Cataclysm that sent the dungeon (`Cataclysm`). Set by
	 * `ACataclysmDungeonGameMode::DungeonIdentity` from `CataclysmTheBossBelongsTo`, and `None` on every other floor
	 * and in a struct built by hand. Read by `LayoutFor`, which gives Death's arena the walled graveyard
	 * (`ECataclysmFloorLayout::CataclysmGraveyard`, `docs/Proposal_Death_Cataclysm_Boss.md`, 2026-12-10), War's arena
	 * the oval colosseum (`ECataclysmFloorLayout::CataclysmColosseum`, `docs/Proposal_War_Cataclysm_Boss.md`), the
	 * Void's arena the round black room with five seals (`ECataclysmFloorLayout::CataclysmNexusRoom`, 2026-12-21) and
	 * every other arena the round room.
	 *
	 * A FIELD AND NOT A QUESTION TO THE GAME MODE, so the rules stay functions of a struct a test can build by hand.
	 */
	ECataclysmType ArenaCataclysm = ECataclysmType::None;

	/**
	 * The share of this dungeon's Common enemies that are rolled as a higher rank instead: the empire tree's Hunting
	 * Grounds, 0.025 a point (`FCataclysmEmpireTreePlayerBonuses::CommonEnemiesRaised`), the owner, 2026-12-30. 0
	 * outside a dungeon of the empire and in a struct built by hand, which draws at the rarity table's own weights.
	 * A FIELD AND NOT A QUESTION TO THE GAME MODE, for the reason `ArenaCataclysm` gives.
	 */
	float CommonEnemiesRaised = 0.0f;

	/**
	 * What the number of enemies on every floor of it is multiplied by: the empire tree's Crowded Halls and the city's
	 * upgrade, added up, and Quality over Quantity's quarter off that, held between a half and one and a half
	 * (`UCataclysmEmpireTree::EnemiesTimesFor`), 2027-01-01. One outside a dungeon of the empire.
	 */
	float EnemiesTimes = 1.0f;

	/** The chance, from nought to one, that a floor of it that is not the last ends with a boss: the empire tree's Lords of
	 *  the Deep, 2027-01-01. Read by `BossAtTheExit`, which says where it does not count. */
	float FloorBossChance = 0.0f;

	/** Whether it is a Quest dungeon, whose floors have goals of their own. Read by `BossAtTheExit`. */
	bool bQuest = false;
};

/**
 * What one floor of one dungeon is, decided before anything is built.
 *
 * WHAT IT IS FOR. It is the one thing the floor pipeline reads that knows which
 * dungeon it is building for. `FCataclysmFloorGenerator::Generate` takes its
 * layout, `FCataclysmFloorPopulator::Populate` takes the rest, and
 * `UCataclysmEnemyScore` reads its modifier score off the game mode. A rule that
 * cannot be said in these fields is a rule this seam cannot carry, which is a
 * useful thing to be able to say plainly.
 *
 * A DEFAULT-CONSTRUCTED ONE IS AN ORDINARY FLOOR: Halls, no modifiers, no boss,
 * not a wave. That is what every caller that does not name a dungeon gets, and
 * it is the behaviour the floor pipeline had before this existed.
 */
struct CATACLYSM_API FCataclysmFloorBrief
{
	/** Which floor of the dungeon this describes, counted from 1. */
	int32 FloorNumber = 1;

	/** Which family carves it. */
	ECataclysmFloorLayout Layout = ECataclysmFloorLayout::Halls;

	/** What War's siege asks on this floor: nothing in every other dungeon and on the dark floor. */
	ECataclysmSiegePart Siege = ECataclysmSiegePart::None;

	/**
	 * The modifiers in force on THIS floor, as row keys.
	 *
	 * **THIS IS THE FIELD THAT MADE THE SEAM NECESSARY.** A dungeon's modifiers
	 * were drawn once and stored on the dungeon, so "Dungeon modifiers change
	 * every floor" -- the whole of what the design gives the Volatile sub-type
	 * -- could not be said at all. Making them a per-floor quantity is what
	 * lets it be said, and it is why the rules take a floor number.
	 *
	 * USUALLY THE DUNGEON'S OWN, and that is not a special case being handled:
	 * an ordinary dungeon's floors all carry the same list, which is exactly
	 * what a per-floor quantity that never changes looks like.
	 */
	TArray<FName> Modifiers;

	/** The sum of those modifiers' danger scores, for the enemy score model. */
	float ModifierScore = 0.0f;

	/**
	 * The row Reality Twister added to this floor, or none. Also in `Modifiers`; kept apart so the floor panel can name
	 * it. Issues #1820 and #41.
	 */
	FName TwistedIn = NAME_None;

	/**
	 * The one rule change Rule of Chaos drew for this floor: one of `FCataclysmDungeonFloorRules::RuleOfChaos...`, or
	 * `RuleOfChaosNoChange` on a floor not carrying the row. NOT a row and NOT in `Modifiers`: it is which of the row's
	 * three changes is in force here. Drawn by `ModifiersFor`. Issues #1820 and #41.
	 */
	int32 RuleOfChaosChange = 0;

	/**
	 * Unstable Dimensions' new reality on this floor: the Generic enemy modifier every creature placed here is given, or
	 * none -- on floor 1, on a floor not carrying the row, or when the enemy-modifier table will not load. NOT in
	 * `Modifiers`, which are dungeon rows; this is a creature's. Ruled 2026-10-01; see `ModifiersFor`'s rule 3.
	 */
	FName EveryCreatureModifier = NAME_None;

	/**
	 * Whether a boss stands at this floor's exit.
	 *
	 * TRUE ON THE LAST FLOOR OF EVERY DUNGEON, which is the design's universal
	 * rule -- "Every dungeon has a boss on the final floor",
	 * `docs/Cataclysm_GDD_v2.md` section VIII -- and true on EVERY floor of an
	 * Elite dungeon, which is the whole of what the design gives that sub-type.
	 *
	 * AT THE EXIT AND NOT SOMEWHERE ON THE FLOOR. "Every floor ends with a boss
	 * fight" names where it stands as well as that it is there: the end of a
	 * floor is the way down off it.
	 */
	bool bBossAtTheExit = false;

	/**
	 * Whether this floor's creatures are one wave rather than several
	 * encounters spread over it.
	 *
	 * THE POPULATION PASS ALREADY NAMED BOTH OPTIONS. Its
	 * `LeastCellsBetweenPacks` exists so "a floor reads as a series of
	 * encounters rather than as one crowd that arrives together" -- its own
	 * words. A wave is the other one of those two, so this is the case that
	 * rule is turned off for, and the creatures are gathered around one point
	 * instead of scattered.
	 */
	bool bOneWave = false;

	/**
	 * Whether this floor's creatures arrive around the outside of the arena and
	 * run at the player, rather than standing gathered at its far end.
	 *
	 * THE PROJECT OWNER'S RULE, 2026-09-07: "Horde dungeons are basically
	 * arenas, they should be one big open space with all of the enemies spawning
	 * around the outside and rushing you." It is a different placement from
	 * `bOneWave` and not a stronger version of it: a gathered wave stands at one
	 * point and this one rings the rim, so a player cannot walk around it.
	 *
	 * `bOneWave` IS STILL TRUE ALONGSIDE IT for a Horde floor, because the
	 * creatures are still one body rather than separated encounters --
	 * `LeastCellsBetweenPacks` is off either way. The two flags answer different
	 * questions: whether the floor is one crowd, and where that crowd forms.
	 */
	bool bWaveWalksIn = false;

	/**
	 * The share of each pack a Horde wave places: half of every pack, rounded down and never below one creature, with
	 * the SAME NUMBER OF PACKS as before. THE PROJECT OWNER'S RULINGS, 2026-11-28, issue #2992. From a playtest of the
	 * packaged game, verbatim: "we need to change horde dungeons. I think we should halve the enemies that spawn in, and
	 * maybe make each wave more of a trickle in instead of all at once. It's impossible right now." And, when halving
	 * the count of creatures was measured to leave a small floor's wave bunched on one side rather than around the
	 * outside, the owner's answer, verbatim: "Halve pack size (Rec.)".
	 *
	 * Applied by `FCataclysmFloorPopulator::Populate` on a floor whose wave walks in (`bWaveWalksIn`), and nowhere
	 * else, so an ordinary floor does not change. The density's count (the population's `Wanted`) still
	 * decides how many packs are placed, so the packs stand on as many points of the rim as a full wave's would. The
	 * boss is not a pack and is kept. A pack's escort, one creature, is not halved.
	 */
	static constexpr float HordeWavePackShare = 0.5f;

	/** One dungeon in this many is carved as caverns. Issue #3036, the coordinating session's ruling of 2026-12-02. */
	static constexpr int32 CavernsOneDungeonIn = 3;

	/** Mixed into the dungeon's seed to draw whether it is a cavern, so the draw is its own. Issue #3036. */
	static constexpr int32 CavernsSalt = 0x636176;

	/**
	 * Whether this floor is the same space the floor before it was.
	 *
	 * **THIS IS WHAT MAKES A HORDE DUNGEON ONE ARENA.** The design sentence is
	 * "Two enemy waves for each floor.", and the owner's rule is
	 * that a Horde dungeon is "one big open space". Both are true at once only
	 * if the waves come into one arena rather than ten separate carves: a
	 * 10-floor Horde dungeon is 20 waves, and it is worth and costs to walk what
	 * 10 floors do. What this seam calls a floor is a wave in a Horde.
	 *
	 * WHAT THE GAME MODE DOES WITH IT. It does not re-carve the floor, does not
	 * clear what is lying on it, does not move the player back to the entrance,
	 * and places no stairs. Going down a floor becomes the next wave arriving.
	 *
	 * FALSE ON FLOOR 1 OF EVEN A HORDE DUNGEON, because the arena has to be
	 * carved once before it can be kept.
	 */
	bool bSameArenaAsLastFloor = false;

	/**
	 * Which floor number's geometry this floor is carved from.
	 *
	 * USUALLY ITS OWN, and then this is just `FloorNumber` again. **A HORDE
	 * DUNGEON'S IS ALWAYS 1**, because every one of its floors is the same
	 * arena and an arena carved from floor 5's seed is a different shape from
	 * one carved from floor 1's.
	 *
	 * **`bSameArenaAsLastFloor` IS NOT ENOUGH ON ITS OWN AND THAT IS THE POINT
	 * OF THIS FIELD.** That one says to keep the floor already standing, which
	 * works while the player is playing and does nothing when there is no floor
	 * standing to keep -- loading a save taken on wave 5 builds a floor from
	 * nothing, and without this it would build floor 5's shape and drop the
	 * player into an arena they had never been in.
	 */
	int32 CarvedAsFloorNumber = 1;

	/**
	 * What this floor's creatures multiply the distance they notice a target by.
	 *
	 * ONE, AND NOT ZERO, ON AN ORDINARY FLOOR. It multiplies rather than
	 * replaces, so every creature keeps the notice radius it was given -- the
	 * design deliberately gives each its own, because "a Hellhound that charges
	 * and a Corrupted Sentinel that shoots from 14 metres cannot share one number", which
	 * is `ACataclysmEnemyCharacter::MeleeReachCm`'s own note.
	 *
	 * A HORDE FLOOR IS THE ONLY THING THAT MOVES IT. The owner's rule is that in
	 * a Horde dungeon "enemies should also get a much larger aggro range, so
	 * they all always run towards the player". Carrying it on the brief is what
	 * keeps it from leaking: no creature's own default is touched, so the same
	 * Imp in an ordinary dungeon notices at the distance it always did.
	 */
	float SightRadiusMultiplier = 1.0f;

	/**
	 * Which Cataclysm sent the dungeon this floor belongs to: `FCataclysmDungeonIdentity::Cataclysm`, unchanged on
	 * every floor. Slice B3, 2026-11-25.
	 *
	 * READ BY THE POPULATION PASS for which roster the floor's groups are drawn from
	 * (`FCataclysmFloorPopulator::PackKindsFor`), which is the Demonic seven for every Cataclysm until Death's and
	 * War's own creatures exist. A default-constructed brief carries `None`, which draws the same roster.
	 */
	ECataclysmType Cataclysm = ECataclysmType::None;

	/**
	 * Whether this floor is one of a Cataclysm dungeon's arenas: `FCataclysmDungeonIdentity::bCataclysmArenas`. Slice
	 * S3, 2026-12-04. READ BY THE POPULATION PASS, which places the boss and nothing else on it
	 * (`FCataclysmFloorPopulator::Populate`).
	 */
	bool bArena = false;

	/**
	 * Which Cataclysm's arena this floor is: `FCataclysmDungeonIdentity::ArenaCataclysm`, `None` on every floor that is
	 * not an arena (`docs/Proposal_Death_Cataclysm_Boss.md`, 2026-12-10).
	 */
	ECataclysmType ArenaCataclysm = ECataclysmType::None;

	/**
	 * `FCataclysmDungeonIdentity::CommonEnemiesRaised`, for everything that rolls a rank on this floor: a creature the
	 * floor places, a wave, an ambush or a summons without a set rank (`ACataclysmGameMode::RarityStepFor`), a War
	 * squad's rung (`FCataclysmFloorPopulator::DrawWarSquadRung`) and a Hollow seal's waves. A creature with a set rank
	 * is not touched.
	 */
	float CommonEnemiesRaised = 0.0f;

	/** `FCataclysmDungeonIdentity::EnemiesTimes`, for the one place that works out how many enemies a floor or a wave
	 *  holds (`FCataclysmFloorPopulator::Populate`). */
	float EnemiesTimes = 1.0f;

	/**
	 * `Modifiers` without the row the arena's room carries of itself (`FCataclysmDungeonFloorRules::RoomModifierOf`):
	 * the modifiers the run rolled, which is what the empire tree counts as active. THE COORDINATING SESSION'S RULING
	 * OF 2026-12-10, under the owner's delegation: the Death arena's Necrotic Ground is the room and not a modifier the
	 * player chose to face, so it gives no magic find and `ModifiersActive` leaves it out. On every other floor this is
	 * `Modifiers` itself.
	 */
	TArray<FName> ModifiersTheRunRolled() const;
};

/**
 * What a dungeon does to the floors it generates.
 *
 * **THIS IS THE SEAM, AND IT HAS FOUR USERS.** Three dungeon sub-types and one
 * of the 123 dungeon modifiers. Every one of them is a rule of the form "this
 * dungeon's floors are not like an ordinary dungeon's", and before this existed
 * there was nowhere to write one down. Issue #41.
 *
 * | User | What the design says | Which field carries it |
 * | :-- | :-- | :-- |
 * | Volatile sub-type | "Dungeon modifiers change every floor." | `Modifiers`, `ModifierScore` |
 * | Elite sub-type | "Every floor ends with a boss fight." | `bBossAtTheExit` |
 * | Horde sub-type | "Two enemy waves for each floor.", and the owner's four rules of 2026-09-07 | `Layout`, `bOneWave`, `bWaveWalksIn`, `bSameArenaAsLastFloor`, `SightRadiusMultiplier` |
 * | Unstable Dimensions modifier | "Every time you clear a floor ... a new, random modifier ... on the next floor." | `Modifiers`, `ModifierScore` |
 *
 * TWO USERS SHARE ONE FIELD AND DO DIFFERENT THINGS WITH IT, which is the point
 * of the last row being here. Volatile replaces a floor's modifier list; the
 * Unstable Dimensions modifier adds one to it. Both are per-floor modifier
 * rules and neither could be written before.
 *
 * A PLAIN CLASS OF STATICS OVER PLAIN STRUCTS, the shape
 * `FCataclysmFloorGenerator` and `FCataclysmFloorPopulator` next door already
 * use, and for the reason they give: the automation tests run with `-nullrhi`,
 * so a rule that can be called with a struct built by hand can be swept over a
 * thousand floors and a rule that needs a world cannot. Nothing here spawns
 * anything, reads a DataTable or touches a `UObject`.
 *
 * **IT IS IN THIS MODULE AND NOT IN `CataclysmEmpire`, WHICH IS THE OPPOSITE
 * ARRANGEMENT FROM `UCataclysmDungeonModifierRules`, AND FOR THE OPPOSITE
 * REASON.** Those rules had to be readable BY the empire layer, so they went
 * there and the DataTable row was left behind. These rules have to name
 * `ECataclysmFloorLayout`, which is a fact about how a floor is carved and is
 * declared in `Dungeon/CataclysmFloorPlan.h` here. The dependency runs one way
 * -- `Cataclysm` may use `CataclysmEmpire` and not the reverse,
 * `CataclysmEmpire.Build.cs` says so -- so a rule that names both a sub-type
 * and a layout can only live on this side of the line.
 */
class CATACLYSM_API FCataclysmDungeonFloorRules
{
public:
	// ----------------------------------------------------------------------
	// The whole answer
	// ----------------------------------------------------------------------

	/**
	 * What floor `FloorNumber` of this dungeon is.
	 *
	 * @param Dungeon     what the dungeon is. A default-constructed one gives an
	 *                    ordinary floor
	 * @param FloorNumber counted from 1. Below 1 is clamped, the way
	 *                    `ACataclysmDungeonGameMode::GoToFloor` clamps it
	 */
	static FCataclysmFloorBrief BriefFor(const FCataclysmDungeonIdentity& Dungeon,
										 int32 FloorNumber);

	// ----------------------------------------------------------------------
	// The rules it is made of, each callable on its own so each can be tested
	// ----------------------------------------------------------------------

	/**
	 * Which family carves this floor.
	 *
	 * **HORDE IS ALWAYS ONE OPEN SPACE.** `ECataclysmFloorLayout::Arena`'s own
	 * comment has said "What a Horde floor is, and what a boss floor wants"
	 * since the layout families were built, and nothing had ever made it true.
	 * A wave of creatures in a warren of rooms is not a wave; it is the ordinary
	 * floor with the rooms full.
	 *
	 * **ONE DUNGEON IN THREE IS A CAVERN**, issue #3036: the owner, 2026-12-02, "we need to make the floors actually
	 * procedurally generated. Right now they seem mostly the same", and the coordinating session ruled Caverns for one
	 * dungeon in three. Every floor of a dungeon shares its layout; which dungeons are caverns is drawn from the
	 * dungeon's seed (`CavernsOneDungeonIn`). A layout chosen by hand is kept, and a dungeon that needs Halls
	 * (`FCataclysmDungeonIdentity::bNeedsHalls`) keeps Halls.
	 */
	static ECataclysmFloorLayout LayoutFor(const FCataclysmDungeonIdentity& Dungeon,
										   int32 FloorNumber);

	/**
	 * Whether a boss stands at this floor's exit.
	 *
	 * TWO RULES, AND THE SECOND DOES NOT REPLACE THE FIRST. Every dungeon has a
	 * boss on its final floor; an Elite dungeon has one on every floor,
	 * including the final one. So an Elite dungeon of eight floors holds eight
	 * bosses and an ordinary one holds one.
	 *
	 * AND A FALLEN CITY HOLDS AS MANY AS IT COUNTS, SPREAD EVENLY. Issue #1466,
	 * the owner's answer of 2026-10-29, "Spread evenly": boss i of B stands at
	 * the exit of floor ceil(i x floors / B), so the last is on the final floor;
	 * at most one on a floor, and every one is the Gatekeeper fight. A count of
	 * one, which every other dungeon has, gives the final floor alone. A count
	 * above the floors is held to one per floor; a Fallen City's floors are never
	 * fewer than its bosses (`CataclysmSurge.cpp`), so that is a guard only.
	 *
	 * A DUNGEON WITH NO BOTTOM HAS NO LAST FLOOR AND SO HAS NO BOSS, which is
	 * reachable and is not a fault: pressing Play in `L_Dungeon` descends for
	 * ever, and `ACataclysmDungeonGameMode::IsOnTheLastFloor` says the same
	 * thing about the same case. An Elite dungeon still has one on every floor,
	 * because that rule does not depend on where the bottom is.
	 */
	static bool BossAtTheExit(const FCataclysmDungeonIdentity& Dungeon,
							  int32 FloorNumber);

	/**
	 * Where the `One`-th of `Count` things spread evenly down `TotalFloors` floors stands: floor
	 * ceil(One x TotalFloors / Count), so the last of them is on the final floor.
	 *
	 * THE SPREAD THE OWNER CHOSE FOR A FALLEN CITY'S BOSSES on 2026-10-29 (issue #1466, "Spread evenly"), and the one
	 * the owner chose for a Rift's four altars on 2026-11-24 (issue #51). Both rules call this, so the two cannot come
	 * apart. NOT HELD TO ONE A FLOOR HERE: a caller that wants that passes a `Count` no larger than `TotalFloors`, as
	 * both do. Nought for a `Count` below one.
	 */
	static int32 SpreadFloorOf(int32 One, int32 Count, int32 TotalFloors);

	// ----------------------------------------------------------------------
	// A Rift's four altars: the Demonic Quest dungeon, issue #51 slice B1
	// ----------------------------------------------------------------------

	/**
	 * How many altars a Rift holds. `docs/Cataclysm_GDD_v2.md` section XI, Hell on Earth: "destroy the four altars
	 * powering each one". `tools/tests/test_a_rifts_four_altars.py` holds this to that sentence.
	 */
	static constexpr int32 RiftAltars = 4;

	/**
	 * Which floor of a Rift `TotalFloors` deep altar `Altar` (counted from 1) stands on, or nought when there is no
	 * such altar or no such floor.
	 *
	 * THE OWNER'S RULING OF 2026-11-24 (issue #51, Q2), VERBATIM: "One per floor, spread (Recommended)", that is
	 * "Altar *i* on floor ceil(*i* x floors / 4), the spread ruled for a Fallen City's bosses on 2026-10-29 (#1466); a
	 * Rift of fewer than four floors puts the rest on its last floor."
	 *
	 * SO, AS THE FALLEN CITY'S BOSSES ARE, AT MOST ONE A FLOOR, AND THE REST ON THE LAST. Of four altars and F floors,
	 * min(4, F) are spread by `SpreadFloorOf`, one a floor, and the remaining 4 - min(4, F) stand on floor F. From four
	 * floors on that is ceil(i x F / 4) for every altar. Below four it is altar i on floor i and the rest on the last:
	 * 1, 2, 2, 2 for a Rift of two floors. A READING OF THE RULING, stated so it can be checked: the bare formula would
	 * give 1, 1, 2, 2 there, two on the first floor, which is not "one per floor" and leaves no "rest" for the last.
	 *
	 * A RIFT IS FOUR FLOORS DEEP, the owner's ruling later the same day: "A Rift is a Quest dungeon of exactly 4 floors,
	 * one altar on each floor (this replaces the altar spread ceil(i x floors / 4), which now always gives one per
	 * floor)." At four floors this gives 1, 2, 3, 4. THE SPREAD IS KEPT FOR ANY OTHER DEPTH, ruled by the coordinating
	 * session that evening: a Quest dungeon Demonic rolled before the empire made Rifts four floors deep (slice B2) was 20 to
	 * 70 floors deep.
	 */
	static int32 RiftAltarFloor(int32 TotalFloors, int32 Altar);

	/** How many of a Rift's altars stand on `FloorNumber` of a Rift `TotalFloors` deep, by `RiftAltarFloor`. */
	static int32 RiftAltarsOnFloor(int32 TotalFloors, int32 FloorNumber);

	/**
	 * How many of a Rift's altars stand on floors above `FloorNumber`, by `RiftAltarFloor`. Every one of them has
	 * fallen by the time the player stands on `FloorNumber`: each seals its floor's stairs while it stands, and no chasm
	 * opens on a floor holding one (`ACataclysmDungeonGameMode::PlaceTheChasms`).
	 */
	static int32 RiftAltarsAboveFloor(int32 TotalFloors, int32 FloorNumber);

	/** The first floor below `FloorNumber` of a Rift `TotalFloors` deep that holds an altar, or nought when none does. */
	static int32 NextRiftAltarFloorAfter(int32 TotalFloors, int32 FloorNumber);

	/**
	 * Whether this floor's creatures arrive as one wave.
	 *
	 * ONE OF THIS SEAM'S FLOORS IS ONE WAVE. The design counts
	 * "Two enemy waves for each floor." since 2027-01-01, so the game mode asks
	 * for twice as many of them as the dungeon has floors
	 * (`FCataclysmDungeon::FloorsWalked`): ten floors are twenty waves.
	 *
	 * **THE TWENTY WAVES ARE FOUGHT IN ONE ARENA, AND THAT COSTS THE DUNGEON
	 * NOTHING.** `SameArenaAsLastFloor` is what keeps the space the same from
	 * one wave to the next. The worry that made this comment argue the other way
	 * until 2026-09-07 was that "one arena with twenty waves in it" would make
	 * the dungeon one floor deep, and `CLAUDE.md` is explicit that depth and
	 * reward are the same axis. It does not, because the floor count is not
	 * touched: the player still walks twenty floors, still spends twenty floors'
	 * worth of days, and the dungeon is still worth what twenty floors are
	 * worth. What changed is only that the floors are not twenty separate
	 * carves.
	 */
	static bool OneWave(const FCataclysmDungeonIdentity& Dungeon,
						int32 FloorNumber);

	/**
	 * Whether this floor's creatures arrive around the outside and run inward.
	 *
	 * THE OWNER'S RULE, AND IT IS ABOUT WHERE THEY FORM rather than about how
	 * many there are. `OneWave` above says the floor's creatures are one body;
	 * this says that body rings the rim of the arena instead of standing at its
	 * far end. `CataclysmFloorRimDistances` is what "the outside" means.
	 */
	static bool WaveWalksIn(const FCataclysmDungeonIdentity& Dungeon,
							int32 FloorNumber);

	/**
	 * Whether this floor is the arena the floor before it was.
	 *
	 * TRUE FOR EVERY FLOOR OF A HORDE DUNGEON EXCEPT THE FIRST. The first
	 * carves the arena and the rest are waves into it, which is what makes a
	 * Horde dungeon one open space while its floor count stays what it was.
	 *
	 * A DUNGEON OF ONE FLOOR NEVER REACHES IT, because there is no floor before
	 * floor 1 to be the same space as.
	 */
	static bool SameArenaAsLastFloor(const FCataclysmDungeonIdentity& Dungeon,
									 int32 FloorNumber);

	/**
	 * Which floor number's geometry carves this floor.
	 *
	 * ONE FOR EVERY FLOOR OF A HORDE DUNGEON, and the floor's own number for
	 * everything else. See `FCataclysmFloorBrief::CarvedAsFloorNumber` for the
	 * case that needs it: a floor built from nothing after a save is loaded.
	 */
	static int32 CarvedAsFloorNumber(const FCataclysmDungeonIdentity& Dungeon,
									 int32 FloorNumber);

	/**
	 * What this floor's creatures multiply their notice radius by.
	 *
	 * ONE FOR EVERY SUB-TYPE BUT HORDE. That is the whole of rule 3 and the
	 * whole of what keeps it from leaking into other dungeons.
	 */
	static float SightRadiusMultiplierFor(const FCataclysmDungeonIdentity& Dungeon,
										  int32 FloorNumber);

	/**
	 * The damage type a creature of a dungeon sent by this Cataclysm deals, as `ACataclysmEnemyCharacter::DamageType`
	 * holds it: `UCataclysmRoster::NameFor`, "Death", "War", "Void". Slice B3, 2026-11-25.
	 *
	 * NAME_None FOR `None`, AND THAT IS NOT A DAMAGE TYPE TO WRITE: it means "leave the creature its class's own",
	 * which is Demonic. `UCataclysmRoster::NameFor` spells `None` as "None", which as an `FName` is `NAME_None`
	 * itself; a creature given it would draw from the Generic column alone and its blows would carry no type, so meet
	 * no resistance. The caller must not write it. See `ACataclysmDungeonGameMode::GiveTheDungeonsCataclysm`, the one
	 * writer on a floor.
	 *
	 * THE SAME NAME FOR ALL EIGHT, not only Death and War. The design's rule is the same for every Cataclysm, and the
	 * owner's acceptance of 2026-11-24 (the plan's Q16) gives its reason in those terms. A judgement, recorded in
	 * `docs/DECISIONS.md` (2026-11-25).
	 */
	static FName CreatureDamageTypeFor(ECataclysmType Cataclysm);

	/**
	 * How many of a wave may still be alive before the next one arrives.
	 *
	 * **THE ROUNDING IS DOWN, AND IT IS DERIVED RATHER THAN CHOSEN.** The
	 * owner's rule is that the next wave spawns "when there is only 10% or less
	 * of the previous wave remaining", so the question this answers is the
	 * largest whole number of survivors that is still 10% or less of what the
	 * wave spawned. For 40 that is 4, because 4 is exactly 10%. For 7 it is 0,
	 * because one survivor out of seven is 14.3% and 14.3% is not "10% or less".
	 * Rounding to nearest would answer 1 there and let the next wave in while
	 * more than a tenth of the last was standing, which is not what the rule
	 * says. Rounding down is the only rounding that makes the sentence true.
	 *
	 * **IT CANNOT SOFT LOCK, AND THAT IS WORTH SAYING BECAUSE IT IS THE OBVIOUS
	 * WAY TO GET THIS WRONG.** The answer is never below zero and never above
	 * the count itself, and zero survivors is always reachable: every creature
	 * the population pass places stands on a cell it has already proved can be
	 * walked to from the entrance, so there is no wave whose last member cannot
	 * be reached and killed. A threshold that rounded UP could leave a wave
	 * finished with survivors still standing, which is a different behaviour and
	 * not a lock; a threshold that could exceed the wave's own size would let
	 * every wave finish the instant it arrived, which is why it is clamped.
	 *
	 * @param WaveSpawned how many creatures the wave put on the floor. Zero or
	 *                    fewer answers zero, so an empty wave is finished rather
	 *                    than waiting for something that was never there.
	 */
	static int32 NextWaveArrivesAtOrBelow(int32 WaveSpawned);

	/**
	 * Which modifiers are in force on this floor, and what they are worth.
	 *
	 * THREE RULES IN ORDER, AND THEY COMPOSE RATHER THAN EXCLUDE EACH OTHER:
	 *
	 *   1. **An ordinary dungeon's floor carries the dungeon's own modifiers.**
	 *      Every floor carries the same list, which is the behaviour there was
	 *      before this function existed.
	 *   2. **A Volatile dungeon re-draws them for every floor.** The design
	 *      gives that sub-type one sentence -- "Dungeon modifiers change every
	 *      floor" -- and this is it. The count is the same count the dungeon
	 *      itself drew, `UCataclysmDungeonModifierRules::CountFor`, so a
	 *      Volatile dungeon is not carrying more modifiers than a plain one at
	 *      the same tier; it is carrying different ones on every floor.
	 *   3. **A floor carrying Unstable Dimensions imposes a new reality on its creatures.**
	 *      `Chaos_Unstable_Dimensions` in `game/Data/DungeonModifiers.csv`:
	 *      "Every time you clear a floor, the very fabric of the dungeon warps.
	 *      A new 'reality' is imposed, granting a new, random modifier to all
	 *      enemies on the next floor." CORRECTED 2026-10-01, as ruled: the reality
	 *      is one GENERIC ENEMY modifier, given to every creature placed on the
	 *      floor -- not a dungeon row added to the floor, which is what this rule
	 *      did until then -- and NONE ON FLOOR 1, where no floor has been cleared.
	 *      It is drawn LAST, after rule 4, from the floor's final list, so an
	 *      Unstable Dimensions that Reality Twister adds imposes a reality too, and
	 *      a Volatile floor that re-drew the row does. It adds nothing to the score.
	 *      Answered through `OutEveryCreatureModifier`.
	 *   6. **An Ascendant adds one Divine Edict a floor, up to four**, since
	 *      2026-10-22: `UCataclysmDungeonModifierRules::EdictsOnFloor`, beyond
	 *      the modifiers rules 1 and 2 left, passing over an Edict already
	 *      among them, on a stream of the dungeon's own (`EdictSeed`) and not
	 *      the floor's. Their danger scores are added to the floor's score.
	 *      AFTER RULE 2 AND BEFORE RULE 4, so Reality Twister never draws an
	 *      Edict already in force. Not a pool draw: a dungeon whose pools were
	 *      never filled still carries its Edicts, at a danger of nought.
	 *
	 * **THE DRAW IS SEEDED FROM THE FLOOR AND NOT FROM THE RUN.** Its stream
	 * comes from the dungeon's seed and the floor number, so the same floor of
	 * the same dungeon always carries the same modifiers -- a player who leaves
	 * and returns finds what they left -- and nothing here advances
	 * `UCataclysmEmpireRun::ModifierStream`. Taking these draws from that stream
	 * would shift every later draw the run makes, which the modifier slice's own
	 * `TheDrawDoesNotShiftAnythingElseTheRunRolls` was written to prevent.
	 *
	 * **AN EMPTY POOL LEAVES THE DUNGEON'S OWN MODIFIERS ALONE.** A run whose
	 * modifier pool was never filled -- every headless test, because filling it
	 * needs the DataTable -- gets a Volatile dungeon whose floors all carry the
	 * dungeon's list. That is the honest answer: there is nothing to re-draw
	 * from, so nothing changes.
	 *
	 * @param Dungeon        what the dungeon is
	 * @param FloorNumber    counted from 1
	 * @param OutModifiers   the row keys in force on this floor
	 * @param OutScore       the sum of their danger scores
	 * @param OutTwistedIn   when given, the row Reality Twister added, or none
	 * @param OutEveryCreatureModifier when given, Unstable Dimensions' new reality, or none
	 * @param OutRuleOfChaosChange when given, the rule change Rule of Chaos drew, or `RuleOfChaosNoChange`
	 */
	static void ModifiersFor(const FCataclysmDungeonIdentity& Dungeon,
							 int32 FloorNumber,
							 TArray<FName>& OutModifiers,
							 float& OutScore,
							 FName* OutTwistedIn = nullptr,
							 FName* OutEveryCreatureModifier = nullptr,
							 int32* OutRuleOfChaosChange = nullptr);

	// ----------------------------------------------------------------------

	/**
	 * The row key of the dungeon modifier that gives every creature of a floor after the first one more enemy modifier.
	 *
	 * A ROW KEY AND NOT A NEW ENUM, because the 123 modifiers are data and one
	 * of them behaving differently does not make it a different kind of thing.
	 * `Cataclysm.FloorBrief.TheModifierThatChangesAFloorIsARealRowOfTheTable` is
	 * what fails if this key stops naming a row of
	 * `game/Data/DungeonModifiers.csv`.
	 */
	static const TCHAR* UnstableDimensionsKey;

	/**
	 * The row key of the dungeon modifier that adds one row of any Cataclysm to each floor, drawn again on the next.
	 * Issues #1820 and #41. Decided by the owner on 2026-09-26; see `ModifiersFor`'s rule 4.
	 */
	static const TCHAR* RealityTwisterKey;

	/**
	 * The row key of the dungeon modifier whose floors each draw one rule change. Issues #1820 and #41.
	 *
	 * `Chaos_Rule_of_Chaos`: "The normal rules of the game are suspended within these dungeons. Gameplay mechanics and
	 * systems become randomized or altered, challenging players to adapt on the fly. This could involve changes to
	 * character attributes, skill behavior, or even unconventional victory conditions."
	 *
	 * THE SENTENCE IS WIDER THAN WHAT IS BUILT. What is built is three named changes, one drawn a floor, which the
	 * owner approved on 2026-10-08 "for now": the list may be revisited. Each floor draws ONE of them, evenly, on the
	 * floor's own stream, so the same dungeon seed and floor give the same change:
	 *
	 *   1. `RuleOfChaosSkillsPaidInHealth`, a change to character attributes: a skill costs no mana and costs
	 *      `UCataclysmDungeonModifierEffects::DesperateMeasuresHealthPercent` of current health instead, at any mana.
	 *   2. `RuleOfChaosKillsClearCooldowns`, a change to skill behaviour: every cooldown is
	 *      `UCataclysmDungeonModifierEffects::RuleOfChaosCooldownLongerPercent` longer, and each kill by the player
	 *      clears every cooldown and returns every spent use. The clearing has NO ROLL, as ruled on 2026-10-08:
	 *      see `ACataclysmDungeonGameMode::NoteDeathForRuleOfChaos`.
	 *   3. `RuleOfChaosStairsOpenByTime`, an unconventional victory condition: the stairs are sealed when the floor
	 *      begins and open `UCataclysmDungeonModifierEffects::RuleOfChaosStairsOpenAfterSeconds` later, whatever has
	 *      or has not been slain. See `ACataclysmDungeonGameMode::RuleOfChaosSealsTheStairs`.
	 *
	 * The three changes and every figure are labelled judgements by the coordinating session under the owner's
	 * delegation, 2026-10-08.
	 */
	static const TCHAR* RuleOfChaosKey;

	/**
	 * The dungeon modifier an arena's room carries of itself, whatever the run rolled, or `NAME_None`. The Death
	 * Cataclysm's arena, the graveyard, carries Necrotic Ground, every part of it but the boss's regeneration: the
	 * owner, 2026-12-09, "just make it so it always has necrotic ground then" and, asked which parts, "All but boss
	 * regen" (`docs/Proposal_Death_Cataclysm_Boss.md`). Every other arena carries nothing (the ruling of 2026-12-04).
	 * It adds nothing to the floor's modifier score, which stays 0, as every arena's does.
	 */
	static FName RoomModifierOf(ECataclysmType ArenaCataclysm);

	/** What `FCataclysmFloorBrief::RuleOfChaosChange` holds. Numbered from one so that nought is "none drawn". */
	static constexpr int32 RuleOfChaosNoChange = 0;
	static constexpr int32 RuleOfChaosSkillsPaidInHealth = 1;
	static constexpr int32 RuleOfChaosKillsClearCooldowns = 2;
	static constexpr int32 RuleOfChaosStairsOpenByTime = 3;

	/** How many changes the draw chooses between. The draw is even between them. */
	static constexpr int32 RuleOfChaosChanges = 3;

	/**
	 * Mixed into a floor's seed so a per-floor modifier draw is not taken from
	 * the numbers the carve or the creatures used.
	 *
	 * THE SAME DEVICE `FCataclysmFloorPopulator::PopulationSalt` USES and for
	 * the same stated reason: reusing the floor's seed directly would still be
	 * deterministic, and would also mean the first modifier drawn was decided by
	 * a number that already decided the size of a room.
	 */
	static constexpr int32 ModifierSalt = 0x6D6F64;

	/** Mixed with the dungeon's seed and a floor's number for Lords of the Deep's chance. */
	static constexpr int32 LordsOfTheDeepSalt = 0x6C6F7264;

	/**
	 * Mixed with the dungeon's seed for the dark floor a fall into a chasm leads to (`Void_Those_in_the_Dark`),
	 * so that floor is its own floor and not a copy of the floor its number names. Issues #1820 and #41, ruled
	 * 2026-10-09.
	 *
	 * THE DARK FLOOR CARRIES THE NUMBER OF THE FLOOR ITS STAIRS LEAD TO, and a floor is fixed by its dungeon seed
	 * and its number: the carve, the creatures, the gated shortcuts, Scarcity's slot and this file's draw of the
	 * floor's rows. So the seed is the one thing that can tell the two apart. `SeedOnTheDarkFloor` is the seed
	 * the game mode hands to all of them while the player is on the dark floor, and to none of them otherwise.
	 * The letters "dark".
	 */
	static constexpr int32 DarkFloorSalt = 0x6461726B;

	/** The seed a dungeon of this seed gives its dark floor: `SeedForFloor(DungeonSeed, DarkFloorSalt)`. */
	static int32 SeedOnTheDarkFloor(int32 DungeonSeed);

	/**
	 * How much of a wave may still be standing when the next one arrives.
	 *
	 * THE PROJECT OWNER'S FIGURE, 2026-09-07, VERBATIM: "the next wave should
	 * spawn when there is only 10% or less of the previous wave remaining".
	 * `NextWaveArrivesAtOrBelow` is what turns it into a count.
	 */
	static constexpr float NextWaveAtFractionRemaining = 0.10f;

	/**
	 * The smallest distance any designed creature notices a target from, in
	 * centimetres.
	 *
	 * WRITTEN DOWN HERE SO THE MULTIPLIER BELOW CAN BE CHECKED AGAINST IT, and
	 * it is a copy of a number that lives on the creatures --
	 * `ACataclysmImpCharacter::ImpNoticeRadiusCm` and four others are 1,000, the
	 * Corrupted Sentinel and the Gatekeeper are 1,400. A copy can drift, so
	 * `Cataclysm.FloorBrief.NoCreatureNoticesFromCloserThanTheHordeRuleAssumes`
	 * fails if any creature is given a shorter one than this.
	 */
	static constexpr float SmallestCreatureNoticeRadiusCm = 1000.0f;

	/**
	 * What a Horde dungeon's creatures multiply their notice radius by.
	 *
	 * **DERIVED FROM THE SIZE OF THE ARENA, NOT PICKED.** The owner's rule is
	 * that in a Horde dungeon the enemies "all always run towards the player",
	 * so the requirement is exact: the creature that notices from closest must
	 * still notice the player from the furthest corner of the largest arena.
	 * A floor is at most `MostFloorSide` cells on each axis and a cell is
	 * `CellSizeCm` across, so the longest straight line across one is the
	 * diagonal of 48 by 48 cells: 19,200 cm each way, 27,153 cm corner to
	 * corner. Thirty times the shortest notice radius is 30,000 cm, which
	 * covers it with room to spare. The `static_assert` below is what keeps
	 * that true if the arena is ever made bigger.
	 *
	 * A MULTIPLIER RATHER THAN A REPLACEMENT, so the Corrupted Sentinel still
	 * notices from further than an Imp does. The design gives every creature its
	 * own figure on purpose and flattening them all to one number in a Horde
	 * dungeon would throw that away for nothing -- every one of them already
	 * reaches the whole arena.
	 */
	static constexpr float HordeSightRadiusMultiplier = 30.0f;

	/** The longest straight line across the largest floor that can be carved. */
	static constexpr float LargestFloorDiagonalCm =
		FCataclysmFloorGenerator::MostFloorSide
			* FCataclysmFloorGenerator::CellSizeCm * 1.41422f;

	static_assert(
		SmallestCreatureNoticeRadiusCm * HordeSightRadiusMultiplier
			>= LargestFloorDiagonalCm,
		"A Horde dungeon's creatures must all run at the player, so the one "
		"that notices from closest has to reach the far corner of the biggest "
		"arena. Raise HordeSightRadiusMultiplier, or the floor got bigger.");
};
