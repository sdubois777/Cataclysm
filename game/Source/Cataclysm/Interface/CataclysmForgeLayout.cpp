// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmForgeLayout.h"

#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmDropRoll.h"
// A gold amount as a player reads it, issue #2830.
#include "Items/CataclysmDroppedItem.h"
// The gems a socket fits and their names, issue #46 slice G4.
#include "Items/CataclysmGems.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
// An affix read as the tool tip reads it, issue #47 slice F1.
#include "Interface/CataclysmItemTooltip.h"
// The Learned tab's column widths, the owner's of 2026-12-18.
#include "Interface/CataclysmCraftingLook.h"
// What a tag is called, for the Enchanter's search.
#include "Interface/CataclysmTagWords.h"
// The inset every scrolling list takes from its bar, 2026-12-18.
#include "Components/HorizontalBoxSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelSlot.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Widget.h"

namespace
{
	const TCHAR* const ForgeWornPrefix = TEXT("Worn_");
	const TCHAR* const ForgeCarriedPrefix = TEXT("Carried_");
	const TCHAR* const ForgeCombinePrefix = TEXT("Combine_");
}

FString UCataclysmForgeLayout::Title()
{
	return TEXT("Cataclysmic Forge");
}

/**
 * The crafting screen's tab and reason-row button prefixes. A NAMED NAMESPACE: the module is a unity build
 * (`tools/tests/test_no_two_files_share_an_anonymous_helper.py`). Crafting slice 1, issue #2919.
 */
namespace CataclysmCraftTabNames
{
	const TCHAR* const TabPrefix = TEXT("CraftTab_");
	const TCHAR* const UnavailablePrefix = TEXT("CraftUnavailable_");
}

/**
 * What a piece's row and the item card draw. Crafting screen slice 2a. A NAMED NAMESPACE, for the unity build, as above.
 */
namespace CataclysmCraftPieces
{
	/** An affix's words as the item card writes them, "+64 to armour", without the tier the tool tip ends with. The
	 *  action rows name the affix with the same words (crafting screen slice 2b). */
	FString AffixWordsOf(const FCataclysmRolledAffix& Rolled, const FCataclysmItem& Item, const UDataTable* BaseTable,
						 const UDataTable* AffixTable)
	{
		FString Words = UCataclysmItemTooltip::AffixLine(Rolled, Item, BaseTable, AffixTable);
		// THE TIER ONCE, AT THE RIGHT: the tool tip's line ends with it, and the note says it again with the roll.
		const FString TierWords = FString::Printf(TEXT(" (tier %d)"), Rolled.Tier);
		if (Words.EndsWith(TierWords))
		{
			Words.LeftChopInline(TierWords.Len());
		}
		return Words.IsEmpty() ? Rolled.Affix.ToString() : Words;
	}

	ECataclysmRarity RarityOf(const FCataclysmItem& Item)
	{
		// EVERYDAY FOR A PIECE NO RARITY DESCRIBES, the fallback the inventory screen draws with (`RarityOfCarried`).
		ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
		UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Rarity);
		return Rarity;
	}

	/** The base's slot, "Head" or "Weapon", from the item base table; empty for a base the table lacks. */
	FString BaseSlotOf(const FCataclysmItem& Item)
	{
		const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
		const FCataclysmItemBaseRow* Row = (BaseTable != nullptr && !Item.Base.IsNone())
			? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("crafting screen piece"), /*bWarnIfRowMissing*/ false)
			: nullptr;
		return Row != nullptr ? Row->Slot : FString();
	}

	void Describe(const FCataclysmItem& Item, FCataclysmForgeEntry& Entry)
	{
		Entry.Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
											 UCataclysmDropRoll::LoadAffixTable());
		// THE SLOT IT IS WORN IN, or for a carried piece the slot its base goes in, as the mocks' "Head +2" and "Boots +0".
		const FString Slot = Entry.Target.bWorn ? UCataclysmGearSlots::DisplayName(Entry.Target.WornSlot) : BaseSlotOf(Item);
		Entry.Where = Slot.IsEmpty() ? FString::Printf(TEXT("+%d"), Item.GearLevel)
									 : FString::Printf(TEXT("%s +%d"), *Slot, Item.GearLevel);
		Entry.Colour = UCataclysmDropSpawner::ColourFor(UCataclysmDropRoll::LoadGearRarityTable(), RarityOf(Item));
		Entry.Base = Item.Base;
	}

	FCataclysmCraftLine Heading(const FString& Words)
	{
		FCataclysmCraftLine Line;
		Line.Kind = ECataclysmCraftLineKind::Heading;
		Line.Left = Words.ToUpper();
		return Line;
	}

	FCataclysmCraftLine Line(const FString& Left, const FString& Right, ECataclysmCraftLineKind Kind)
	{
		FCataclysmCraftLine Out;
		Out.Kind = Kind;
		Out.Left = Left;
		Out.Right = Right;
		return Out;
	}
}

const TCHAR* UCataclysmForgeLayout::ConfirmIdleText = TEXT("Choose an action to see what it costs");
const TCHAR* UCataclysmForgeLayout::CancelText = TEXT("Cancel");

TArray<ECataclysmCraftTab> UCataclysmForgeLayout::CraftTabs()
{
	return {ECataclysmCraftTab::Forge, ECataclysmCraftTab::Enchanter, ECataclysmCraftTab::Jeweler,
			ECataclysmCraftTab::Dismantle, ECataclysmCraftTab::Learned};
}

FString UCataclysmForgeLayout::TabName(ECataclysmCraftTab Tab)
{
	switch (Tab)
	{
	case ECataclysmCraftTab::Enchanter:
		return TEXT("Enchanter");
	case ECataclysmCraftTab::Jeweler:
		return TEXT("Jeweler");
	case ECataclysmCraftTab::Dismantle:
		return TEXT("Dismantle");
	case ECataclysmCraftTab::Learned:
		return TEXT("Learned");
	case ECataclysmCraftTab::Forge:
	default:
		return TEXT("Forge");
	}
}

FName UCataclysmForgeLayout::TabButtonNameFor(ECataclysmCraftTab Tab)
{
	return FName(*(FString(CataclysmCraftTabNames::TabPrefix) + TabName(Tab)));
}

bool UCataclysmForgeLayout::TabForButton(FName ButtonName, ECataclysmCraftTab& OutTab)
{
	for (const ECataclysmCraftTab Tab : CraftTabs())
	{
		if (ButtonName == TabButtonNameFor(Tab))
		{
			OutTab = Tab;
			return true;
		}
	}
	return false;
}

TArray<ECataclysmCraftFamily> UCataclysmForgeLayout::FamiliesOn(ECataclysmCraftTab Tab)
{
	// THE MOCKS' GROUPING: the item's level, its affixes and its residue on the Forge; enchantments on the Enchanter, with
	// damage types, which no mock placed and which change what a weapon deals as an enchantment does (a judgement);
	// sockets and every combine, stones and gems, on the Jeweler; the dismantle on its own tab.
	switch (Tab)
	{
	case ECataclysmCraftTab::Enchanter:
		return {ECataclysmCraftFamily::Enchantments, ECataclysmCraftFamily::DamageTypes};
	case ECataclysmCraftTab::Jeweler:
		return {ECataclysmCraftFamily::Sockets, ECataclysmCraftFamily::Combine};
	case ECataclysmCraftTab::Dismantle:
		return {ECataclysmCraftFamily::Dismantle};
	case ECataclysmCraftTab::Learned:
		return {ECataclysmCraftFamily::Learned};
	case ECataclysmCraftTab::Forge:
	default:
		// THE BASE LAST (2026-12-30): a craft of two days used far less often than the three above it, whose rows the
		// mock `7_forge_item.png` draws first. A judgement.
		return {ECataclysmCraftFamily::ItemLevel, ECataclysmCraftFamily::Affixes, ECataclysmCraftFamily::Residue,
				ECataclysmCraftFamily::Base};
	}
}

ECataclysmCraftTab UCataclysmForgeLayout::TabOf(ECataclysmCraftFamily Family)
{
	for (const ECataclysmCraftTab Tab : CraftTabs())
	{
		if (FamiliesOn(Tab).Contains(Family))
		{
			return Tab;
		}
	}
	return ECataclysmCraftTab::Forge;
}

FString UCataclysmForgeLayout::FamilyHeading(ECataclysmCraftFamily Family)
{
	switch (Family)
	{
	case ECataclysmCraftFamily::Affixes:
		return TEXT("AFFIXES");
	case ECataclysmCraftFamily::Residue:
		return TEXT("RESIDUE");
	case ECataclysmCraftFamily::Base:
		return TEXT("CHANGE BASE");
	case ECataclysmCraftFamily::Enchantments:
		return TEXT("ENCHANTMENTS");
	case ECataclysmCraftFamily::DamageTypes:
		return TEXT("DAMAGE TYPES");
	case ECataclysmCraftFamily::Sockets:
		return TEXT("SOCKETS ON THIS PIECE");
	case ECataclysmCraftFamily::Combine:
		return TEXT("COMBINE (NO PIECE NEEDED)");
	case ECataclysmCraftFamily::Dismantle:
		return TEXT("DISMANTLE");
	case ECataclysmCraftFamily::Learned:
		// THE LEARNED TAB'S RIGHT COLUMN is the enchantments learned (`5_learned.png`); its affixes are in the middle.
		return TEXT("ENCHANTMENTS LEARNED");
	case ECataclysmCraftFamily::ItemLevel:
	default:
		return TEXT("ITEM LEVEL");
	}
}

FString UCataclysmForgeLayout::UnavailableReasonFor(ECataclysmCraftFamily Family, bool bHasChosen, bool bWorn)
{
	// A COMBINE NEEDS NO PIECE; every other family works on the piece chosen.
	if (Family == ECataclysmCraftFamily::Combine)
	{
		return TEXT("You hold no upgrade stones or gems the forge can combine.");
	}
	// LEARNED NEEDS NO PIECE EITHER. Its right column lists the enchantments for the chosen item slot
	// (`LearnedEnchantmentsOn`), so this reason is shown only when that list is empty: no enchantment table loaded, or
	// none that can be learned. The affixes learned are listed in the middle column (`LearnedAffixLinesFor`).
	if (Family == ECataclysmCraftFamily::Learned)
	{
		return TEXT("No enchantment can be learned.");
	}
	if (!bHasChosen)
	{
		return TEXT("Choose a piece on the left first.");
	}
	switch (Family)
	{
	case ECataclysmCraftFamily::Affixes:
		return TEXT("The forge offers no affix craft for this piece.");
	case ECataclysmCraftFamily::Residue:
		return TEXT("No residue tool applies to this piece.");
	case ECataclysmCraftFamily::Base:
		return TEXT("This piece has no other base to become.");
	case ECataclysmCraftFamily::Enchantments:
		return TEXT("The forge offers no enchantment craft for this piece.");
	case ECataclysmCraftFamily::DamageTypes:
		return TEXT("No damage-type craft is open to this piece.");
	case ECataclysmCraftFamily::Sockets:
		return TEXT("The forge offers no socket craft for this piece.");
	case ECataclysmCraftFamily::Dismantle:
		// `DismantleLabelFor`'s two refusals: a worn piece, and a piece that is not dismantled at all.
		return bWorn ? TEXT("A worn piece is not dismantled: take it off first.")
					 : TEXT("This piece cannot be dismantled.");
	case ECataclysmCraftFamily::ItemLevel:
	default:
		return TEXT("The forge offers no upgrade for this piece.");
	}
}

FName UCataclysmForgeLayout::UnavailableButtonNameFor(int32 Index)
{
	return FName(*FString::Printf(TEXT("%s%d"), CataclysmCraftTabNames::UnavailablePrefix, Index));
}

FString UCataclysmForgeLayout::ConfirmButtonText(const FString& Action, int64 Gold, int32 Days)
{
	const FString Cost = Gold > 0 || Days > 0
		? FString::Printf(TEXT("%s, %d day%s"), *ACataclysmDroppedItem::GoldName(Gold), Days, Days == 1 ? TEXT("") : TEXT("s"))
		: FString(TEXT("no gold, no days"));
	return FString::Printf(TEXT("%s: %s"), *Action, *Cost);
}

TArray<FCataclysmForgeEntry> UCataclysmForgeLayout::EntriesFor(const UCataclysmEquipmentComponent* Equipment,
															   const UCataclysmInventoryComponent* Inventory)
{
	TArray<FCataclysmForgeEntry> Out;
	if (Equipment != nullptr)
	{
		for (int32 Index = 0; Index < UCataclysmEquipmentComponent::SlotCount; ++Index)
		{
			const ECataclysmGearSlot Slot = static_cast<ECataclysmGearSlot>(Index);
			if (const FCataclysmItem* Worn = Equipment->EquippedAt(Slot))
			{
				FCataclysmForgeEntry Entry;
				Entry.Target = FCataclysmForgeTarget::Worn(Slot);
				Entry.ButtonName = ButtonNameFor(Entry.Target);
				Entry.Label = LabelFor(*Worn, Entry.Target);
				CataclysmCraftPieces::Describe(*Worn, Entry);
				Out.Add(MoveTemp(Entry));
			}
		}
	}
	if (Inventory != nullptr)
	{
		for (int32 Cell = 0; Cell < Inventory->GetSlots().Num(); ++Cell)
		{
			if (const FCataclysmItem* Carried = Inventory->ItemAt(Cell))
			{
				FCataclysmForgeEntry Entry;
				Entry.Target = FCataclysmForgeTarget::Carried(Cell);
				Entry.ButtonName = ButtonNameFor(Entry.Target);
				Entry.Label = LabelFor(*Carried, Entry.Target);
				CataclysmCraftPieces::Describe(*Carried, Entry);
				Out.Add(MoveTemp(Entry));
			}
		}
	}
	return Out;
}

TArray<FCataclysmForgeEntry> UCataclysmForgeLayout::EntriesOn(ECataclysmCraftTab Tab,
															   const TArray<FCataclysmForgeEntry>& All)
{
	if (Tab != ECataclysmCraftTab::Dismantle)
	{
		return All;
	}
	// CARRIED ONLY ON THE DISMANTLE TAB (`4_dismantle.png`): a worn piece is never dismantled.
	TArray<FCataclysmForgeEntry> Out;
	for (const FCataclysmForgeEntry& Entry : All)
	{
		if (!Entry.Target.bWorn)
		{
			Out.Add(Entry);
		}
	}
	return Out;
}

float UCataclysmForgeLayout::CardColumnWidthFor(ECataclysmCraftTab Tab)
{
	return Tab == ECataclysmCraftTab::Learned ? CataclysmCraftingLook::LearnedCardColumnPx
											  : CataclysmCraftingLook::CardColumnPx;
}

float UCataclysmForgeLayout::ActionsColumnWidthFor(ECataclysmCraftTab Tab)
{
	return Tab == ECataclysmCraftTab::Learned ? CataclysmCraftingLook::LearnedActionsColumnPx : 0.0f;
}

void UCataclysmForgeLayout::InsetFromScrollBar(UWidget* Widget, float OwnRightPx)
{
	// SET, NOT ADDED: called on every refresh, and the generated slot may already hold the inset.
	SetRightPadding(Widget, CataclysmCraftingLook::ScrollTextInsetPx + OwnRightPx);
}

namespace CataclysmForgeLayoutPadding
{
	template <typename SlotType>
	bool SetRightOf(UPanelSlot* Placed, float RightPx)
	{
		SlotType* Typed = Cast<SlotType>(Placed);
		if (Typed == nullptr)
		{
			return false;
		}
		FMargin Padding = Typed->GetPadding();
		Padding.Right = RightPx;
		Typed->SetPadding(Padding);
		return true;
	}
}

void UCataclysmForgeLayout::SetRightPadding(UWidget* Widget, float RightPx)
{
	using namespace CataclysmForgeLayoutPadding;
	UPanelSlot* Placed = Widget != nullptr ? Widget->Slot.Get() : nullptr;
	if (Placed == nullptr)
	{
		return;
	}
	if (SetRightOf<UScrollBoxSlot>(Placed, RightPx) || SetRightOf<UVerticalBoxSlot>(Placed, RightPx))
	{
		return;
	}
	if (!SetRightOf<UHorizontalBoxSlot>(Placed, RightPx))
	{
		SetRightOf<UOverlaySlot>(Placed, RightPx);
	}
}

FString UCataclysmForgeLayout::LabelFor(const FCataclysmItem& Item, const FCataclysmForgeTarget& Target)
{
	const FString Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	return Target.bWorn
		? FString::Printf(TEXT("Worn, %s: %s +%d"), *UCataclysmGearSlots::DisplayName(Target.WornSlot), *Name,
						  Item.GearLevel)
		: FString::Printf(TEXT("Carried: %s +%d"), *Name, Item.GearLevel);
}

FName UCataclysmForgeLayout::ButtonNameFor(const FCataclysmForgeTarget& Target)
{
	return Target.bWorn
		? FName(*FString::Printf(TEXT("%s%d"), ForgeWornPrefix, static_cast<int32>(Target.WornSlot)))
		: FName(*FString::Printf(TEXT("%s%d"), ForgeCarriedPrefix, Target.CarriedSlot));
}

bool UCataclysmForgeLayout::TargetForButton(FName ButtonName, FCataclysmForgeTarget& OutTarget)
{
	const FString Text = ButtonName.ToString();
	if (Text.StartsWith(ForgeWornPrefix))
	{
		const int32 Index = FCString::Atoi(*Text.RightChop(FCString::Strlen(ForgeWornPrefix)));
		if (Index < 0 || Index >= UCataclysmEquipmentComponent::SlotCount)
		{
			return false;
		}
		OutTarget = FCataclysmForgeTarget::Worn(static_cast<ECataclysmGearSlot>(Index));
		return true;
	}
	if (Text.StartsWith(ForgeCarriedPrefix))
	{
		OutTarget = FCataclysmForgeTarget::Carried(FCString::Atoi(*Text.RightChop(FCString::Strlen(ForgeCarriedPrefix))));
		return true;
	}
	return false;
}

FString UCataclysmForgeLayout::DetailFor(const FCataclysmItem& Item, const FCataclysmForgeUpgrade& Plan)
{
	const FString Name = UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
												 UCataclysmDropRoll::LoadAffixTable());
	const FString Head = FString::Printf(TEXT("%s, +%d, residue %d."), *Name, Item.GearLevel,
										 FMath::RoundToInt(Item.Residue));
	if (Plan.Stone.IsNone())
	{
		return Head + TEXT(" ") + Plan.Refusal;
	}
	const FString Cost = FString::Printf(
		TEXT(" Raising it to +%d takes two +%d stones (%d held) and %s, adds %d residue (to %d) and costs %d day%s of the run."),
		Plan.ToLevel, Plan.ToLevel, Plan.StonesHeld, *ACataclysmDroppedItem::GoldName(Plan.Gold),
		FMath::RoundToInt(UCataclysmForge::ResiduePerLevel), FMath::RoundToInt(Plan.ResidueAfter),
		UCataclysmForge::RunDaysFor(Plan.Days), UCataclysmForge::RunDaysFor(Plan.Days) == 1 ? TEXT("") : TEXT("s"));
	return Head + Cost;
}

FString UCataclysmForgeLayout::UpgradeButtonText(const FCataclysmForgeUpgrade& Plan)
{
	return Plan.Stone.IsNone() ? FString(TEXT("Upgrade")) : FString::Printf(TEXT("Upgrade to +%d"), Plan.ToLevel);
}

FString UCataclysmForgeLayout::StonesLine(const UCataclysmInventoryComponent* Inventory)
{
	TArray<FString> Held;
	for (int32 Level = 1; Inventory != nullptr && Level <= UCataclysmForge::HighestStone; ++Level)
	{
		const int32 Count = Inventory->CountOfMaterial(UCataclysmForge::StoneFor(Level));
		if (Count > 0)
		{
			Held.Add(FString::Printf(TEXT("+%d x%d"), Level, Count));
		}
	}
	return Held.IsEmpty() ? FString(TEXT("No upgrade stones held."))
						  : TEXT("Upgrade stones held: ") + FString::Join(Held, TEXT(", "));
}

FString UCataclysmForgeLayout::CombineButtonText(int32 Level)
{
	return FString::Printf(TEXT("2 x Stone +%d into one +%d"), Level, Level + 1);
}

FName UCataclysmForgeLayout::UpgradeButtonName()
{
	return FName(TEXT("Upgrade"));
}

FName UCataclysmForgeLayout::CombineButtonNameFor(int32 Level)
{
	return FName(*FString::Printf(TEXT("%s%d"), ForgeCombinePrefix, Level));
}

int32 UCataclysmForgeLayout::CombineLevelForButton(FName ButtonName)
{
	const FString Text = ButtonName.ToString();
	return Text.StartsWith(ForgeCombinePrefix) ? FCString::Atoi(*Text.RightChop(FCString::Strlen(ForgeCombinePrefix)))
											   : INDEX_NONE;
}

TArray<int32> UCataclysmForgeLayout::CombineLevelsFor(const UCataclysmInventoryComponent* Inventory)
{
	TArray<int32> Levels;
	for (int32 Level = 1; Inventory != nullptr && Level < UCataclysmForge::HighestStone; ++Level)
	{
		if (Inventory->CountOfMaterial(UCataclysmForge::StoneFor(Level)) > 0)
		{
			Levels.Add(Level);
		}
	}
	return Levels;
}

TArray<FCataclysmForgeSocketAction> UCataclysmForgeLayout::SocketActionsFor(const FCataclysmItem& Item,
																			const UCataclysmInventoryComponent* Inventory)
{
	TArray<FCataclysmForgeSocketAction> Out;
	const UDataTable* GemTable = UCataclysmGems::LoadGeneratedTable();
	// THE PIECE'S OWN "FIT ANY GEM TYPE" ENCHANTMENT, read once for all its sockets (slice G10).
	const UDataTable* EffectTable = UCataclysmItemModifiers::LoadEnchantmentEffectTable();
	const bool bFitsAnyGem = UCataclysmGems::FitsAnyGem(Item, EffectTable);
	for (int32 Index = 0; Index < Item.Sockets.Num(); ++Index)
	{
		const FCataclysmSocket& Socket = Item.Sockets[Index];
		if (!Socket.Gem.IsNone())
		{
			FCataclysmForgeSocketAction& Action = Out.AddDefaulted_GetRef();
			Action.bUnsocket = true;
			Action.Socket = Index;
			Action.Gem = Socket.Gem;
			Action.Rarity = Socket.GemRarity;
			Action.ButtonName = FName(*FString::Printf(TEXT("Unsocket_%d"), Index));
			Action.Label = FString::Printf(TEXT("Unsocket %s from %d"), *UCataclysmGems::NameOf(Socket.Gem), Index + 1);
			continue;
		}
		if (Inventory == nullptr)
		{
			continue;
		}
		// EACH CARRIED STACK THAT FITS THIS SOCKET, in the gems tab's order (by gem, then rarity). Read from the gems tab
		// since #2849; `Cell` is the stack's place in it, as it was a bag cell before.
		const TArray<FCataclysmCarriedSlot>& Slots = Inventory->GetGemStacks();
		for (int32 Cell = 0; Cell < Slots.Num(); ++Cell)
		{
			const FCataclysmCarriedSlot& Carried = Slots[Cell];
			const FCataclysmGemRow* Row = Carried.Gem.IsNone() || Carried.Quantity <= 0
				? nullptr
				: UCataclysmGems::RowOf(GemTable, Carried.Gem);
			if (Row == nullptr || !(bFitsAnyGem || UCataclysmGems::GemFits(Socket.Type, Row->GemType)))
			{
				continue;
			}
			FCataclysmForgeSocketAction& Action = Out.AddDefaulted_GetRef();
			Action.Socket = Index;
			Action.Gem = Carried.Gem;
			Action.Rarity = Carried.GemRarity;
			Action.ButtonName = FName(*FString::Printf(TEXT("Socket_%d_Cell_%d"), Index, Cell));
			const FString Type = bFitsAnyGem || Socket.Type == ECataclysmSocketType::Any
				? FString(TEXT("any gem"))
				: UCataclysmGems::SocketTypeName(Socket.Type);
			Action.Label = FString::Printf(TEXT("Socket %s (%s) into %d %s"), *UCataclysmGems::NameOf(Carried.Gem),
										   *UCataclysmGems::RarityName(Carried.GemRarity), Index + 1, *Type);
		}
	}
	return Out;
}

bool UCataclysmForgeLayout::SocketActionForButton(FName ButtonName, const TArray<FCataclysmForgeSocketAction>& Shown,
												  FCataclysmForgeSocketAction& OutAction)
{
	for (const FCataclysmForgeSocketAction& Action : Shown)
	{
		if (Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

FString UCataclysmForgeLayout::SocketsDetailFor(const FCataclysmItem& Item)
{
	const TArray<FString> Lines = UCataclysmGems::SocketLinesFor(Item);
	return Lines.IsEmpty() ? FString() : FString::Printf(TEXT("Sockets: %s"), *FString::Join(Lines, TEXT("; ")));
}

TArray<FCataclysmForgeSocketWorkAction> UCataclysmForgeLayout::SocketWorkActionsFor(const FCataclysmItem& Item,
																					int32 MaxSockets)
{
	TArray<FCataclysmForgeSocketWorkAction> Out;
	if (Item.Base.IsNone())
	{
		return Out;
	}
	if (Item.Sockets.Num() < MaxSockets)
	{
		FCataclysmForgeSocketWorkAction& Add = Out.AddDefaulted_GetRef();
		Add.bAdd = true;
		Add.Socket = Item.Sockets.Num();
		Add.ButtonName = FName(TEXT("AddSocket"));
		Add.Label = FString::Printf(TEXT("Add a socket (%d of %d)"), Item.Sockets.Num() + 1, MaxSockets);
	}
	const ECataclysmSocketType Types[] = { ECataclysmSocketType::Attack, ECataclysmSocketType::Defense,
										   ECataclysmSocketType::Utility };
	for (int32 Index = 0; Index < Item.Sockets.Num(); ++Index)
	{
		const FCataclysmSocket& Socket = Item.Sockets[Index];
		// NO CHANGE FOR A FULL SOCKET OR ONE FOR ANY GEM, ruled 2026-11-22 (Q4, Q5).
		if (!Socket.Gem.IsNone() || Socket.Type == ECataclysmSocketType::Any)
		{
			continue;
		}
		for (const ECataclysmSocketType Type : Types)
		{
			if (Type == Socket.Type)
			{
				continue;
			}
			FCataclysmForgeSocketWorkAction& Change = Out.AddDefaulted_GetRef();
			Change.Socket = Index;
			Change.NewType = Type;
			const FString TypeName = UCataclysmGems::SocketTypeName(Type);
			Change.ButtonName = FName(*FString::Printf(TEXT("ChangeSocket_%d_%s"), Index, *TypeName));
			Change.Label = FString::Printf(TEXT("Make socket %d %s"), Index + 1, *TypeName);
		}
	}
	return Out;
}

bool UCataclysmForgeLayout::SocketWorkActionForButton(FName ButtonName,
													  const TArray<FCataclysmForgeSocketWorkAction>& Shown,
													  FCataclysmForgeSocketWorkAction& OutAction)
{
	for (const FCataclysmForgeSocketWorkAction& Action : Shown)
	{
		if (Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

FString UCataclysmForgeLayout::AffixesDetailFor(const FCataclysmItem& Item)
{
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	TArray<FString> Lines;
	for (int32 Index = 0; Index < Item.Affixes.Num(); ++Index)
	{
		const FCataclysmRolledAffix& Rolled = Item.Affixes[Index];
		// THE TOOL TIP'S OWN LINE, so the forge and the tool tip cannot read one affix two ways; the row key for an affix
		// the table does not hold, which the tool tip leaves out.
		FString Line = UCataclysmItemTooltip::AffixLine(Rolled, Item, BaseTable, AffixTable);
		if (Line.IsEmpty())
		{
			Line = FString::Printf(TEXT("%s (tier %d)"), *Rolled.Affix.ToString(), Rolled.Tier);
		}
		Lines.Add(FString::Printf(TEXT("%d. %s, roll %d percent"), Index + 1, *Line,
								  UCataclysmForge::RollPercent(Rolled.Roll)));
	}
	// THE ROUGH DRAFT AFFIX LAST, named as one no craft can change (empire tree slices 6 and 7).
	if (Item.HasRoughDraftAffix())
	{
		FString Line = UCataclysmItemTooltip::AffixLine(Item.RoughDraftAffix, Item, BaseTable, AffixTable);
		if (Line.IsEmpty())
		{
			Line = FString::Printf(TEXT("%s (tier %d)"), *Item.RoughDraftAffix.Affix.ToString(), Item.RoughDraftAffix.Tier);
		}
		Lines.Add(FString::Printf(TEXT("%s: %s, roll %d percent"), *UCataclysmItemTooltip::RoughDraftHeading(), *Line,
								  UCataclysmForge::RollPercent(Item.RoughDraftAffix.Roll)));
	}
	const FString Exalted = Item.bExalted ? FString::Printf(TEXT(" %s."), *UCataclysmItemTooltip::ExaltedLine()) : FString();
	return Lines.IsEmpty() ? FString()
						   : FString::Printf(TEXT("Affixes: %s%s"), *FString::Join(Lines, TEXT("; ")), *Exalted);
}

FString UCataclysmForgeLayout::EnchantmentsDetailFor(const FCataclysmItem& Item, const UDataTable* PositiveTable,
													const UDataTable* NegativeTable)
{
	// THE TOOL TIP'S OWN HEADING, so the two cannot count the slots two ways.
	const FString Heading = UCataclysmItemTooltip::EnchantmentHeading(Item);
	if (Heading.IsEmpty())
	{
		return FString();
	}
	TArray<FString> Lines;
	for (int32 Index = 0; Index < Item.Enchantments.Num(); ++Index)
	{
		const FCataclysmRolledEnchantment& Pair = Item.Enchantments[Index];
		const TArray<FString> Halves = UCataclysmItemTooltip::EnchantmentLines(Pair, PositiveTable, NegativeTable);
		Lines.Add(FString::Printf(TEXT("%d. %s"), Index + 1,
								  Halves.IsEmpty() ? *Pair.Positive.ToString() : *FString::Join(Halves, TEXT(" / "))));
	}
	return Lines.IsEmpty() ? Heading : FString::Printf(TEXT("%s: %s"), *Heading, *FString::Join(Lines, TEXT("; ")));
}

TArray<FCataclysmForgeAffixAction> UCataclysmForgeLayout::AffixActionsFor(const FCataclysmItem& Item,
																		   const TArray<int32>& KnownTiers)
{
	TArray<FCataclysmForgeAffixAction> Out;
	if (Item.Base.IsNone())
	{
		return Out;
	}
	// EACH ROW NAMES ITS AFFIX AS THE CARD DOES, "Reroll: +64 to armour", the mocks' words (crafting screen slice 2b).
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	for (int32 Index = 0; Index < Item.Affixes.Num(); ++Index)
	{
		const FCataclysmRolledAffix& Rolled = Item.Affixes[Index];
		const FString Words = CataclysmCraftPieces::AffixWordsOf(Rolled, Item, BaseTable, AffixTable);
		FCataclysmForgeAffixAction& Reroll = Out.AddDefaulted_GetRef();
		Reroll.Craft = ECataclysmForgeAffixCraft::RerollValue;
		Reroll.Affix = Index;
		Reroll.ButtonName = FName(*FString::Printf(TEXT("RerollAffix_%d"), Index));
		Reroll.Label = FString::Printf(TEXT("Reroll: %s"), *Words);
		// NO PERFECTING OF A ROLL AT THE TOP, AND NO UPGRADE AT TIER 7, as the rule refuses them.
		if (Rolled.Roll < 1.0f)
		{
			FCataclysmForgeAffixAction& Perfect = Out.AddDefaulted_GetRef();
			Perfect.Craft = ECataclysmForgeAffixCraft::PerfectRoll;
			Perfect.Affix = Index;
			Perfect.ButtonName = FName(*FString::Printf(TEXT("PerfectAffix_%d"), Index));
			Perfect.Label = FString::Printf(TEXT("Perfect: %s"), *Words);
		}
		if (Rolled.Tier < UCataclysmItemValues::MaxAffixTier)
		{
			FCataclysmForgeAffixAction& Raise = Out.AddDefaulted_GetRef();
			Raise.Craft = ECataclysmForgeAffixCraft::UpgradeTier;
			Raise.Affix = Index;
			Raise.ButtonName = FName(*FString::Printf(TEXT("RaiseAffix_%d"), Index));
			Raise.Label = FString::Printf(TEXT("Raise tier: %s, %d to %d"), *Words, Rolled.Tier, Rolled.Tier + 1);
			// THE TIER LEARNED, which a raise may not pass (#2919), so the limit is read before the press.
			if (KnownTiers.IsValidIndex(Index))
			{
				Raise.Label += KnownTiers[Index] > 0 ? FString::Printf(TEXT(" (learned up to %d)"), KnownTiers[Index])
													 : FString(TEXT(" (not learned)"));
			}
		}
	}
	return Out;
}

// THE ONE-ARGUMENT FORM AFTER THE FULL ONE, so a reader of the first `AffixActionsFor` body reads the rule itself
// (tools/tests/test_the_forge_crafts_one_affix.py).
TArray<FCataclysmForgeAffixAction> UCataclysmForgeLayout::AffixActionsFor(const FCataclysmItem& Item)
{
	return AffixActionsFor(Item, TArray<int32>());
}

FString UCataclysmForgeLayout::AffixWordsFor(const FCataclysmItem& Item, int32 Index)
{
	return Item.Affixes.IsValidIndex(Index)
		? CataclysmCraftPieces::AffixWordsOf(Item.Affixes[Index], Item, UCataclysmItemModifiers::LoadBaseTable(),
											 UCataclysmDropRoll::LoadAffixTable())
		: FString();
}

bool UCataclysmForgeLayout::AffixActionForButton(FName ButtonName, const TArray<FCataclysmForgeAffixAction>& Shown,
												 FCataclysmForgeAffixAction& OutAction)
{
	for (const FCataclysmForgeAffixAction& Action : Shown)
	{
		if (Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

FName UCataclysmForgeLayout::AddAffixButtonName()
{
	return FName(TEXT("AddAffix"));
}

TArray<FCataclysmForgeAffixChangeAction> UCataclysmForgeLayout::ShiftActionsFor(const FCataclysmItem& Item)
{
	TArray<FCataclysmForgeAffixChangeAction> Out;
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	for (int32 Index = 0; !Item.Base.IsNone() && Index < Item.Affixes.Num(); ++Index)
	{
		FCataclysmForgeAffixChangeAction& Shift = Out.AddDefaulted_GetRef();
		Shift.bShift = true;
		Shift.Affix = Index;
		Shift.ButtonName = FName(*FString::Printf(TEXT("ShiftAffix_%d"), Index));
		Shift.Label = FString::Printf(TEXT("Shift: %s"),
									  *CataclysmCraftPieces::AffixWordsOf(Item.Affixes[Index], Item, BaseTable, AffixTable));
	}
	return Out;
}

TArray<FCataclysmForgeAffixChangeAction> UCataclysmForgeLayout::AddAffixActionsFor(const FCataclysmItem& Item,
																					const TArray<FName>& Addable,
																					int32 Chosen,
																					const UDataTable* AffixTable)
{
	TArray<FCataclysmForgeAffixChangeAction> Out;
	// ONLY WITH A FREE AFFIX SLOT OF THE FOUR, as `UCataclysmForge::DeterministicAffixOf` refuses the rest. Enchantments
	// have slots of their own (2026-12-09), so they do not count here. Offered with nothing learned that fits too, greyed
	// by its cost with the reason, as the mock's row is (2026-12-18).
	if (Item.Base.IsNone() || Item.Affixes.Num() >= UCataclysmItemValues::AffixSlotsPerPiece)
	{
		return Out;
	}
	FCataclysmForgeAffixChangeAction& Adding = Out.AddDefaulted_GetRef();
	Adding.ButtonName = AddAffixButtonName();
	const FName Affix = Addable.IsValidIndex(Chosen) ? Addable[Chosen] : NAME_None;
	const FCataclysmAffixRow* Row = AffixTable != nullptr && !Affix.IsNone()
		? AffixTable->FindRow<FCataclysmAffixRow>(Affix, TEXT("UCataclysmForgeLayout::AddAffixActionsFor"),
												  /*bWarnIfMissing=*/false)
		: nullptr;
	Adding.Label = AddAffixRowLabel(Affix.IsNone() ? FString() : UCataclysmForge::AffixNameOf(Affix, AffixTable),
									UCataclysmItemValues::LowestTierOf(Row));
	Adding.Affix = Item.Affixes.Num();
	return Out;
}

FString UCataclysmForgeLayout::AddAffixRowLabel(const FString& ChosenName, int32 Tier)
{
	// THE MOCK'S ELLIPSIS, "opens a choice" (`1_forge.png`). The hybrid's tier is said before one is chosen, since it
	// costs more than the row then shows, which is a plain affix's cost (issue #2915).
	return ChosenName.IsEmpty()
		? FString::Printf(TEXT("Add a learned affix (adds at tier 1, a hybrid at tier %d)\u2026"),
						  UCataclysmItemValues::LowestHybridTier)
		: FString::Printf(TEXT("Add a learned affix: %s (adds at tier %d)\u2026"), *ChosenName, Tier);
}

FString UCataclysmForgeLayout::AddAffixNothingLearnedText()
{
	// SAID, so a player who has learned nothing is not left to find out why nothing is offered (#2919).
	return TEXT("No affix you have learned fits that piece. Dismantling a piece teaches the affixes on it.");
}

FString UCataclysmForgeLayout::AddAffixListHeading(const FString& CardName)
{
	return CataclysmCraftPieces::Heading(TEXT("Add an affix to ") + CardName).Left;
}

FName UCataclysmForgeLayout::AddAffixBackButtonName()
{
	return FName(TEXT("AddAffixBack"));
}

namespace CataclysmAddAffixList
{
	const TCHAR* const ChoicePrefix = TEXT("AddAffixChoice_");
}

FName UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(FName Affix)
{
	return FName(FString(CataclysmAddAffixList::ChoicePrefix) + Affix.ToString());
}

bool UCataclysmForgeLayout::AddAffixChoiceForButton(FName ButtonName, FName& OutAffix)
{
	const FString Name = ButtonName.ToString();
	if (!Name.StartsWith(CataclysmAddAffixList::ChoicePrefix, ESearchCase::CaseSensitive))
	{
		return false;
	}
	const FString Row = Name.RightChop(FCString::Strlen(CataclysmAddAffixList::ChoicePrefix));
	OutAffix = FName(*Row);
	return !Row.IsEmpty();
}

FString UCataclysmForgeLayout::AddAffixLearnedNote(int32 KnownTier)
{
	return FString::Printf(TEXT("learned up to tier %d"), KnownTier);
}

TArray<FCataclysmAddAffixChoice> UCataclysmForgeLayout::AddAffixChoicesFor(const FCataclysmItem& Item,
																			const TArray<FCataclysmLearnedAffix>& Learned,
																			const FString& Slot,
																			const TArray<FName>& Addable)
{
	TArray<FCataclysmAddAffixChoice> Out;
	if (Slot.IsEmpty())
	{
		return Out;
	}
	// THE LEARNED TAB'S LIST FOR THE SLOT, in its order and words (`LearnedAffixLinesFor`'s filter).
	for (const FCataclysmLearnedAffix& Affix : Learned)
	{
		if (!Affix.Slots.Contains(Slot))
		{
			continue;
		}
		FCataclysmAddAffixChoice& Choice = Out.AddDefaulted_GetRef();
		Choice.Affix = Affix.Affix;
		Choice.Name = Affix.Name;
		if (Affix.KnownTier < 1)
		{
			Choice.Note = LearnedNote();
		}
		else if (Addable.Contains(Affix.Affix))
		{
			Choice.bChoosable = true;
			Choice.Note = AddAffixLearnedNote(FMath::Min(Affix.KnownTier, UCataclysmItemValues::MaxAffixTier));
		}
		else
		{
			// LEARNED, AND REFUSED FOR THIS PIECE: the row itself on it, or a stat group it holds, the drop's rule
			// (`UCataclysmForge::AddableAffixesFor`). The words are a judgement; the rule's own is "cannot be added".
			const bool bOnIt = Item.AffixesThatCount().ContainsByPredicate(
				[&Affix](const FCataclysmRolledAffix& Rolled) { return Rolled.Affix == Affix.Affix; });
			Choice.Note = bOnIt ? TEXT("already on this piece") : TEXT("the piece holds an affix of its kind");
		}
	}
	return Out;
}

FString UCataclysmForgeLayout::AddAffixDetailFor(const FCataclysmItem& Item, const TArray<FName>& Addable, int32 Chosen,
												 const UDataTable* AffixTable)
{
	if (Item.Base.IsNone())
	{
		return FString();
	}
	if (Item.Affixes.Num() >= UCataclysmItemValues::AffixSlotsPerPiece)
	{
		return TEXT("No affix can be added: that piece holds four affixes.");
	}
	if (Addable.IsEmpty())
	{
		return AddAffixNothingLearnedText();
	}
	// SOMETHING TO ADD: the add row names the affix chosen, so nothing more is said (2026-12-18).
	return FString();
}

bool UCataclysmForgeLayout::AffixChangeActionForButton(FName ButtonName,
													   const TArray<FCataclysmForgeAffixChangeAction>& Shown,
													   FCataclysmForgeAffixChangeAction& OutAction)
{
	for (const FCataclysmForgeAffixChangeAction& Action : Shown)
	{
		if (Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

FName UCataclysmForgeLayout::StabilizerButtonName()
{
	return FName(TEXT("OptionStabilizer"));
}

FName UCataclysmForgeLayout::ShardsButtonName()
{
	return FName(TEXT("OptionShards"));
}

FName UCataclysmForgeLayout::CleanseButtonName()
{
	return FName(TEXT("Cleanse"));
}

TArray<FCataclysmForgeOptionAction> UCataclysmForgeLayout::OptionActionsFor(const FCataclysmItem& Item,
																			 const FCataclysmForgeCraftOptions& Options,
																			 int32 StabilizersHeld, int32 ShardsHeld,
																			 int32 EssenceHeld)
{
	TArray<FCataclysmForgeOptionAction> Out;
	if (Item.Base.IsNone())
	{
		return Out;
	}
	if (StabilizersHeld > 0 || Options.bChaosStabilizer)
	{
		// ON OR OFF IS THE ROW'S GROUND, as a waiting craft's is; the held count is its material column (slice 2b).
		Out.Add({StabilizerButtonName(), TEXT("Use a Chaos Stabilizer (halves this craft's residue)")});
	}
	if (ShardsHeld > 0 || Options.TaintedShards > 0)
	{
		Out.Add({ShardsButtonName(), FString::Printf(TEXT("Tainted Shards: %d of %d held"), FMath::Max(0, Options.TaintedShards),
													 FMath::Max(0, ShardsHeld))});
	}
	if (Item.Residue > 0.0f)
	{
		Out.Add({CleanseButtonName(), TEXT("Cleanse half the residue")});
	}
	return Out;
}

FName UCataclysmForgeLayout::DismantleButtonName()
{
	return FName(TEXT("Dismantle"));
}

FString UCataclysmForgeLayout::DismantleLabelFor(const FCataclysmItem& Item, bool bWorn)
{
	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
	if (bWorn || Item.Base.IsNone() || Item.bMadeAtCreation
		|| !UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Rarity))
	{
		return FString();
	}
	return TEXT("Dismantle this piece (it is destroyed)");
}

FString UCataclysmForgeLayout::DamageTypesDetailFor(const FCataclysmItem& Item, int32 MaxTypes)
{
	if (Item.Base.IsNone() || MaxTypes <= 0)
	{
		return FString();
	}
	const FString Types = Item.DamageTypes.IsEmpty()
		? FString(TEXT("none"))
		: FString::JoinBy(Item.DamageTypes, TEXT(", "), [](const FName& Type) { return Type.ToString(); });
	// THE WEAPON MADE AT CREATION SAYS WHICH TYPE STAYS, the first, chosen for the character (issue #2845, option (b)).
	if (Item.bMadeAtCreation && !Item.DamageTypes.IsEmpty())
	{
		return FString::Printf(TEXT("Damage types: %s; %d of at most %d. %s was chosen at creation and stays."), *Types,
							   Item.DamageTypes.Num(), MaxTypes, *Item.DamageTypes[0].ToString());
	}
	return FString::Printf(TEXT("Damage types: %s; %d of at most %d."), *Types, Item.DamageTypes.Num(), MaxTypes);
}

TArray<FCataclysmCraftLine> UCataclysmForgeLayout::DamageTypesCardLinesFor(const FCataclysmItem& Item, int32 MaxTypes)
{
	TArray<FCataclysmCraftLine> Out;
	if (Item.Base.IsNone() || MaxTypes <= 0)
	{
		return Out;
	}
	// THE WORDS `DamageTypesDetailFor` HAS, as a card section: the types at the left, the count at the right.
	const FString Types = Item.DamageTypes.IsEmpty()
		? FString(TEXT("none"))
		: FString::JoinBy(Item.DamageTypes, TEXT(", "), [](const FName& Type) { return Type.ToString(); });
	FString Count = FString::Printf(TEXT("%d of at most %d"), Item.DamageTypes.Num(), MaxTypes);
	// THE WEAPON MADE AT CREATION SAYS WHICH TYPE STAYS, the first, chosen for the character (issue #2845, option (b)).
	if (Item.bMadeAtCreation && !Item.DamageTypes.IsEmpty())
	{
		Count += FString::Printf(TEXT("; %s stays"), *Item.DamageTypes[0].ToString());
	}
	Out.Add(CataclysmCraftPieces::Heading(TEXT("Damage types")));
	Out.Add(CataclysmCraftPieces::Line(Types, Count));
	return Out;
}

TArray<FCataclysmForgeDamageTypeAction> UCataclysmForgeLayout::DamageTypeActionsFor(const FCataclysmItem& Item,
																					 const TArray<FName>& Open,
																					 int32 MaxTypes, FName Picked)
{
	TArray<FCataclysmForgeDamageTypeAction> Out;
	// NONE FOR AN ITEM THAT IS NO WEAPON, as the rule refuses them.
	if (Item.Base.IsNone() || MaxTypes <= 0)
	{
		return Out;
	}
	// THE INFUSIONS BELOW THE MAXIMUM ONLY (Q20, Q21), and only with a type left to add.
	if (Item.DamageTypes.Num() < MaxTypes && !Open.IsEmpty())
	{
		FCataclysmForgeDamageTypeAction& Random = Out.AddDefaulted_GetRef();
		Random.Craft = ECataclysmForgeDamageTypeCraft::InfuseRandom;
		Random.ButtonName = FName(TEXT("InfuseRandomType"));
		Random.Label = TEXT("Infuse a random damage type");
		// ONE ROW FOR THE TYPE THE PLAYER CHOOSES, which opens the list of `Open` (the owner, 2026-12-18), in place of an
		// "Infuse <type>" row for each. Its type is the one chosen from the list while the weapon still lacks it.
		FCataclysmForgeDamageTypeAction& Chosen = Out.AddDefaulted_GetRef();
		Chosen.Craft = ECataclysmForgeDamageTypeCraft::InfuseSpecific;
		Chosen.Type = Open.Contains(Picked) ? Picked : NAME_None;
		Chosen.ButtonName = InfuseChosenTypeButtonName();
		Chosen.Label = InfuseChosenTypeRowLabel(Chosen.Type.IsNone() ? FString() : Chosen.Type.ToString());
	}
	// A CHANGE FOR EACH TYPE CARRIED, at the maximum too, while there is a type it lacks to draw. NOT FOR THE FIRST TYPE OF
	// THE WEAPON MADE AT CREATION, the one chosen for the character, which the rule refuses (issue #2845, option (b)).
	if (!Open.IsEmpty())
	{
		for (int32 Entry = Item.bMadeAtCreation ? 1 : 0; Entry < Item.DamageTypes.Num(); ++Entry)
		{
			const FName& Type = Item.DamageTypes[Entry];
			FCataclysmForgeDamageTypeAction& Change = Out.AddDefaulted_GetRef();
			Change.Craft = ECataclysmForgeDamageTypeCraft::Change;
			Change.Type = Type;
			Change.ButtonName = FName(*FString::Printf(TEXT("ChangeType_%s"), *Type.ToString()));
			Change.Label = FString::Printf(TEXT("Change %s"), *Type.ToString());
		}
	}
	return Out;
}

// THE THREE-ARGUMENT FORM AFTER THE FULL ONE, so a reader of the first `DamageTypeActionsFor` body reads the rule itself
// (tools/tests/test_the_forge_changes_damage_types.py).
TArray<FCataclysmForgeDamageTypeAction> UCataclysmForgeLayout::DamageTypeActionsFor(const FCataclysmItem& Item,
																					 const TArray<FName>& Open,
																					 int32 MaxTypes)
{
	return DamageTypeActionsFor(Item, Open, MaxTypes, NAME_None);
}

FName UCataclysmForgeLayout::InfuseChosenTypeButtonName()
{
	return FName(TEXT("InfuseChosenType"));
}

FString UCataclysmForgeLayout::InfuseChosenTypeRowLabel(const FString& TypeName)
{
	// THE ADD ROW'S ELLIPSIS, "opens a choice", as the add-an-affix row has it.
	return TypeName.IsEmpty() ? FString(TEXT("Add a damage type you choose\u2026"))
							  : FString::Printf(TEXT("Add a damage type you choose: %s\u2026"), *TypeName);
}

FString UCataclysmForgeLayout::DamageTypeListHeading(const FString& CardName)
{
	return CataclysmCraftPieces::Heading(TEXT("Add a damage type to ") + CardName).Left;
}

FName UCataclysmForgeLayout::DamageTypeListBackButtonName()
{
	return FName(TEXT("InfuseTypeBack"));
}

/** The Enchanter's damage-type list's and the progressive views' button prefixes. A NAMED NAMESPACE, for the unity build. */
namespace CataclysmProgressiveForgeNames
{
	const TCHAR* const TypeChoicePrefix = TEXT("InfuseTypeChoice_");
	const TCHAR* const CardAffixPrefix = TEXT("CardAffix_");
	const TCHAR* const CardSocketPrefix = TEXT("CardSocket_");

	/** The number after `Prefix` in `ButtonName`, or false for a button of another kind. */
	bool IndexAfterPrefix(FName ButtonName, const TCHAR* Prefix, int32& OutIndex)
	{
		const FString Name = ButtonName.ToString();
		if (!Name.StartsWith(Prefix, ESearchCase::CaseSensitive))
		{
			return false;
		}
		const FString Number = Name.RightChop(FCString::Strlen(Prefix));
		if (Number.IsEmpty() || !Number.IsNumeric())
		{
			return false;
		}
		OutIndex = FCString::Atoi(*Number);
		return OutIndex >= 0;
	}
}

FName UCataclysmForgeLayout::DamageTypeChoiceButtonNameFor(FName Type)
{
	return FName(FString(CataclysmProgressiveForgeNames::TypeChoicePrefix) + Type.ToString());
}

bool UCataclysmForgeLayout::DamageTypeChoiceForButton(FName ButtonName, FName& OutType)
{
	const FString Name = ButtonName.ToString();
	if (!Name.StartsWith(CataclysmProgressiveForgeNames::TypeChoicePrefix, ESearchCase::CaseSensitive))
	{
		return false;
	}
	const FString Type = Name.RightChop(FCString::Strlen(CataclysmProgressiveForgeNames::TypeChoicePrefix));
	OutType = FName(*Type);
	return !Type.IsEmpty();
}

// ---- The progressive Forge and Jeweler (the owner, 2026-12-18).

FName UCataclysmForgeLayout::CardAffixButtonNameFor(int32 Affix)
{
	return FName(*FString::Printf(TEXT("%s%d"), CataclysmProgressiveForgeNames::CardAffixPrefix, Affix));
}

FName UCataclysmForgeLayout::CardSocketButtonNameFor(int32 Socket)
{
	return FName(*FString::Printf(TEXT("%s%d"), CataclysmProgressiveForgeNames::CardSocketPrefix, Socket));
}

bool UCataclysmForgeLayout::CardAffixForButton(FName ButtonName, int32& OutAffix)
{
	return CataclysmProgressiveForgeNames::IndexAfterPrefix(ButtonName, CataclysmProgressiveForgeNames::CardAffixPrefix,
															 OutAffix);
}

bool UCataclysmForgeLayout::CardSocketForButton(FName ButtonName, int32& OutSocket)
{
	return CataclysmProgressiveForgeNames::IndexAfterPrefix(ButtonName, CataclysmProgressiveForgeNames::CardSocketPrefix,
															 OutSocket);
}

FName UCataclysmForgeLayout::CardButtonNameFor(const FCataclysmCraftLine& Line, ECataclysmCraftTab Tab)
{
	// AN AFFIX ON THE FORGE TAB, A SOCKET ON THE JEWELER: each tab's own part of the piece, and nothing on the others,
	// where pressing it would offer nothing (`7_forge_item.png` draws the sockets plain on the Forge tab).
	if (Tab == ECataclysmCraftTab::Forge && Line.AffixIndex != INDEX_NONE)
	{
		return CardAffixButtonNameFor(Line.AffixIndex);
	}
	if (Tab == ECataclysmCraftTab::Jeweler && Line.SocketIndex != INDEX_NONE)
	{
		return CardSocketButtonNameFor(Line.SocketIndex);
	}
	return NAME_None;
}

FName UCataclysmForgeLayout::ViewBackButtonName()
{
	return FName(TEXT("ViewBack"));
}

FString UCataclysmForgeLayout::WholePieceTitle()
{
	return TEXT("The whole piece");
}

FString UCataclysmForgeLayout::SelectAffixHint()
{
	return TEXT("Select an affix on the card for its reroll, perfect, raise tier and shift.");
}

FString UCataclysmForgeLayout::SelectAffixCardNote()
{
	return TEXT("Select an affix to change it.");
}

FString UCataclysmForgeLayout::AffixViewNote(const FCataclysmRolledAffix& Rolled, bool bExalted, int32 KnownTier)
{
	// THE TIER, ITS ROLL AND THE TIER LEARNED, which a raise may not pass (#2919): all three are on the piece and the
	// character's record, so nothing here is guessed.
	const FString Roll = bExalted ? FString(TEXT("Exalted"))
								  : FString::Printf(TEXT("roll %d%%"), UCataclysmForge::RollPercent(Rolled.Roll));
	const FString Learned = KnownTier > 0
		? FString::Printf(TEXT("Learned up to tier %d."), FMath::Min(KnownTier, UCataclysmItemValues::MaxAffixTier))
		: FString(TEXT("Not learned."));
	return FString::Printf(TEXT("Tier %d of %d, %s. %s"), Rolled.Tier, UCataclysmItemValues::MaxAffixTier, *Roll, *Learned);
}

FString UCataclysmForgeLayout::AffixViewRowLabel(ECataclysmForgeAffixCraft Craft, const FCataclysmRolledAffix& Rolled,
												 bool bExalted)
{
	switch (Craft)
	{
	case ECataclysmForgeAffixCraft::PerfectRoll:
		return FString::Printf(TEXT("Perfect the roll (to the top of tier %d)"), Rolled.Tier);
	case ECataclysmForgeAffixCraft::UpgradeTier:
		// THE ROLL IS KEPT BY A RAISE (`UCataclysmForge::AffixWorkOf`), so the row says what it stays at; an Exalted
		// piece's roll sets nothing, so it says nothing of it.
		return bExalted ? FString::Printf(TEXT("Raise tier, %d to %d"), Rolled.Tier, Rolled.Tier + 1)
						: FString::Printf(TEXT("Raise tier, %d to %d (roll stays %d%%)"), Rolled.Tier, Rolled.Tier + 1,
										  UCataclysmForge::RollPercent(Rolled.Roll));
	case ECataclysmForgeAffixCraft::RerollValue:
	default:
		return TEXT("Reroll the value");
	}
}

FString UCataclysmForgeLayout::ShiftViewRowLabel()
{
	return TEXT("Shift to another affix of its kind");
}

FString UCataclysmForgeLayout::ResidueOptionHeading()
{
	return TEXT("RESIDUE OPTION");
}

FString UCataclysmForgeLayout::SocketViewTitle(const FCataclysmItem& Item, int32 Socket)
{
	if (!Item.Sockets.IsValidIndex(Socket))
	{
		return FString();
	}
	const FCataclysmSocket& Each = Item.Sockets[Socket];
	const FString Type = Each.Type == ECataclysmSocketType::Any ? FString(TEXT("any gem"))
																 : UCataclysmGems::SocketTypeName(Each.Type);
	return FString::Printf(TEXT("Socket %d, %s, %s"), Socket + 1, *Type,
						   Each.Gem.IsNone() ? TEXT("empty") : TEXT("filled"));
}

FString UCataclysmForgeLayout::SocketGemsHeading()
{
	return TEXT("PUT A GEM IN");
}

FString UCataclysmForgeLayout::SocketWorkHeading()
{
	return TEXT("THE SOCKET");
}

FString UCataclysmForgeLayout::SocketGemHeading()
{
	return TEXT("THE GEM");
}

FString UCataclysmForgeLayout::SocketViewRowLabel(const FCataclysmForgeSocketAction& Action)
{
	// THE HEADING NAMES THE SOCKET, so the row names only the gem (`9_jeweler_socket.png`).
	return Action.bUnsocket
		? FString::Printf(TEXT("Unsocket %s"), *UCataclysmGems::NameOf(Action.Gem))
		: FString::Printf(TEXT("Socket %s (%s)"), *UCataclysmGems::NameOf(Action.Gem),
						  *UCataclysmGems::RarityName(Action.Rarity));
}

FString UCataclysmForgeLayout::SocketWorkViewRowLabel(const FCataclysmForgeSocketWorkAction& Action)
{
	if (Action.bAdd)
	{
		return Action.Label;
	}
	const FString Type = UCataclysmGems::SocketTypeName(Action.NewType);
	// "AN" BEFORE A VOWEL: "an Attack socket", "a Defense socket", as the mock writes it.
	const bool bVowel = !Type.IsEmpty() && FString(TEXT("AEIOUaeiou")).Contains(Type.Left(1));
	return FString::Printf(TEXT("Make it %s %s socket"), bVowel ? TEXT("an") : TEXT("a"), *Type);
}

FString UCataclysmForgeLayout::NoGemFitsText()
{
	return TEXT("You carry no gem that fits this socket.");
}

FString UCataclysmForgeLayout::SocketKeepsItsTypeText(bool bFilled)
{
	// `SocketWorkActionsFor`'s two refusals, ruled 2026-11-22 (Q4, Q5): a full socket, and a socket for any gem.
	return bFilled ? TEXT("A socket holding a gem keeps its type: take the gem out first.")
				   : TEXT("A socket for any gem keeps its type.");
}

FString UCataclysmForgeLayout::SelectSocketHint()
{
	return TEXT("Select a socket on the card to put a gem in, take one out or change its type.");
}

FString UCataclysmForgeLayout::BaseStatsOf(const FCataclysmItemBaseRow& Row, int32 GearLevel, const UDataTable* AffixTable)
{
	const bool bTwoHanded = Row.Hands == 2;
	TArray<FString> Lines;
	for (const FString& Line :
		 {UCataclysmItemTooltip::ImplicitLine(Row.Implicit1Stat, Row.Implicit1Kind, Row.Implicit1AtZero, GearLevel, bTwoHanded,
											  AffixTable),
		  UCataclysmItemTooltip::ImplicitLine(Row.Implicit2Stat, Row.Implicit2Kind, Row.Implicit2AtZero, GearLevel, bTwoHanded,
											  AffixTable)})
	{
		if (!Line.IsEmpty())
		{
			Lines.Add(Line);
		}
	}
	return FString::Join(Lines, TEXT("; "));
}

namespace CataclysmForgeLayoutBases
{
	/** One built-in stat of a base: what it is, its value at +0, and whether the row holds it at all. */
	struct FBuiltIn
	{
		FString Stat;
		FString Kind;
		int32 AtZero = 0;
	};

	TArray<FBuiltIn> BuiltInsOf(const FCataclysmItemBaseRow& Row)
	{
		TArray<FBuiltIn> Out;
		if (!Row.Implicit1Stat.IsEmpty())
		{
			Out.Add({Row.Implicit1Stat, Row.Implicit1Kind, Row.Implicit1AtZero});
		}
		if (!Row.Implicit2Stat.IsEmpty())
		{
			Out.Add({Row.Implicit2Stat, Row.Implicit2Kind, Row.Implicit2AtZero});
		}
		return Out;
	}

	/** The same stat counted the same way: a flat and an increased figure of one stat are two built-in stats. */
	bool IsSame(const FBuiltIn& One, const FBuiltIn& Other)
	{
		return One.Stat.Equals(Other.Stat, ESearchCase::IgnoreCase) && One.Kind.Equals(Other.Kind, ESearchCase::IgnoreCase);
	}
}

FString UCataclysmForgeLayout::BaseStatsBeside(const FCataclysmItemBaseRow& From, const FCataclysmItemBaseRow& To,
											   int32 GearLevel, const UDataTable* AffixTable)
{
	using namespace CataclysmForgeLayoutBases;
	// BOTH OF A KIND, so both take the same hands (`UCataclysmItemModifiers::AreBasesOfOneKind`).
	const bool bTwoHanded = To.Hands == 2;
	const TArray<FBuiltIn> Now = BuiltInsOf(From);
	const TArray<FBuiltIn> With = BuiltInsOf(To);
	const auto Written = [&](const FBuiltIn& Each)
	{
		return UCataclysmItemTooltip::ImplicitLine(Each.Stat, Each.Kind, Each.AtZero, GearLevel, bTwoHanded, AffixTable);
	};
	TArray<FString> Parts;
	for (const FBuiltIn& Each : With)
	{
		const FString Line = Written(Each);
		const FBuiltIn* Before = Now.FindByPredicate([&Each](const FBuiltIn& Held) { return IsSame(Held, Each); });
		if (Before == nullptr)
		{
			Parts.Add(Line + TEXT(", new"));
			continue;
		}
		// THE FIGURES AS WRITTEN DECIDE, as the comparison of two pieces does (`UCataclysmItemComparison::ChangeLineNamed`):
		// two values that read the same are "as now". "up" and "down" are that comparison's words.
		if (Line == Written(*Before))
		{
			Parts.Add(Line + TEXT(", as now"));
			continue;
		}
		const float Value = UCataclysmItemValues::ImplicitValueAtLevel(Each.AtZero, GearLevel, bTwoHanded);
		const float Held = UCataclysmItemValues::ImplicitValueAtLevel(Before->AtZero, GearLevel, bTwoHanded);
		Parts.Add(FString::Printf(TEXT("%s, %s %s%s"), *Line, Value > Held ? TEXT("up") : TEXT("down"),
								  *UCataclysmItemTooltip::NumberInWords(FMath::Abs(Value - Held)),
								  Line.Contains(TEXT("%")) ? TEXT("%") : TEXT("")));
	}
	for (const FBuiltIn& Each : Now)
	{
		if (!With.ContainsByPredicate([&Each](const FBuiltIn& Offered) { return IsSame(Offered, Each); }))
		{
			Parts.Add(TEXT("loses ") + Written(Each));
		}
	}
	return FString::Join(Parts, TEXT("; "));
}

FName UCataclysmForgeLayout::ChangeBaseButtonNameFor(FName Base)
{
	return FName(*FString::Printf(TEXT("ChangeBase_%s"), *Base.ToString()));
}

FString UCataclysmForgeLayout::BaseTodayLine(const FCataclysmForgeBaseAction& Today)
{
	// NO ARTICLE BEFORE A BASE'S NAME, here and in every text of this craft: "a Gauntlets" and "a Amulet" are wrong.
	return Today.Stats.IsEmpty() ? FString::Printf(TEXT("Base now: %s"), *Today.Label)
								 : FString::Printf(TEXT("Base now: %s: %s"), *Today.Label, *Today.Stats);
}

TArray<FCataclysmForgeBaseAction> UCataclysmForgeLayout::BaseActionsFor(const FCataclysmItem& Item,
																		 const UDataTable* BaseTable,
																		 const UDataTable* AffixTable)
{
	TArray<FCataclysmForgeBaseAction> Out;
	const TCHAR* Context = TEXT("UCataclysmForgeLayout::BaseActionsFor");
	const FCataclysmItemBaseRow* From = BaseTable != nullptr && !Item.Base.IsNone()
		? BaseTable->FindRow<FCataclysmItemBaseRow>(Item.Base, Context, /*bWarnIfMissing=*/false)
		: nullptr;
	if (From == nullptr)
	{
		return Out;
	}
	FCataclysmForgeBaseAction& Today = Out.AddDefaulted_GetRef();
	Today.Base = Item.Base;
	Today.Label = From->BaseName;
	Today.bToday = true;
	Today.Stats = BaseStatsOf(*From, Item.GearLevel, AffixTable);
	// EVERY OTHER BASE OF ITS KIND, the ones the rule takes (`UCataclysmForge::ChangeBaseOf`), by row name.
	for (const FName& Base : UCataclysmItemModifiers::BasesOfTheKindOf(BaseTable, Item.Base))
	{
		const FCataclysmItemBaseRow* To = BaseTable->FindRow<FCataclysmItemBaseRow>(Base, Context, /*bWarnIfMissing=*/false);
		if (Base == Item.Base || To == nullptr)
		{
			continue;
		}
		FCataclysmForgeBaseAction& Offered = Out.AddDefaulted_GetRef();
		Offered.Base = Base;
		Offered.ButtonName = ChangeBaseButtonNameFor(Base);
		Offered.Label = To->BaseName;
		Offered.Stats = BaseStatsBeside(*From, *To, Item.GearLevel, AffixTable);
	}
	return Out;
}

bool UCataclysmForgeLayout::BaseActionForButton(FName ButtonName, const TArray<FCataclysmForgeBaseAction>& Shown,
												FCataclysmForgeBaseAction& OutAction)
{
	for (const FCataclysmForgeBaseAction& Action : Shown)
	{
		if (!Action.bToday && Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

bool UCataclysmForgeLayout::DamageTypeActionForButton(FName ButtonName,
													  const TArray<FCataclysmForgeDamageTypeAction>& Shown,
													  FCataclysmForgeDamageTypeAction& OutAction)
{
	for (const FCataclysmForgeDamageTypeAction& Action : Shown)
	{
		if (Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

namespace CataclysmForgeLayoutImprint
{
	/**
	 * WHETHER THE SCREEN OFFERS AN IMPRINT ON A PIECE, random or chosen: four affixes and a free enchantment slot (Q16).
	 * One test for both, so the chooser shows where the random imprint does (crafting slice 4, issue #2919).
	 */
	bool OffersAnImprint(const FCataclysmItem& Item)
	{
		ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
		return !Item.Base.IsNone() && UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Rarity)
			&& Item.Affixes.Num() >= UCataclysmItemValues::AffixSlotsPerPiece
			&& Item.EnchantmentCount < UCataclysmItemValues::EnchantmentSlotsPerPiece;
	}
}

TArray<FCataclysmForgeEnchantmentAction> UCataclysmForgeLayout::EnchantmentActionsFor(const FCataclysmItem& Item,
																					  const UDataTable* PositiveTable,
																					  const UDataTable* NegativeTable)
{
	TArray<FCataclysmForgeEnchantmentAction> Out;
	if (Item.Base.IsNone())
	{
		return Out;
	}
	// ONE IMPRINT, ON A PIECE WITH FOUR AFFIXES AND A FREE ENCHANTMENT SLOT (Q16). Nothing is given up since 2026-12-09
	// (option D2), so there is no affix to choose; until then there was a button for each affix (Q15).
	if (CataclysmForgeLayoutImprint::OffersAnImprint(Item))
	{
		FCataclysmForgeEnchantmentAction& Imprint = Out.AddDefaulted_GetRef();
		Imprint.bImprint = true;
		Imprint.Index = INDEX_NONE;
		Imprint.ButtonName = FName(TEXT("Imprint"));
		Imprint.Label = TEXT("Imprint a random enchantment");
	}
	// A DRAWBACK TO CHANGE FOR EACH ENCHANTMENT THAT IS NOT A SET'S: a set's drawback is the set's own.
	for (int32 Index = 0; Index < Item.Enchantments.Num(); ++Index)
	{
		const FCataclysmRolledEnchantment& Pair = Item.Enchantments[Index];
		const FCataclysmEnchantmentRow* Positive = PositiveTable != nullptr
			? PositiveTable->FindRow<FCataclysmEnchantmentRow>(Pair.Positive, TEXT("EnchantmentActionsFor"),
															   /*bWarnIfMissing=*/false)
			: nullptr;
		if (Positive == nullptr || UCataclysmDropRoll::EnchantmentSetId(*Positive) > 0)
		{
			continue;
		}
		const TArray<FString> Lines = UCataclysmItemTooltip::EnchantmentLines(Pair, PositiveTable, NegativeTable);
		FCataclysmForgeEnchantmentAction& Change = Out.AddDefaulted_GetRef();
		Change.Index = Index;
		Change.Named = Lines.IsValidIndex(0) ? Lines[0] : Pair.Positive.ToString();
		Change.ButtonName = FName(*FString::Printf(TEXT("ChangeDrawback_%d"), Index));
		// THE DRAWBACK'S OWN LINE, "Change -5% armour", as the mocks name it; the benefit when it has no drawback line.
		const FString Drawback = Lines.IsValidIndex(1) ? Lines[1] : FString();
		const FString Prefix = UCataclysmItemTooltip::DrawbackPrefix;
		Change.Label = FString::Printf(TEXT("Change %s"),
									   Drawback.StartsWith(Prefix) ? *Drawback.RightChop(Prefix.Len())
																   : (Drawback.IsEmpty() ? *Change.Named : *Drawback));
	}
	return Out;
}

FName UCataclysmForgeLayout::ChosenEnchantmentButtonName()
{
	return FName(TEXT("ImprintChosen"));
}

TArray<FCataclysmForgeEnchantmentAction> UCataclysmForgeLayout::ChosenEnchantmentActionsFor(
	const FCataclysmItem& Item, const TArray<FName>& Offered, FName Picked, const UDataTable* PositiveTable)
{
	TArray<FCataclysmForgeEnchantmentAction> Out;
	// ONLY WHERE THE RANDOM IMPRINT IS OFFERED AND SOMETHING LEARNED FITS, as `UCataclysmForge::ChosenEnchantmentOf`
	// refuses the rest.
	if (!CataclysmForgeLayoutImprint::OffersAnImprint(Item) || Offered.IsEmpty())
	{
		return Out;
	}
	FCataclysmForgeEnchantmentAction& Imprint = Out.AddDefaulted_GetRef();
	Imprint.ButtonName = ChosenEnchantmentButtonName();
	Imprint.bImprint = true;
	Imprint.bChosen = true;
	Imprint.Label = TEXT("Imprint an enchantment you have learned...");
	if (Offered.Contains(Picked))
	{
		Imprint.Positive = Picked;
		Imprint.Named = UCataclysmForge::EnchantmentTextOf(Picked, PositiveTable);
		Imprint.Label = TEXT("Imprint ") + Imprint.Named;
	}
	return Out;
}

FString UCataclysmForgeLayout::ChosenEnchantmentDetailFor(const FCataclysmItem& Item, const TArray<FName>& Offered)
{
	if (!CataclysmForgeLayoutImprint::OffersAnImprint(Item))
	{
		return FString();
	}
	if (Offered.IsEmpty())
	{
		// SAID, so a player who has learned nothing is not left to find out why no list is offered (#2919).
		return TEXT("No enchantment you have learned fits that piece. Dismantling a piece teaches the enchantments on it.");
	}
	return Offered.Num() == 1
		? FString(TEXT("You have learned 1 enchantment that fits that piece."))
		: FString::Printf(TEXT("You have learned %d enchantments that fit that piece."), Offered.Num());
}

FString UCataclysmForgeLayout::ChosenEnchantmentPreview(FName Picked, const UDataTable* PositiveTable,
														const UDataTable* NegativeTable)
{
	FString Text = UCataclysmForge::EnchantmentTextOf(Picked, PositiveTable);
	Text.RemoveFromEnd(TEXT("."));
	const FName SetsOwn = UCataclysmDropRoll::SetDrawbackFor(Picked, PositiveTable, NegativeTable);
	return FString::Printf(TEXT("Imprint: %s. Drawback: %s"), *Text,
						   SetsOwn.IsNone() ? TEXT("drawn at random")
											: *UCataclysmForge::EnchantmentTextOf(SetsOwn, NegativeTable));
}

/** The Enchanter's list's button names and words. A NAMED NAMESPACE, for the unity build. */
namespace CataclysmEnchantmentList
{
	const TCHAR* const ChoicePrefix = TEXT("ImprintPick_");
	const TCHAR* const FilterPrefix = TEXT("ImprintFilter_");

	constexpr ECataclysmEnchantmentFilter EveryFilter[] = {
		ECataclysmEnchantmentFilter::All, ECataclysmEnchantmentFilter::General, ECataclysmEnchantmentFilter::Skill,
		ECataclysmEnchantmentFilter::Aura, ECataclysmEnchantmentFilter::Set};

	/**
	 * What a row's tags add to the search beside their words: "Stat.Defense.Block" gives "defense block". A gear slot and a
	 * weapon add nothing: "weapon" would find every skill's enchantment, and the note names a skill's weapon.
	 */
	FString TagSearchWords(const FString& Tags)
	{
		TArray<FString> Each;
		Tags.ParseIntoArray(Each, TEXT(","), /*InCullEmpty=*/true);
		FString Out;
		for (FString& Tag : Each)
		{
			Tag.TrimStartAndEndInline();
			FString Family;
			FString Rest;
			if (Tag.StartsWith(TEXT("Item.")) || !Tag.Split(TEXT("."), &Family, &Rest))
			{
				continue;
			}
			Out += TEXT(" ") + Rest.Replace(TEXT("."), TEXT(" "));
		}
		return Out;
	}
}

TArray<FCataclysmEnchantmentChoice> UCataclysmForgeLayout::EnchantmentChoicesFor(const TArray<FName>& Offered,
																				 const UDataTable* PositiveTable)
{
	TArray<FCataclysmEnchantmentChoice> Out;
	for (const FName Positive : Offered)
	{
		const FCataclysmEnchantmentRow* Row = PositiveTable != nullptr
			? PositiveTable->FindRow<FCataclysmEnchantmentRow>(Positive, TEXT("UCataclysmForgeLayout::EnchantmentChoicesFor"),
															   /*bWarnIfMissing=*/false)
			: nullptr;
		if (Row == nullptr)
		{
			continue;
		}
		FCataclysmEnchantmentChoice& Choice = Out.AddDefaulted_GetRef();
		Choice.Positive = Positive;
		Choice.Text = Row->Effect;
		FString WeaponTag;
		FString DamageType;
		const ECataclysmEnchantmentScope Scope = UCataclysmDropRoll::EnchantmentScopeOf(*Row, WeaponTag, DamageType);
		if (UCataclysmDropRoll::EnchantmentSetId(*Row) > 0)
		{
			Choice.Kind = ECataclysmEnchantmentFilter::Set;
			Choice.Note = TEXT("Set");
		}
		else if (Scope == ECataclysmEnchantmentScope::Skill)
		{
			Choice.Kind = ECataclysmEnchantmentFilter::Skill;
			Choice.Note = DamageType + TEXT(" ")
				+ WeaponTag.Replace(TEXT("Item.Weapon."), TEXT("")).Replace(TEXT("2H"), TEXT("2H "));
		}
		else if (Scope == ECataclysmEnchantmentScope::Aura)
		{
			Choice.Kind = ECataclysmEnchantmentFilter::Aura;
			Choice.Note = DamageType + TEXT(" aura");
		}
		Choice.SearchWords = (Choice.Text + TEXT(" ") + Choice.Note + TEXT(" ")
							  + FString::Join(FCataclysmTagWords::WordsFor(Row->Tags), TEXT(" "))
							  + CataclysmEnchantmentList::TagSearchWords(Row->Tags))
								 .ToLower();
	}
	Out.StableSort([](const FCataclysmEnchantmentChoice& A, const FCataclysmEnchantmentChoice& B)
				   { return A.Text.Compare(B.Text, ESearchCase::IgnoreCase) < 0; });
	return Out;
}

TArray<FCataclysmEnchantmentChoice> UCataclysmForgeLayout::EnchantmentChoicesMatching(
	const TArray<FCataclysmEnchantmentChoice>& Choices, ECataclysmEnchantmentFilter Filter, const FString& Search)
{
	TArray<FString> Words;
	Search.ToLower().ParseIntoArrayWS(Words);
	return Choices.FilterByPredicate(
		[Filter, &Words](const FCataclysmEnchantmentChoice& Each)
		{
			return (Filter == ECataclysmEnchantmentFilter::All || Each.Kind == Filter)
				&& !Words.ContainsByPredicate([&Each](const FString& Word)
											  { return !Each.SearchWords.Contains(Word, ESearchCase::CaseSensitive); });
		});
}

TArray<ECataclysmEnchantmentFilter> UCataclysmForgeLayout::EnchantmentFiltersFor(
	const TArray<FCataclysmEnchantmentChoice>& Choices)
{
	TArray<ECataclysmEnchantmentFilter> Out;
	for (const ECataclysmEnchantmentFilter Each : CataclysmEnchantmentList::EveryFilter)
	{
		if (Each == ECataclysmEnchantmentFilter::All
			|| Choices.ContainsByPredicate([Each](const FCataclysmEnchantmentChoice& Choice) { return Choice.Kind == Each; }))
		{
			Out.Add(Each);
		}
	}
	// ALL AND ONE KIND SHOW THE SAME ROWS, so there is nothing to filter.
	if (Out.Num() <= 2)
	{
		Out.Reset();
	}
	return Out;
}

FString UCataclysmForgeLayout::EnchantmentFilterName(ECataclysmEnchantmentFilter Filter)
{
	switch (Filter)
	{
	case ECataclysmEnchantmentFilter::General:
		return TEXT("General");
	case ECataclysmEnchantmentFilter::Skill:
		return TEXT("One skill");
	case ECataclysmEnchantmentFilter::Aura:
		return TEXT("Auras");
	case ECataclysmEnchantmentFilter::Set:
		return TEXT("Sets");
	case ECataclysmEnchantmentFilter::All:
	default:
		return TEXT("All");
	}
}

FName UCataclysmForgeLayout::EnchantmentFilterButtonNameFor(ECataclysmEnchantmentFilter Filter)
{
	return FName(CataclysmEnchantmentList::FilterPrefix + EnchantmentFilterName(Filter).Replace(TEXT(" "), TEXT("")));
}

bool UCataclysmForgeLayout::EnchantmentFilterForButton(FName ButtonName, ECataclysmEnchantmentFilter& OutFilter)
{
	for (const ECataclysmEnchantmentFilter Each : CataclysmEnchantmentList::EveryFilter)
	{
		if (ButtonName == EnchantmentFilterButtonNameFor(Each))
		{
			OutFilter = Each;
			return true;
		}
	}
	return false;
}

FString UCataclysmForgeLayout::EnchantmentListTitle(const FString& CardName)
{
	return TEXT("Imprint on ") + CardName;
}

FString UCataclysmForgeLayout::EnchantmentListNote(int32 Matching, int32 Of)
{
	return Matching == Of ? FString::Printf(TEXT("%d learned enchantments fit"), Of)
						  : FString::Printf(TEXT("%d of %d learned enchantments"), Matching, Of);
}

FString UCataclysmForgeLayout::EnchantmentSearchHint()
{
	return TEXT("Search: block, bleed, Demonic Sword");
}

FString UCataclysmForgeLayout::EnchantmentListNothingText()
{
	return TEXT("Nothing you have learned matches. Type fewer words, or choose All.");
}

FName UCataclysmForgeLayout::EnchantmentChoiceButtonNameFor(FName Positive)
{
	return FName(CataclysmEnchantmentList::ChoicePrefix + Positive.ToString());
}

bool UCataclysmForgeLayout::EnchantmentChoiceForButton(FName ButtonName, FName& OutPositive)
{
	const FString Name = ButtonName.ToString();
	const FString Prefix = CataclysmEnchantmentList::ChoicePrefix;
	if (!Name.StartsWith(Prefix, ESearchCase::CaseSensitive) || Name.Len() == Prefix.Len())
	{
		return false;
	}
	OutPositive = FName(Name.RightChop(Prefix.Len()));
	return true;
}

FName UCataclysmForgeLayout::EnchantmentShowMoreButtonName()
{
	return FName(TEXT("ImprintShowMore"));
}

FString UCataclysmForgeLayout::EnchantmentShowMoreText(int32 Left)
{
	return FString::Printf(TEXT("Show more (%d left)"), Left);
}

bool UCataclysmForgeLayout::EnchantmentActionForButton(FName ButtonName,
													   const TArray<FCataclysmForgeEnchantmentAction>& Shown,
													   FCataclysmForgeEnchantmentAction& OutAction)
{
	for (const FCataclysmForgeEnchantmentAction& Action : Shown)
	{
		if (Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

TArray<FCataclysmForgeGemCombineAction> UCataclysmForgeLayout::GemCombineActionsFor(
	const UCataclysmInventoryComponent* Inventory)
{
	TArray<FCataclysmForgeGemCombineAction> Out;
	if (Inventory == nullptr)
	{
		return Out;
	}
	// THE GEMS TAB, in its order (by gem, then rarity), since #2849; `Cell` is the stack's place in it.
	const TArray<FCataclysmCarriedSlot>& Slots = Inventory->GetGemStacks();
	for (int32 Cell = 0; Cell < Slots.Num(); ++Cell)
	{
		const FCataclysmCarriedSlot& Carried = Slots[Cell];
		if (Carried.Gem.IsNone() || Carried.Quantity <= 0 || Carried.GemRarity == ECataclysmRarity::Cataclysmic)
		{
			continue;
		}
		const ECataclysmRarity Next = static_cast<ECataclysmRarity>(static_cast<uint8>(Carried.GemRarity) + 1);
		const FString Name = UCataclysmGems::NameOf(Carried.Gem);
		FCataclysmForgeGemCombineAction& Action = Out.AddDefaulted_GetRef();
		Action.Gem = Carried.Gem;
		Action.Rarity = Carried.GemRarity;
		Action.ButtonName = FName(*FString::Printf(TEXT("CombineGem_Cell_%d"), Cell));
		Action.Label = FString::Printf(TEXT("2 x %s (%s) into one %s"), *Name, *UCataclysmGems::RarityName(Carried.GemRarity),
									   *UCataclysmGems::RarityName(Next));
	}
	return Out;
}

bool UCataclysmForgeLayout::GemCombineActionForButton(FName ButtonName,
													  const TArray<FCataclysmForgeGemCombineAction>& Shown,
													  FCataclysmForgeGemCombineAction& OutAction)
{
	for (const FCataclysmForgeGemCombineAction& Action : Shown)
	{
		if (Action.ButtonName == ButtonName)
		{
			OutAction = Action;
			return true;
		}
	}
	return false;
}

// ---- Crafting screen slice 2a: the item list's headings and the item card's sections.

FString UCataclysmForgeLayout::PieceHeading(bool bWorn)
{
	return bWorn ? TEXT("WORN") : TEXT("CARRIED");
}

FCataclysmCraftCard UCataclysmForgeLayout::CardFor(const FCataclysmItem& Item, int32 MaxSockets,
												   const UDataTable* PositiveTable, const UDataTable* NegativeTable)
{
	using namespace CataclysmCraftPieces;
	FCataclysmCraftCard Card;
	Card.Name = FString::Printf(TEXT("%s +%d"),
								*UCataclysmForge::NameOf(Item, UCataclysmItemModifiers::LoadBaseTable(),
														 UCataclysmDropRoll::LoadAffixTable()),
								Item.GearLevel);
	const ECataclysmRarity Rarity = RarityOf(Item);
	Card.NameColour = UCataclysmDropSpawner::ColourFor(UCataclysmDropRoll::LoadGearRarityTable(), Rarity);

	// THE GREY LINE UNDER THE NAME, the mocks' `.sub`: rarity, slot, residue, sockets.
	TArray<FString> Sub;
	Sub.Add(UCataclysmGems::RarityName(Rarity));
	// EXALTED BESIDE THE RARITY (empire tree slices 6 and 7): every affix below reads 50% above its maximum.
	if (Item.bExalted)
	{
		Sub.Add(TEXT("Exalted"));
	}
	const FString Slot = BaseSlotOf(Item);
	if (!Slot.IsEmpty())
	{
		Sub.Add(Slot);
	}
	Sub.Add(FString::Printf(TEXT("residue %d"), FMath::RoundToInt(Item.Residue)));
	if (MaxSockets > 0)
	{
		Sub.Add(FString::Printf(TEXT("sockets %d of %d"), Item.Sockets.Num(), MaxSockets));
	}
	Card.Sub = FString::Join(Sub, TEXT(", "));

	// AFFIXES: the tool tip's line at the left, its tier and roll at the right, as the mocks' "tier 3, roll 72%".
	const FString AffixWords = UCataclysmItemTooltip::AffixHeading(Item);
	if (!AffixWords.IsEmpty() || !Item.Affixes.IsEmpty())
	{
		Card.Lines.Add(Heading(AffixWords.IsEmpty() ? FString(TEXT("Affixes")) : AffixWords));
	}
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	// THE FOUR, THEN THE ROUGH DRAFT AFFIX UNDER A HEADING OF ITS OWN (empire tree slices 6 and 7). On an Exalted piece
	// the roll does not set the value, so the note says "Exalted" where it would say the roll.
	TArray<const FCataclysmRolledAffix*> Shown;
	for (const FCataclysmRolledAffix& Rolled : Item.Affixes)
	{
		Shown.Add(&Rolled);
	}
	if (Item.HasRoughDraftAffix())
	{
		Shown.Add(&Item.RoughDraftAffix);
	}
	for (const FCataclysmRolledAffix* Each : Shown)
	{
		const FCataclysmRolledAffix& Rolled = *Each;
		if (Each == &Item.RoughDraftAffix)
		{
			Card.Lines.Add(Heading(UCataclysmItemTooltip::RoughDraftHeading()));
		}
		const FString Words = AffixWordsOf(Rolled, Item, BaseTable, AffixTable);
		Card.Lines.Add(Line(Words, Item.bExalted
									   ? FString::Printf(TEXT("tier %d, Exalted"), Rolled.Tier)
									   : FString::Printf(TEXT("tier %d, roll %d%%"), Rolled.Tier,
														 UCataclysmForge::RollPercent(Rolled.Roll))));
		// ONE OF THE FOUR IS PRESSABLE ON THE FORGE TAB (the owner, 2026-12-18); the Rough Draft affix is not, as no craft
		// changes it.
		if (Each != &Item.RoughDraftAffix)
		{
			Card.Lines.Last().AffixIndex = static_cast<int32>(Each - Item.Affixes.GetData());
		}
	}

	// ENCHANTMENTS: the benefit at the left, the drawback at the right, each in its own colour.
	const FString EnchantmentWords = UCataclysmItemTooltip::EnchantmentHeading(Item);
	if (!EnchantmentWords.IsEmpty())
	{
		Card.Lines.Add(Heading(EnchantmentWords));
	}
	for (const FCataclysmRolledEnchantment& Pair : Item.Enchantments)
	{
		const TArray<FString> Halves = UCataclysmItemTooltip::EnchantmentLines(Pair, PositiveTable, NegativeTable);
		Card.Lines.Add(Line(Halves.IsEmpty() ? Pair.Positive.ToString() : Halves[0],
							Halves.Num() > 1 ? Halves[1] : FString(), ECataclysmCraftLineKind::Enchantment));
	}

	// SOCKETS: the socket's own line at the left, "filled" or "empty" at the right.
	const TArray<FString> SocketLines = UCataclysmGems::SocketLinesFor(Item);
	if (!SocketLines.IsEmpty())
	{
		Card.Lines.Add(Heading(TEXT("Sockets")));
	}
	for (int32 Index = 0; Index < SocketLines.Num(); ++Index)
	{
		const bool bEmpty = !Item.Sockets.IsValidIndex(Index) || Item.Sockets[Index].Gem.IsNone();
		FString Words = SocketLines[Index];
		if (bEmpty)
		{
			Words.RemoveFromEnd(TEXT(": empty"));
		}
		Card.Lines.Add(Line(FString::Printf(TEXT("%d. %s"), Index + 1, *Words),
							bEmpty ? FString(TEXT("empty")) : FString(TEXT("filled"))));
		// PRESSABLE ON THE JEWELER TAB (the owner, 2026-12-18), for that socket's own actions.
		Card.Lines.Last().SocketIndex = Index;
	}
	return Card;
}

// ---- The Learned tab, `5_learned.png`.

namespace CataclysmLearnedTab
{
	const TCHAR* const SlotButtonPrefix = TEXT("LearnedSlot_");
}

TArray<FString> UCataclysmForgeLayout::LearnedSlotsFor(const TArray<FCataclysmLearnedAffix>& Affixes)
{
	TArray<FString> Slots;
	for (const FCataclysmLearnedAffix& Affix : Affixes)
	{
		for (const FString& Slot : Affix.Slots)
		{
			if (!Slot.IsEmpty())
			{
				Slots.AddUnique(Slot);
			}
		}
	}
	return Slots;
}

FName UCataclysmForgeLayout::LearnedSlotButtonNameFor(const FString& Slot)
{
	return FName(FString(CataclysmLearnedTab::SlotButtonPrefix) + Slot);
}

bool UCataclysmForgeLayout::LearnedSlotForButton(FName ButtonName, FString& OutSlot)
{
	const FString Name = ButtonName.ToString();
	if (!Name.StartsWith(CataclysmLearnedTab::SlotButtonPrefix, ESearchCase::CaseSensitive))
	{
		return false;
	}
	OutSlot = Name.RightChop(FCString::Strlen(CataclysmLearnedTab::SlotButtonPrefix));
	return !OutSlot.IsEmpty();
}

FString UCataclysmForgeLayout::LearnedSlotsHeading()
{
	return TEXT("SHOW AFFIXES FOR");
}

TArray<FCataclysmCraftLine> UCataclysmForgeLayout::LearnedAffixLinesFor(const TArray<FCataclysmLearnedAffix>& Affixes,
																		 const FString& Slot)
{
	TArray<FCataclysmCraftLine> Lines;
	FCataclysmCraftLine& Heading = Lines.AddDefaulted_GetRef();
	Heading.Kind = ECataclysmCraftLineKind::Heading;
	Heading.Left = FString::Printf(TEXT("AFFIXES (KNOWN TIER OF %d)"), UCataclysmItemValues::MaxAffixTier);
	for (const FCataclysmLearnedAffix& Affix : Affixes)
	{
		if (!Affix.Slots.Contains(Slot))
		{
			continue;
		}
		FCataclysmCraftLine& Each = Lines.AddDefaulted_GetRef();
		Each.Left = Affix.Name;
		if (Affix.KnownTier > 0)
		{
			Each.Kind = ECataclysmCraftLineKind::Tier;
			Each.Tier = FMath::Min(Affix.KnownTier, UCataclysmItemValues::MaxAffixTier);
		}
		else
		{
			Each.Kind = ECataclysmCraftLineKind::Unlearned;
			Each.Right = LearnedNote();
		}
	}
	return Lines;
}

FString UCataclysmForgeLayout::LearnedNote()
{
	return TEXT("dismantle a piece that has it");
}

FString UCataclysmForgeLayout::LearnedFooter()
{
	return TEXT("What you learn is kept for this lethality mode. A Solo Self-Found character keeps its own.");
}

TArray<FCataclysmLearnedEnchantment> UCataclysmForgeLayout::LearnedEnchantmentsOn(
	const TArray<FCataclysmLearnedEnchantment>& All, const FString& Slot)
{
	TArray<FCataclysmLearnedEnchantment> Out;
	for (const FCataclysmLearnedEnchantment& Each : All)
	{
		// THE DROP'S OWN RULE, asked of the row's tags, which are all it reads: never a copy of it here, or the tab lists
		// what can never roll on the slot, as it listed skill rows under Chest until 2026-12-17.
		FCataclysmEnchantmentRow Row;
		Row.Tags = Each.Tags;
		if (UCataclysmDropRoll::EnchantmentCanBeOnSlot(Row, Slot))
		{
			Out.Add(Each);
		}
	}
	return Out;
}

FString UCataclysmForgeLayout::LearnedEnchantmentsHeading(int32 Learned, int32 Of)
{
	return FString::Printf(TEXT("ENCHANTMENTS LEARNED (%d OF %d)"), Learned, Of);
}

FString UCataclysmForgeLayout::UnlearnedEnchantmentsLine(int32 Count)
{
	return FString::Printf(TEXT("%d not learned: dismantle a piece that has one"), Count);
}

namespace CataclysmForgeRowCost
{
	/** A crafting material's name as the screens write it, and its row's name for a row the table does not hold. */
	FString MaterialNameFor(FName Material)
	{
		const FString Name = UCataclysmDropRoll::MaterialNameOf(UCataclysmDropRoll::LoadCraftingMaterialTable(), Material);
		return Name.IsEmpty() ? Material.ToString() : Name;
	}
}

FString UCataclysmForgeLayout::RowMaterialText(const FCataclysmForgeRowCost& Cost)
{
	if (!Cost.bCosted)
	{
		return FString();
	}
	if (!Cost.MaterialWords.IsEmpty())
	{
		return FString::Printf(TEXT("%s (%d)"), *Cost.MaterialWords, Cost.MaterialHeld);
	}
	const auto Line = [](FName Material, int32 Count, int32 Held)
	{
		const FString Name = CataclysmForgeRowCost::MaterialNameFor(Material);
		return Count > 1 ? FString::Printf(TEXT("%d x %s (%d)"), Count, *Name, Held)
						 : FString::Printf(TEXT("%s (%d)"), *Name, Held);
	};
	if (Cost.Material.IsNone())
	{
		return FString();
	}
	const FString First = Line(Cost.Material, Cost.MaterialCount, Cost.MaterialHeld);
	return Cost.SecondMaterial.IsNone()
		? First
		: First + TEXT("\n") + Line(Cost.SecondMaterial, Cost.SecondCount, Cost.SecondHeld);
}

FString UCataclysmForgeLayout::RowGoldText(const FCataclysmForgeRowCost& Cost)
{
	return !Cost.bCosted ? FString() : !Cost.GoldWords.IsEmpty() ? Cost.GoldWords : FText::AsNumber(Cost.Gold).ToString();
}

FString UCataclysmForgeLayout::RowDaysText(const FCataclysmForgeRowCost& Cost)
{
	return !Cost.bCosted ? FString() : !Cost.DaysWords.IsEmpty() ? Cost.DaysWords : FString::FromInt(Cost.Days);
}

// ---- The foot's preview, and the Dismantle tab's view. The forge's mock comparison, 2026-12-18.

FString UCataclysmForgeLayout::CostWords(const FCataclysmForgeRowCost& Cost)
{
	TArray<FString> Parts;
	if (!Cost.Material.IsNone() && Cost.MaterialCount > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d %s"), Cost.MaterialCount, *CataclysmForgeRowCost::MaterialNameFor(Cost.Material)));
	}
	if (!Cost.SecondMaterial.IsNone() && Cost.SecondCount > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d %s"), Cost.SecondCount,
								  *CataclysmForgeRowCost::MaterialNameFor(Cost.SecondMaterial)));
	}
	if (Cost.Gold > 0)
	{
		Parts.Add(ACataclysmDroppedItem::GoldName(Cost.Gold));
	}
	if (Parts.IsEmpty() && Cost.Days <= 0)
	{
		return TEXT("nothing; no days pass");
	}
	Parts.Add(Cost.Days > 0 ? FString::Printf(TEXT("%d day%s"), Cost.Days, Cost.Days == 1 ? TEXT("") : TEXT("s"))
							: FString(TEXT("no days pass")));
	return FString::Join(Parts, TEXT(", "));
}

TArray<FCataclysmForgePreviewRow> UCataclysmForgeLayout::CraftPreviewFor(const FString& Label,
																		 const FCataclysmForgeRowCost& Cost)
{
	TArray<FCataclysmForgePreviewRow> Out;
	FString Key;
	FString Value;
	if (Label.Split(TEXT(": "), &Key, &Value))
	{
		Out.Add({Key, Value});
	}
	else
	{
		Out.Add({TEXT("Craft"), Label});
	}
	if (Cost.bResidue)
	{
		Out.Add({TEXT("Residue"), FString::Printf(TEXT("%d to %d"), FMath::RoundToInt(Cost.ResidueBefore),
												  FMath::RoundToInt(Cost.ResidueAfter))});
	}
	Out.Add({TEXT("Cost"), CostWords(Cost)});
	return Out;
}

FString UCataclysmForgeLayout::DismantleChanceWords(float Expected)
{
	// AS `UCataclysmForge::DrawWholeAndFraction` PAYS IT: the whole part always, and one more with the fraction's chance.
	// A fraction within a ten-thousandth of a whole is read as that whole, so 2.0 held as 1.9999999 reads "2".
	const float Clamped = FMath::Max(0.0f, Expected);
	int32 Whole = FMath::FloorToInt(Clamped);
	float Fraction = Clamped - static_cast<float>(Whole);
	if (Fraction > 1.0f - KINDA_SMALL_NUMBER)
	{
		++Whole;
		Fraction = 0.0f;
	}
	int32 Percent = Fraction < KINDA_SMALL_NUMBER ? 0 : FMath::Clamp(FMath::RoundToInt(Fraction * 100.0f), 1, 99);
	if (Whole == 0 && Percent == 0)
	{
		return TEXT("none");
	}
	if (Whole == 0)
	{
		return FString::Printf(TEXT("%d%% chance of 1"), Percent);
	}
	return Percent == 0 ? FString::FromInt(Whole)
						: FString::Printf(TEXT("%d, and %d%% chance of 1 more"), Whole, Percent);
}

FString UCataclysmForgeLayout::DismantleGemsWords(const TArray<TPair<FName, ECataclysmRarity>>& Gems)
{
	if (Gems.IsEmpty())
	{
		return TEXT("none socketed");
	}
	TArray<FString> Each;
	for (const TPair<FName, ECataclysmRarity>& Gem : Gems)
	{
		Each.Add(FString::Printf(TEXT("%s (%s)"), *UCataclysmGems::NameOf(Gem.Key), *UCataclysmGems::RarityName(Gem.Value)));
	}
	return FString::Join(Each, TEXT(", "));
}

FString UCataclysmForgeLayout::DismantleStonesWords(const TArray<FName>& RefundStones)
{
	if (RefundStones.IsEmpty())
	{
		return TEXT("none (never raised)");
	}
	// BY LEVEL, LOWEST FIRST: each stone's level from its row key, `Material_Upgrade_Stone_<level>`.
	TMap<int32, int32> CountByLevel;
	for (const FName& Stone : RefundStones)
	{
		FString Text = Stone.ToString();
		const int32 Level = Text.RemoveFromStart(TEXT("Material_Upgrade_Stone_")) ? FCString::Atoi(*Text) : 0;
		++CountByLevel.FindOrAdd(Level);
	}
	CountByLevel.KeySort(TLess<int32>());
	TArray<FString> Each;
	for (const TPair<int32, int32>& Pair : CountByLevel)
	{
		Each.Add(FString::Printf(TEXT("%d x +%d"), Pair.Value, Pair.Key));
	}
	return FString::Printf(TEXT("%s stone%s"), *FString::Join(Each, TEXT(", ")), RefundStones.Num() == 1 ? TEXT("") : TEXT("s"));
}

FString UCataclysmForgeLayout::DismantleTeachesWords(int32 KnownTier, int32 TaughtTier)
{
	if (KnownTier < 1)
	{
		return FString::Printf(TEXT("new: tier %d"), TaughtTier);
	}
	return TaughtTier > KnownTier ? FString::Printf(TEXT("known tier %d to %d"), KnownTier, TaughtTier)
								  : FString::Printf(TEXT("known tier %d"), KnownTier);
}

FString UCataclysmForgeLayout::DismantleEnchantmentWords(bool bKnown, bool bWaitsForItsLook)
{
	if (bWaitsForItsLook)
	{
		return FString(TEXT("not in the game yet"));
	}
	return bKnown ? FString(TEXT("known")) : FString(TEXT("new"));
}

TArray<FCataclysmCraftLine> UCataclysmForgeLayout::DismantleLinesFor(const FCataclysmItem& Item, const FString& CardName,
																	 const FCataclysmForgeDismantle& Plan,
																	 const TMap<FName, int32>& Learned,
																	 const TArray<FName>& LearnedEnchantments,
																	 const UDataTable* PositiveTable,
																	 const UDataTable* NegativeTable)
{
	using namespace CataclysmCraftPieces;
	TArray<FCataclysmCraftLine> Lines;
	Lines.Add(Heading(TEXT("Dismantle ") + CardName));
	Lines.Add(Line(TEXT("Gems returned"), DismantleGemsWords(Plan.Gems)));
	Lines.Add(Line(TEXT("Stones refunded"), DismantleStonesWords(Plan.RefundStones)));
	Lines.Add(Line(TEXT("Schematic Fragments"), DismantleChanceWords(Plan.FragmentsExpected)));
	Lines.Add(Line(TEXT("Upgrade stone"), DismantleChanceWords(Plan.StonesExpected)));
	// DUST ONLY FOR A PIECE WITH SOCKETS: it is 0.02 a socket, so a piece with none gives none.
	if (Item.Sockets.Num() > 0)
	{
		Lines.Add(Line(TEXT("Dismantling Dust"), DismantleChanceWords(Plan.DustExpected)));
	}

	Lines.Add(Heading(TEXT("It teaches")));
	const int32 Before = Lines.Num();
	// EVERY AFFIX THAT COUNTS, in the card's order, taught as `UCataclysmForge::TaughtByDismantling` teaches: an affix row
	// met twice is taught from the tier the first left it at.
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
	TMap<FName, int32> Now = Learned;
	for (const FCataclysmRolledAffix& Rolled : Item.AffixesThatCount())
	{
		if (Rolled.Affix.IsNone())
		{
			continue;
		}
		const int32 Known = UCataclysmForge::KnownTierIn(Now, Rolled.Affix);
		const int32 Taught = UCataclysmForge::TierTaughtByDismantling(Known, Rolled.Tier);
		if (Taught > Known)
		{
			Now.Add(Rolled.Affix, Taught);
		}
		Lines.Add(Line(AffixWordsOf(Rolled, Item, BaseTable, AffixTable), DismantleTeachesWords(Known, Taught)));
	}
	// AND EVERY ENCHANTMENT, by its benefit as the card reads it.
	for (const FCataclysmRolledEnchantment& Pair : Item.Enchantments)
	{
		const TArray<FString> Halves = UCataclysmItemTooltip::EnchantmentLines(Pair, PositiveTable, NegativeTable);
		const FString Benefit = Halves.IsEmpty() ? Pair.Positive.ToString() : Halves[0];
		const FCataclysmEnchantmentRow* Row = PositiveTable
			? PositiveTable->FindRow<FCataclysmEnchantmentRow>(Pair.Positive, TEXT("UCataclysmForgeLayout::DismantleLinesFor"),
															   /*bWarnIfRowMissing=*/false)
			: nullptr;
		Lines.Add(Line(TEXT("Enchantment ") + Benefit,
					   DismantleEnchantmentWords(LearnedEnchantments.Contains(Pair.Positive),
												 Row != nullptr && Row->WaitsForItsLook)));
	}
	if (Lines.Num() == Before)
	{
		Lines.Add(Line(TEXT("Nothing: the piece has no affix or enchantment"), FString()));
	}
	return Lines;
}

TArray<FCataclysmForgePreviewRow> UCataclysmForgeLayout::DismantlePreviewFor(const FString& CardName)
{
	return {{TEXT("Dismantle"), FString::Printf(TEXT("%s is destroyed"), *CardName)},
			{TEXT("Cost"), TEXT("nothing; no days pass")}};
}

FString UCataclysmForgeLayout::DismantleConfirmText(bool bWaiting)
{
	return bWaiting ? TEXT("Press again to dismantle") : TEXT("Dismantle");
}

uint8 UCataclysmForgeLayout::AllRaritiesTicked()
{
	uint8 All = 0;
	for (int32 Index = 0; Index < FCataclysmForgeDismantleBatch::Rarities; ++Index)
	{
		All |= FCataclysmForgeDismantleBatch::BitOf(static_cast<ECataclysmRarity>(Index));
	}
	return All;
}

bool UCataclysmForgeLayout::IsRarityTickedIn(uint8 Ticked, ECataclysmRarity Rarity)
{
	return (Ticked & FCataclysmForgeDismantleBatch::BitOf(Rarity)) != 0;
}

bool UCataclysmForgeLayout::AreAllRaritiesTickedIn(uint8 Ticked)
{
	return (Ticked & AllRaritiesTicked()) == AllRaritiesTicked();
}

uint8 UCataclysmForgeLayout::WithRarityTicked(uint8 Ticked, ECataclysmRarity Rarity, bool bTicked)
{
	const uint8 Bit = FCataclysmForgeDismantleBatch::BitOf(Rarity);
	return bTicked ? static_cast<uint8>(Ticked | Bit) : static_cast<uint8>(Ticked & ~Bit);
}

uint8 UCataclysmForgeLayout::WithAllRaritiesTicked(bool bTicked)
{
	return bTicked ? AllRaritiesTicked() : static_cast<uint8>(0);
}

FString UCataclysmForgeLayout::AllRaritiesLabel()
{
	return TEXT("All rarities");
}

FString UCataclysmForgeLayout::RarityLabel(ECataclysmRarity Rarity)
{
	return UCataclysmGems::RarityName(Rarity);
}

FName UCataclysmForgeLayout::DismantleCheckedButtonName()
{
	return FName(TEXT("DismantleChecked"));
}

FString UCataclysmForgeLayout::DismantleCheckedButtonText(int32 Count)
{
	return FString::Printf(TEXT("Dismantle checked rarities (%d)"), Count);
}

FString UCataclysmForgeLayout::DismantleCheckedRefusal(const FString& RulesRefusal, uint8 Ticked, int32 Count)
{
	if (!RulesRefusal.IsEmpty())
	{
		return RulesRefusal;
	}
	if ((Ticked & AllRaritiesTicked()) == 0)
	{
		return TEXT("Tick a rarity to dismantle every carried piece of it.");
	}
	return Count > 0 ? FString() : FString(TEXT("No carried piece of a ticked rarity can be dismantled."));
}

FString UCataclysmForgeLayout::DismantleCheckedRarityWords(const FCataclysmForgeDismantleBatch& Batch)
{
	TArray<FString> Each;
	for (int32 Index = FCataclysmForgeDismantleBatch::Rarities - 1; Index >= 0; --Index)
	{
		if (Batch.CountByRarity[Index] > 0)
		{
			Each.Add(FString::Printf(TEXT("%d %s"), Batch.CountByRarity[Index],
									 *RarityLabel(static_cast<ECataclysmRarity>(Index))));
		}
	}
	return FString::Join(Each, TEXT(", "));
}

FString UCataclysmForgeLayout::DismantleCheckedYieldWords(const FCataclysmForgeDismantleBatch& Batch)
{
	return FString::Printf(TEXT("%d gem%s returned, %d stone%s refunded, about %.2f Schematic Fragments, about %.2f upgrade "
								"stones, about %.2f Dismantling Dust"),
						   Batch.Gems, Batch.Gems == 1 ? TEXT("") : TEXT("s"), Batch.RefundStones,
						   Batch.RefundStones == 1 ? TEXT("") : TEXT("s"), Batch.FragmentsExpected, Batch.StonesExpected,
						   Batch.DustExpected);
}

FString UCataclysmForgeLayout::DismantleCheckedTeachWords(const FCataclysmForgeDismantleBatch& Batch)
{
	return FString::Printf(TEXT("raises %d affix%s (%d of them new) and teaches %d enchantment%s"), Batch.AffixesRaised,
						   Batch.AffixesRaised == 1 ? TEXT("") : TEXT("es"), Batch.AffixesNew, Batch.EnchantmentsTaught,
						   Batch.EnchantmentsTaught == 1 ? TEXT("") : TEXT("s"));
}

TArray<FCataclysmForgePreviewRow> UCataclysmForgeLayout::DismantleCheckedPreviewFor(const FCataclysmForgeDismantleBatch& Batch)
{
	const FString Pieces = FString::Printf(TEXT("%d piece%s in all"), Batch.Num(), Batch.Num() == 1 ? TEXT("") : TEXT("s"));
	return {{TEXT("Dismantle"), FString::Printf(TEXT("%s; %s"), *DismantleCheckedRarityWords(Batch), *Pieces)},
			{TEXT("Gives"), DismantleCheckedYieldWords(Batch)},
			{TEXT("Teaches"), DismantleCheckedTeachWords(Batch)}};
}

FString UCataclysmForgeLayout::DismantleCheckedConfirmText(int32 Count)
{
	return FString::Printf(TEXT("Dismantle %d piece%s"), Count, Count == 1 ? TEXT("") : TEXT("s"));
}

FString UCataclysmForgeLayout::DismantleCheckedDoneText(int32 Dismantled, int32 Asked, const FCataclysmForgeDismantle& Gave,
														 const FString& Stopped)
{
	FString Out;
	if (Stopped.IsEmpty())
	{
		Out = FString::Printf(TEXT("Dismantled %d piece%s."), Dismantled, Dismantled == 1 ? TEXT("") : TEXT("s"));
	}
	else
	{
		FString Why = Stopped.TrimStartAndEnd();
		if (!Why.EndsWith(TEXT(".")))
		{
			Why += TEXT(".");
		}
		Out = FString::Printf(TEXT("Dismantled %d of %d pieces, then stopped: %s"), Dismantled, Asked, *Why);
	}
	if (Dismantled > 0)
	{
		Out += FString::Printf(TEXT(" They gave %s."), *UCataclysmForge::DismantleGiven(Gave));
		const FString Taught = UCataclysmForge::TaughtText(Gave.Teaches, UCataclysmDropRoll::LoadAffixTable(),
															 Gave.TeachesEnchantments,
															 UCataclysmDropRoll::LoadPositiveEnchantmentTable());
		if (!Taught.IsEmpty())
		{
			Out += FString::Printf(TEXT(" They taught %s."), *Taught);
		}
	}
	return Out;
}
