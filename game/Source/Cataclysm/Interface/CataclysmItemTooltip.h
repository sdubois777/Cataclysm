// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "CataclysmItemTooltip.generated.h"

class UAbilitySystemComponent;

struct FCataclysmCarriedSlot;
struct FCataclysmItem;
struct FCataclysmRolledAffix;
struct FCataclysmRolledEnchantment;
class UDataTable;

/**
 * What a carried item says about itself, as lines of text.
 *
 * WHY THIS EXISTS. Issue #733. A cell in the carried inventory shows the item
 * base's own name and nothing else -- `Circlet`, `Jerkin`, `Striders`. Everything
 * that makes one Circlet different from another is invisible: its rarity, its
 * upgrade level, its affixes with their tiers and rolls, its enchantments, its
 * sockets and its Cataclysmic Residue.
 *
 * That matters because of a rule the design makes on purpose. The Storage
 * section of `docs/Cataclysm_GDD_v2.md` says an item that will not fit "stays on
 * the floor" and the player decides what is worth a slot. **A player cannot make
 * that decision from what the grid shows.**
 *
 * WHY IT IS A SEPARATE CLASS FROM THE WIDGET, which is the same reason
 * `UCataclysmInventoryScreen` is separate from `UCataclysmInventoryWidget` and
 * `UCataclysmCombatOverlay` is separate from `ACataclysmHUD`. The automation test
 * command in `tools/unreal_build.py` passes `-nullrhi`, so nothing that reaches
 * the screen can be watched by a test. Everything here is a static function over
 * plain values, so every wording rule below is covered while the drawing stays
 * uncovered.
 *
 * WHAT DECIDES WHERE THE PANEL GOES: NOTHING HERE, AND THAT IS NOT AN OMISSION.
 * Issue #733 asks what to do when the cursor is near a screen edge and how wide
 * the panel is, because when it was written the screen was drawn on a canvas and
 * had to work both out by hand. The port to Slate in issue #735 deleted
 * `CellRectFor` and `PanelCoversPoint` along with the rest of that arithmetic.
 * A Slate tool tip places itself, follows the cursor, keeps itself on screen and
 * knows which widget it belongs to, so the only thing left to decide is what it
 * says. That is this file.
 *
 * WHAT IS NOT HERE. Comparing the hovered item against what is worn, which is
 * what Diablo and Last Epoch both put beside the tool tip. Issue #832 built it,
 * in `UCataclysmItemComparison`: the character's totals that wearing the item
 * would change, and the worn piece's own lines from `LinesFor` here as a second
 * column. This file still says only what one item is.
 */
UCLASS()
class CATACLYSM_API UCataclysmItemTooltip : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * A character sheet stat name as a player reads it.
	 *
	 * `max_health` becomes `maximum health`, `crit_chance` becomes `critical
	 * strike chance`.
	 *
	 * WHY A TRANSFORMATION RATHER THAN A TABLE OF DISPLAY NAMES. There is no
	 * such table. `game/Data/Attributes.csv` says which primary attribute drives
	 * which stat and carries no wording, and adding a column would mean the
	 * workbook, the generator and the importer all changing for twenty short
	 * phrases. The whole transformation is underscores to spaces plus four word
	 * expansions, and
	 * `Cataclysm.Tooltip.EveryStatInTheDataReadsAsWords` checks the result
	 * against every stat that actually appears in `game/Data/ItemBases.csv` and
	 * `game/Data/Affixes.csv`, so a stat added later that this reads badly is a
	 * test failure rather than a surprise on screen.
	 */
	static FString StatInWords(const FString& Stat);

	/**
	 * How one affix reads, including its tier.
	 *
	 * THE FOUR SHAPES, AND THE FOURTH IS WHY THIS DOES NOT JUST FORMAT A NUMBER.
	 * `game/Data/Affixes.csv` holds 85 rows in four kinds and they do not all
	 * carry the same fields:
	 *
	 * | Kind | Rows | What it looks like |
	 * | :-- | --: | :-- |
	 * | Stat, flat | 20 | `+120 to maximum health (tier 7)` |
	 * | Stat, increased | 38 | `12% increased maximum health (tier 7)` |
	 * | Resistance | 3 | `+45 to Fire resistance (tier 7)` |
	 * | Hybrid | 13 | `+8 to maximum health, +5 to armor (tier 3)` |
	 * | Ailment | 11 | falls back to the sheet's own phrase |
	 *
	 * THE FLAT AND INCREASED WORDING FOLLOWS PATH OF EXILE, which writes
	 * `+120 to maximum Life` and `12% increased maximum Life`. Last Epoch and
	 * Diablo IV both use the same two shapes. It is the convention a player
	 * coming from any of them already reads without being taught, and the
	 * project has no reason to differ.
	 *
	 * A HYBRID READS AS ITS TWO HALVES, each its own affix two tiers down
	 * (`UCataclysmItemValues::HybridHalfValue`, issue #2883), joined onto one line
	 * because they came from one affix and occupy one of the item's four affix slots.
	 * Until issue #1177 it read the hybrid row's own top value, which is 0.0 on
	 * all thirteen of them, and printed `Health and armor: 0` on an item that
	 * was granting both halves perfectly well -- issue #847 fixed what a hybrid
	 * is WORTH and left what it SAYS.
	 *
	 * THE AILMENT FALLBACK IS NOT A PLACEHOLDER. An Ailment affix carries no
	 * value kind at all, so it has no "+N to X" shape to be put into. It names
	 * itself clearly in the sheet -- `Chance to bleed` -- so the line is that
	 * phrase and the number. `Cataclysm.Tooltip.EveryAffixInTheDataReads` walks
	 * all 85 rows and fails on any that produces nothing, which is what stops a
	 * shape added later being silently blank.
	 *
	 * @return an empty string when the affix is not in the table, since an affix
	 *         that cannot be looked up has nothing to say
	 */
	static FString AffixLine(const FCataclysmRolledAffix& Rolled,
							 const FCataclysmItem& Item,
							 const UDataTable* BaseTable,
							 const UDataTable* AffixTable);

	/**
	 * How one of a base's implicit stats reads.
	 *
	 * An implicit does not roll, so it has no tier and no band. It does scale
	 * with the piece's upgrade level, so a +5 helm states a bigger number than a
	 * +0 one and the tool tip has to say the number this piece actually has.
	 *
	 * THE AFFIX TABLE IS PASSED IN BECAUSE IT IS THE ONLY TABLE THAT SAYS
	 * WHETHER A STAT IS A PERCENTAGE. An implicit names a stat and a value
	 * and nothing about the unit, so without it a helmet's implicit evasion
	 * printed "+4 to evasion" two lines above an affix reading
	 * "+1.2% to evasion". Issue #1224.
	 *
	 * @param AtZero  the implicit's whole value at +0, the base row's
	 *                ImplicitNAtZero (issue #2883), not its stated +10 figure
	 * @return an empty string when the stat name is empty, which is how a base
	 *         with only one implicit says so
	 */
	static FString ImplicitLine(const FString& Stat, const FString& Kind,
								int32 AtZero, int32 GearLevel,
								bool bTwoHanded,
								const UDataTable* AffixTable);

	/**
	 * The lines describing what a weapon is, and nothing for anything else.
	 *
	 * How many hands it takes and which weapon type it is, its sub type, how
	 * fast it swings, the damage types it carries and how many it could ever
	 * carry. Issue #856.
	 *
	 * SEPARATE FROM LinesFor SO IT CAN BE ASKED DIRECTLY, because each of
	 * these has a rule behind it worth a test of its own -- most of all that a
	 * Shield states no swing rate, because a shield is not swung.
	 *
	 * @return empty for anything that is not a weapon, which is every base
	 *         whose WeaponType column is blank
	 */
	static TArray<FString> WeaponLines(const FCataclysmItem& Item,
									   const UDataTable* BaseTable);

	/**
	 * The word marking the negative half of an enchantment. "Drawback".
	 *
	 * THE DESIGN'S OWN WORD, from the weight table in
	 * `docs/Cataclysm_GDD_v2.md`: "significant drawback", "manageable drawback",
	 * "minor drawback". Not a term invented here.
	 */
	static const TCHAR* DrawbackPrefix;

	/**
	 * How one enchantment reads: its positive, then its negative. Up to 2 lines.
	 *
	 * TWO LINES FOR ONE SLOT, because one enchantment is a positive and a
	 * negative together and both are true of the item. Running them onto one
	 * line would make the longest tool tip in the game unreadable; a Cataclysmic
	 * piece carries four of these.
	 *
	 * THE NEGATIVE IS MARKED AND THE POSITIVE IS NOT. Issue #45 states the
	 * requirement: "The negatives are build-breaking by design, so the equip
	 * flow must make them impossible to miss." Colour is not available -- these
	 * are plain strings, and everything that draws them draws one colour -- so
	 * the word is what does it.
	 *
	 * THE SHEET'S OWN WORDING, WITH EACH RANGE REPLACED BY THIS ITEM'S NUMBER.
	 * The project owner ruled on 2026-09-11 that an enchantment "rolls a value
	 * evenly inside its range and keeps it, and the hover text shows it".
	 * `UCataclysmItemValues::EnchantmentTextAtRoll` writes the number, and it is
	 * the number the character's stat receives. Unlike an affix's, it is not
	 * scaled by the upgrade level: the same ruling says upgrading does not
	 * change it.
	 *
	 * @return no lines when neither row can be looked up, which is what an item
	 *         loaded from a save written before enchantments were stored gives
	 */
	static TArray<FString> EnchantmentLines(
		const FCataclysmRolledEnchantment& Rolled,
		const UDataTable* PositiveEnchantmentTable,
		const UDataTable* NegativeEnchantmentTable);

	/**
	 * Every line describing what a carried slot holds, in reading order.
	 *
	 * An empty slot gives no lines. A crafting material gives its name, how many
	 * are stacked and what it is for. An item gives its whole name, its upgrade
	 * level, what it is if it is a weapon, its implicits, its affixes, its
	 * enchantments, its sockets and its residue.
	 *
	 * ENCHANTMENTS COME AFTER THE AFFIXES AND BEFORE THE SOCKETS. They sit with
	 * the affixes because they are the same kind of thing to a player -- what
	 * carrying this does to the character -- and after them because they are the
	 * rarer half of that pair.
	 *
	 * EACH HALF UNDER A HEADING THAT COUNTS ITS SLOTS, "Affixes (3 of 4)" and
	 * "Enchantments (1 of 4)" (`AffixHeading`, `EnchantmentHeading`): since the
	 * owner's ruling of 2026-12-09 a piece holds up to four of each in slots of
	 * their own, and a player cannot otherwise see that a Legendary with three
	 * affixes has a place the forge can fill.
	 *
	 * `Character`, since issue #2835: the character reading it. Only a gem stack's lines read it, to say whether the gem
	 * does nothing for that character (`UCataclysmGems::NothingToIncreaseLineFor`); null keeps the line true for all.
	 */
	static TArray<FString> LinesFor(const FCataclysmCarriedSlot& Slot,
									const UDataTable* BaseTable,
									const UDataTable* AffixTable,
									const UDataTable* CraftingMaterialTable,
									const UDataTable* PositiveEnchantmentTable,
									const UDataTable* NegativeEnchantmentTable,
									const UAbilitySystemComponent* Character = nullptr);

	/**
	 * "Affixes (3 of 4)": how many of its four affix slots a piece of gear fills.
	 * Every piece of gear states it, the starting weapon's "(0 of 4)" included,
	 * since the forge can add an affix to any piece.
	 */
	static FString AffixHeading(const FCataclysmItem& Item);

	/** "Exalted: every affix 50% above its maximum", said under an Exalted piece's name. Empire tree slices 6 and 7. */
	static FString ExaltedLine();

	/** "Rough Draft affix (no craft can change it)", said above the piece's Rough Draft affix, under the four. Empire
	 *  tree slices 6 and 7: the owner's "5th affix" that "cannot be modified". */
	static FString RoughDraftHeading();

	/**
	 * "Enchantments (1 of 4)", or empty for a piece that carries none and has
	 * fewer than four affixes: one with four affixes is Masterful or better and
	 * can take an imprint, so its empty enchantment slots are worth stating.
	 */
	static FString EnchantmentHeading(const FCataclysmItem& Item);

	/** The same lines joined with newlines, which is what a tool tip takes. */
	static FString TextFor(const FCataclysmCarriedSlot& Slot,
						   const UDataTable* BaseTable,
						   const UDataTable* AffixTable,
						   const UDataTable* CraftingMaterialTable,
						   const UDataTable* PositiveEnchantmentTable,
						   const UDataTable* NegativeEnchantmentTable,
						   const UAbilitySystemComponent* Character = nullptr);

	/**
	 * A number as a tool tip states it: no decimal point when it is whole.
	 *
	 * `120` rather than `120.0`, and `2.5` rather than `2.500000`. Affix values
	 * come out of a tier band and a roll, so most are not whole and a few are.
	 */
	static FString NumberInWords(float Value);
};
