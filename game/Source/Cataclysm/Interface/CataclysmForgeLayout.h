// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Items/CataclysmForge.h"
#include "Player/CataclysmForgeCraft.h"
#include "CataclysmForgeLayout.generated.h"

class UCataclysmInventoryComponent;
class UCataclysmEquipmentComponent;

/** One piece of gear the forge lists: where it is, the name of its button, and its words. */
struct FCataclysmForgeEntry
{
	FCataclysmForgeTarget Target;
	FName ButtonName;
	FString Label;

	// ---- Crafting screen slice 2a: what the piece's row draws, the mocks' `.piece`.

	/** The piece's name alone, "Quality Helm", drawn in its rarity's colour. */
	FString Name;

	/** Its slot and level, drawn at the row's right in grey: "Head +2". */
	FString Where;

	/** The colour its name is drawn in: its rarity's, from the gear rarity table, as the inventory draws it. */
	FLinearColor Colour = FLinearColor::White;

	// ---- Crafting slice 5, the merchant's lists (`6_merchant.png`): the forge sets neither.

	/** A price drawn after the slot and level in the gold colour, "1,200 gold"; empty draws nothing. */
	FString Price;

	/** A stock piece already bought (`.piece.gone`): its name, where and price drawn in the edge colour. */
	bool bGone = false;
};

/** What one line of the crafting screen's item card, or a heading of its item list, is. Crafting screen slice 2a. */
enum class ECataclysmCraftLineKind : uint8
{
	/** A section's heading, grey capitals: "AFFIXES (2 OF 4)", "WORN". */
	Heading,
	/** A plain line: its words at the left, a grey note at the right ("tier 3, roll 72%", "empty"). */
	Line,
	/** An enchantment: its benefit at the left in the enchantment colour, its drawback at the right in the drawback's. */
	Enchantment,
	/** A learned affix on the Learned tab: its name at the left, its known tier at the right as seven pips, `Tier` filled. */
	Tier,
	/** An affix not learned, on the Learned tab: its name greyed at the left, and at the right how it is learned. */
	Unlearned,
	/** A rarity's chance on the merchant's Buy tab (`.odds .row`): a line in the smaller size, closer together. Slice 5. */
	Odds,
	/** The merchant's Sell price (`.sum`): the words at the left, the price at the right in gold and larger, a rule above
	 *  it in the edge colour and none under it. The rule above is the screen's to place. Crafting slice 5. */
	Sum,
};

/** One line of the item card, the mocks' `.card .head` and `.card .row`. */
struct FCataclysmCraftLine
{
	ECataclysmCraftLineKind Kind = ECataclysmCraftLineKind::Line;
	FString Left;
	FString Right;
	/** For a `Tier` line, the known tier, 1 to 7: how many of its seven pips are filled. 0 for every other kind. */
	int32 Tier = 0;
	/** The colour of the words at the left in place of the kind's own: a rarity's name in its colour, the merchant's
	 *  enchantment line. Unset on every forge line. Crafting slice 5. */
	TOptional<FLinearColor> LeftColour;
};

/**
 * THE FORGE'S WORDS FOR A PIECE, shared with the merchant's screen (crafting slice 5) so a piece reads the same on both.
 * Defined in `CataclysmForgeLayout.cpp`. A named namespace: the module is a unity build.
 */
namespace CataclysmCraftPieces
{
	/** An affix's words as the item card writes them, "+64 to armour", without the tier. */
	FString AffixWordsOf(const FCataclysmRolledAffix& Rolled, const FCataclysmItem& Item, const UDataTable* BaseTable,
						 const UDataTable* AffixTable);

	/** The piece's rarity, Everyday for a piece no rarity describes. */
	ECataclysmRarity RarityOf(const FCataclysmItem& Item);

	/** The base's slot, "Head" or "Weapon", from the item base table; empty for a base the table lacks. */
	FString BaseSlotOf(const FCataclysmItem& Item);

	/** A heading line, its words in capitals. */
	FCataclysmCraftLine Heading(const FString& Words);

	/** A line of `Kind`. */
	FCataclysmCraftLine Line(const FString& Left, const FString& Right,
							 ECataclysmCraftLineKind Kind = ECataclysmCraftLineKind::Line);
}

/** The item card, the mocks' `.card`: the piece's name in its rarity's colour, a grey line under it, and its sections. */
struct FCataclysmCraftCard
{
	FString Name;
	FLinearColor NameColour = FLinearColor::White;
	FString Sub;
	TArray<FCataclysmCraftLine> Lines;
};

/**
 * One socket action the forge offers for the piece chosen: put a carried gem into an empty socket, or take a gem out.
 * Issue #46, slice G4.
 */
struct FCataclysmForgeSocketAction
{
	FName ButtonName;
	FString Label;
	bool bUnsocket = false;
	int32 Socket = INDEX_NONE;
	FName Gem;
	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
};

/**
 * One socket the forge offers to add, or one socket's type it offers to change, for the piece chosen. Issue #46, slice
 * G9.
 */
struct FCataclysmForgeSocketWorkAction
{
	FName ButtonName;
	FString Label;
	bool bAdd = false;
	int32 Socket = INDEX_NONE;
	ECataclysmSocketType NewType = ECataclysmSocketType::Any;
};

/** One affix craft the forge offers for the piece chosen: reroll, perfect or raise the tier of one affix. #47, F1. */
struct FCataclysmForgeAffixAction
{
	FName ButtonName;
	FString Label;
	ECataclysmForgeAffixCraft Craft = ECataclysmForgeAffixCraft::RerollValue;
	int32 Affix = INDEX_NONE;
};

/**
 * One affix shift, or one step of choosing an affix to add, that the forge offers for the piece chosen. Issue #47, slice
 * F2. A shift names its affix; the chooser's steps name what they change; only `AddAffixButtonName` adds.
 */
struct FCataclysmForgeAffixChangeAction
{
	FName ButtonName;
	FString Label;
	bool bShift = false;
	int32 Affix = INDEX_NONE;
};

/** One of the residue tools' buttons for the piece chosen: an option to toggle or step, or the cleanse. #47, F5. */
struct FCataclysmForgeOptionAction
{
	FName ButtonName;
	FString Label;
};

/** One damage-type craft the forge offers for the weapon chosen. Issue #47, slice F4. */
struct FCataclysmForgeDamageTypeAction
{
	FName ButtonName;
	FString Label;
	ECataclysmForgeDamageTypeCraft Craft = ECataclysmForgeDamageTypeCraft::InfuseRandom;

	/** The type a specific infusion adds, or the type a change replaces; None for a random infusion. */
	FName Type;
};

/**
 * One imprint the forge offers, giving up one affix, or one enchantment whose drawback it offers to change, for the piece
 * chosen. Issue #47, slice F3.
 */
struct FCataclysmForgeEnchantmentAction
{
	FName ButtonName;
	FString Label;
	bool bImprint = false;

	/** A change's enchantment pair, from 0; none for an imprint, which gives nothing up (since 2026-12-09). */
	int32 Index = INDEX_NONE;

	/**
	 * What a change's question names: the enchantment's benefit as the tool tip reads it. For a chosen imprint, the
	 * benefit row's sentence. Empty for a random imprint.
	 */
	FString Named;

	/**
	 * An imprint of a chosen, learned enchantment, `Positive` its benefit row: true with `bImprint`. Crafting slice 4,
	 * issue #2919. The chooser's steps are actions too, with neither flag set; only `ChosenEnchantmentButtonName` imprints.
	 */
	bool bChosen = false;
	FName Positive;
};

/**
 * One gem combine the forge offers: two carried gems of a kind and rarity into one of the next rarity. Issue #46, slice
 * G6.
 */
struct FCataclysmForgeGemCombineAction
{
	FName ButtonName;
	FString Label;
	FName Gem;
	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
};

/**
 * The crafting screen's tabs, in the order they are shown: the approved mocks' five. A tab only chooses which actions are
 * shown; every action is handled as it was before tabs existed. LEARNED IS SHOWN EMPTY until the screen lists what has
 * been learned: its one
 * family offers no action, so it shows its heading and the reason (the coordinating session, 2026-12-17, the plan for
 * the properly built screens).
 */
enum class ECataclysmCraftTab : uint8
{
	Forge,
	Enchanter,
	Jeweler,
	Dismantle,
	Learned,
};

/** The kinds of action the screen groups under a heading, each on one tab. Crafting slice 1, issue #2919. */
enum class ECataclysmCraftFamily : uint8
{
	ItemLevel,
	Affixes,
	Residue,
	Enchantments,
	DamageTypes,
	Sockets,
	Combine,
	Dismantle,
	/** What dismantling has taught (crafting slice 3). No action yet: the tab does not list it yet. */
	Learned,
};

/**
 * One row of a tab: a heading, an action to press, or the reason a family offers nothing, greyed. Crafting slice 1: a
 * tab with nothing to offer still shows its headings, each with its reason, and never an empty column (the coordinating
 * session, 2026-12-17).
 */
struct FCataclysmForgeRowCost
{
	/** True for a row with a craft behind it. An option or a chooser's step has none, and its columns stay empty. */
	bool bCosted = false;

	/** Whether a press could do it now, and if not why: the rules', the plan's or the options' refusal. */
	bool bPossible = true;
	FString Refusal;

	/** The material it takes, how many, and how many are held. None for a craft that takes no material. */
	FName Material;
	int32 MaterialCount = 0;
	int32 MaterialHeld = 0;

	/** The gold and the days of the run it costs, with the options chosen. */
	int64 Gold = 0;
	int32 Days = 0;

	/** An option's gold and days as the mocks write them, "+870" and "-"; empty for a craft, whose figures are written
	 *  from `Gold` and `Days`. */
	FString GoldWords;
	FString DaysWords;

	/** A gem's name for a gem combine's material, "Of Life", which is not a row of the materials table; empty for a
	 *  material, whose name is read from that table. */
	FString MaterialWords;
};

/**
 * WHAT ONE ACTION ROW COSTS, as its columns show it under ACTION / MATERIAL (HELD) / GOLD / DAYS (crafting screen slice
 * 2b, the mocks' right-hand column). Read from the same quote the row's first press asks with
 * (`UCataclysmForgeWidget::RowCostFor`), so a row and its press cannot disagree.
 */
struct FCataclysmCraftRow
{
	FName ButtonName;
	FString Label;
	ECataclysmCraftFamily Family = ECataclysmCraftFamily::ItemLevel;
	bool bHeading = false;

	/** False for a reason row: shown greyed, and no press reaches it. */
	bool bAvailable = true;

	/** The row waiting on its confirm, or an option that is on. */
	bool bChosen = false;

	/**
	 * A listed line, not an action: an enchantment learned, on the Learned tab. Drawn as text in the enchantment colour
	 * the item card uses, at the card line's size; `bAvailable` is false with it, so no press reaches it.
	 */
	bool bListed = false;

	/** What an action row costs, and whether it can be done now. Empty for a heading, a reason or a listed line. */
	FCataclysmForgeRowCost Cost;
};

/**
 * Every word and every list the forge's screen shows, as pure functions of the character's gear and stones, so a test
 * reads them with no widget at all. The screen, `UCataclysmForgeWidget`, lays them out. The owner's ruling of
 * 2026-11-19.
 */
UCLASS()
class CATACLYSM_API UCataclysmForgeLayout : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The screen's title. */
	static FString Title();

	// ---- Crafting slice 1, issue #2919: the tabs, their headings, the reason a family offers nothing, the confirm.

	/** The tabs in the order shown, and each one's name and button. */
	static TArray<ECataclysmCraftTab> CraftTabs();
	static FString TabName(ECataclysmCraftTab Tab);
	static FName TabButtonNameFor(ECataclysmCraftTab Tab);
	static bool TabForButton(FName ButtonName, ECataclysmCraftTab& OutTab);

	/** The families on a tab, in the order shown, and the tab each is on. */
	static TArray<ECataclysmCraftFamily> FamiliesOn(ECataclysmCraftTab Tab);
	static ECataclysmCraftTab TabOf(ECataclysmCraftFamily Family);

	/** A family's heading, as the mocks write it. */
	static FString FamilyHeading(ECataclysmCraftFamily Family);

	/**
	 * Why a family offers nothing for the piece chosen, or with none chosen: what the greyed row says. `bWorn` says the
	 * piece chosen is worn, which is why a dismantle is not offered.
	 */
	static FString UnavailableReasonFor(ECataclysmCraftFamily Family, bool bHasChosen, bool bWorn);

	/** A reason row's button name: no press handler answers it. */
	static FName UnavailableButtonNameFor(int32 Index);

	/**
	 * The confirm button's words while a craft waits on it: the action and what the craft will charge, so a player never
	 * presses to find out (the coordinating session, 2026-12-17). "Upgrade to +1: 500 gold, 1 day".
	 */
	static FString ConfirmButtonText(const FString& Action, int64 Gold, int32 Days);

	/** The confirm button's words with nothing waiting on it. */
	static const TCHAR* ConfirmIdleText;

	/** The cancel button's words. */
	static const TCHAR* CancelText;

	/**
	 * Every piece the forge can raise, in the order the screen lists them: what is worn, in gear slot order, then what
	 * is carried, in cell order. A material's cell and an empty one are not pieces.
	 */
	static TArray<FCataclysmForgeEntry> EntriesFor(const UCataclysmEquipmentComponent* Equipment,
												   const UCataclysmInventoryComponent* Inventory);

	/** The item list's two headings, "WORN" and "CARRIED". Crafting screen slice 2a. */
	static FString PieceHeading(bool bWorn);

	/**
	 * THE ITEM CARD, for the piece chosen. Crafting screen slice 2a. Its sections hold the same words the card's text
	 * holds (`AffixesDetailFor`, `EnchantmentsDetailFor`, `SocketsDetailFor`), each split into a line with a note, and
	 * under the same headings the tool tip uses (`UCataclysmItemTooltip::AffixHeading`, `EnchantmentHeading`). A section
	 * with nothing in it and no heading of its own is left out.
	 */
	static FCataclysmCraftCard CardFor(const FCataclysmItem& Item, int32 MaxSockets, const UDataTable* PositiveTable,
									   const UDataTable* NegativeTable);

	//~ THE LEARNED TAB, the approved mocks' `5_learned.png`: the item slots at the left, the chosen slot's affixes with
	//  their known tier in the middle, the enchantments learned at the right. Filled once dismantling could teach
	//  (crafting slice 3, issue #2919); the coordinating session's acceptance of the plan, 2026-12-17.

	/** The item slots the affix table names, each once, in the order the table first names them. */
	static TArray<FString> LearnedSlotsFor(const TArray<FCataclysmLearnedAffix>& Affixes);

	/** The pieces column's button for the item slot `Slot` on the Learned tab, "LearnedSlot_Chest", and back. */
	static FName LearnedSlotButtonNameFor(const FString& Slot);
	static bool LearnedSlotForButton(FName ButtonName, FString& OutSlot);

	/** The pieces column's heading on the Learned tab, "SHOW AFFIXES FOR". */
	static FString LearnedSlotsHeading();

	/**
	 * The Learned tab's middle column for the item slot `Slot`: the heading "AFFIXES (KNOWN TIER OF 7)", then one line
	 * per affix that may appear on that slot, in the table's order. A learned one is a `Tier` line, its known tier's
	 * pips filled; one not learned is an `Unlearned` line saying how it is learned (`LearnedNote`).
	 */
	static TArray<FCataclysmCraftLine> LearnedAffixLinesFor(const TArray<FCataclysmLearnedAffix>& Affixes,
															const FString& Slot);

	/** What an affix not learned says at its right: "dismantle a piece that has it". */
	static FString LearnedNote();

	/**
	 * The words under the Learned tab's columns, where what is learned is kept: each lethality mode's account record,
	 * and a Solo Self-Found character's own record (`UCataclysmGameInstance::LearnedAffixTiersBy`).
	 */
	static FString LearnedFooter();

	/**
	 * The enchantments the Learned tab lists for the item slot `Slot`: every one of `All` that can be on a piece of that
	 * slot, by the rule the drop uses (`UCataclysmDropRoll::EnchantmentCanBeOnSlot`: its slot tags, and a skill or aura
	 * row on weapons and rings only), in `All`'s order. `All` is `UCataclysmForgeCraft::LearnedEnchantmentListFor`.
	 */
	static TArray<FCataclysmLearnedEnchantment> LearnedEnchantmentsOn(const TArray<FCataclysmLearnedEnchantment>& All,
																	  const FString& Slot);

	/** The Learned tab's right-hand heading with its count, as `5_learned.png` draws it: "ENCHANTMENTS LEARNED (3 OF 41)". */
	static FString LearnedEnchantmentsHeading(int32 Learned, int32 Of);

	/** The one greyed line for the enchantments not learned: "38 not learned: dismantle a piece that has one". */
	static FString UnlearnedEnchantmentsLine(int32 Count);

	//~ AN ACTION ROW'S COLUMNS, as the mocks draw them (crafting screen slice 2b). Each is empty for a row with no cost.

	/** "2 x Stone +5 (3)" for more than one, "Corrupted Mote (14)" for one: the material's name and the count held. */
	static FString RowMaterialText(const FCataclysmForgeRowCost& Cost);

	/** The gold, grouped as the game shows numbers: "1,740". */
	static FString RowGoldText(const FCataclysmForgeRowCost& Cost);

	/** The days of the run: "3". */
	static FString RowDaysText(const FCataclysmForgeRowCost& Cost);

	/** A piece's button: "Worn, Necklace: Quality Torc of Warding +2" or "Carried: Everyday Gloves +0". */
	static FString LabelFor(const FCataclysmItem& Item, const FCataclysmForgeTarget& Target);

	/** The button name that stands for a target, "Worn_9" or "Carried_14", and back. */
	static FName ButtonNameFor(const FCataclysmForgeTarget& Target);
	static bool TargetForButton(FName ButtonName, FCataclysmForgeTarget& OutTarget);

	/**
	 * What the screen says about the piece chosen: its name and level, its residue, and what raising it takes or why
	 * it cannot be raised. "Quality Torc of Warding, +2, residue 87. Raising it to +3 takes two +3 stones (5 held), adds
	 * 25 residue (to 112) and costs 1 day of the run."
	 */
	static FString DetailFor(const FCataclysmItem& Item, const FCataclysmForgeUpgrade& Plan);

	/** The upgrade button's words: "Upgrade to +3", or "Upgrade" for a piece that cannot be raised. */
	static FString UpgradeButtonText(const FCataclysmForgeUpgrade& Plan);

	/** The stones held, every level that has any: "Upgrade stones held: +1 x16, +2 x19, +3 x5", or that none are. */
	static FString StonesLine(const UCataclysmInventoryComponent* Inventory);

	/** A combine button's words: "Combine two +2 stones into one +3". */
	static FString CombineButtonText(int32 Level);

	/** The name of the upgrade button, and of a combine button for a level, and back. */
	static FName UpgradeButtonName();
	static FName CombineButtonNameFor(int32 Level);
	static int32 CombineLevelForButton(FName ButtonName);

	/** The levels a combine button is shown for: every level from 1 to 9 with at least one stone held. */
	static TArray<int32> CombineLevelsFor(const UCataclysmInventoryComponent* Inventory);

	//~ Gems in sockets. Issue #46, slice G4.

	/**
	 * The socket actions for a piece, socket by socket: a filled socket offers to take its gem out, "Unsocket Of The
	 * Viper (Superb) from socket 2"; an empty one offers each carried gem stack that fits it, "Socket Of The Titan
	 * (Superb) into socket 1 (Defense)". Sockets are numbered from 1 to the player. A gem that fits no socket of the
	 * piece is not offered.
	 */
	static TArray<FCataclysmForgeSocketAction> SocketActionsFor(const FCataclysmItem& Item,
																const UCataclysmInventoryComponent* Inventory);

	/** The action a button stands for, among those shown. False for a button that is no socket action. */
	static bool SocketActionForButton(FName ButtonName, const TArray<FCataclysmForgeSocketAction>& Shown,
									  FCataclysmForgeSocketAction& OutAction);

	/** The piece's sockets for the screen's detail, "Sockets: Attack socket: empty; Defense socket: ...", or empty. */
	static FString SocketsDetailFor(const FCataclysmItem& Item);

	//~ Adding a socket and changing a socket's type. Issue #46, slice G9.

	/**
	 * "Add a socket (3 of 6)" for a piece below its slot's maximum `MaxSockets`, then, socket by socket, "Make socket 1
	 * Defense" and "Make socket 1 Utility" for each EMPTY socket of a type, the two types it is not. A socket holding a gem
	 * and a socket for any gem are offered no change, as `UCataclysmForge::ChangeSocketTypeOf` refuses them.
	 */
	static TArray<FCataclysmForgeSocketWorkAction> SocketWorkActionsFor(const FCataclysmItem& Item, int32 MaxSockets);

	/** The action a button stands for, among those shown. False for a button that is none of them. */
	static bool SocketWorkActionForButton(FName ButtonName, const TArray<FCataclysmForgeSocketWorkAction>& Shown,
										  FCataclysmForgeSocketWorkAction& OutAction);

	//~ The three affix crafts. Issue #47, slice F1.

	/**
	 * The piece's affixes for the screen's detail, numbered from 1 as the buttons are: "Affixes: 1. +12 to armor (tier
	 * 2), roll 50 percent; 2. ...", each read as the item's tool tip reads it; empty for a piece with none.
	 */
	static FString AffixesDetailFor(const FCataclysmItem& Item);

	/**
	 * The piece's enchantments for the screen's detail, under the tool tip's own heading: "Enchantments (1 of 4): 1. Gain
	 * 20% increased health / You have no armor", each pair as the tool tip reads it. "Enchantments (0 of 4)" for a piece
	 * with four affixes and none, which an imprint can fill; empty when the tool tip states no heading. Since the owner's
	 * ruling of 2026-12-09, four of each in slots of their own.
	 */
	static FString EnchantmentsDetailFor(const FCataclysmItem& Item, const UDataTable* PositiveTable,
										 const UDataTable* NegativeTable);

	/**
	 * The affix crafts for a piece, affix by affix: "Reroll affix 1", then "Perfect affix 1" while its roll is below the
	 * top, then "Raise affix 1 to tier 3" while its tier is below 7. A perfecting and an upgrade that
	 * `UCataclysmForge::AffixWorkOf` would refuse for the affix itself are not offered; one refused for the material or
	 * the gold is, so pressing it says why.
	 */
	static TArray<FCataclysmForgeAffixAction> AffixActionsFor(const FCataclysmItem& Item);

	/** The same, with each affix's known tier, one per affix in the item's order (`UCataclysmForgeCraft::
	 *  KnownAffixTierFor`): a raise row then ends "(learned up to N)", or "(not learned)", the tier a raise may not
	 *  pass (crafting screen slice 2b, the mocks' words). */
	static TArray<FCataclysmForgeAffixAction> AffixActionsFor(const FCataclysmItem& Item, const TArray<int32>& KnownTiers);

	/** Affix `Index` of `Item` in the words the item card and the action rows use, "+64 to armour", read from the
	 *  shipped tables; empty for no such affix. Crafting screen slice 2b. */
	static FString AffixWordsFor(const FCataclysmItem& Item, int32 Index);

	/** The action a button stands for, among those shown. False for a button that is none of them. */
	static bool AffixActionForButton(FName ButtonName, const TArray<FCataclysmForgeAffixAction>& Shown,
									 FCataclysmForgeAffixAction& OutAction);

	//~ Adding a chosen affix, and shifting an affix. Issue #47, slice F2.

	/**
	 * The chooser's buttons: step through the affixes, and add the one shown. Its tier buttons went with crafting slice 3
	 * (issue #2919), which adds every chosen affix at tier 1.
	 */
	static FName AddAffixPreviousButtonName();
	static FName AddAffixNextButtonName();
	static FName AddAffixButtonName();

	/** "Shift affix 1", and so on, one for each affix of the piece. */
	static TArray<FCataclysmForgeAffixChangeAction> ShiftActionsFor(const FCataclysmItem& Item);

	/**
	 * The chooser for adding an affix, when the piece has a free slot of the four and `Addable` is not empty: "Previous
	 * affix", "Next affix", then "Add Flat armor". The affix shown is `Addable[Chosen]`; `Chosen` is the screen's, kept
	 * within the list by the screen. `Addable` is what the character has learned (crafting slice 3, issue #2919).
	 */
	static TArray<FCataclysmForgeAffixChangeAction> AddAffixActionsFor(const FCataclysmItem& Item,
																		const TArray<FName>& Addable, int32 Chosen,
																		const UDataTable* AffixTable);

	/**
	 * The chooser's line for the screen's detail: "Affix to add: Flat armor (prefix), 3 of 32", or that the
	 * piece holds four affixes, or that no learned affix fits it, or empty for a piece with no base.
	 */
	static FString AddAffixDetailFor(const FCataclysmItem& Item, const TArray<FName>& Addable, int32 Chosen,
									 const UDataTable* AffixTable);

	/** The action a button stands for, among those shown. False for a button that is none of them. */
	static bool AffixChangeActionForButton(FName ButtonName, const TArray<FCataclysmForgeAffixChangeAction>& Shown,
										   FCataclysmForgeAffixChangeAction& OutAction);

	//~ The residue tools. Issue #47, slice F5.

	/** The buttons' names: the Chaos Stabilizer's toggle, the Tainted Shards' step, and the cleanse. */
	static FName StabilizerButtonName();
	static FName ShardsButtonName();
	static FName CleanseButtonName();

	/**
	 * The residue tools' buttons for a piece: "Chaos Stabilizer: off (2 held)" while one is held or it is on; "Tainted
	 * Shards: 1 of 2 held" while one is held or some are asked; and "Cleanse half the residue (1 Purified Essence held)"
	 * while the piece carries residue. The two options apply to whichever craft is pressed next on this piece.
	 */
	static TArray<FCataclysmForgeOptionAction> OptionActionsFor(const FCataclysmItem& Item,
																 const FCataclysmForgeCraftOptions& Options,
																 int32 StabilizersHeld, int32 ShardsHeld, int32 EssenceHeld);

	//~ Dismantling a carried piece. Issue #2848, slice S2.

	/** The dismantle button's name. */
	static FName DismantleButtonName();

	/**
	 * The dismantle button's label for the piece chosen, "Dismantle this piece (it is destroyed)", for a carried piece
	 * with a rarity that is not the weapon made at creation, as `UCataclysmForge::DismantleOf` would take it; empty for any
	 * other, worn ones included, which are offered none.
	 */
	static FString DismantleLabelFor(const FCataclysmItem& Item, bool bWorn);

	//~ The three damage-type crafts. Issue #47, slice F4.

	/**
	 * A weapon's damage types for the screen's detail: "Damage types: War, Death; 2 of at most 4.", or, for the weapon
	 * made at creation, that the forge does not change them. Empty for an item that is no weapon (`MaxTypes` 0).
	 */
	static FString DamageTypesDetailFor(const FCataclysmItem& Item, int32 MaxTypes);

	/**
	 * The damage-type crafts for a weapon: below its maximum, "Infuse a random damage type" and "Infuse Death" for each
	 * type in `Open`, the types designed for it that it lacks; and, while `Open` is not empty, "Change War" for each type
	 * it carries. None for an item that is no weapon (`MaxTypes` 0) or the weapon made at creation (issue #2845).
	 */
	static TArray<FCataclysmForgeDamageTypeAction> DamageTypeActionsFor(const FCataclysmItem& Item,
																		 const TArray<FName>& Open, int32 MaxTypes);

	/** The action a button stands for, among those shown. False for a button that is none of them. */
	static bool DamageTypeActionForButton(FName ButtonName, const TArray<FCataclysmForgeDamageTypeAction>& Shown,
										  FCataclysmForgeDamageTypeAction& OutAction);

	//~ Imprinting an enchantment and changing an enchantment's drawback. Issue #47, slice F3.

	/**
	 * For a piece with four affixes and a free enchantment slot, Masterful and up, one "Imprint an enchantment", which
	 * gives nothing up since 2026-12-09 (until then one button for each affix, the player choosing which went, the
	 * survey's Q15); then "Change the drawback of 10% increased attack
	 * speed" for each enchantment that is not a set's, as `UCataclysmForge::ChangeNegativeOf` refuses a set's (ruled
	 * 2026-11-22, F3-Q1). A piece below the gear level the imprint needs is still offered it, so that pressing it says
	 * what it needs, as a stone level with one stone is offered a combine.
	 */
	static TArray<FCataclysmForgeEnchantmentAction> EnchantmentActionsFor(const FCataclysmItem& Item,
																		  const UDataTable* PositiveTable,
																		  const UDataTable* NegativeTable);

	/** The action a button stands for, among those shown. False for a button that is none of them. */
	static bool EnchantmentActionForButton(FName ButtonName, const TArray<FCataclysmForgeEnchantmentAction>& Shown,
										   FCataclysmForgeEnchantmentAction& OutAction);

	//~ Imprinting a chosen enchantment. Crafting slice 4, issue #2919.

	/** The chooser's buttons: step through the learned enchantments the piece can take, and imprint the one shown. */
	static FName ChosenEnchantmentPreviousButtonName();
	static FName ChosenEnchantmentNextButtonName();
	static FName ChosenEnchantmentButtonName();

	/**
	 * The chooser, on a piece the random imprint is offered on and with `Offered` not empty: "Previous enchantment",
	 * "Next enchantment", then "Imprint 10% increased attack speed", the benefit's sentence. The enchantment shown is
	 * `Offered[Chosen]`; `Chosen` is the screen's, kept within the list by the screen. `Offered` is
	 * `UCataclysmForgeCraft::ChosenEnchantmentsFor`: what the character has learned that the piece can take.
	 */
	static TArray<FCataclysmForgeEnchantmentAction> ChosenEnchantmentActionsFor(const FCataclysmItem& Item,
																				const TArray<FName>& Offered,
																				int32 Chosen,
																				const UDataTable* PositiveTable);

	/**
	 * The chooser's line for the screen's detail: "Enchantment to imprint: 10% increased attack speed, 3 of 12", or that
	 * no learned enchantment fits the piece; empty on a piece the random imprint is not offered on.
	 */
	static FString ChosenEnchantmentDetailFor(const FCataclysmItem& Item, const TArray<FName>& Offered, int32 Chosen,
											  const UDataTable* PositiveTable);

	//~ Combining gems. Issue #46, slice G6.

	/**
	 * A combine for each carried gem stack below Cataclysmic, in cell order: "Combine two Of Life (Superb) into one Of
	 * Life (Masterful), 3 held". A stack of one is still offered, as a stone level with one stone is, so that pressing it
	 * says why it cannot be done.
	 */
	static TArray<FCataclysmForgeGemCombineAction> GemCombineActionsFor(const UCataclysmInventoryComponent* Inventory);

	/** The gem combine a button stands for, among those shown. False for a button that is no gem combine. */
	static bool GemCombineActionForButton(FName ButtonName, const TArray<FCataclysmForgeGemCombineAction>& Shown,
										  FCataclysmForgeGemCombineAction& OutAction);
};
