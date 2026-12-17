// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmSurge.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"

struct FCataclysmItemBaseRow;

/**
 * One of the hoard's guaranteed upgrades: the worn slot it is for, the item base slot it rolls in, the weapon type it
 * must be (empty for any), and the upgrade level it drops at. `FCataclysmHoard::UpgradePlanFor` makes them.
 */
struct CATACLYSM_API FCataclysmHoardUpgrade
{
	ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;

	/** `UCataclysmGearSlots::BaseSlotFor(Slot)`: "Ring" for a ring slot, "Weapon" for a weapon slot. */
	FString BaseSlot;

	/** The worn weapon's own type for a weapon slot that holds one; empty for any other slot and an empty one. */
	FString WeaponType;

	/** The lowest upgrade level, from the rarity's gate up to `UCataclysmPowerScore::MaxUpgrade`, that beats the worn piece. */
	int32 GearLevel = 0;
};

/**
 * What the last arena's boss of a Cataclysm dungeon drops when it dies, in place of what the dungeon's floors used to
 * drop: THE HOARD. Issue #3037, slice S6. Pure rules a test can call without a world; `UCataclysmDropSpawner::
 * SpawnTheHoardFor` puts it on the floor and `ACataclysmDungeonGameMode::NoteDeathForTheCataclysmBoss` calls that.
 *
 * THE DESIGN is `docs/Cataclysm_GDD_v2.md`, "What the bosses drop in place of the floors", and the figures are
 * `sim/analyse_boss_room_loot.py`'s, which `tools/tests/test_the_hoard_matches_the_loot_script.py` compares with these:
 *
 *   tier                       1     2     3     4     5     6     7     8
 *   items of the best rarity   8     8     8     3     1     2     2     2
 *   of them guaranteed upgrades 3    3     2     1     1     1     1     1
 *
 * and 1,685 crafting materials, what the floors drop at the owner's kill share, split by the creature rarity that
 * would have dropped them.
 *
 * THE COORDINATING SESSION'S RULINGS OF 2026-12-04, not the design's, recorded in `docs/DECISIONS.md`:
 *
 *   R1  every contribution the last arena holds adds 2% to the item count and each Cow Level one a further 10%,
 *       ADDED, not compounded; the count is rounded down after adding, and shares are fractional as in slice S4.
 *       The cap of 8 holds the base count only; the extra items are ordinary hoard items, not upgrades.
 *   R2  an upgrade "beats" a worn piece when its gear term (`GearTermAt`, the Power Score's rarity times one plus the
 *       upgrade level) is STRICTLY higher. It drops at the lowest upgrade level that does, from its rarity's gate up
 *       to +10. Weakest slot first, each slot once; an empty slot is the weakest; gems are not compared. Where no slot
 *       can be beaten the piece is an ordinary hoard item. This replaces the design's "rolled until it beats that
 *       piece's Power Score", which cannot work: what a piece rolled does not enter its Power Score.
 *   R3  a weapon slot's upgrade is the worn weapon's own type; an empty weapon slot rolls any weapon.
 *
 * AND THE WRITING SESSION'S JUDGEMENT, listed for the owner: a weapon slot left empty BECAUSE the other holds a
 * two-handed weapon is not a candidate, since nothing could be worn there beside it.
 */
struct CATACLYSM_API FCataclysmHoard
{
	/** The hoard's items of the tier's best rarity (`UCataclysmDropRoll::TierBestRarity`) before contributions, tiers 1 to 8. */
	static constexpr int32 ItemsByTier[8] = {8, 8, 8, 3, 1, 2, 2, 2};

	/** Of those, how many are guaranteed upgrades, tiers 1 to 8. */
	static constexpr int32 UpgradesByTier[8] = {3, 3, 2, 1, 1, 1, 1, 1};

	/**
	 * The hoard's crafting materials, 1,685 in all, by the creature rarity that would have dropped them on the floors:
	 * `sim/analyse_boss_room_loot.py`'s per-rarity figures (Common 342.495, Elite 362.8125, Legendary 544.21875, Herald
	 * 435.375) rounded by largest remainder so they add to the rounded whole. Each is rolled at its own rarity's magic
	 * find, so the mix of material tiers is the floors' own.
	 */
	static constexpr int32 CommonMaterials = 343;
	static constexpr int32 EliteMaterials = 363;
	static constexpr int32 LegendaryMaterials = 544;
	static constexpr int32 HeraldMaterials = 435;

	/** R1: what each contribution the last arena holds adds to the item count, of any sub-type. */
	static constexpr float QuantityPerContribution = 0.02f;

	/** R1: what each Cow Level contribution adds on top of `QuantityPerContribution`. */
	static constexpr float QuantityPerCowLevelContribution = 0.10f;

	/** Added before rounding down, so a count that is a whole number in decimal is not lost to binary rounding. */
	static constexpr float WholeNumberTolerance = 1.0e-3f;

	/** The base count at a difficulty tier, clamped to 1 to 8. */
	static int32 BaseItemsAt(int32 DifficultyTier);

	/** The guaranteed upgrades at a difficulty tier, clamped to 1 to 8. */
	static int32 UpgradesAt(int32 DifficultyTier);

	/** R1: the items of the hoard, the base count raised by the last arena's contributions and rounded down. */
	static int32 ItemsAt(int32 DifficultyTier, const FCataclysmArenaContributions& Held);

	/** The Power Score's gear term of a piece of this rarity number (1 Everyday to 8 Cataclysmic) at this level. */
	static float GearTermAt(int32 RarityNumber, int32 GearLevel);

	/** `GearTermAt` of a worn piece: 0 for an empty slot and for a piece with no rarity, which the score does not count. */
	static float GearTermOf(const FCataclysmItem& Item);

	/**
	 * R2: the lowest upgrade level, from `Gate` up to `UCataclysmPowerScore::MaxUpgrade`, at which a piece of this rarity
	 * number has a gear term strictly above `WornTerm`; -1 when none does.
	 */
	static int32 LevelThatBeats(int32 RarityNumber, int32 Gate, float WornTerm);

	/**
	 * R2 and R3: which slots the hoard's guaranteed upgrades are for, and at what level each drops.
	 *
	 * @param Worn        every slot's item, indexed by `ECataclysmGearSlot` as `UCataclysmEquipmentComponent::GetSlots`
	 *                    holds it; a shorter array counts the missing slots as empty
	 * @param Rarity      the hoard's rarity, the tier's best (`TierBestRarity`)
	 * @param Gate        that rarity's upgrade level gate (`UCataclysmDropRoll::GearLevelGateFor`)
	 * @param Upgrades    how many guaranteed upgrades the tier gives
	 * @param BaseTable   the item bases, for a worn weapon's type and hands; null reads every weapon as one-handed of
	 *                    no type
	 * @return at most `Upgrades` entries, weakest slot first; fewer when fewer slots can be beaten
	 */
	static TArray<FCataclysmHoardUpgrade> UpgradePlanFor(const TArray<FCataclysmItem>& Worn, ECataclysmRarity Rarity,
														 int32 Gate, int32 Upgrades, const UDataTable* BaseTable);

private:
	static const FCataclysmItemBaseRow* BaseRowOf(const FCataclysmItem& Item, const UDataTable* BaseTable);
};
