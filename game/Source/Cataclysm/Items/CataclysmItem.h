// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "CataclysmItem.generated.h"

struct FCataclysmAffixRow;
struct FCataclysmEnchantmentEffectRow;
struct FCataclysmItemBaseRow;
class UDataTable;

/**
 * The eight item rarities, weakest first.
 *
 * RARITY IS NOT STORED ON AN ITEM. It is a label for what the item carries, so
 * it is computed rather than set: an item carrying one enchantment is a
 * Legendary, and one carrying three regular affixes and no enchantment is a
 * Superb. See UCataclysmItemValues::RarityOf.
 */
UENUM(BlueprintType)
enum class ECataclysmRarity : uint8
{
	Everyday	UMETA(DisplayName = "Everyday"),
	Quality		UMETA(DisplayName = "Quality"),
	Superb		UMETA(DisplayName = "Superb"),
	Masterful	UMETA(DisplayName = "Masterful"),
	Legendary	UMETA(DisplayName = "Legendary"),
	Mythical	UMETA(DisplayName = "Mythical"),
	Ascendant	UMETA(DisplayName = "Ascendant"),
	Cataclysmic	UMETA(DisplayName = "Cataclysmic"),
};

/**
 * One affix as it sits on a particular item.
 *
 * The affix itself -- what stat it grants, whether it is flat or increased, its
 * top value and which slots it may roll on -- lives in game/Data/Affixes.csv.
 * What belongs to the item is only which affix it got, at what tier, and where
 * in that tier's band it landed.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmRolledAffix
{
	GENERATED_BODY()

	/** Row name in the Affixes table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	FName Affix;

	/** 1 to 7. Tier N is worth N sevenths of the affix's top value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	int32 Tier = 1;

	/**
	 * Where in the tier's band the roll landed. 0 is the floor, 1 is the top.
	 *
	 * Stored rather than the resolved number, because the value also depends on
	 * the piece's upgrade level and on whether the piece is a two-handed weapon,
	 * both of which change after the item exists.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	float Roll = 1.0f;

	/**
	 * Which damage types a resistance affix covers. Empty for every other kind.
	 *
	 * A resistance family says how MANY types it covers and not which: the
	 * single-resistance family covers one, and which one is decided when the
	 * item drops. So the choice belongs to the item rather than to the affix.
	 * Left empty on a family covering all eight, since there is no choice to
	 * make.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	TArray<FName> DamageTypes;
};

/**
 * One enchantment as it sits on a particular item: a positive and a negative.
 *
 * ONE SLOT HOLDS BOTH HALVES, ruled by the project owner on 2026-09-07. The
 * design document's weight table describes each weight as an effect AND a
 * consequence together -- "Rare -- very powerful effect, severe consequence" --
 * and the section beneath it says a player "could theoretically land a weight 1
 * positive paired with a weight 1 negative". So an enchantment is a bargain
 * rather than a modifier, and one of an item's four enchantment slots buys the
 * whole bargain.
 *
 * THE TWO HALVES ARE DRAWN INDEPENDENTLY, which is the rest of that sentence:
 * "Positives and negatives roll independently -- a strong positive is not
 * guaranteed to come with a weak negative." The pools are different sizes, 379
 * and 196, so they could not be paired in the data even if the design wanted it.
 *
 * WHY ROW NAMES RATHER THAN THE TEXT. The same reason FCataclysmRolledAffix
 * stores which affix rather than what it grants: the effect wording lives in
 * `game/Data/EnchantmentsPositive.csv` and `EnchantmentsNegative.csv` and is one
 * answer for every item that rolled it. What belongs to the item is which two
 * rows it drew, and where inside each row's stated range it rolled.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmRolledEnchantment
{
	GENERATED_BODY()

	/** Row name in the EnchantmentsPositive table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	FName Positive;

	/** Row name in the EnchantmentsNegative table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	FName Negative;

	/**
	 * Where inside the positive row's stated range this item rolled: 0 is the
	 * first number the sentence states and 1 the second.
	 *
	 * THE PROJECT OWNER'S RULING OF 2026-09-11: "When an enchantment is put on
	 * an item, it rolls a value evenly inside its range and keeps it, and the
	 * hover text shows it. Upgrading the item from +0 to +10 does not change
	 * it." So this is set once, by `UCataclysmDropRoll::RollEnchantments`, and
	 * nothing afterwards moves it. `UCataclysmItemValues::EnchantmentValue`
	 * turns it into the number.
	 *
	 * STORED RATHER THAN THE NUMBER IT GIVES, as FCataclysmRolledAffix::Roll
	 * is, so that a range retuned in the workbook moves every item that rolled
	 * it rather than leaving each one holding a number the sheet no longer
	 * states.
	 *
	 * ONE ROLL FOR THE WHOLE HALF. Five sentences state two ranges, and both
	 * read this one number, so "a 20%-35% slow for 2-4 seconds" rolls a strong
	 * slow together with a long one. That keeps a save to one number per half,
	 * which is the cost the owner was shown when choosing this rule.
	 *
	 * 1 BY DEFAULT, THE TOP OF THE RANGE, which is FCataclysmRolledAffix::Roll's
	 * default too. An item built in code, or loaded from a save written before
	 * this field existed, therefore states the second number of each range.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	float PositiveRoll = 1.0f;

	/** The same as PositiveRoll, for the negative row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	float NegativeRoll = 1.0f;
};

/**
 * Which gems a socket fits. Issue #46, slice G3.
 *
 * Ruled by the coordinating session on 2026-11-21: sockets are typed, rolled evenly among the three on a drop, and a
 * gem fits a socket of its own type, its `GemType` in `game/Data/Gems.csv`. `Any` is no drop's type: it is what a socket
 * saved before sockets had types becomes ("sockets migrated from today's count fit any type").
 *
 * THE ENCHANTMENT "Sockets on this equipment fit any gem type" DOES NOT MAKE A SOCKET `Any`. It is read off the piece
 * each time a gem is socketed or applied (`UCataclysmGems::FitsAnyGem`) and never written into the socket, ruled by the
 * coordinating session on 2026-11-22 (slice G10, Q1), so a socket keeps the type it rolled under it. This comment said
 * the enchantment made a piece's sockets `Any` until then; that was the plan's sentence, and no code did it.
 */
UENUM(BlueprintType)
enum class ECataclysmSocketType : uint8
{
	Attack		UMETA(DisplayName = "Attack"),
	Defense		UMETA(DisplayName = "Defense"),
	Utility		UMETA(DisplayName = "Utility"),
	Any			UMETA(DisplayName = "Any"),
};

/**
 * One gem socket on an item: its type, and the gem in it, if any. Issue #46, slice G3.
 *
 * EVERY FIELD IS `SaveGame`, for the reason `FCataclysmItem` gives.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSocket
{
	GENERATED_BODY()

	/** Which gems it fits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	ECataclysmSocketType Type = ECataclysmSocketType::Any;

	/** The gem in it, a row key in `game/Data/Gems.csv`. None when it is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	FName Gem;

	/** That gem's rarity. Read only when `Gem` names one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	ECataclysmRarity GemRarity = ECataclysmRarity::Everyday;
};

/**
 * One item: which base it is, how far it has been upgraded, and what it rolled.
 *
 * WHAT IS NOT HERE. Rarity, because it is computed from the contents. The affix
 * values, because they depend on the upgrade level and the base. What an enchantment DOES, which is
 * `UCataclysmItemModifiers::AccumulateEnchantmentsInto` reading
 * `game/Data/EnchantmentEffects.csv` since issue #45: an enchantment with no row
 * there still changes nothing.
 *
 * EVERY FIELD ON THIS STRUCT AND ON FCataclysmRolledAffix IS MARKED `SaveGame`,
 * and it has to be, one field at a time. An item is persisted inside a character
 * record, and `FCataclysmSaveStorage` converts only properties carrying that flag
 * -- a rule it applies all the way down, into structs held by structs. A field
 * added here without the flag is dropped from every save with no error and no
 * warning, and the item comes back with that value at its default. Issue #529 and
 * `docs/Save_System_Design.md` section 4.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmItem
{
	GENERATED_BODY()

	/** Row name in the ItemBases table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	FName Base;

	/** The +0 to +10 upgrade level. It multiplies every affix and implicit on
	 *  the piece, by about 3.52 at +10. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	int32 GearLevel = 0;

	/**
	 * The damage types this weapon carries. Empty on anything but a weapon.
	 *
	 * THE WEAPON'S OWN, NOT AN AFFIX'S. FCataclysmRolledAffix above also has
	 * a DamageTypes array and it is a different thing: that one says which
	 * types a resistance affix covers. This one is what the weapon itself
	 * grants, and it is what unlocks class trees and skills.
	 *
	 * ROLLED WHEN THE ITEM DROPS and never afterwards, from one type up to
	 * the lower of the base's MaxDamageTypes and how many types that weapon
	 * type has at all, at any difficulty tier since 2026-10-25.
	 * UCataclysmDropRoll::RollDamageTypes does it and carries the design
	 * document's wording for the rule.
	 *
	 * THE CLASS TREES READ IT, AND SO DO THE SKILLS. Since issue #857 layer 1
	 * the worn weapons' lists decide which class trees can be spent in and whose
	 * effects apply (`UCataclysmEquipmentComponent::CarriedDamageTypesOf`). Since
	 * issue #837 layer 2 the same list decides the skill pool: each worn weapon
	 * type with the types that weapon's own list carries (the owner's "Each
	 * weapon its own types", 2026-12-03), each slot filled by default
	 * (`UCataclysmWeaponSkills::PoolFor`). The player choosing which skill goes
	 * in which slot is issue #837's later layers.
	 *
	 * AND THE WEAPON CREATION GIVES CARRIES THE CHOSEN TYPE, not a roll. Ruled
	 * 2026-10-25. A changed creation choice changes it in place
	 * (`UCataclysmEquipmentComponent::CarryCreationDamageType`), on a weapon
	 * marked `bMadeAtCreation` and on no other (Q-L1). ON THAT WEAPON THE FIRST
	 * ENTRY IS THE CHOSEN TYPE and any after it were added by the forge, which
	 * that change keeps (issue #2845, option (b), ruled 2026-12-09).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	TArray<FName> DamageTypes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	TArray<FCataclysmRolledAffix> Affixes;

	/**
	 * How many enchantments the piece carries, 0 to 4, in slots of their own.
	 *
	 * STILL THE RARITY AUTHORITY, and still a separate field from the array
	 * below on purpose. From the first enchantment, rarity is this count, and an
	 * item assembled by hand in a test sets this without naming any
	 * enchantment. Collapsing the two would make every such test name two
	 * rows it does not care about.
	 *
	 * WHEN BOTH ARE SET THEY MUST AGREE. A dropped item fills the array and this
	 * count from the same rarity, so the array's length equals this.
	 * `Cataclysm.Enchantments.ADroppedItemCarriesAsManyEnchantmentsAsItsRaritySays`
	 * is what holds them together.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	int32 EnchantmentCount = 0;

	/**
	 * Which enchantments the piece carries, each a positive and a negative.
	 *
	 * EMPTY IS NOT THE SAME AS NONE. An item built by hand may set
	 * EnchantmentCount above and leave this empty; a dropped item fills both.
	 * Anything reading this for display has to cope with an item whose count
	 * says four and whose array is empty, which is what every item that dropped
	 * before this field existed looks like after being loaded from a save.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	TArray<FCataclysmRolledEnchantment> Enchantments;

	/**
	 * The piece's gem sockets, from none up to its base's maximum, each with its type and the gem in it.
	 *
	 * A LIST SINCE ISSUE #46 (slice G3), AND A COUNT BEFORE IT. The name is kept so that every reader of the old count
	 * stops compiling rather than reading a list as a number. A drop rolls how many uniformly, so a piece can arrive
	 * with none, and the Add Socket craft only has something to do because of that; each socket's type is rolled
	 * evenly among Attack, Defense and Utility. A gem in a socket of a WORN piece adds its modifier
	 * (`UCataclysmGems::AddSocketedGems`); in a carried piece it does nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	TArray<FCataclysmSocket> Sockets;

	/**
	 * The Cataclysmic Residue the piece carries.
	 *
	 * A COST, NEVER A BENEFIT. It raises what crafting this item charges in gold
	 * and days, and it counts toward the Worn Residue that can get a character
	 * hunted by a corrupted copy of itself. An item carries some from the moment
	 * it drops, in a band set by its rarity.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	float Residue = 0.0f;

	/**
	 * Kills made while this item was worn in a weapon slot. Issue #1833, the
	 * kill counter: "This weapon has 5-20% more damage for every
	 * 100,000-500,000 kills" reads it.
	 *
	 * EVERY PLAYER KILL COUNTS ON BOTH WORN WEAPONS, or on the one item when it
	 * is two-handed, because both weapons' damage is in every blow: the game
	 * sums their damage into one attack damage and nothing records which hand
	 * struck. Ruled 2026-09-25 under the owner's delegation.
	 * `UCataclysmEquipmentComponent::NoteKillOnWornWeapons` raises it.
	 *
	 * SAVED WITH THE ITEM, so a weapon keeps its count unequipped, in the stash
	 * and across a save.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	int32 Kills = 0;

	/**
	 * Whether this is the weapon character creation gave: the starting weapon, or the weapon a creation choice put
	 * on. Issue #857 layer 1, ruled 2026-10-25 (Q-L1).
	 *
	 * WHY A MARKER AND NOT THE ITEM'S CONTENTS. A change of the creation choice's damage type rewrites the creation
	 * weapon's `DamageTypes` (`UCataclysmEquipmentComponent::CarryCreationDamageType`). Recognising that weapon by
	 * what it holds would also rewrite a player's own drop of the same weapon type carrying one type, once saves load
	 * (#753). Only this flag says which weapon it is.
	 *
	 * SET ONLY BY `ACataclysmPlayerCharacter::GiveStartingWeapon` AND `ApplyCreationChoice`. False on every drop and
	 * every item built elsewhere. SAVED WITH THE ITEM; a field with a default is not a schema version bump, and a file
	 * without it reads as false. `Cataclysm.LoadCharacter` loads a save since 2026-10-30 (#753).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	bool bMadeAtCreation = false;

	/**
	 * The gear level the item arrived at: a drop's `UCataclysmDropRoll::ArrivalGearLevel` (`RollItem`), which follows the
	 * tier since the owner's ruling of 2026-12-16 and was the rarity's gate before it, 0 for the weapon made at creation. Issue #2848, slice S2, ruled by the coordinating session on 2026-11-22.
	 *
	 * WHAT A DISMANTLE REFUNDS READS IT: one upgrade stone of each level the item was RAISED through, from this + 1 to
	 * `GearLevel`, which is exactly half of the two stones each level consumed. The level alone cannot say it: a Legendary
	 * can drop at +4 with no stone spent, so reading `GearLevel` would hand a dropped Cataclysmic stones nobody paid for.
	 *
	 * -1, UNKNOWN, FOR AN ITEM SAVED BEFORE THE FIELD EXISTED, read as the gate of its present rarity, so it never refunds
	 * more than was spent. A field with a default is not a schema version bump, by `bMadeAtCreation`'s precedent.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	int32 GearLevelAtDrop = -1;

	/**
	 * The difficulty tier the item dropped at, 1 to 8; the tier in play for the weapon made at creation. Issue #2848, slice
	 * S2. A dismantle's base upgrade stone is capped at this tier's best stone, so a tier 1 piece carried to tier 8 gives
	 * a tier 1 piece's stones. 0, UNKNOWN, for an item saved before the field existed, read as the run's tier at the
	 * dismantle. A field with a default, so no schema version bump.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	int32 TierAtDrop = 0;

	/**
	 * Whether the piece is Exalted: every affix on it, the Rough Draft affix included, is worth its tier's maximum times
	 * 1.5 (`UCataclysmItemValues::ExaltedHalves` halves) whatever its roll. Flawless Production and Residue Mastery
	 * give a craft the chance (empire tree slices 6 and 7, 2026-12-17). The owner's text: "all rolls to +50 of their max
	 * values"; the owner chose "50% above max", a fixed figure. ONE FLAG ON THE ITEM, NOT ONE PER AFFIX, so an affix added later
	 * is Exalted too and no affix is an exception a player must find by testing (the coordinating session, 2026-12-17).
	 *
	 * A field with a default, so no schema version bump; a file without it reads as false.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	bool bExalted = false;

	/**
	 * Rough Draft's affix, in a slot of its own beside the four: the owner's "5th affix" that "cannot be modified".
	 * `Affix` is none when the piece has no such affix. Any crafted piece can gain one, however many of the four are
	 * filled ("5th" names the slot; the coordinating session, 2026-12-17).
	 *
	 * HELD APART FROM `Affixes` ON PURPOSE. Rarity, the item's name, Imprint, dismantling, the merchant's four-affix
	 * limit, Add Affix's limit and every per-affix forge button read `Affixes` as four at most. Kept apart, no craft can
	 * reach it, and only what should see it reads it: the stat sum, the merchant's price, dismantle teaching, the tool
	 * tip and the forge card. Last Epoch's sealed affix is the same shape: it moves "to a 5th affix slot", and "Sealed
	 * affixes cannot be crafted on" (Maxroll's Last Epoch crafting guide).
	 *
	 * A field with a default, so no schema version bump; a file without it reads as none.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Item")
	FCataclysmRolledAffix RoughDraftAffix;

	/** Whether `RoughDraftAffix` holds an affix. */
	bool HasRoughDraftAffix() const { return !RoughDraftAffix.Affix.IsNone(); }

	/** The four affixes, then the Rough Draft affix when there is one: every affix whose value counts. */
	TArray<FCataclysmRolledAffix> AffixesThatCount() const
	{
		TArray<FCataclysmRolledAffix> Out = Affixes;
		if (HasRoughDraftAffix())
		{
			Out.Add(RoughDraftAffix);
		}
		return Out;
	}
};

/**
 * What an item is worth, ported from `sim/cataclysm_sim/affixes.py`.
 *
 * Static functions over plain numbers, like UCataclysmDamageCalculation and
 * UCataclysmStatPipeline, so every curve can be tested by passing values in.
 *
 * THREE THINGS DECIDE AN AFFIX'S VALUE, and they are independent of each other:
 *
 *   TIER      seven of them. Since issue #2883 each affix states seven
 *             whole-number ranges, tier 1 first, in its row's T1 Min to T7 Max
 *             cells (`FCataclysmAffixRow::TierRange`).
 *
 *   ROLL      picks one of the whole numbers in the tier's range, each equally
 *             likely (`WholeAtRoll`), so that the crafting materials which
 *             reroll and perfect a value have something to do.
 *
 *   UPGRADE   the piece's +0 to +10 level multiplies each end of the range by
 *             1 + 0.15 a level, 2.5 at +10, rounded half up (`UpgradedWhole`).
 *             AN AFFIX'S TIER RANGES ARE ITS +0 FIGURES, so a +10 piece gives
 *             2.5 times what the cells state: a T7 23 to 25 reads 58 to 63.
 *             An implicit is the other way round: its stated figure is the +10
 *             one, and its +0 value is that over 2.5 (issue #2883, D9).
 *             This said every stated affix value was the +10 figure, and the
 *             tiers sevenths of a top value, until 2026-12-06; both had been
 *             false since #2883 replaced that rule on 2026-11-25.
 *
 * A two-handed weapon then doubles the result, which is what balances its four
 * affix slots against the eight a dual wielder holds.
 */
UCLASS()
class CATACLYSM_API UCataclysmItemValues : public UObject
{
	GENERATED_BODY()

public:
	/** Affixes have seven tiers, because the crafting material that raises them
	 *  levels an affix to the seventh. */
	static constexpr int32 MaxAffixTier = 7;

	/** A piece upgrades from +0 to +10. */
	static constexpr int32 MaxGearLevel = 10;

	/**
	 * Up to four regular affixes a piece, and up to four enchantments in slots
	 * of their own. Ruled by the project owner on 2026-12-09 ("Build 4+4 as
	 * is"); until then the four slots held affixes and enchantments between
	 * them. Two constants, so no code adds the two counts together.
	 */
	static constexpr int32 AffixSlotsPerPiece = 4;
	static constexpr int32 EnchantmentSlotsPerPiece = 4;

	/** At most two of the four affixes may be prefixes, and at most two suffixes. */
	static constexpr int32 PrefixesPerPiece = 2;
	static constexpr int32 SuffixesPerPiece = 2;

	/**
	 * How far below its top a tier's band reaches. 0.25 is 25%.
	 *
	 * Without a band the crafting materials that reroll and perfect a value are
	 * dead content, because a tier would have exactly one possible value.
	 */
	static constexpr float RollBandFraction = 0.25f;

	/**
	 * Each upgrade level adds this share, so a +10 piece is 2.5 times a +0 one.
	 *
	 * WAS 0.25245807054891267 AND IS NOW 0.15, changed on 2026-09-03 for issue
	 * #1179. The old figure was the Power Score model's own upgrade weight,
	 * shared deliberately so gear level could not mean two things in two places.
	 * It now does mean two things, and that is the point: how much an upgrade is
	 * WORTH to a rating is one question, and how much it MULTIPLIES the numbers
	 * printed on an item is another. Easing the second would otherwise have
	 * moved every Power Score in the game, which has its own anchors and no
	 * reason to change.
	 *
	 * WHY IT WAS EASED. This ladder multiplies the affix tier ladder, and 9.33
	 * times 3.52 put a tier 1 roll on an un-upgraded drop at 3.04% of the
	 * endgame value -- against Last Epoch's 16.7% across its own seven tiers.
	 * Twelve affixes could not show more than three different numbers early in
	 * the game and three could only ever display 0.0.
	 *
	 * BOTH LADDERS WERE EASED AND NEITHER WAS DELETED, which is the project
	 * owner's decision of 2026-09-03: two levers are the point, and the fault
	 * was the size of their product. See TierFraction for the other half. 3.0
	 * times 2.5 is about 10x, against 32.9x before.
	 *
	 * `sim/cataclysm_sim/affixes.py` holds the same number as
	 * `GEAR_LEVEL_FACTOR`, and `POWER_SCORE_UPGRADE_FACTOR` beside it still
	 * holds the Power Score weight, so a reader sees both and sees they differ.
	 */
	static constexpr float GearLevelFactor = 0.15f;

	/**
	 * How much more a tier 7 affix is worth than a tier 1 one, before the roll.
	 *
	 * WAS EFFECTIVELY 7.0, as the ladder `Tier / MaxAffixTier`, AND IS NOW 3.0.
	 * See TierFraction for the shape and GearLevelFactor above for why.
	 * Issue #1179.
	 */
	static constexpr float TierLadderSpan = 3.0f;

	/**
	 * What each half of a hybrid affix is worth, against the whole affix.
	 *
	 * THE DESIGN STATES IT TWICE. `docs/Cataclysm_GDD_v2.md`, on why a hybrid
	 * and one of its halves cannot sit on one piece: "A hybrid grants each half
	 * at 70%". And the Hybrid Affixes section: "A hybrid is worth 1.4 affixes
	 * spread across two stats, where a single affix is worth 1.0 concentrated in
	 * one. So it wins a slot when a build needs both and loses when it needs one
	 * badly."
	 *
	 * IT IS DERIVED RATHER THAN CHOSEN, and `sim/cataclysm_sim/affixes.py` says
	 * why: it is the ratio the project owner already set between the
	 * two-resistance affix and the single-resistance one, 14 against 20. Both
	 * rows are in game/Data/Affixes.csv, and
	 * Cataclysm.Items.TheHybridShareIsTheResistanceRatio reads them and fails if
	 * this constant stops matching, rather than the two quietly drifting.
	 */
	static constexpr float HybridFraction = 0.7f;

	/**
	 * What a two-handed weapon multiplies its own implicits and affixes by.
	 *
	 * DERIVED, NOT CHOSEN. Two one-handed weapons hold eight affix slots against
	 * a two-hander's four, so 2 is the figure that makes the two loadouts worth
	 * the same in affixes -- which the design requires, because the Power Score
	 * model counts two one-handed weapons as one equipped piece so that dual
	 * wielding is not worth free power.
	 *
	 * It reaches the implicits as well as the affixes. Without that the
	 * two-hander loses outright: two one-handed bases SUM their damage, so an
	 * Axe and a Sword give 86 against a Greatsword's stated 78.
	 */
	static constexpr float TwoHandedMultiplier = 2.0f;

	/** What a piece at this upgrade level does to everything it carries. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static float GearLevelMultiplier(int32 GearLevel);

	/** Tier N is worth N sevenths of an affix's top value. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static float TierFraction(int32 Tier);

	/** The lowest and highest an affix can roll at a tier, at +10. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static void TierBand(float TopValue, int32 Tier, float& OutLow, float& OutHigh);

	/**
	 * What the three ladders leave of an affix at their very bottom.
	 *
	 * Tier 1's share of the top, times the bottom of the roll band, times
	 * an un-upgraded piece against a fully upgraded one. It comes to 0.1,
	 * and that product is the whole of issue #1230: the worst roll of every
	 * affix in the game was exactly a tenth of its stated top.
	 *
	 * COMPUTED FROM THE THREE CONSTANTS RATHER THAN WRITTEN OUT, so easing
	 * any of them moves this with it instead of leaving a fourth number to
	 * keep in step.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static float WorstMultiplier();

	/**
	 * Each upgrade level adds this many hundredths to the multiplier: +0 is
	 * 100, +10 is 250. GearLevelFactor written as whole hundredths, because
	 * the upgrade rounding below is exact only in integers: 10 x 1.15 is 11.5
	 * on paper and 11.4999... in floating point, which rounds the wrong way.
	 * Issue #2883.
	 */
	static constexpr int32 GearLevelStepHundredths = 15;

	/**
	 * A HYBRID AT TIER N GRANTS EACH HALF AS ITS OWN AFFIX AT TIER N - 2, so a
	 * hybrid rolls tiers 3 to 7 only. Two tiers down on the old ladder was
	 * 0.693 of the value, the design's 70% hybrid share within one per cent,
	 * read off each half's own whole-number ladder rather than multiplied
	 * (D6 of the approved proposal, issue #2883).
	 */
	static constexpr int32 HybridTierDrop = 2;
	static constexpr int32 LowestHybridTier = HybridTierDrop + 1;

	/**
	 * THE LOWEST TIER A ROW'S AFFIX IS MADE AT: `LowestHybridTier` for a hybrid, 1 for every other and for no row. The
	 * drop, each craft that puts an affix on a piece and the read of a save ask this one function (issue #2915), so no
	 * piece in play holds a hybrid below tier 3.
	 */
	static int32 LowestTierOf(const FCataclysmAffixRow* Row);

	/**
	 * AN EXALTED AFFIX IS WORTH ITS TIER'S MAXIMUM TIMES THIS, whatever its roll: the maximum at the piece's level and
	 * hands, times 1.5, rounded once with a half going up. The owner's text: "all rolls to +50 of their max values"; the
	 * owner chose "50% above max". Diablo IV's Greater Affix has the same shape: the maximum possible value plus 50%.
	 * Held as whole halves, 3 halves being 1.5, so the rounding is exact in integers (`ExaltedWhole`).
	 */
	static constexpr int32 ExaltedHalves = 3;

	/** The per cent above the maximum an Exalted affix is worth: 50. For the words that say so. */
	static constexpr int32 ExaltedPercentAbove = (ExaltedHalves - 2) * 50;

	/** A tier's maximum, Exalted: `High` times `ExaltedHalves` halves, a half going up. Every value is at least zero. */
	static int32 ExaltedWhole(int32 High) { return (High * ExaltedHalves + 1) / 2; }

	/**
	 * A +0 whole number at an upgrade level: multiplied in whole hundredths
	 * and rounded once, a half going up. Always from the +0 number, never
	 * from the level below, so rounding never compounds. A two-handed weapon
	 * doubles inside the rounding. Issue #2883, rule 3.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static int32 UpgradedWhole(int32 AtZero, int32 GearLevel, bool bTwoHanded = false);

	/**
	 * One of the whole numbers Low to High, each equally likely: the roll in
	 * [0, 1] is cut into High - Low + 1 equal shares. EnchantmentValue's rule
	 * at a precision of one. Issue #2883, rule 4.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static int32 WholeAtRoll(int32 Low, int32 High, float Roll);

	/** An affix's tier range at an upgrade level: both ends of its +0 range
	 *  upgraded. Zero to zero on a Hybrid row. */
	static void AffixRangeAt(const FCataclysmAffixRow& Affix, int32 Tier,
							 int32 GearLevel, bool bTwoHanded,
							 int32& OutLow, int32& OutHigh);

	/**
	 * One affix's value, a whole number: the roll's position among the whole
	 * numbers of its tier's range at the piece's upgrade level.
	 *
	 * SINCE ISSUE #2883 THE RANGE IS READ FROM THE ROW'S T1Min..T7Max, the
	 * approved proposal's whole-number ranges at +0. TopValue and Floor are no
	 * longer read here; issue #2904 retires them.
	 *
	 * THE ROLL IS A POSITION, NOT A +0 NUMBER. An item stores its roll in
	 * [0, 1], and the number is that position among the tier's whole numbers at
	 * the item's level, so every number a tool tip's range shows can roll, and
	 * upgrading never lowers a roll. A save carries Affix, Tier and Roll and
	 * never a value, so the new ranges need no save migration.
	 */
	static float AffixValue(const FCataclysmAffixRow& Affix, int32 Tier,
							float Roll, int32 GearLevel, bool bTwoHanded = false,
							bool bExalted = false);

	/**
	 * One half of a hybrid at a hybrid tier: that half's own affix at tier
	 * HybridTier - HybridTierDrop.
	 *
	 * A TIER BELOW 3 IS READ AS TIER 3, ruled by the coordinating session on
	 * 2026-11-25 for pieces saved before issue #2883 bounded the drop. Since
	 * issue #2915 nothing in play is below it: every maker starts a hybrid at
	 * tier 3 (`LowestTierOf`), and a saved one below it is lifted as its record
	 * is read (`FCataclysmAffixRenames::LiftHybridsIn`).
	 */
	static float HybridHalfValue(const FCataclysmAffixRow& Half, int32 HybridTier,
								 float Roll, int32 GearLevel, bool bTwoHanded = false,
								 bool bExalted = false);

	/**
	 * An implicit's value: its whole +0 value (the base row's ImplicitNAtZero)
	 * upgraded as an affix's range is. It does not roll, so it has no tier.
	 *
	 * RENAMED FROM ImplicitValue IN ISSUE #2883, which took the stated +10
	 * figure and divided it. A different name rather than a changed parameter,
	 * so a caller still passing the +10 figure fails to compile instead of
	 * being converted to an integer in silence.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static float ImplicitValueAtLevel(int32 AtZero, int32 GearLevel,
									  bool bTwoHanded = false);

	/**
	 * One enchantment number: where a roll lands inside a stated range.
	 *
	 * `From` is the value at a roll of 0 and `To` the value at a roll of 1:
	 * the first and second numbers of the range the sentence states, each
	 * carrying the row's sign. So "reduced by 30%-50%" is From -30 and To -50,
	 * and the top roll is the larger reduction, which is what the hover text
	 * says.
	 *
	 * EVERY WRITTEN VALUE IS EQUALLY LIKELY. This is how the project owner's
	 * "rolls a value evenly inside its range" is read. The range is cut into
	 * the values it can be written as, at the precision of its two ends --
	 * "10%-30%" is the 21 whole numbers 10 to 30, and "0.5-1" the six tenths
	 * 0.5 to 1 -- and the roll picks one of them, each with an equal share.
	 * Rounding a continuous draw instead would give each end half the chance
	 * of every value between them.
	 *
	 * NOT SCALED BY THE UPGRADE LEVEL, which is the second half of the same
	 * ruling, and why this takes no gear level where AffixValue does.
	 *
	 * A RANGE OF ONE VALUE, which is every row whose sentence states a single
	 * number, gives that number whatever the roll.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static float EnchantmentValue(float From, float To, float Roll);

	/**
	 * An enchantment's sentence with every range in it replaced by the number
	 * this roll gives, for the hover text. "Your block chance is increased by
	 * 10%-20%" at a roll of 1 reads "Your block chance is increased by 20%".
	 *
	 * THE SAME NUMBER THE STAT RECEIVES. The number comes from EnchantmentValue
	 * given the two ends as the sentence writes them, and
	 * `tools/generate_datatables.py` refuses an effect row whose two values are
	 * not a range that sentence states, so what the player reads and what the
	 * character gets cannot differ.
	 *
	 * A RANGE IS TWO NUMBERS JOINED BY A HYPHEN, each with an optional percent
	 * sign, with optional spaces around the hyphen. All 390 ranges in the two
	 * enchantment tables are written that way, measured on 2026-09-11. A
	 * number may carry thousands commas, as in "100,000 - 500,000", and the
	 * number that replaces it keeps them. A hyphen that does not sit between
	 * two numbers, as in "2-Piece", is left alone.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static FString EnchantmentTextAtRoll(const FString& Effect, float Roll);

	/**
	 * An enchantment row's sentence at this roll, WITH THE RANGES ITS ROW MARKS
	 * AS ROLLING DOWN rolled from their second number to their first. This is
	 * what the hover text shows. `EnchantmentTextAtRoll` above is this with no
	 * range marked.
	 *
	 * @param RollsDown  the row's `RollsDown`: places counted from 1, separated
	 *                   by commas. A place the sentence does not have is ignored
	 */
	static FString EnchantmentTextFor(const FString& Effect, const FString& RollsDown,
									  float Roll);

	/** The places a `RollsDown` cell names, counted from 1. */
	static TSet<int32> RangesRollingDown(const FString& RollsDown);

	/**
	 * Every range an enchantment's sentence states, as the first and second
	 * number of each, in the order the sentence gives them. These are the
	 * ranges EnchantmentTextAtRoll replaces.
	 */
	static TArray<FVector2D> EnchantmentRanges(const FString& Effect);

	/**
	 * What an item carrying this many enchantments and affixes IS.
	 *
	 * The definition of rarity, not a lookup on a stored field. From the first
	 * enchantment the enchantment count decides, with 0 to 4 affixes; with
	 * none, the affix count does. Returns false for a combination no item can
	 * have: nothing at all, or more than four of either.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static bool RarityOf(int32 EnchantmentCount, int32 AffixCount,
						 ECataclysmRarity& OutRarity);

	/** How many regular affixes a piece of this rarity drops with: four from Masterful up. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static int32 AffixSlotsFor(ECataclysmRarity Rarity);

	/** How many enchantments a piece of this rarity carries, 0 to 4. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static int32 EnchantmentsFor(ECataclysmRarity Rarity);

	/** A slot count divided into prefixes and suffixes, at its most even. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static void PrefixSuffixSplit(int32 Slots, int32& OutPrefixes,
								  int32& OutSuffixes);
};

/**
 * Turning an item into the modifiers a character's stats are computed from.
 *
 * Separated from the value curves above because this one needs the data tables
 * and those need nothing. Every function here takes the tables as arguments
 * rather than finding them, so a test can build its own.
 */
UCLASS()
class CATACLYSM_API UCataclysmItemModifiers : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Every modifier one item contributes, KEYED BY THE STAT IT AFFECTS.
	 *
	 * Keyed rather than returned as one flat list because
	 * UCataclysmStatPipeline::Evaluate answers "what is this ONE stat worth",
	 * so it needs the modifiers for that stat and no others. A flat list would
	 * have to be filtered by something the modifier does not carry.
	 *
	 * Stat names are the character sheet's own, matching
	 * `sim/cataclysm_sim/character.py`: `max_health`, `armor`,
	 * `resistance_demonic` and so on.
	 *
	 * A RESISTANCE FAMILY BECOMES ONE MODIFIER PER DAMAGE TYPE. The affix says
	 * how many types it covers; the item says which. A family covering all eight
	 * needs no choice, so an empty list on the item means all of them.
	 *
	 * AN ITEM NEVER PRODUCES A "MORE" MULTIPLIER. Affixes and implicits are
	 * flat or increased; the multiplicative bucket belongs to gems, passive
	 * keystones and enchantments. The pipeline enforces that too, but producing
	 * one here would be caught only as a warning at evaluation time.
	 */
	static TMap<FName, TArray<FCataclysmStatModifier>> ModifiersFor(
		const FCataclysmItem& Item,
		const UDataTable* BaseTable,
		const UDataTable* AffixTable);

	/** Merge one item's modifiers into a character's running totals. */
	static void AccumulateInto(TMap<FName, TArray<FCataclysmStatModifier>>& Totals,
							   const FCataclysmItem& Item,
							   const UDataTable* BaseTable,
							   const UDataTable* AffixTable);

	/** The eight damage types, in the order the design document lists them. */
	static const TArray<FName>& DamageTypeNames();

	/** The character sheet stat holding resistance to a damage type. */
	static FName ResistanceStatFor(FName DamageType);

	/** The rarity an item is, from what fills its slots. */
	static bool RarityOfItem(const FCataclysmItem& Item,
							 ECataclysmRarity& OutRarity);

	/** Whether the base is a two-handed weapon, which doubles its values. */
	static bool IsTwoHanded(const FCataclysmItem& Item,
							const UDataTable* BaseTable);

	/**
	 * The Affixes table row whose AffixName is this, or null.
	 *
	 * BY DISPLAY NAME RATHER THAN BY ROW KEY, because a hybrid affix names its
	 * two halves as the affix names they are ("Flat magic find") and the row key
	 * is decorated with the kind ("Stat_Flat_magic_find").
	 *
	 * SHARED RATHER THAN COPIED, and that is not tidiness. It lived in an
	 * anonymous namespace in CataclysmDropRoll.cpp, and a second copy in another
	 * file of this module would compile alone and collide the moment both files
	 * were clean at once, because Unreal's unity build merges them and excludes
	 * only the files you have modified. That has broken `development` once
	 * already.
	 */
	static const FCataclysmAffixRow* AffixNamed(const UDataTable* AffixTable,
												const FString& AffixName);

	/** The stat name a weapon's own damage is carried under, in every sheet. */
	static const TCHAR* AttackDamageStat;

	/**
	 * The stat name a swing rate is carried under, in every sheet.
	 *
	 * NOT WHERE A WEAPON'S OWN RATE LIVES, unlike the damage above. A base
	 * states its rate in its own AttackSpeed column; this name is what an
	 * INCREASE to that rate is carried under, whether it comes from an affix or
	 * from a base's implicit. A Sword carries `attack_speed increased 5` as its
	 * second implicit, for example.
	 */
	static const TCHAR* AttackSpeedStat;

	/**
	 * `crit_chance`, the third stat whose base comes from what is held.
	 *
	 * IT BEHAVES LIKE ATTACK SPEED AND NOT LIKE ATTACK DAMAGE. The design
	 * gives critical strike chance to the skill being used rather than to
	 * the character, so like a swing rate it is a base that no class line
	 * can state and no implicit supplies, and it arrives through
	 * UCataclysmPlayerClassStats::ApplyTo's BaseOverrides argument.
	 */
	static const TCHAR* CritChanceStat;

	/**
	 * `area_of_effect`, how wide a skill's shape is drawn.
	 *
	 * NAMED HERE WITH THE OTHER THREE because a stat name is the key that ties
	 * a sheet's row to a gameplay attribute, and a second spelling of one in
	 * another file is a modifier that silently reaches nothing. This one is read
	 * by `UCataclysmSkillTemplate::AreaOfEffectMultiplier` rather than by
	 * anything about an item, which is why it did not need a name until issue
	 * #943 gave a skill a reason to ask for the stat by name.
	 */
	static const TCHAR* AreaOfEffectStat;

	/** Where the imported item base table lives. */
	static const TCHAR* BaseTableAssetPath;

	/** The item base table, or null with the reason logged. */
	static const UDataTable* LoadBaseTable();

	/** Where the imported enchantment effect table lives. Issue #45. */
	static const TCHAR* EnchantmentEffectTableAssetPath;

	/** The enchantment effect table, or null with the reason logged. */
	static const UDataTable* LoadEnchantmentEffectTable();

	/**
	 * Every modifier the enchantments on these worn items grant, merged into a
	 * character's running totals. Issue #45.
	 *
	 * WHAT A ROW GRANTS IS IN `game/Data/EnchantmentEffects.csv`, and an
	 * enchantment with no row there grants nothing. Every modifier here comes
	 * from the Enchantment source, which the pipeline lets into the "more"
	 * bucket.
	 *
	 * A BENEFIT APPLIES ONCE, HOWEVER MANY WORN PIECES CARRY IT, AT THE HIGHER
	 * OF THEIR ROLLS. The design: "Each enchantment can only appear once across
	 * all of a player's equipped gear", to prevent "degenerate stacking of
	 * powerful effects". `docs/DECISIONS.md` settled on 2026-09-11 that the
	 * same benefit on a second piece is refused at equip with a message, and
	 * nothing refuses it yet. Until something does, this keeps the rule's
	 * purpose true, and takes the higher roll so that the result does not
	 * depend on which piece was put on first.
	 *
	 * A DRAWBACK APPLIES FOR EVERY WORN PIECE CARRYING IT, each at its own
	 * roll. Nothing here may make a cost smaller than the items say, and two
	 * pieces that share only a drawback may both be worn.
	 *
	 * A SET ROW GRANTS NOTHING PER PIECE. Granting one per piece would hand a
	 * single piece its set's two-piece bonus, because the row an item records
	 * for a set is that set's lowest threshold row. The worn pieces of each set
	 * are counted instead, and then:
	 *
	 *   - every bonus row of that set whose threshold the count reaches is
	 *     granted, so ten pieces hold the 2-piece, 6-piece and 10-piece bonuses
	 *     together;
	 *   - the set's drawback is granted once for the whole set, joining at the
	 *     first bonus's threshold, which is the owner's ruling of 2026-09-08;
	 *   - a set with no drawback row grants nothing at all, because
	 *     `UCataclysmDropRoll::EveryEnchantmentSet` leaves it out. Never a
	 *     bonus without its cost.
	 *
	 * AN ITEM IS ONE PIECE OF A SET however many of its enchantment slots carry
	 * that set, and an item carrying two different sets is a piece of each.
	 *
	 * ALL THREE TABLES ARE NEEDED. Without the two enchantment tables a set row
	 * cannot be told from any other, so a missing one grants nothing at all.
	 *
	 * @param Actions where rows that MOVE A POOL go, or null to skip them. A row
	 *                naming an action is not a stat modifier and cannot be one,
	 *                so it leaves by this door instead of through `Totals`. It
	 *                rides this same walk because the rules about which roll
	 *                applies -- a benefit once at the higher roll, a drawback per
	 *                piece at its own -- are the same for both kinds of row and
	 *                must not be written twice.
	 *
	 * @param ExtraRows effect rows to grant as they are, after the worn items',
	 *                at the set rows' roll, or null for none: the rows a held
	 *                random buff wears, each already renamed under the buff's
	 *                own enchantment name
	 *                (`UCataclysmAbilitySystemComponent::HeldRandomBuffEffectRows`).
	 *                Built by the same lines as a worn row, so no action is
	 *                built a second way. Issue #2538, batch 2.
	 *
	 * @param TagChanges where TAG ROWS go (`AddsTags`, `RemovesTags`), or null to skip them. A tag row is neither a
	 *                modifier nor an action, so it adds to neither. Ruled by the owner 2026-12-09.
	 *
	 * @return how many modifiers were added. ACTIONS ARE NOT COUNTED IN IT: the
	 *         figure has meant modifiers since issue #45 and a caller reading it
	 *         as "did anything apply" would be told something different from
	 *         what it was told before.
	 */
	static int32 AccumulateEnchantmentsInto(
		TMap<FName, TArray<FCataclysmStatModifier>>& Totals,
		const TArray<FCataclysmItem>& Worn,
		const UDataTable* EffectTable,
		const UDataTable* PositiveTable,
		const UDataTable* NegativeTable,
		TArray<FCataclysmPoolAction>* Actions = nullptr,
		const TArray<FCataclysmEnchantmentEffectRow>* ExtraRows = nullptr,
		TArray<FCataclysmSkillTagChange>* TagChanges = nullptr);

	/**
	 * The key a row's own stacks are counted under: its enchantment and its
	 * stat, which the generator never lets two rows share. Issue #1833. Two
	 * worn copies of one enchantment share it, and so share one count.
	 */
	static FName OwnStackKeyFor(const FCataclysmEnchantmentEffectRow& Effect);

	/**
	 * How far a row scaled by `enemies_in_reach_while_own_stack` counts enemies,
	 * in metres. Ruled by the project owner on 2026-10-17 for Warlord's Will's
	 * ten-piece bonus: "+10% more damage per enemy within 8 m". A constant and
	 * not a cell, because the Enchantment Effects sheet has no reach column;
	 * `EnchantmentModifierFor` writes it onto the modifier, which is where
	 * `UCataclysmAbilitySystemComponent::WithEnemiesInReach` reads a reach.
	 */
	static constexpr float OwnStackWindowReachMetres = 8.0f;

	/**
	 * The step a row's scale takes at this roll. Issue #1833, the kill counter.
	 * `ScaleStep` for a row stating one step; for a row stating
	 * `ScaleStepHigh`, the number between the two at the roll's place, as
	 * `UCataclysmItemValues::EnchantmentValue` places a value, so one roll
	 * picks both of a sentence's numbers.
	 */
	static float RolledScaleStep(const FCataclysmEnchantmentEffectRow& Effect, float Roll);

	/**
	 * How long a row's stacks last at this roll. Issue #1833, ruled 2026-09-30.
	 * `StackSeconds` for a row stating one time; for a row stating
	 * `StackSecondsHigh`, the number between the two at the roll's place, the
	 * way `RolledScaleStep` picks a step.
	 */
	static float RolledStackSeconds(const FCataclysmEnchantmentEffectRow& Effect, float Roll);

	/**
	 * A row's first condition's threshold at this roll. Issue #1833, ruled
	 * 2026-09-30. `ConditionValue` for a row stating one threshold; for a row
	 * stating `ConditionValueHigh`, the number between the two at the roll's
	 * place, the way `RolledScaleStep` picks a step.
	 *
	 * A HIGHER ROLL IS A HIGHER THRESHOLD, WHICH MAY BE WORSE. "Your abilities
	 * are free when above 80%-95% hp" is 80 to 95, so the hover text, which
	 * shows the sentence's number at the roll, and the threshold agree; the top
	 * roll is the hardest to meet. A labelled judgement of the same ruling.
	 */
	static float RolledConditionValue(const FCataclysmEnchantmentEffectRow& Effect, float Roll);

	/**
	 * Whether one more kill takes this item across a step of a `weapon_kills`
	 * row one of its enchantments carries, from a count of `KillsBefore`.
	 * Issue #1833. The equipment refreshes the grant only when it does.
	 */
	static bool KillCrossesAStep(const FCataclysmItem& Item, int32 KillsBefore,
								 const UDataTable* EffectTable);

	/**
	 * The first base of a weapon type: the row a weapon TYPE stands for wherever no item names its own.
	 *
	 * A TYPE HAS FIVE BASES SINCE 2026-12-30 (the owner's "Yes, all three" to the page of that day), and they differ in
	 * their implicits, their damage included: an Axe gives 18 at +0 and a Hatchet 16. So "a Sword" with no item behind
	 * it has to be one certain row, and it is the one that was the type's only base until then: `Weapon_Sword`,
	 * `Weapon_Two_Handed_Crossbow`. A new character's weapon (`UCataclysmCharacterCreation::ItemBaseFor`),
	 * `WeaponDamageForType` and the frame benchmark's weapon ask here.
	 *
	 * THE SMALLEST ROW NAME OF THE TYPE, and `tools/generate_datatables.py` names the rows so that this is that base:
	 * every later base of a type carries the first one's name in front, `Weapon_Sword_Falchion` (`base_row_key`). Not
	 * the first row met: a DataTable's rows live in a map, and its order is not the sheet's.
	 *
	 * A SKILL NEVER ASKS THIS FOR ITS DAMAGE. That reads the weapon worn (`WeaponDamageForItem`).
	 *
	 * @return none when the table is missing or no row is of that weapon type
	 */
	static FName FirstBaseOfWeaponType(const UDataTable* BaseTable, const FString& WeaponType);

	/**
	 * Whether two bases are of one kind: both rows of the table, of the same slot and, for weapons, the same weapon type.
	 * The bases a drop picks between at its last step (`UCataclysmDropRoll::RollBase`), and the ones the forge's Change
	 * Base turns into each other (`UCataclysmForge::ChangeBaseOf`).
	 *
	 * THE SAME HANDS AND THE SAME CELLS TOO. `tools/generate_datatables.py` refuses a weapon type whose bases differ in
	 * them, and every base of an armor or jewelry slot takes the same cells; asked here as well, because a piece that
	 * changes its base keeps its hand and its cells in the bag, and a table that broke that rule must not move it.
	 *
	 * A base is of its own kind. False for a base the table lacks, and with no table.
	 */
	static bool AreBasesOfOneKind(const UDataTable* BaseTable, FName One, FName Other);

	/**
	 * Every base of the kind of `Base`, itself included, by row name from the smallest: a slot's five or six, a weapon
	 * type's five with the one the type had before first (`FirstBaseOfWeaponType`). Sorted, because a DataTable's order
	 * is not the sheet's. Empty for a base the table lacks.
	 */
	static TArray<FName> BasesOfTheKindOf(const UDataTable* BaseTable, FName Base);

	/**
	 * What a weapon of this TYPE supplies as attack damage: its first base's (`FirstBaseOfWeaponType`).
	 *
	 * BY TYPE RATHER THAN BY BASE NAME, because that is what the game currently
	 * has to ask with. UCataclysmWeaponSlotsComponent equips a weapon TYPE --
	 * "Greataxe" -- rather than a rolled item, since items that carry a rolled
	 * damage type and a gear level do not exist yet. Every other function on
	 * this class takes an FCataclysmItem and should be preferred once they do.
	 *
	 * THE TWO-HANDED MULTIPLIER IS APPLIED HERE, and leaving it out would be a
	 * silent halving. The sheets state a Greataxe at 72 and that is the figure
	 * BEFORE doubling, so a Greataxe supplies 144 at gear level 10 and about 41
	 * at gear level 0. FCataclysmItemBaseRow says so, and TwoHandedMultiplier
	 * explains why two-handers double.
	 *
	 * @param GearLevel  0 to 10. The stated values are the +10 figures.
	 * @return 0 when the table is missing, the type is not a weapon, or the
	 *         base carries no attack damage implicit
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static float WeaponDamageForType(const UDataTable* BaseTable,
									 const FString& WeaponType,
									 int32 GearLevel);

	/**
	 * How many times a second a weapon type swings.
	 *
	 * NOT AN IMPLICIT, UNLIKE THE DAMAGE ABOVE, which is why this reads its own
	 * column rather than searching the two implicit slots. A weapon's rate is an
	 * intrinsic property of the base, listed apart from its modifiers -- Path of
	 * Exile and Last Epoch both treat it that way, and FCataclysmItemBaseRow
	 * says so on the field itself.
	 *
	 * NO GEAR LEVEL, ALSO UNLIKE THE DAMAGE. A weapon does not swing faster for
	 * being a better example of itself. Increased attack speed comes from
	 * affixes, which multiply this base -- and multiplied nothing until issue
	 * #647, because nothing ever wrote this onto a character.
	 *
	 * @return 0 when the table is missing or the type is not a weapon. Zero
	 *         means "no rate at all", which the automatic basic attack reads as
	 *         never swinging rather than as swinging infinitely fast.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Item")
	static float WeaponAttackSpeedForType(const UDataTable* BaseTable,
										  const FString& WeaponType);

	// -- what the weapons actually worn are worth. Issue #840 --------------
	//
	// PREFER THESE OVER THE TWO BY TYPE ABOVE. Those take a weapon TYPE because
	// that is all the game could ask with when they were written, and their own
	// header says every function taking an FCataclysmItem should be preferred
	// once rolled items exist. They exist, since issues #828 and #830, and a
	// type cannot answer at what upgrade level the weapon is held, nor which of
	// two worn weapons is meant.

	/**
	 * What one worn weapon supplies as attack damage, at its own upgrade level.
	 *
	 * THE UPGRADE LEVEL COMES FROM THE ITEM, which is the whole difference from
	 * WeaponDamageForType. That function is given a level by its caller, and
	 * UCataclysmWeaponSlotsComponent passed 0 every time because nothing ever
	 * set it, so a worn +5 whip was computed as a +0 whip. Issue #840.
	 *
	 * IMPLICITS ONLY, NOT AFFIXES, matching `weapon_base_damage` in
	 * `sim/cataclysm_sim/player_damage.py`, which is the model these numbers
	 * were tuned against. A weapon's attack damage AFFIXES are a separate
	 * question and are not answered here or anywhere else yet.
	 *
	 * @return 0 when the table is missing, the base is not in it, or the base
	 *         carries no attack damage implicit. A Shield returns 0.
	 */
	static float WeaponDamageForItem(const FCataclysmItem& Item,
									 const UDataTable* BaseTable);

	/**
	 * Whether a worn weapon supplies any attack damage at all.
	 *
	 * A SHIELD DOES NOT, and it is the only weapon today that does not. The rule
	 * reads the base's own implicits rather than naming the Shield, so another
	 * weapon of the same kind needs no change here. `armed_weapons_in` in
	 * `sim/cataclysm_sim/player_damage.py` says the same thing the same way:
	 * a weapon granting no damage contributes nothing to the basic attack,
	 * neither damage nor swing rate.
	 */
	static bool WeaponIsArmed(const FCataclysmItem& Item,
							  const UDataTable* BaseTable);

	/**
	 * The attack damage a character's worn weapons supply between them. SUMMED.
	 *
	 * THE DESIGN SAYS SUM, and this is the code that makes it true. From the
	 * Dual Wielding section of `docs/Cataclysm_GDD_v2.md`: "this game blends two
	 * weapons into one swing, summing their base damage and averaging their
	 * attack speed, so there is no first weapon for the swing to belong to."
	 * Before issue #840 the game answered with one weapon's damage, taken from
	 * whichever weapon slot happened to be occupied first, so a second weapon
	 * changed nothing at all.
	 *
	 * Weapons supplying no damage are skipped, so a weapon with a Shield is
	 * worth the weapon.
	 */
	static float BlendedWeaponDamage(const TArray<FCataclysmItem>& Weapons,
									 const UDataTable* BaseTable);

	/**
	 * The rate a character's worn weapons swing at. AVERAGED.
	 *
	 * AVERAGED RATHER THAN SUMMED, AND THAT ASYMMETRY IS THE POINT. It is what
	 * stops summing damage being a strict advantage: a character holding two
	 * weapons deals more per swing than either alone but does not also swing at
	 * the faster weapon's rate. `attack_speed_of` in
	 * `sim/cataclysm_sim/affixes.py` records that both Path of Exile and Last
	 * Epoch resolve it the same way, Path of Exile by alternating hands.
	 *
	 * AVERAGED OVER THE WEAPONS THAT ARM, so a weapon held with a Shield swings
	 * at its own rate rather than at the mean of itself and a shield that is
	 * never swung.
	 *
	 * NOT MULTIPLIED BY ANYTHING. The two-handed multiplier applies to a
	 * weapon's implicits and affixes, and a rate is neither.
	 *
	 * @return 0 when nothing armed is worn, which the automatic basic attack
	 *         reads as never swinging rather than as swinging infinitely fast.
	 */
	static float BlendedAttackSpeed(const TArray<FCataclysmItem>& Weapons,
									const UDataTable* BaseTable);
};
