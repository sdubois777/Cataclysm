// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Items/CataclysmForge.h"
#include "Player/CataclysmForgeCraft.h"
#include "CataclysmForgeLayout.generated.h"

class UCataclysmInventoryComponent;
class UCataclysmEquipmentComponent;
class UWidget;
struct FCataclysmItemBaseRow;

/** One piece of gear the forge lists: where it is, the name of its button, and its words. */
struct FCataclysmForgeEntry
{
	FCataclysmForgeTarget Target;
	FName ButtonName;
	FString Label;

	// ---- Crafting screen slice 2a: what the piece's row draws, the mocks' `.piece`.

	/** The piece's name alone, "Quality Helm", drawn in its rarity's colour. */
	FString Name;

	/** Its base, whose picture stands at the row's left (`FCataclysmItemPictures`); none draws no picture. 2026-12-31. */
	FName Base;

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

	/** THE PROGRESSIVE FORGE (the owner, 2026-12-18, "Forge views approved, include Jeweler and Enchanter"): the affix
	 *  this card line shows, by its place on the piece from 0, which makes the line pressable on the Forge tab; and the
	 *  socket it shows, from 0, which makes it pressable on the Jeweler tab. INDEX_NONE on every other line, the Rough
	 *  Draft affix's included, which no craft changes. `UCataclysmForgeLayout::CardButtonNameFor`. */
	int32 AffixIndex = INDEX_NONE;
	int32 SocketIndex = INDEX_NONE;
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
 * One base of the chosen piece's kind on the Forge tab: the base it has, or one the forge offers to turn it into. The
 * owner's Change Base, 2026-12-30. ALL OF A KIND AT ONCE, each with its built-in stats: no list to click through (the
 * owner, 2026-12-27, of the enchanter: "you have to click through the entire list to find the one you want").
 */
struct FCataclysmForgeBaseAction
{
	/** `ChangeBase_<row name>`; none for the base the piece has, which no press reaches. */
	FName ButtonName;

	/** The base's name, "Hood". */
	FString Label;

	/** The base's row in the item base table. */
	FName Base;

	/** True for the base the piece has. */
	bool bToday = false;

	/**
	 * The base's built-in stats at the piece's upgrade level, as the tool tip writes them, each beside today's: "+46 to
	 * armor, up 6", "+36 to armor, down 4", "+40 to armor, as now", "+30 to evasion, new", and "loses +40 to armor" for
	 * one the piece gives up. Today's base lists its own and nothing more.
	 */
	FString Stats;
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
	 * issue #2919. `Positive` is None until one is chosen from the list, 2026-12-30.
	 */
	bool bChosen = false;
	FName Positive;
};

/**
 * The Enchanter's list narrowed to one kind of enchantment (2026-12-30): every one, those that are no one skill's, one
 * weapon skill's, one damage type's aura's (`UCataclysmDropRoll::EnchantmentScopeOf`), or a set's.
 */
enum class ECataclysmEnchantmentFilter : uint8
{
	All,
	General,
	Skill,
	Aura,
	Set,
};

/**
 * One enchantment in the Enchanter's list (2026-12-30, the owner's request): a learned one the piece can take, its
 * sentence, the note at its right -- "Demonic Greataxe", "Demonic aura" or "Set", empty for a general one -- its kind for
 * the filters, and the lower-case words the search looks in: the sentence, the note and what its tags say.
 */
struct FCataclysmEnchantmentChoice
{
	FName Positive;
	FString Text;
	FString Note;
	ECataclysmEnchantmentFilter Kind = ECataclysmEnchantmentFilter::General;
	FString SearchWords;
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
	/** Change Base: every base of the chosen piece's kind (the owner, 2026-12-30). The Forge tab's last family. */
	Base,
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

	/** Whether a press could do it now, and if not why: the rules', the plan's or the options' refusal. The refusal is
	 *  empty on the rows of CHANGE BASE when all of them share it: it stands once under their heading (2026-12-30). */
	bool bPossible = true;
	FString Refusal;

	/** The material it takes, how many, and how many are held. None for a craft that takes no material. */
	FName Material;
	int32 MaterialCount = 0;
	int32 MaterialHeld = 0;

	/** A second material, how many and how many are held; none for every craft but a hybrid's addition, which takes
	 *  Potency Crystals beside its Schematic Fragments (issue #2915). */
	FName SecondMaterial;
	int32 SecondCount = 0;
	int32 SecondHeld = 0;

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

	/** The residue the craft takes the piece from and to, with the options chosen, for the foot's preview; unset for a
	 *  craft on no piece (a combine). The forge's mock comparison of 2026-12-18. */
	bool bResidue = false;
	float ResidueBefore = 0.0f;
	float ResidueAfter = 0.0f;
};

/** One row of the forge's foot preview (`1_forge.png`, `4_dismantle.png`): a grey key and its value. */
struct FCataclysmForgePreviewRow
{
	FString Key;
	FString Value;
};

/**
 * One affix in the Forge tab's add-an-affix list (2026-12-18, the owner's request): an affix the piece's slot can take,
 * in the Learned tab's order and words, whether it can be chosen, and the note at its right -- "learned up to tier 3",
 * "dismantle a piece that has it", or why this piece refuses it.
 */
struct FCataclysmAddAffixChoice
{
	FName Affix;
	FString Name;
	bool bChoosable = false;
	FString Note;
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

	/** A row of the add-an-affix list (the Forge tab's "Add a learned affix...", 2026-12-18) or the Enchanter's list: the
	 *  words at its right in
	 *  place of the cost columns, "learned up to tier 3", and whether it is greyed. A greyed one is drawn as an action
	 *  row, but its press does nothing. Empty and false on every other row. */
	FString Note;
	bool bGreyed = false;

	/** A row of the Enchanter's list: its words run up to its note at the right edge, with no room kept for the cost
	 *  columns (2026-12-30). An enchantment's sentence is too long for the action column alone. */
	bool bAcrossTheColumns = false;

	/** The row waiting on its confirm, or an option that is on. */
	bool bChosen = false;

	/**
	 * A line of words that belongs to the action row above it, or stands for a thing the piece has: a base's built-in
	 * stats under its row on the Forge tab (2026-12-30). Drawn as an action row's reason line is, small and quiet, and
	 * set in as the rows' names are; `bAvailable` is false with it, so no press reaches it. `bInInk` keeps the ink colour
	 * and the note's size for the line to be read first, "Base now: ...".
	 */
	bool bDetail = false;
	bool bInInk = false;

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

	/**
	 * The pieces `Tab` lists, of `All` (`EntriesFor`), in its order: on the Dismantle tab only what is carried, as
	 * `4_dismantle.png` lists it -- a worn piece is never dismantled (`UCataclysmForgeCraft::DismantlePlanFor`), so
	 * listing it only to grey it adds nothing; on every other tab all of them. The forge's mock comparison, 2026-12-18.
	 */
	static TArray<FCataclysmForgeEntry> EntriesOn(ECataclysmCraftTab Tab, const TArray<FCataclysmForgeEntry>& All);

	/** The item list's two headings, "WORN" and "CARRIED". Crafting screen slice 2a. */
	static FString PieceHeading(bool bWorn);

	/** The card column's width on `Tab`, in pixels: the Learned tab's affix list is wider (the owner, 2026-12-18). */
	static float CardColumnWidthFor(ECataclysmCraftTab Tab);

	/** The actions column's width on `Tab`, in pixels; 0 for a column that fills the rest, as it does off Learned. */
	static float ActionsColumnWidthFor(ECataclysmCraftTab Tab);

	/**
	 * THE INSET FROM THE SCROLL BAR (`CataclysmCraftingLook::ScrollTextInsetPx`, 2026-12-18): sets the right padding of
	 * `Widget`'s slot to the inset plus `OwnRightPx`, the widget's own padding at that side, and keeps its other three
	 * sides (`SetRightPadding`). The screens and the rows call it every refresh, so the inset holds on a screen whose
	 * Blueprints were generated before it.
	 */
	static void InsetFromScrollBar(UWidget* Widget, float OwnRightPx = 0.0f);

	/** Sets the right padding of `Widget`'s slot, in a scroll box, a vertical or horizontal box or an overlay, and keeps
	 *  the other three sides. Nothing for a widget in any other slot, or in none. */
	static void SetRightPadding(UWidget* Widget, float RightPx);

	/**
	 * A WEAPON'S DAMAGE TYPES FOR THE ITEM CARD, the one part of the forge's old sentence under the card that nothing
	 * else shows (the forge's mock comparison, 2026-12-18): the heading "DAMAGE TYPES", then a line with the types at
	 * the left, "War, Death", and "2 of at most 4" at the right. Nothing for an item that is no weapon (`MaxTypes` 0).
	 */
	static TArray<FCataclysmCraftLine> DamageTypesCardLinesFor(const FCataclysmItem& Item, int32 MaxTypes);

	//~ THE FOOT'S PREVIEW (`1_forge.png`): the chosen action and what it does, its residue and its cost.

	/**
	 * The preview for the action waiting on its confirm, from its row's words and cost: the words before the row's colon
	 * as the key and the rest as the value ("Raise tier" / "+64 to armour, 3 to 4"), or "Craft" and the words for a row
	 * with no colon; "Residue" / "87 to 117" when the cost names the residue; "Cost" / `CostWords`.
	 */
	static TArray<FCataclysmForgePreviewRow> CraftPreviewFor(const FString& Label, const FCataclysmForgeRowCost& Cost);

	/** What a craft costs, as the preview writes it: "1 Potency Crystal, 2,600 gold, 3 days"; "nothing; no days pass". A
	 *  second material follows the first. */
	static FString CostWords(const FCataclysmForgeRowCost& Cost);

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

	/** "2 x Stone +5 (3)" for more than one, "Corrupted Mote (14)" for one: the material's name and the count held. A second
	 *  material is on a line of its own, since the column is no wider than one name. */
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
	 * The add row's button: pressed, it opens the add-an-affix list in the actions column; the confirm adds the affix
	 * chosen there. Its Previous and Next steps went on 2026-12-18 (the owner's request, the mock's one row), and its
	 * tier buttons with crafting slice 3 (issue #2919), which adds every chosen affix at its lowest tier.
	 */
	static FName AddAffixButtonName();

	/** "Shift affix 1", and so on, one for each affix of the piece. */
	static TArray<FCataclysmForgeAffixChangeAction> ShiftActionsFor(const FCataclysmItem& Item);

	/**
	 * THE ADD ROW, one, when the piece has a free slot of the four: "Add a learned affix (adds at tier 1, a hybrid at tier
	 * 3)...", or, once `Addable[Chosen]` was chosen from the list, "Add a learned affix: Flat armor (adds at tier 1)...".
	 * `Chosen` is INDEX_NONE while nothing is chosen. `Addable` is what the character has learned that the piece can take
	 * (crafting slice 3, issue #2919); the row is offered with it empty too, greyed by its cost with
	 * `AddAffixNothingLearnedText`.
	 */
	static TArray<FCataclysmForgeAffixChangeAction> AddAffixActionsFor(const FCataclysmItem& Item,
																		const TArray<FName>& Addable, int32 Chosen,
																		const UDataTable* AffixTable);

	/** The add row's words: with no affix chosen yet (`ChosenName` empty), and with one and the tier it is added at. */
	static FString AddAffixRowLabel(const FString& ChosenName, int32 Tier);

	/** Why nothing can be added for a piece with a free slot: "No affix you have learned fits that piece. ..." */
	static FString AddAffixNothingLearnedText();

	/**
	 * Why the add row is not offered, or not pressable: that the piece holds four affixes, or that no learned affix fits
	 * it; empty for a piece with no base, and for one that can take an affix. Its "Affix to add: ..., 3 of 32" line went
	 * on 2026-12-18: the add row names the affix chosen.
	 */
	static FString AddAffixDetailFor(const FCataclysmItem& Item, const TArray<FName>& Addable, int32 Chosen,
									 const UDataTable* AffixTable);

	/** The list's heading, "ADD AN AFFIX TO WARPLATE +4", from the card's name. */
	static FString AddAffixListHeading(const FString& CardName);

	/** The list's Back row, which closes it, and the row of each affix in it, and back. */
	static FName AddAffixBackButtonName();
	static FName AddAffixChoiceButtonNameFor(FName Affix);
	static bool AddAffixChoiceForButton(FName ButtonName, FName& OutAffix);

	/** The note of a learned, addable affix in the list: "learned up to tier 3". It is added at its lowest tier. */
	static FString AddAffixLearnedNote(int32 KnownTier);

	/**
	 * THE ADD-AN-AFFIX LIST for `Item`: every affix of `Learned` (`UCataclysmForgeCraft::LearnedAffixesFor`) that may
	 * appear on the item slot `Slot`, in the Learned tab's order and words (`LearnedAffixLinesFor`). One in `Addable` is
	 * choosable, noted "learned up to tier N"; one not learned is greyed with `LearnedNote`; one learned that the piece
	 * refuses is greyed with why: "already on this piece", or "the piece holds an affix of its kind" for a stat group the
	 * piece holds (`UCataclysmForge::AddableAffixesFor`'s rule, which `DeterministicAffixOf` refuses by).
	 */
	static TArray<FCataclysmAddAffixChoice> AddAffixChoicesFor(const FCataclysmItem& Item,
															   const TArray<FCataclysmLearnedAffix>& Learned,
															   const FString& Slot, const TArray<FName>& Addable);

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

	//~ THE DISMANTLE TAB'S VIEW, `4_dismantle.png` (the forge's mock comparison, 2026-12-18): what the piece gives back
	//  and what it teaches, in the actions column's place, and the foot's two lines.

	/**
	 * A drawn yield's expected count `Expected` in the words of how it is drawn (`UCataclysmForge::DrawWholeAndFraction`,
	 * which gives the whole part always and one more with the fraction's chance): "6% chance of 1" below 1, "1, and 30%
	 * chance of 1 more" above it, "2" for a whole count, "none" for 0. A fraction that rounds to 0% reads 1%.
	 */
	static FString DismantleChanceWords(float Expected);

	/** The gems a dismantle gives back, "Of The Titan (Superb), Of Life (Masterful)", or "none socketed". */
	static FString DismantleGemsWords(const TArray<TPair<FName, ECataclysmRarity>>& Gems);

	/** The stones refunded, by level, "1 x +3, 1 x +4 stones", "2 x +3 stones", or "none (never raised)". */
	static FString DismantleStonesWords(const TArray<FName>& RefundStones);

	/** What a dismantle teaches of one affix whose known tier is `KnownTier` and becomes `TaughtTier`: "new: tier 3",
	 *  "known tier 1 to 2", or "known tier 4" when it does not rise. */
	static FString DismantleTeachesWords(int32 KnownTier, int32 TaughtTier);

	/** What a dismantle teaches of one enchantment, a set's too: "new", "known", or "not in the game yet" for one that waits
	 *  for its look (`FCataclysmEnchantmentRow::WaitsForItsLook`). */
	static FString DismantleEnchantmentWords(bool bKnown, bool bWaitsForItsLook = false);

	/**
	 * THE VIEW for a piece whose dismantle `Plan` is possible, `CardName` the card's name: the heading "DISMANTLE BAND OF
	 * ASH +0"; "Gems returned", "Stones refunded", "Schematic Fragments" and "Upgrade stone", and "Dismantling Dust" for a
	 * piece with sockets, each with its words at the right; then "IT TEACHES": one line per affix that counts
	 * (`FCataclysmItem::AffixesThatCount`), in the card's order, against `Learned` as `UCataclysmForge::
	 * TaughtByDismantling` teaches it, and one per enchantment, "Enchantment <its benefit>", against `LearnedEnchantments`.
	 */
	static TArray<FCataclysmCraftLine> DismantleLinesFor(const FCataclysmItem& Item, const FString& CardName,
														 const FCataclysmForgeDismantle& Plan,
														 const TMap<FName, int32>& Learned,
														 const TArray<FName>& LearnedEnchantments,
														 const UDataTable* PositiveTable, const UDataTable* NegativeTable);

	/** The foot's two lines: "Dismantle" / "Band of Ash +0 is destroyed", "Cost" / "nothing; no days pass". */
	static TArray<FCataclysmForgePreviewRow> DismantlePreviewFor(const FString& CardName);

	/** The confirm button's words on the Dismantle tab: "Dismantle", and "Press again to dismantle" after the first. */
	static FString DismantleConfirmText(bool bWaiting);

	//~ DISMANTLING BY RARITY (2026-12-18): the Dismantle tab's boxes under the carried pieces, "All rarities" and one per
	//  rarity, and the button under them that dismantles every carried piece of the rarities ticked, after a confirm.

	/** The set with every rarity ticked. */
	static uint8 AllRaritiesTicked();

	/** Whether `Rarity` is in the set `Ticked`. */
	static bool IsRarityTickedIn(uint8 Ticked, ECataclysmRarity Rarity);

	/** WHETHER "All rarities" SHOWS TICKED: exactly when every rarity is, so unticking any one clears it and ticking the
	 *  last one ticks it. */
	static bool AreAllRaritiesTickedIn(uint8 Ticked);

	/** The set after one rarity's box is ticked or unticked. */
	static uint8 WithRarityTicked(uint8 Ticked, ECataclysmRarity Rarity, bool bTicked);

	/** The set after "All rarities" is ticked, every rarity, or unticked, none. */
	static uint8 WithAllRaritiesTicked(bool bTicked);

	/** "All rarities", and a rarity's box's words, its name ("Legendary"). */
	static FString AllRaritiesLabel();
	static FString RarityLabel(ECataclysmRarity Rarity);

	/** The button's name, and its words: "Dismantle checked rarities (3)", `Count` the pieces it would take. */
	static FName DismantleCheckedButtonName();
	static FString DismantleCheckedButtonText(int32 Count);

	/**
	 * Why the button cannot be pressed now, empty when it can: `RulesRefusal` first (`UCataclysmForgeCraft::RefusalNow`,
	 * a walk's), then no rarity ticked, then no carried piece of a ticked rarity the forge can dismantle.
	 */
	static FString DismantleCheckedRefusal(const FString& RulesRefusal, uint8 Ticked, int32 Count);

	/** "2 Legendary, 5 Masterful, 3 Superb": each rarity with pieces, the highest first, with its count. */
	static FString DismantleCheckedRarityWords(const FCataclysmForgeDismantleBatch& Batch);

	/** "4 gems returned, 6 stones refunded, about 3.20 Schematic Fragments, about 1.10 upgrade stones, about 0.04
	 *  Dismantling Dust": the certain yields as counts and the drawn ones as their chances summed. */
	static FString DismantleCheckedYieldWords(const FCataclysmForgeDismantleBatch& Batch);

	/** "raises 7 affixes (3 of them new) and teaches 2 enchantments". */
	static FString DismantleCheckedTeachWords(const FCataclysmForgeDismantleBatch& Batch);

	/** The foot's three lines after the button's first press: "Dismantle" / the rarities and the total, "Gives" / the
	 *  yields, "Teaches" / what it teaches. */
	static TArray<FCataclysmForgePreviewRow> DismantleCheckedPreviewFor(const FCataclysmForgeDismantleBatch& Batch);

	/** The confirm button's words while the button's press waits on it: "Dismantle 10 pieces". */
	static FString DismantleCheckedConfirmText(int32 Count);

	/**
	 * What the press that did it says: "Dismantled 10 pieces." then what they gave and taught; or, when the dismantle of
	 * a piece failed, how many of `Asked` were dismantled, that it stopped and why (`Stopped`), then what those gave.
	 * `Gave` holds every finished piece's yield and teaching together.
	 */
	static FString DismantleCheckedDoneText(int32 Dismantled, int32 Asked, const FCataclysmForgeDismantle& Gave,
											const FString& Stopped);

	//~ The three damage-type crafts. Issue #47, slice F4.

	/**
	 * A weapon's damage types for the screen's detail: "Damage types: War, Death; 2 of at most 4.", or, for the weapon
	 * made at creation, that the forge does not change them. Empty for an item that is no weapon (`MaxTypes` 0).
	 */
	static FString DamageTypesDetailFor(const FCataclysmItem& Item, int32 MaxTypes);

	/**
	 * The damage-type crafts for a weapon: below its maximum, "Infuse a random damage type" and one "Add a damage type you
	 * choose..." row for the types in `Open`, those with a skill for it that it lacks (until 2026-12-18 an "Infuse Death"
	 * row for each); and, while `Open` is not empty, "Change War" for each type it carries but, on the weapon made at
	 * creation, its first (issue #2845). None for an item that is no weapon (`MaxTypes` 0). No type chosen yet.
	 */
	static TArray<FCataclysmForgeDamageTypeAction> DamageTypeActionsFor(const FCataclysmItem& Item,
																		 const TArray<FName>& Open, int32 MaxTypes);

	/** The same, with the type chosen from the Enchanter's list (`Picked`, None for none): THE ONE CHOOSER ROW in place of
	 *  an "Infuse <type>" row for each type in `Open` (the owner, 2026-12-18): "Add a damage type you choose..." before a
	 *  choice, "Add a damage type you choose: Death..." after it, its craft `InfuseSpecific` and its type `Picked` while
	 *  `Open` holds it. Its press opens the list (`DamageTypeChoiceButtonNameFor`); the confirm infuses the type chosen. */
	static TArray<FCataclysmForgeDamageTypeAction> DamageTypeActionsFor(const FCataclysmItem& Item, const TArray<FName>& Open,
																		 int32 MaxTypes, FName Picked);

	//~ Change Base: every base of the chosen piece's kind, on the Forge tab at once. The owner, 2026-12-30.

	/**
	 * The base the piece has, first, then every other base of its kind by row name: a slot's six, a weapon type's
	 * five. Each with its built-in stats at the piece's level beside today's. None for nothing chosen and for a base the
	 * table lacks.
	 */
	static TArray<FCataclysmForgeBaseAction> BaseActionsFor(const FCataclysmItem& Item, const UDataTable* BaseTable,
															const UDataTable* AffixTable);

	/** The built-in stats of `To` at `GearLevel` beside those of `From`: see `FCataclysmForgeBaseAction::Stats`. */
	static FString BaseStatsBeside(const FCataclysmItemBaseRow& From, const FCataclysmItemBaseRow& To, int32 GearLevel,
								   const UDataTable* AffixTable);

	/** The built-in stats of a base at `GearLevel`, as the tool tip writes them, joined by "; ". */
	static FString BaseStatsOf(const FCataclysmItemBaseRow& Row, int32 GearLevel, const UDataTable* AffixTable);

	/** The button that turns the piece into `Base`: `ChangeBase_Head_Hood`. */
	static FName ChangeBaseButtonNameFor(FName Base);

	/** What the row of the base the piece has reads: "Base now: Helm: +40 to armor". */
	static FString BaseTodayLine(const FCataclysmForgeBaseAction& Today);

	/** The offered base a button stands for, among those shown. False for a button that is none of them. */
	static bool BaseActionForButton(FName ButtonName, const TArray<FCataclysmForgeBaseAction>& Shown,
									FCataclysmForgeBaseAction& OutAction);

	/** The action a button stands for, among those shown. False for a button that is none of them. */
	static bool DamageTypeActionForButton(FName ButtonName, const TArray<FCataclysmForgeDamageTypeAction>& Shown,
										  FCataclysmForgeDamageTypeAction& OutAction);

	//~ THE ENCHANTER'S DAMAGE-TYPE LIST (the owner, 2026-12-18), the add-an-affix list's pattern: the chooser row opens it
	//  in the actions column with Back; a type chosen there is quoted in the foot and the confirm infuses it.

	/** The chooser row's button, and its words with no type chosen yet (`TypeName` empty) and with one. */
	static FName InfuseChosenTypeButtonName();
	static FString InfuseChosenTypeRowLabel(const FString& TypeName);

	/** The list's heading, "ADD A DAMAGE TYPE TO MASTERFUL STAFF +1", from the card's name. */
	static FString DamageTypeListHeading(const FString& CardName);

	/** The list's Back row, which closes it, and the row of each type in it, and back. */
	static FName DamageTypeListBackButtonName();
	static FName DamageTypeChoiceButtonNameFor(FName Type);
	static bool DamageTypeChoiceForButton(FName ButtonName, FName& OutType);

	//~ THE PROGRESSIVE FORGE AND JEWELER (the owner, 2026-12-18; `7_forge_item.png`, `8_forge_affix.png`,
	//  `9_jeweler_socket.png`): the actions column shows what acts on the whole piece first; pressing an affix on the card
	//  (Forge tab) or a socket (Jeweler tab) shows only that one's actions, under a heading with Back.

	/** A card line's button: "CardAffix_2" for affix 2 on the Forge tab, "CardSocket_1" for socket 1 on the Jeweler tab;
	 *  None for a line that is not pressable on `Tab`. */
	static FName CardButtonNameFor(const FCataclysmCraftLine& Line, ECataclysmCraftTab Tab);
	static FName CardAffixButtonNameFor(int32 Affix);
	static FName CardSocketButtonNameFor(int32 Socket);
	static bool CardAffixForButton(FName ButtonName, int32& OutAffix);
	static bool CardSocketForButton(FName ButtonName, int32& OutSocket);

	/** The Back beside a selected affix's or socket's heading: it returns to the opening view. */
	static FName ViewBackButtonName();

	/** The Forge tab's opening view's heading, "The whole piece", and the two hints that say an affix can be pressed: the
	 *  one at the foot of the actions and the one under the card. */
	static FString WholePieceTitle();
	static FString SelectAffixHint();
	static FString SelectAffixCardNote();

	/** The line under a selected affix's heading: "Tier 3 of 7, roll 86%. Learned up to tier 6." "Exalted" in place of the
	 *  roll on an Exalted piece; "Not learned." for a known tier of 0. */
	static FString AffixViewNote(const FCataclysmRolledAffix& Rolled, bool bExalted, int32 KnownTier);

	/** A selected affix's rows' words, `8_forge_affix.png`'s: "Reroll the value", "Perfect the roll (to the top of tier
	 *  3)", "Raise tier, 3 to 4 (roll stays 86%)", and "Shift to another affix of its kind". The heading names the affix,
	 *  so the rows do not; the foot's preview and the confirm still read each action's own label. */
	static FString AffixViewRowLabel(ECataclysmForgeAffixCraft Craft, const FCataclysmRolledAffix& Rolled, bool bExalted);
	static FString ShiftViewRowLabel();

	/** The selected affix view's heading over the residue options, "RESIDUE OPTION". */
	static FString ResidueOptionHeading();

	/** A selected socket's heading, "Socket 2, Utility, empty", "Socket 1, Defense, filled" or "Socket 3, any gem, empty";
	 *  empty for no such socket. */
	static FString SocketViewTitle(const FCataclysmItem& Item, int32 Socket);

	/** The socket view's headings and words: "PUT A GEM IN", "THE SOCKET", "THE GEM"; a selected gem row's words, "Socket
	 *  Of Life (Masterful)"; a type change's, "Make it a Defense socket"; an unsocket's, "Unsocket Of Life"; and the
	 *  greyed lines for no gem that fits and a socket whose type is not changed. */
	static FString SocketGemsHeading();
	static FString SocketWorkHeading();
	static FString SocketGemHeading();
	static FString SocketViewRowLabel(const FCataclysmForgeSocketAction& Action);
	static FString SocketWorkViewRowLabel(const FCataclysmForgeSocketWorkAction& Action);
	static FString NoGemFitsText();
	static FString SocketKeepsItsTypeText(bool bFilled);

	/** The Jeweler's opening view's hint at the foot of its socket actions, for a piece with a socket. */
	static FString SelectSocketHint();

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
	//
	//  FROM A LIST SINCE 2026-12-30. The owner, 2026-12-27: "Right now you have to click through the entire list to find the
	//  one you want and that's terrible." One row opens the list in the actions column: what is learned and fits the
	//  piece, a search box, a filter for each kind there is, and one press chooses. How Diablo IV, Last Epoch and Path of
	//  Exile 2 do it is in `docs/DECISIONS.md`, 2026-12-30.

	/** The row that opens the list, and imprints once one is chosen and confirmed. */
	static FName ChosenEnchantmentButtonName();

	/**
	 * That row, on a piece the random imprint is offered on and with `Offered` not empty: "Imprint an enchantment you have
	 * learned..." before a choice, "Imprint 10% increased attack speed" after it. `Offered` is
	 * `UCataclysmForgeCraft::ChosenEnchantmentsFor`; a `Picked` not in it is no choice.
	 */
	static TArray<FCataclysmForgeEnchantmentAction> ChosenEnchantmentActionsFor(const FCataclysmItem& Item,
																				const TArray<FName>& Offered, FName Picked,
																				const UDataTable* PositiveTable);

	/** The note under the card: how many learned enchantments the piece can take, or that none fits; empty on a piece the
	 *  random imprint is not offered on. */
	static FString ChosenEnchantmentDetailFor(const FCataclysmItem& Item, const TArray<FName>& Offered);

	/** The foot's words for the one chosen, "Imprint: <sentence>. Drawback: drawn at random", or a set's own drawback. */
	static FString ChosenEnchantmentPreview(FName Picked, const UDataTable* PositiveTable, const UDataTable* NegativeTable);

	/** The list for the rows `Offered`, by sentence. */
	static TArray<FCataclysmEnchantmentChoice> EnchantmentChoicesFor(const TArray<FName>& Offered,
																	 const UDataTable* PositiveTable);

	/** The choices of one kind that hold EVERY word typed, in any order and any case. Nothing typed keeps all of the kind. */
	static TArray<FCataclysmEnchantmentChoice> EnchantmentChoicesMatching(const TArray<FCataclysmEnchantmentChoice>& Choices,
																		  ECataclysmEnchantmentFilter Filter,
																		  const FString& Search);

	/** The filters worth a button: All, then each kind the list holds; none when it holds only one kind. */
	static TArray<ECataclysmEnchantmentFilter> EnchantmentFiltersFor(const TArray<FCataclysmEnchantmentChoice>& Choices);
	static FString EnchantmentFilterName(ECataclysmEnchantmentFilter Filter);
	static FName EnchantmentFilterButtonNameFor(ECataclysmEnchantmentFilter Filter);
	static bool EnchantmentFilterForButton(FName ButtonName, ECataclysmEnchantmentFilter& OutFilter);

	/** The head over the list, "Imprint on Masterful Helm", and the note under it, "12 of 40 learned enchantments". */
	static FString EnchantmentListTitle(const FString& CardName);
	static FString EnchantmentListNote(int32 Matching, int32 Of);

	/** The grey words in the empty search box, and the line in place of the rows when nothing matches. */
	static FString EnchantmentSearchHint();
	static FString EnchantmentListNothingText();

	/** An enchantment's row in the list, and back. */
	static FName EnchantmentChoiceButtonNameFor(FName Positive);
	static bool EnchantmentChoiceForButton(FName ButtonName, FName& OutPositive);

	/** HOW MANY ROWS THE LIST SHOWS AT FIRST, and how many more each press of its last row shows: a ring can take some five
	 *  hundred, and that many rows made again at every key typed would hold the screen up. */
	static constexpr int32 EnchantmentRowsAtOnce = 60;
	static FName EnchantmentShowMoreButtonName();
	static FString EnchantmentShowMoreText(int32 Left);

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
