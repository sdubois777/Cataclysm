// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmRoster.h"
#include "Math/RandomStream.h"
#include "UObject/Object.h"
#include "CataclysmDungeonModifier.generated.h"

struct FCataclysmDungeon;

/**
 * One row of the dungeon modifier table, as the empire layer needs it.
 *
 * A COPY OF THREE COLUMNS AND NOT THE ROW. `game/Data/DungeonModifiers.csv` has
 * 123 rows and five columns; this carries the three the draw uses and leaves the
 * description where it is. The table itself is a `UDataTable` whose row type
 * `FCataclysmDungeonModifierRow` lives in the `Cataclysm` module, and this module
 * must not depend on that one.
 *
 * SO THE POOL IS HANDED IN RATHER THAN LOADED. `UCataclysmDungeonModifierTable`
 * over in the `Cataclysm` module reads the asset and builds a list of these;
 * `UCataclysmEmpireRun::ModifierPool` holds it. That is the same arrangement
 * `UCataclysmEmpireRun::Begin` already uses for the lethality rung, and it gives
 * the same benefit: every rule here can be tested against a pool built by hand,
 * with no asset, no editor and no rendering.
 *
 * `Danger` IS THE `Weight` COLUMN AND IT IS NOT A SPAWN FREQUENCY. The project
 * owner settled that on 2026-09-05 -- their words were "How dangerous it is" --
 * and it is recorded in `docs/DECISIONS.md` under "The dungeon modifier Weight
 * column is a danger score, not a spawn frequency". It is renamed here because
 * "weight" beside a random draw reads as the thing being drawn on, which is
 * exactly the misreading the C++ carried for four months. Nothing in this file
 * gives `Danger` to the draw.
 */
USTRUCT(BlueprintType)
struct CATACLYSMEMPIRE_API FCataclysmDungeonModifier
{
	GENERATED_BODY()

	/** The table's row key, e.g. `Celestial_Edict_of_Silence`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FName RowKey;

	/** What the design calls it, e.g. `Edict of Silence`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	FName ModifierName;

	/**
	 * Which Cataclysm's column it came from.
	 *
	 * `None` IS THE `Generic` COLUMN, and that is what keeps the Corrupted
	 * Stalker out of every pool without a rule of its own. See
	 * `UCataclysmDungeonModifierRules::PoolFor`.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	ECataclysmType Cataclysm = ECataclysmType::None;

	/** How much harder it makes the dungeon. The `Weight` column. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Empire")
	float Danger = 0.0f;
};

/**
 * Which modifiers a dungeon carries, and how dangerous they make it.
 *
 * WHAT THIS ANSWERS. `game/Data/DungeonModifiers.csv` held 117 rows from the
 * day the design workbook was imported (120 from 2026-10-22, 123 since 2026-10-23) and **nothing in the
 * game had ever read one**.
 * `FCataclysmScoredFloor::ModifierScore` was hard-zeroed with a comment saying
 * dungeon modifiers do not exist. Issue #41.
 *
 * THREE RULES, AND TWO OF THEM ARE WRITTEN DOWN IN THE DESIGN.
 *
 *   - **How many.** `docs/Cataclysm_GDD_v2.md` section VIII: "A dungeon carries
 *     one modifier per difficulty tier, so a tier 8 dungeon carries eight. A
 *     Sacrificial dungeon carries double that." `CountFor` is that sentence.
 *   - **Which pool.** The modifiers of every Cataclysm the run is facing, pooled
 *     together. `config.py` states it: "dungeons then draw from the combined
 *     modifier pool of every ACTIVE Cataclysm". The `Generic` column is excluded,
 *     because the project owner ruled on 2026-09-05 that the one row in it, the
 *     Corrupted Stalker, is "granted separately" and does not compete for a slot.
 *   - **Which ones out of that pool.** An equal chance, no repeats, ruled by
 *     the project owner on 2026-09-07 because the design does not state it. See
 *     `Draw`.
 *
 * A STATIC OVER A LIST AND A STREAM, so it can be tested. This is the shape
 * `UCataclysmEnemyModifiers` uses for the same job on a creature, and the reason
 * it gives holds here: a rule that lived on the run could only be checked by
 * building a run.
 */
UCLASS()
class CATACLYSMEMPIRE_API UCataclysmDungeonModifierRules : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * How many modifiers one difficulty tier is worth.
	 *
	 * A PORT OF `config.modifiers_per_tier`, which is 1.
	 * `tools/tests/test_dungeon_modifier_port.py` fails if the two part company.
	 */
	static constexpr int32 ModifiersPerTier = 1;

	/**
	 * What a Sacrificial dungeon multiplies that by.
	 *
	 * A PORT OF `config.sacrificial_modifier_multiplier`, which is 2. The design:
	 * "A Sacrificial dungeon carries double that, which the player may either
	 * shed by sacrificing materials or keep for bonus rewards."
	 *
	 * THE SHEDDING IS NOT BUILT AND THIS IS ONLY THE DOUBLING. A Sacrificial
	 * dungeon gets twice the modifiers and there is nothing yet to sacrifice
	 * materials to, so today it is purely harder. Issue #41 keeps that half.
	 */
	static constexpr int32 SacrificialMultiplier = 2;

	/**
	 * The highest difficulty tier at which a Rift never draws the Demonic Guide (`DemonicGuideKey`). The owner,
	 * 2026-11-25, issue #51, verbatim: "Make demonic guide not spawn on the Rifts. It would be really annoying if you're
	 * trying to destroy a pillar and you can't because that guy will kill you if you let him get out of range.", and a
	 * moment later, "at least not on t1" (a "pillar" is a Rift's altar). So a Rift of tier 1 draws its modifiers from the
	 * pool without the Guide, and a Rift of tier 2 or above draws it as it draws any row. A PORT OF
	 * `TuningConfig.rift_without_the_guide_up_to_tier`.
	 */
	static constexpr int32 RiftWithoutTheGuideUpToTier = 1;

	/**
	 * The Demonic Guide's row in `game/Data/DungeonModifiers.csv`: `Demonic_Demonic_Guide`. The same name as
	 * `UCataclysmDungeonModifierEffects::DemonicGuideKey` in the Cataclysm module, which this module may not include;
	 * `tools/tests/test_a_tier_one_rift_never_draws_the_demonic_guide.py` holds the two and the table's row together.
	 */
	static FName DemonicGuideKey();

	/**
	 * The pool a Rift of this tier draws its modifiers from: `Pool` without the Demonic Guide's row at
	 * `RiftWithoutTheGuideUpToTier` and below, and `Pool` itself above it. Every other row is kept, in its order.
	 * A Rift's two can still always be drawn at tier 1: the pool is Demonic's 14 rows, 13 without the Guide.
	 */
	static TArray<FCataclysmDungeonModifier> RiftPoolFor(const TArray<FCataclysmDungeonModifier>& Pool,
														 int32 DifficultyTier);

	/**
	 * The pool a Hollow of this tier draws from: `Pool` without the rows that keep the player from its seals, or do nothing
	 * there. LIGHTFORGED WALLS shut the way between the seals until every enemy of a section is dead; THOSE IN THE DARK opens
	 * chasms, which would skip a floor's seals and so are not opened there; SUPPLY LINES has a cart to walk beside, which
	 * nobody can who holds a seal; THE REAPER, the owner, 2026-12-27: "We need to make it so the reaper can't spawn on the
	 * void quest dungeons"; THE DEMONIC GUIDE at `RiftWithoutTheGuideUpToTier` and below, as for a Rift
	 * (`RiftPoolFor`), because a place to stand on away from the guide costs health. The coordinating session, 2026-12-23.
	 * The model's `HOLLOW_NEVER_DRAWS`.
	 */
	static TArray<FCataclysmDungeonModifier> HollowPoolFor(const TArray<FCataclysmDungeonModifier>& Pool,
														   int32 DifficultyTier);

	/**
	 * The pool the siege draws from, War's Quest dungeon: `Pool` without THOSE IN THE DARK, whose chasms would take the player
	 * past an army or a weapon, as a Hollow's, and without MORALE BREAK, by which soldiers flee: only the dead open an army's stairs. Its place leaves out the rest (`LeftOutOf`). The model's `SIEGE_NEVER_DRAWS`.
	 */
	static TArray<FCataclysmDungeonModifier> SiegePoolFor(const TArray<FCataclysmDungeonModifier>& Pool);

	/**
	 * THE ONE LIST OF THE ROWS THAT DO NOTHING ON A PLACE'S FLOORS, so none of them is drawn there: a player would be shown
	 * a rule that does not exist and be paid for it. The coordinating session, 2026-12-23. `CARVED` LEAVES OUT NONE: a
	 * dungeon that draws one of these is made of Halls (one of arenas is not, below),
	 * where every row works. A carved dungeon that is NOT made of Halls
	 * leaves out `RowsThatNeedHalls` when a rule draws a row for one floor
	 * (`ACataclysmDungeonGameMode::DungeonIdentity`).
	 *
	 * LIGHTFORGED WALLS, FRAGMENTED REALITY AND SIEGE LINES need a floor in sections, SOUL CHAINS and THE LABRYNTH a second
	 * way round, and an open place is planned with neither. SIEGE LINES WORKS ON WAR'S FIELD, where it closes ways over the
	 * trenches. A row that gets its form on a place comes off that place's list; a new place gets its own.
	 */
	static const TArray<FName>& LeftOutOf(ECataclysmDungeonPlace Place);

	/**
	 * THE SAME FOR A WHOLE DUNGEON: a Horde dungeon leaves out `RowsAHordeNeverHas` whatever its place, because all its
	 * floors are one arena.
	 */
	static const TArray<FName>& LeftOutOf(const FCataclysmDungeon& Dungeon);

	/**
	 * THE ROWS OF `Pool` THAT CAN WORK IN A DUNGEON, WHICH IS WHAT A DRAW ASKS AND WHAT A LOAD HOLDS A STANDING DUNGEON TO:
	 * all but `LeftOutOf`, all but a Hollow's (`HollowPoolFor`), and NONE FOR A CATACLYSM DUNGEON, whose arenas hold no
	 * modifier: until 2026-12-30 it drew some, which did nothing and were still named and counted in its score.
	 */
	static TArray<FCataclysmDungeonModifier> PoolThatWorksIn(const FCataclysmDungeon& Dungeon,
															 const TArray<FCataclysmDungeonModifier>& Pool,
															 int32 DifficultyTier);

	/**
	 * The seventeen rows that cannot work in a Horde dungeon, whose floors are waves in one arena without stairs: the five of
	 * `RowsThatNeedHalls` and twelve more, each with its reason in the function. The owner, 2026-12-27: "Supply wagon probably
	 * shouldn't spawn in horde dungeons", "Blood Bond can't spawn in horde dungeons", "Demonic Guide shouldn't spawn in horde
	 * dungeons". The other nine did nothing there. THE REAPER STAYS: the owner, 2026-12-09, "It should be allowed". The
	 * model's `HORDE_NEVER_DRAWS`.
	 */
	static const TArray<FName>& RowsAHordeNeverHas();

	/** The five rows that do nothing on a floor that is not Halls, unless the place gives them a form of its own. */
	static const TArray<FName>& RowsThatNeedHalls();

	/**
	 * The rows that find no place on the Siege Commander's field, the last floor of War's Quest dungeon, and so are not on that
	 * floor: nothing may stand in its strips, and its three free columns lie nearer to the entrance than any rule puts its
	 * things. The dungeon's other floors keep them. The coordinating session, 2027-01-01.
	 */
	static const TArray<FName>& RowsTheCommandersFieldNeverHas();

	/** `Pool` without the rows of `LeftOut`, the others in their order. */
	static TArray<FCataclysmDungeonModifier> PoolWithout(const TArray<FCataclysmDungeonModifier>& Pool,
														 const TArray<FName>& LeftOut);

	/**
	 * How many modifiers a dungeon of this tier and sub-type carries.
	 *
	 * @param DifficultyTier the run's tier, 1 to 8. Clamped at zero from below,
	 *                       so a tier of 0 or less asks for no modifiers rather
	 *                       than for a negative number of them
	 * @param SubType        Sacrificial doubles it; every other sub-type leaves
	 *                       it alone
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static int32 CountFor(int32 DifficultyTier,
						  ECataclysmDungeonSubType SubType);

	/**
	 * The modifiers a run facing these Cataclysms may draw, sorted by row key.
	 *
	 * THE `Generic` COLUMN FALLS OUT RATHER THAN BEING CUT OUT. Its rows carry
	 * `ECataclysmType::None`, and `None` is never in an active set --
	 * `UCataclysmRoster::All` leaves it out and `ActiveFor` draws from that. So
	 * the ordinary membership test excludes it, with no second rule to keep in
	 * step with the first. `Cataclysm.DungeonModifiers.TheGenericColumnIsNever
	 * Drawable` is what holds that true rather than the argument.
	 *
	 * SORTED, BECAUSE THE ORDER OF THE INPUT IS NOT GUARANTEED. The pool is
	 * built by walking a `UDataTable`, which is a map, so an unsorted walk would
	 * hand the same seed a different modifier on a different run.
	 * `UCataclysmEnemyModifiers::PoolFor` sorts for the same reason.
	 *
	 * @param All     every row of the table
	 * @param Active  the run's `ActiveCataclysms`
	 */
	static TArray<FCataclysmDungeonModifier> PoolFor(
		const TArray<FCataclysmDungeonModifier>& All,
		const TArray<ECataclysmType>& Active);

	/**
	 * Draw `Count` distinct modifiers from a pool.
	 *
	 * **AN EQUAL CHANCE ACROSS THE POOL, WITH NO REPEATS. THE PROJECT OWNER
	 * CHOSE IT ON 2026-09-07.** No design document says which modifiers a
	 * dungeon gets, so it was put to them as three options: an equal chance; the
	 * more dangerous a modifier is the rarer it is; the more dangerous a modifier
	 * is the commoner it becomes at high difficulty tiers. They picked the first.
	 *
	 * THEY SELECTED RATHER THAN WROTE, so there is no sentence of theirs to
	 * quote. `docs/DECISIONS.md` carries the exact text of all three options as
	 * it was shown to them, which is what a quotation would have been for. The
	 * two they refused are the part worth reading: they are what stops this
	 * being re-opened.
	 *
	 * **THE DANGER SCORE IS NEVER READ HERE, AND THAT IS THE POINT.** Using it
	 * to control frequency was one of the two shapes that was refused, and the
	 * owner's earlier ruling of 2026-09-05 -- that the `Weight` column is a
	 * danger score -- says in as many words not to reuse it as one. So
	 * `FCataclysmDungeonModifier::Danger` appears nowhere in this function.
	 *
	 * THE RULING AGREES WITH WHAT THE REST OF THE REPOSITORY ALREADY DID, which
	 * is why the question could be asked in one sentence:
	 * `Simulation._make_dungeon` in `sim/cataclysm_sim/engine.py`, which issue
	 * #41 names as the reference implementation, draws with `rng.sample`, and
	 * `UCataclysmEnemyModifiers::Draw` next door draws a creature's modifiers the
	 * same way. Neither was a decision until now.
	 *
	 * NO DUPLICATES. Two copies of one environmental effect on one dungeon read
	 * to a player as one effect that is worse, which is the reasoning the project
	 * owner accepted for enemy modifiers on 2026-09-05, and `rng.sample` in the
	 * model is a draw without replacement too.
	 *
	 * **IT IS STILL TRUE THAT NOTHING SAYS HOW OFTEN EACH MODIFIER SHOULD
	 * APPEAR.** Uniform is not a designed distribution; it is the absence of
	 * one, chosen deliberately. If a rarity is ever designed it belongs in a
	 * column of `game/Data/DungeonModifiers.csv` of its own, not in `Danger`.
	 *
	 * FEWER THAN ASKED FOR WHEN THE POOL RUNS OUT, rather than repeating. It can
	 * happen: one active Cataclysm is 12 to 21 rows and difficulty tier 8
	 * Sacrificial asks for 16. `config.py` names that exact risk -- "~26
	 * modifiers to roll from, which is what stops deep tiers running dry" -- and
	 * a run at tier 8 has all eight Cataclysms active, so the pool is 122 and it
	 * cannot happen in a real run. A test asks for more than a pool holds anyway.
	 *
	 * @param Pool    what may be drawn. Not modified
	 * @param Count   how many. Zero or fewer draws none
	 * @param Stream  advanced once per modifier drawn, and not at all when none
	 *                is
	 */
	static TArray<FCataclysmDungeonModifier> Draw(
		const TArray<FCataclysmDungeonModifier>& Pool, int32 Count,
		FRandomStream& Stream);

	/**
	 * What these modifiers add to the enemy score of every creature in the
	 * dungeon.
	 *
	 * THE SUM OF THE DANGER SCORES, straight from the design:
	 * `docs/Cataclysm_GDD_v2.md` section VIII, "the sum of the weights on a
	 * dungeon is the Modifier Score in the Enemy Score formula". A flat addend
	 * rather than a multiplier, which is what `UCataclysmEnemyScore::ScoreFor`
	 * expects, so no modifiers is exactly zero and not an approximation.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static float DangerOf(const TArray<FCataclysmDungeonModifier>& Drawn);

	/** Just the row keys, in the order they were drawn. */
	static TArray<FName> KeysOf(const TArray<FCataclysmDungeonModifier>& Drawn);

	// ----------------------------------------------------------------------
	// The Divine Edicts and the Ascendant -- 2026-10-22
	// ----------------------------------------------------------------------

	/**
	 * Which rows of the modifier table are Divine Edicts, in a fixed order.
	 *
	 * `docs/Cataclysm_GDD_v2.md`, Heaven's Wrath: "Each Edict is a Celestial
	 * dungeon modifier". Eight are designed and all eight are rows: the Edict
	 * of Silence, `Celestial_Edict_of_Silence`; the Edicts of Temperance,
	 * Patience and Stillness, `Celestial_Edict_of_Temperance`,
	 * `Celestial_Edict_of_Patience` and `Celestial_Edict_of_Stillness`, rows
	 * since 2026-10-22 (G7b); the Edicts of Abstinence, Vigil and Humility,
	 * `Celestial_Edict_of_Abstinence`, `Celestial_Edict_of_Vigil` and
	 * `Celestial_Edict_of_Humility`, rows since 2026-10-23 (G7c); and the Edict
	 * of Tithe, which is the existing modifier Forced Tithes,
	 * `Celestial_Forced_Tithes`. A C++ list and not a column of the table, ruled
	 * by the coordinating session on 2026-10-22.
	 *
	 * IN THIS MODULE, because the empire's hit and the floor rules both need
	 * it, and the empire module must not depend on the game's.
	 */
	static const TArray<FName>& EdictKeys();

	/** Whether a row is a Divine Edict. */
	static bool IsEdict(FName RowKey);

	/**
	 * What a player is shown for an Edict: "Edict of Silence", "Edict of
	 * Temperance", "Edict of Patience", "Edict of Abstinence", "Edict of
	 * Stillness", "Edict of Vigil", "Edict of Humility", "Edict of Tithe".
	 * Empty for a row that is not one.
	 *
	 * THE DESIGN'S NAMES AND NOT THE ROWS'. The row of the Edict of Tithe is
	 * called Forced Tithes; the design names it the Edict of Tithe and says it
	 * is that modifier, unchanged. A name and not a lookup, so the city screen
	 * can say it without the modifier table.
	 */
	static FString EdictName(FName RowKey);

	/**
	 * How many Edicts an Ascendant holds at most beyond its modifiers: four,
	 * from floor 4. The owner's, 2026-10-19 ("Full plan design"). The model's
	 * `config.ascendant_extra_modifiers_cap` is the same 4;
	 * `tools/tests/test_the_ascendant_in_the_model_and_in_the_game.py` holds
	 * the two together.
	 */
	static constexpr int32 AscendantMostEdicts = 4;

	/**
	 * How much stronger an Edict is for each floor below the first: a quarter
	 * since 2027-01-01, when dungeons became short, so that a dungeon's last floor
	 * is about as strong as before (x1.5 to 2.0, 2.25 to 3.25 and 3.5 to 4.5 in the
	 * three rings). A tenth until then: the owner's, 2026-10-19, and "From floor
	 * 1", 2026-10-20.
	 */
	static constexpr float EdictStrongerPerFloor = 0.25f;

	/**
	 * What an Edict's numbers are multiplied by on the Ascendant's last floor
	 * while its Heavenly Core stands: half as strong again. The owner's ("Core
	 * floor only", 2026-10-20); the design's "Edicts are 50% stronger inside
	 * gate dungeons", read as the Core's floor.
	 */
	static constexpr float EdictStrongerWhileTheCoreStands = 1.5f;

	/** Mixed into a dungeon's walk seed for the order its Edicts come in. The letters "edct". */
	static constexpr int32 EdictSalt = 0x65646374;

	/** Mixed into a dungeon's walk seed for which Edict its hit leaves. The letters "left". */
	static constexpr int32 LeftEdictSalt = 0x6C656674;

	// ----------------------------------------------------------------------
	// The Corrupted Stalker's grant -- 2026-10-25, issue #1308
	// ----------------------------------------------------------------------

	/** The Corrupted Stalker's row: the one row of the table's `Generic` column. */
	static FName CorruptedStalkerKey();

	/**
	 * The chance that a dungeon carries the Corrupted Stalker: one in twenty.
	 *
	 * THE OWNER'S, 2026-09-05, recorded 2026-10-24: `docs/DECISIONS.md`, "2026-09-05 (recorded 2026-10-24) -- The
	 * Corrupted Stalker is granted by a flat 5% chance on any dungeon, outside the modifier slots". Flat on every
	 * dungeon, Sacrificial and Cataclysm dungeons included, ruled by the coordinating session on 2026-10-25: it is
	 * outside the slots, so nothing that doubles the slots doubles it.
	 */
	static constexpr float CorruptedStalkerChance = 0.05f;

	/** Mixed into the run's seed for the Corrupted Stalker's roll. The letters "stlk". */
	static constexpr int32 CorruptedStalkerSalt = 0x73746C6B;

	/**
	 * Whether a dungeon carries the Corrupted Stalker: one roll, 0 to 100, below 5 carries it.
	 *
	 * ON A STREAM OF ITS OWN, ruled by the coordinating session on 2026-10-25, so no modifier draw moves: the run's
	 * Stalker seed (`UCataclysmEmpireRun::CorruptedStalkerSeed`) mixed with the dungeon's walk seed. The same
	 * dungeon of the same run answers the same every time it is asked.
	 *
	 * THE RUN'S SEED AS WELL AS THE DUNGEON'S, which the Edicts above do not take: a dungeon's walk seed is its
	 * identifier plus one, the same in every campaign, so on it alone the same dungeons of every campaign would
	 * carry the Stalker.
	 *
	 * `Cataclysm.CorruptedStalkerRoll`, 0 to 100, replaces the roll for a test; -1, the default, rolls.
	 */
	static bool CarriesTheCorruptedStalker(int32 RunStalkerSeed, int32 WalkSeed);

	/**
	 * Every Edict, in the order an Ascendant of this walk seed takes them.
	 *
	 * **EVEN, WITH NO REPEATS, AND DRAWN ONCE FOR THE WHOLE DUNGEON.** The
	 * owner's ruling of 2026-09-07 for which modifiers a dungeon carries -- an
	 * equal chance, and the danger score never sets how often; see `Draw` --
	 * is the ruling the coordinating session applied to the Edicts on
	 * 2026-10-22, in place of the design's "by their weights". `Draw` itself,
	 * over every Edict, on a stream made from the walk seed alone: a shuffle.
	 * NEITHER THE DANGER SCORE NOR ANY WEIGHT IS READ HERE.
	 *
	 * FROM THE SEED ALONE, so floor N's Edicts are always the first N of the
	 * same order and hold floor N-1's, and so the empire can answer what a
	 * walk would meet. Nothing here advances any of the run's streams.
	 */
	static TArray<FName> EdictOrderFor(int32 WalkSeed);

	/**
	 * The Edicts an Ascendant adds to floor `FloorNumber`, beyond the
	 * modifiers already in force there.
	 *
	 * ONE ON FLOOR 1, TWO ON FLOOR 2, THREE ON FLOOR 3, FOUR FROM FLOOR 4, as
	 * the design says; and "when none is left to draw, no further Edict is
	 * added". They are taken from `EdictOrderFor` in order, PASSING OVER ONE
	 * ALREADY IN FORCE: an Edict among the dungeon's own modifiers is already
	 * active and is not drawn again. Passing over is still an even draw from
	 * what is left, because an even shuffle of all of them is an even shuffle
	 * of any part of them.
	 *
	 * @param WalkSeed       `FCataclysmDungeon::WalkSeed`
	 * @param AlreadyActive  the modifiers in force without the Edicts
	 * @param FloorNumber    counted from 1; below 1 adds none
	 */
	static TArray<FName> EdictsOnFloor(int32 WalkSeed,
									   const TArray<FName>& AlreadyActive,
									   int32 FloorNumber);

	/**
	 * Which of its Edicts an Ascendant's hit leaves on its city, or none.
	 *
	 * ONE OF THE EDICTS IT WOULD HOLD FROM FLOOR 4, ruled by the coordinating
	 * session on 2026-10-22: `EdictsOnFloor` at `AscendantMostEdicts`, the
	 * same answer a walk gives, walked or not. The owner's "One at random"
	 * picks between them evenly, on a stream made from the walk seed and the
	 * day of the hit, so it moves none of the run's streams; a second hit on
	 * another day may leave another.
	 */
	static FName EdictLeftBy(int32 WalkSeed, const TArray<FName>& AlreadyActive,
							 int32 Day);

	/**
	 * What an Edict's numbers are multiplied by on this floor of an Ascendant:
	 * `(1 + 0.25 x (N - 1))`, and half as much again on its last floor while
	 * its Heavenly Core stands.
	 *
	 * Floor 1 is 1, floor 2 1.25, floor 6 2.25, floor 15 4.5. A floor below 1 is
	 * read as floor 1. ONLY AN ASCENDANT ASKS; an Edict anywhere else, and the
	 * Edict an Ascendant leaves on its city, is at its base strength. What each
	 * Edict scales, and the cap that stops one becoming permanent, is the
	 * Edict's own rule; see `UCataclysmDungeonModifierEffects`.
	 */
	static float EdictStrengthOn(int32 FloorNumber, bool bTheCoreStandsOnIt);
};
