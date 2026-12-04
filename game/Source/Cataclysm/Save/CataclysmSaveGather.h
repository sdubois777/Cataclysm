// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Save/CataclysmSaveRecords.h"

class ACataclysmDroppedItem;
class ACataclysmEnemyCharacter;
class ACataclysmMinion;
class ACataclysmPlayerCharacter;
class UCataclysmEmpireRun;
class UCataclysmEquipmentComponent;
class UCataclysmInventoryComponent;
class UWorld;

/**
 * Reading a running game into a save record.
 *
 * THE OTHER HALF IS `FCataclysmSaveApply`, which puts a record back. The two are
 * separate files rather than one because they fail differently: reading a world
 * can be done to any world at any time and cannot break anything, while writing
 * one destroys what is there first.
 *
 * WHAT IT GATHERS IS THE LEFT-HAND COLUMN OF THE TABLE IN SECTION 6 of
 * `docs/Save_System_Design.md`, and nothing else. Which floor, where everybody
 * is standing, the health each creature has, its rarity and its modifiers, and
 * what is lying on the floor. **What a creature was in the middle of doing is
 * deliberately not read**, and section 6 says why: it is the data whose shape
 * changes every patch, and persisting it would cost a version bump, refusing every
 * older save, every patch for state nobody wants preserved.
 *
 * PART OF THE CHARACTER RECORD STILL HAS NO SOURCE. The passive tree and the 18
 * equipped slots do not exist in the running game, so `CharacterFrom` fills the
 * carried inventory, the attribute allocation and the level, and leaves the rest
 * alone. Issues #38 and #42 are what bring the remainder.
 *
 * THE ATTRIBUTE ALLOCATION JOINED THE CARRIED INVENTORY ON 2026-08-24, when a
 * character could first spend a point, and the level and the progress into it
 * joined them the same day. Issue #50 still brings the passive tree, and
 * nothing yet AWARDS experience: the design says an enemy's Enemy Score is what
 * a kill grants, and Enemy Score has no port at all. That is issue #926.
 */
class CATACLYSM_API FCataclysmSaveGather
{
public:
	/**
	 * One creature, as it stands.
	 *
	 * A DEAD CREATURE IS STILL GATHERED IF IT IS PASSED IN, and the caller is
	 * what decides. `FloorFrom` below skips them, because a corpse waiting out
	 * its death animation is not a creature the player has to fight again.
	 */
	static FCataclysmSavedCreature CreatureFrom(const ACataclysmEnemyCharacter& Creature);

	/** Where one character was standing and what it had left. */
	static FCataclysmSavedCharacterPlacement PlacementFrom(
		const ACataclysmPlayerCharacter& Character, const FGuid& CharacterId);

	/** One drop, gear or crafting materials. */
	static FCataclysmSavedGroundItem GroundItemFrom(const ACataclysmDroppedItem& Drop);

	/**
	 * One minion, gadget or trap a player commands, as `FCataclysmSavedMinion` holds it. The owner's ruling of 2026-12-04,
	 * "Keep them (Recommended)". Times are written as seconds left or seconds passed, because the actor made at the load
	 * starts its own clock at nought.
	 */
	static FCataclysmSavedMinion MinionFrom(const ACataclysmMinion& Minion);

	/**
	 * Whether the save writes `Minion`: alive, not being destroyed, and commanded by a player. AND NOT ONE OF THE KINDS A
	 * LATER CHANGE BRINGS BACK, which stay lost on a load as before: a scrap trap, a warhound, Tyrant's minion and the
	 * two Bone Giants. Each holds state outside the minion or made from its death, which this record does not carry.
	 * The coordinating session's split of 2026-12-04 (PR B).
	 */
	static bool IsAMinionTheSaveKeeps(const ACataclysmMinion& Minion);

	/**
	 * The whole floor: every creature alive, every drop still lying there, and
	 * every character standing on it.
	 *
	 * IT SKIPS THE DEAD, both creatures and characters, and that is the same
	 * decision in two places. A creature killed a moment ago is still an actor
	 * for as long as its death clip runs -- up to 4 seconds, see
	 * `UCataclysmEnemyDeath::LongestCorpseSeconds` -- and writing it into the
	 * record would put it back on its feet when the floor was restored. That is
	 * the exact escape section 6 exists to close, running backwards.
	 *
	 * @param SoloCharacterId  the identifier the one character's placement is
	 *                         recorded against. **SOLO PLAY IS WHAT EXISTS**, and
	 *                         co-operative play needs an identifier per
	 *                         character rather than one for the world; the run
	 *                         record already holds an array of placements for
	 *                         that reason.
	 */
	static FCataclysmSavedFloor FloorFrom(const UWorld& World, FName Dungeon,
										  int32 Floor, const FGuid& SoloCharacterId);

	/**
	 * Every character standing in the world, alive, as `FloorFrom` records them, and nothing else.
	 *
	 * WHAT A RECORD WITH NO FLOOR HOLDS: the capital, which has no floor, and the hand-over before a level change,
	 * which is written with none (issue #2733 slice 3). A creature, a drop or a floor object of the level being left
	 * belongs to no floor such a record names, and the load reads none of them from it; the placements carry the
	 * character's health, mana, energy shield, class resource and potions. `FloorFrom` gathers its characters
	 * through this, so the two cannot disagree about which characters a record holds.
	 */
	static void PlacementsFrom(const UWorld& World, const FGuid& SoloCharacterId,
							   TArray<FCataclysmSavedCharacterPlacement>& OutPlacements);

	/**
	 * The empire's clock, out of a run and into a run record.
	 *
	 * BOTH HALVES OF THE CLOCK OR NEITHER. `Day` is the whole days and
	 * `PartialDay` is the time spent that has not yet added up to one. A save
	 * that kept only the first loses up to just under a day of empire progress
	 * every time it is written, and that only became possible when a dungeon's
	 * walk time was separated from its floor count. See
	 * `UCataclysmRunSave::PartialDay`.
	 *
	 * IT TAKES A RUN RATHER THAN A WORLD, and that is what makes it testable. A
	 * world only holds a run through the game instance, and a world built by
	 * `UWorld::CreateWorld` for a test has none, so a function that went looking
	 * would do nothing in every test that called it and say nothing about it.
	 * `UCataclysmSaveWriter::WriteTheRunRecord` is what does the looking.
	 *
	 * @return whether anything was read. False when the run has no clock, which
	 *         is a run `Begin` has not been called on.
	 */
	static bool RunClockFrom(const UCataclysmEmpireRun& Run,
							 UCataclysmRunSave& Record);

	/**
	 * The empire's cities, out of a run and into a run record.
	 *
	 * IT COPIES THE WHOLE CITY AND LETS THE SAVE MARKERS DECIDE what survives.
	 * `FCataclysmCity` marks only its mutable half, so the name, tier, position
	 * and the three adjacency lists fall away when the record is written and a
	 * restore rebuilds them. Filtering here as well would be a second copy of
	 * that decision, in a place nobody would look for it.
	 *
	 * IT TAKES A RUN RATHER THAN A WORLD, for the reason `RunClockFrom` above
	 * gives.
	 *
	 * @return whether anything was read. False when the run has no map, which is
	 *         a run `Begin` has not been called on, and then the record keeps
	 *         whatever cities it already held rather than being emptied.
	 */
	static bool CitiesFrom(const UCataclysmEmpireRun& Run,
						   UCataclysmRunSave& Record);

	/**
	 * The standing dungeons and their resolve timers, together or not at all.
	 *
	 * IT REFUSES TO WRITE A PAIR THAT DISAGREES, and that is the point of this
	 * function rather than a precaution inside it. A dungeon with no timer never
	 * resolves; a timer with no dungeon bites a city on behalf of nothing.
	 * Checking here means such a pair can never reach a file, so whoever builds
	 * the restore inherits a guarantee rather than a hope -- and the fault is
	 * named against the run that produced it rather than against a file somebody
	 * later fails to load.
	 *
	 * `UCataclysmEmpireRun::DungeonsAgreeWithTimers` IS THE CHECK, and the
	 * restore will call the same one. Two definitions of agreement would drift,
	 * and this is exactly the relationship the design says is kept in step by
	 * one object and nothing else.
	 *
	 * IT TAKES A RUN RATHER THAN A WORLD, for the reason `RunClockFrom` gives.
	 *
	 * @param OutWhy set to what disagreed, when it did. Untouched otherwise.
	 * @return whether anything was written. False when the run has no clock, and
	 *         false when the two lists disagree -- and in both cases the record
	 *         keeps whatever it already held rather than being half-written.
	 */
	static bool DungeonsFrom(const UCataclysmEmpireRun& Run,
							 UCataclysmRunSave& Record, FString& OutWhy);

	/**
	 * When the next wave is due, and where the run's chance had got to.
	 *
	 * THE STREAM'S POSITION IS TAKEN FROM `GetCurrentSeed` RATHER THAN BY
	 * SAVING THE STREAM. See `UCataclysmRunSave::RandomStreamSeed` for why
	 * saving the stream itself would silently rewind it.
	 *
	 * IT TAKES A RUN RATHER THAN A WORLD, for the reason `RunClockFrom` gives.
	 *
	 * @return whether anything was read. False when the run has no scheduler,
	 *         which is a run `Begin` has not been called on, and then the record
	 *         keeps whatever it already held.
	 */
	static bool SurgeScheduleFrom(const UCataclysmEmpireRun& Run,
								  UCataclysmRunSave& Record);

	/**
	 * What the player has achieved this run: the fourteen "Progress" fields of
	 * `UCataclysmRunSave`. Issue #1374. And, since run record version 3, the
	 * five last-death fields after them (issue #41, 2026-11-02), and since
	 * version 4 the three Cataclysm boss dungeon fields after those (issue
	 * #1324 slice 6b, 2026-11-02).
	 *
	 * IT TAKES A RUN RATHER THAN A WORLD, for the reason `RunClockFrom` gives.
	 *
	 * @return whether anything was read. False for a run `Begin` has not been
	 *         called on, which has achieved nothing, and then the record keeps
	 *         whatever it already held.
	 */
	static bool ProgressFrom(const UCataclysmEmpireRun& Run,
							 UCataclysmRunSave& Record);

	/**
	 * What the run IS: its difficulty tier and the Cataclysms it faces, the two
	 * "Identity" fields of `UCataclysmRunSave`. Issue #1471.
	 *
	 * @return whether anything was read. False for a run `Begin` has not been
	 *         called on, and then the record keeps whatever it already held.
	 */
	static bool IdentityFrom(const UCataclysmEmpireRun& Run,
							 UCataclysmRunSave& Record);

	/** The 48 carried slots, exactly as the component holds them. */
	static void CarriedSlotsFrom(const UCataclysmInventoryComponent& Inventory,
								 TArray<FCataclysmCarriedSlot>& OutSlots);

	/** The materials tab and the gems tab, exactly as the component holds them. Record version 16, issue #2849. */
	static void CarriedStacksFrom(const UCataclysmInventoryComponent& Inventory,
								  TArray<FCataclysmCarriedSlot>& OutMaterials, TArray<FCataclysmCarriedSlot>& OutGems);

	/** One entry per occupied worn slot, each naming its slot. See
	 *  `FCataclysmWornItem` for why by name and not by position. */
	static void WornGearFrom(const UCataclysmEquipmentComponent& Equipment,
							 TArray<FCataclysmWornItem>& OutWorn);

	/**
	 * Fill in the part of a character record that the running game can answer.
	 *
	 * THAT IS THE CARRIED INVENTORY AND NOTHING ELSE TODAY. Every other field
	 * the design lists is left untouched rather than zeroed, so a record loaded
	 * from disk and then refreshed does not lose what it already held.
	 *
	 * @return whether anything was read at all
	 */
	static bool CharacterFrom(const ACataclysmPlayerCharacter& Character,
							  UCataclysmCharacterSave& Record);

	/**
	 * The player character in a world, or null.
	 *
	 * THE FIRST ONE, because solo play is what exists. It is here rather than
	 * inline in three callers so that the day co-operative play arrives there is
	 * one place that answers "which characters are on this floor".
	 */
	static ACataclysmPlayerCharacter* CharacterIn(const UWorld& World);

	/**
	 * This run's kill count, off the character's player state, into the run
	 * record. Issue #1833, the kill counter.
	 *
	 * @return whether there was a player state to read; with none, the record
	 *         keeps what it held
	 */
	static bool RunKillsFrom(const ACataclysmPlayerCharacter& Character,
							 UCataclysmRunSave& Record);

	/** Health, mana and energy shield off a character's attributes. */
	static void VitalsOf(const AActor& Actor, float& OutHealth, float& OutMana,
						 float& OutEnergyShield);

	/**
	 * What health and energy shield would be at full.
	 *
	 * READ AS WELL AS THE CURRENT FIGURES, because a creature's maximum is set
	 * by the encounter rather than by its class. See
	 * `FCataclysmSavedCreature::MaxHealth` for the failure that showed it.
	 */
	static void MaximumsOf(const AActor& Actor, float& OutMaxHealth,
						   float& OutMaxEnergyShield);
};
