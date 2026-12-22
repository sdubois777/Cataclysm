// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UDataTable;
class UObject;
class UStruct;

/**
 * Affix rows that were renamed, and the walk that points a loaded save, or a loaded loot filter file, at the new names.
 * Fervour slice B, 2026-12-18: the coordinating session's ruling of 2026-12-17, under the owner's request, that every
 * player-visible "class resource" says Fervour. The flat affix's row name is "Stat_" plus its name, so renaming the
 * affix renames the row, and a saved item, a learned affix or a loot filter rule holding the old name would find nothing.
 *
 * The same shape as `FCataclysmEnchantmentRenames`, with two more kinds of field, because two of the four places an
 * affix name is stored are not structs: the learned affixes are a map's keys, and a loot filter rule's affixes are a
 * list of names.
 *
 * ONE STEP, NEVER A CHAIN. Every old name maps straight to a current row of `game/Data/Affixes.csv`. A Python check
 * that parses `Aliases()` and refuses a target that is not a current row, a target that is also an old name, and an old
 * name that is still a row lands with the workbook rename, because the new row does not exist before it.
 *
 * AND THE SAME WALK LIFTS A STORED HYBRID TO TIER 3, the lowest tier it has (`LiftHybridsIn`, issue #2915).
 */
class CATACLYSM_API FCataclysmAffixRenames
{
public:
	/** Every renamed row: the name a save or a loot filter rule may hold, and the row it means now. */
	static const TMap<FName, FName>& Aliases();

	/** The row a stored name means now: its alias, or the name itself. */
	static FName Current(FName Stored);

	/**
	 * Point every affix name inside this object at its current row. Called by `FCataclysmSaveStorage::FromJson` after a
	 * record's fields are read, beside the enchantment rename, so every loaded record passes through it.
	 *
	 * A WALK OVER THE PROPERTIES: it goes into struct fields and arrays of structs, renames each rolled affix's `Affix`,
	 * re-keys each map `NameMapFields` names and renames each list of names `NameListFields` names.
	 *
	 * @return how many names were changed, so a test can tell "renamed" from "found nothing to rename".
	 */
	static int32 RenameIn(UObject* Object);

	/** The same walk over one struct's memory. `UCataclysmLootFilterStore::FromJson` calls it on the loot filter file. */
	static int32 RenameInStruct(const UStruct* Struct, void* Memory);

	/**
	 * Lift every hybrid affix this object stores below tier 3 to tier 3, and every hybrid learned below tier 3 to tier 3.
	 * A hybrid has no tier 1 or 2 (`UCataclysmItemValues::LowestTierOf`), but the forge added them at tier 1 from
	 * 2026-12-16, and kept a lower tier when a shift drew one, until issue #2915; dismantling such a piece taught that tier.
	 *
	 * NO FIGURE ON A CHARACTER CHANGES: its value was read at tier 3 all along (`HybridHalfValue`), by the ruling of
	 * 2026-11-25 that a hybrid saved at tier 1 or 2 "is read as tier 3 with no save step". What changes is the tier the
	 * screens and the merchant read, and that one raise takes it to tier 4 where the first two changed nothing. NO SAVE
	 * STEP HERE EITHER: the version is the same, and the file is left as it is until the game next writes it.
	 *
	 * Called by `FCataclysmSaveStorage::FromJson` after `RenameIn`, since a row is found by its current name.
	 *
	 * @return how many tiers were lifted; 0 without an affix table.
	 */
	static int32 LiftHybridsIn(UObject* Object, const UDataTable* AffixTable);

	/**
	 * THE LISTS OF AFFIX ROW NAMES THE WALK RENAMES, by field name: today `Affixes`, a loot filter rule's affixes.
	 * Matched by field name, not a property meta tag, as the enchantment walk's are, because meta data is not compiled
	 * into a packaged game and this walk runs there.
	 */
	static const TArray<FName>& NameListFields();

	/**
	 * THE MAPS KEYED BY AFFIX ROW NAME THE WALK RE-KEYS, by field name: today `LearnedAffixTiers`, the account's and a
	 * Solo Self-Found character's learned affixes, each a map from row name to the highest tier learned.
	 */
	static const TArray<FName>& NameMapFields();
};
