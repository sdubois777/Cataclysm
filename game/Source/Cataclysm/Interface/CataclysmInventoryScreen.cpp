// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmInventoryScreen.h"
#include "Data/CataclysmDataRows.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
// A gem stack's name, issue #46 slice G2.
#include "Items/CataclysmGems.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmWearing.h"
#include "Engine/DataTable.h"

const TCHAR* UCataclysmInventoryScreen::PanelHex = TEXT("0A0F12");

FLinearColor UCataclysmInventoryScreen::PanelColour()
{
	FLinearColor Colour = UCataclysmCombatOverlay::ColourFromHex(PanelHex);
	Colour.A = PanelOpacity;
	return Colour;
}

FLinearColor UCataclysmInventoryScreen::InkColour()
{
	return UCataclysmCombatOverlay::ColourFromHex(InkHex);
}
const TCHAR* UCataclysmInventoryScreen::PanelEdgeHex = TEXT("4A525C");
const TCHAR* UCataclysmInventoryScreen::CellInteriorHex = TEXT("0A0F12");
const TCHAR* UCataclysmInventoryScreen::EmptyFrameHex = TEXT("3A424B");
const TCHAR* UCataclysmInventoryScreen::EmptyCellHex = TEXT("5A6470");
const TCHAR* UCataclysmInventoryScreen::InkHex = TEXT("F5F0EA");
const TCHAR* UCataclysmInventoryScreen::QuietInkHex = TEXT("979999");

namespace
{
	/**
	 * The rarity of a carried item, defaulting to the bottom rung.
	 *
	 * THE SAME FALLBACK UCataclysmDropSpawner::SpawnDropsFor USES. Not every
	 * combination of affixes and enchantments is a rarity -- nothing at all, or
	 * more than four of either, is none -- so an item assembled by hand can fail
	 * to be one of the eight. Everyday is then what it is
	 * drawn as, which is a frame the player can see rather than none.
	 */
	ECataclysmRarity RarityOfCarried(const FCataclysmItem& Item)
	{
		ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
		UCataclysmItemValues::RarityOf(Item.EnchantmentCount,
									   Item.Affixes.Num(), Rarity);
		return Rarity;
	}

	/** Whether this slot's gear is what the cell is about. */
	bool HoldsGear(const FCataclysmCarriedSlot& Slot)
	{
		// GEAR FIRST WHEN A SLOT SOMEHOW HOLDS BOTH. Nothing produces such a
		// slot -- AddItem writes only the item and AddMaterial only the stack --
		// but the struct allows it, and a cell has to draw one thing.
		return !UCataclysmInventoryComponent::SlotIsEmpty(Slot.Item);
	}
}

FVector2D UCataclysmInventoryScreen::BesidePlaceFor(int32 Index)
{
	// UNDER THE LINE THAT SAYS WHAT THEY ARE.
	constexpr float Under = UCataclysmInventoryComponent::Rows * CellPx + 34.0f;
	const int32 At = FMath::Max(0, Index);
	return FVector2D(At % BesideColumns * (BesideCellPx + 2.0f), Under + At / BesideColumns * (BesideCellPx + 2.0f));
}

bool UCataclysmInventoryScreen::LandingCornerFor(const FVector2D& InTheGrid, FIntPoint Size, FIntPoint& OutCorner)
{
	const FVector2D Cells = InTheGrid / CellPx;
	OutCorner = FIntPoint(FMath::RoundToInt32(Cells.X - Size.X / 2.0), FMath::RoundToInt32(Cells.Y - Size.Y / 2.0));
	return Cells.X >= 0.0 && Cells.Y >= 0.0 && Cells.X < UCataclysmInventoryComponent::Columns
		&& Cells.Y < UCataclysmInventoryComponent::Rows;
}

FBox2f UCataclysmInventoryScreen::LandingBoxFor(FIntPoint Corner, FIntPoint Size)
{
	const FIntPoint From(FMath::Max(0, Corner.X), FMath::Max(0, Corner.Y));
	const FIntPoint To(FMath::Min(UCataclysmInventoryComponent::Columns, Corner.X + Size.X),
					   FMath::Min(UCataclysmInventoryComponent::Rows, Corner.Y + Size.Y));
	return FBox2f(FVector2f(From) * CellPx, FVector2f(To) * CellPx);
}

FLinearColor UCataclysmInventoryScreen::LandingColourFor(bool bFits, bool bOnAnother)
{
	return !bFits ? FLinearColor(0.75f, 0.06f, 0.04f) : bOnAnother ? FLinearColor(0.80f, 0.80f, 0.80f) : FLinearColor(0.16f, 0.60f, 0.20f);
}

int32 UCataclysmInventoryScreen::LabelFontSizeFor(float SidePx)
{
	// ROUNDED TO A WHOLE POINT, because a font size is a point size and Slate
	// caches a face per size. A size that changed by a fraction as the window
	// resized would rebuild the atlas for no visible gain.
	const int32 Sized = FMath::RoundToInt(FMath::Max(0.0f, SidePx)
										  * LabelFontShareOfCell);
	return FMath::Max(SmallestLabelFontPx, Sized);
}

int32 UCataclysmInventoryScreen::QuantityFontSizeFor(float SidePx)
{
	const int32 Sized = FMath::RoundToInt(FMath::Max(0.0f, SidePx)
										  * QuantityFontShareOfCell);
	return FMath::Max(SmallestLabelFontPx, Sized);
}

FString UCataclysmInventoryScreen::LabelFor(
	const FCataclysmCarriedSlot& Slot, const UDataTable* BaseTable,
	const UDataTable* CraftingMaterialTable)
{
	if (HoldsGear(Slot))
	{
		if (!BaseTable)
		{
			return FString();
		}

		const FCataclysmItemBaseRow* Row =
			BaseTable->FindRow<FCataclysmItemBaseRow>(
				Slot.Item.Base, TEXT("UCataclysmInventoryScreen::LabelFor"),
				/*bWarnIfMissing=*/false);
		return Row ? Row->BaseName : FString();
	}

	// A GEM STACK SHOWS ITS GEM'S NAME, as a material stack shows the material's. Issue #46, slice G2.
	if (!Slot.Gem.IsNone() && !UCataclysmInventoryComponent::SlotIsEmpty(Slot))
	{
		return UCataclysmGems::NameOf(Slot.Gem);
	}

	if (!UCataclysmInventoryComponent::SlotIsEmpty(Slot))
	{
		return UCataclysmDropRoll::MaterialNameOf(CraftingMaterialTable,
												  Slot.Material);
	}

	return FString();
}

FString UCataclysmInventoryScreen::QuantityTextFor(
	const FCataclysmCarriedSlot& Slot)
{
	// A STACK OF A MATERIAL OR OF GEMS, gems since issue #46.
	if (HoldsGear(Slot) || (Slot.Material.IsNone() && Slot.Gem.IsNone()) || Slot.Quantity <= 1)
	{
		return FString();
	}

	return FString::FromInt(Slot.Quantity);
}

namespace CataclysmCellColours
{
	/** A cell's frame and its ground at the strongest place, in the hue the data gives the same rarity or tier. */
	struct FRow
	{
		const TCHAR* Frame;
		const TCHAR* Ground;
	};

	/** By `ECataclysmRarity`. The merchant's and the forge's lists can take theirs from here (`CellColoursOf`). */
	const FRow Rarities[] = {
		{TEXT("484848"), TEXT("121212")}, // Everyday
		{TEXT("757575"), TEXT("1D1D1D")}, // Quality
		{TEXT("42823A"), TEXT("151E14")}, // Superb
		{TEXT("3A5F82"), TEXT("14191E")}, // Masterful
		{TEXT("8A7C3E"), TEXT("1E1C14")}, // Legendary
		{TEXT("825A3A"), TEXT("1E1914")}, // Mythical
		{TEXT("5E3679"), TEXT("1A141E")}, // Ascendant
		{TEXT("823A3A"), TEXT("1E1414")}, // Cataclysmic
	};

	/** By a crafting material's tier, 1 to 5. */
	const FRow MaterialTiers[] = {
		{TEXT("24504A"), TEXT("0C1211")},
		{TEXT("2C615A"), TEXT("0F1615")},
		{TEXT("327068"), TEXT("111918")},
		{TEXT("377A72"), TEXT("131C1B")},
		{TEXT("5C827C"), TEXT("151D1C")},
	};

	UCataclysmInventoryScreen::FCellColours Of(const FRow& Row)
	{
		return {UCataclysmCombatOverlay::ColourFromHex(Row.Frame), UCataclysmCombatOverlay::ColourFromHex(Row.Ground)};
	}
}

UCataclysmInventoryScreen::FCellColours UCataclysmInventoryScreen::CellColoursOf(ECataclysmRarity Rarity)
{
	const int32 Row = FMath::Clamp(static_cast<int32>(Rarity), 0, static_cast<int32>(UE_ARRAY_COUNT(CataclysmCellColours::Rarities)) - 1);
	return CataclysmCellColours::Of(CataclysmCellColours::Rarities[Row]);
}

UCataclysmInventoryScreen::FCellColours UCataclysmInventoryScreen::CellColoursFor(const FCataclysmCarriedSlot& Slot,
																				  const UDataTable* CraftingMaterialTable)
{
	if (UCataclysmInventoryComponent::SlotIsEmpty(Slot))
	{
		return {UCataclysmCombatOverlay::ColourFromHex(EmptyFrameHex), FLinearColor::Transparent};
	}
	if (HoldsGear(Slot))
	{
		return CellColoursOf(RarityOfCarried(Slot.Item));
	}

	// A GEM IN ITS RARITY'S COLOUR, as gear is: "Gems have the same rarity tiers as gear". Issue #46, slice G2.
	if (!Slot.Gem.IsNone())
	{
		return CellColoursOf(Slot.GemRarity);
	}
	const int32 Tiers = UE_ARRAY_COUNT(CataclysmCellColours::MaterialTiers);
	return CataclysmCellColours::Of(CataclysmCellColours::MaterialTiers[
		FMath::Clamp(UCataclysmDropRoll::MaterialTierOf(CraftingMaterialTable, Slot.Material), 1, Tiers) - 1]);
}

float UCataclysmInventoryScreen::FrameThicknessFor(float Scale)
{
	const float Drawn = FMath::Max(Scale, 0.1f);
	return FMath::Max(1.0f, FMath::FloorToFloat(Drawn + 0.7f)) / Drawn;
}

const TCHAR* UCataclysmInventoryScreen::HelpLine =
	TEXT("Left: lift and put down      Right: wear      Lifted, beside this window: drop on the floor");

FString UCataclysmInventoryScreen::CountLineFor(const UCataclysmInventoryComponent* Inventory)
{
	const int32 Pieces = Inventory ? Inventory->NumItems() : 0;
	return FString::Printf(TEXT("%d %s, %d of %d cells used"), Pieces, Pieces == 1 ? TEXT("piece") : TEXT("pieces"),
						   Inventory ? Inventory->NumCellsUsed() : 0,
						   UCataclysmInventoryComponent::Columns * UCataclysmInventoryComponent::Rows);
}

FString UCataclysmInventoryScreen::BesideLineFor(int32 Beside)
{
	if (Beside <= 0)
	{
		return FString();
	}
	return FString::Printf(TEXT("%d %s not fit in the bag. Wear, sell or drop %s: until then you pick up no gear."), Beside,
						   Beside == 1 ? TEXT("piece does") : TEXT("pieces do"), Beside == 1 ? TEXT("it") : TEXT("them"));
}

FString UCataclysmInventoryScreen::SortLineFor(bool bSorted)
{
	return bSorted ? FString() : FString(TEXT("Sorted, the pieces would not all fit. Nothing was moved."));
}

FString UCataclysmInventoryScreen::TabNameFor(ECataclysmInventoryTab Tab, int32 KindsHeld)
{
	switch (Tab)
	{
	case ECataclysmInventoryTab::Materials:
		return FString::Printf(TEXT("Materials (%d)"), FMath::Max(0, KindsHeld));
	case ECataclysmInventoryTab::Gems:
		return FString::Printf(TEXT("Gems (%d)"), FMath::Max(0, KindsHeld));
	default:
		return TEXT("Gear");
	}
}

FLinearColor UCataclysmInventoryScreen::TabColourFor(bool bShown)
{
	return UCataclysmCombatOverlay::ColourFromHex(bShown ? InkHex : QuietInkHex);
}

TArray<FName> UCataclysmInventoryScreen::MaterialTabOrder(const UDataTable* CraftingMaterialTable)
{
	TArray<FName> Out;
	if (CraftingMaterialTable == nullptr)
	{
		return Out;
	}
	// THE TABLE'S OWN ORDER WITHIN A TIER: a stable sort by tier keeps it.
	struct FRowAt
	{
		FName Name;
		int32 Tier = 0;
	};
	TArray<FRowAt> Rows;
	for (const FName& Name : CraftingMaterialTable->GetRowNames())
	{
		const FCataclysmCraftingMaterialRow* Row = CraftingMaterialTable->FindRow<FCataclysmCraftingMaterialRow>(
			Name, TEXT("UCataclysmInventoryScreen::MaterialTabOrder"), /*bWarnIfMissing=*/false);
		Rows.Add({Name, Row != nullptr ? Row->Tier : 0});
	}
	Rows.StableSort([](const FRowAt& A, const FRowAt& B) { return A.Tier < B.Tier; });
	for (const FRowAt& Row : Rows)
	{
		Out.Add(Row.Name);
	}
	return Out;
}

FString UCataclysmInventoryScreen::MaterialTabLabelFor(FName Material, const UDataTable* CraftingMaterialTable)
{
	return UCataclysmDropRoll::MaterialNameOf(CraftingMaterialTable, Material);
}

FString UCataclysmInventoryScreen::MaterialTabCountFor(int32 Held)
{
	return FString::FromInt(FMath::Max(0, Held));
}

int32 UCataclysmInventoryScreen::GemPageCount(int32 Stacks, int32 PerPage)
{
	const int32 Each = FMath::Max(1, PerPage);
	return FMath::Max(1, (FMath::Max(0, Stacks) + Each - 1) / Each);
}

int32 UCataclysmInventoryScreen::ClampGemPage(int32 Page, int32 Pages)
{
	return FMath::Clamp(Page, 1, FMath::Max(1, Pages));
}

int32 UCataclysmInventoryScreen::GemPageStart(int32 Page, int32 PerPage)
{
	return (FMath::Max(1, Page) - 1) * FMath::Max(1, PerPage);
}

FString UCataclysmInventoryScreen::GemPageText(int32 Page, int32 Pages)
{
	return FString::Printf(TEXT("Page %d of %d"), Page, Pages);
}

int32 UCataclysmInventoryScreen::HeldSlotToDraw(
	const UCataclysmInventoryComponent* Inventory)
{
	if (!Inventory || !Inventory->IsHolding())
	{
		return INDEX_NONE;
	}

	// AN EMPTY HELD SLOT DRAWS NOTHING. A slot can be emptied under the hold --
	// a stack spent to nothing, the bag emptied or restored -- and an empty
	// frame following the mouse would claim the player is holding something.
	const int32 OnTheCursor = Inventory->HeldSlot();
	const TArray<FCataclysmCarriedSlot>& Carried = Inventory->GetSlots();
	if (!Carried.IsValidIndex(OnTheCursor)
		|| UCataclysmInventoryComponent::SlotIsEmpty(Carried[OnTheCursor]))
	{
		return INDEX_NONE;
	}

	return OnTheCursor;
}

ECataclysmCellLook UCataclysmInventoryScreen::CellLookFor(
	const UCataclysmInventoryComponent* Inventory, int32 SlotIndex)
{
	if (!Inventory || !Inventory->GetSlots().IsValidIndex(SlotIndex)
		|| UCataclysmInventoryComponent::SlotIsEmpty(
			   Inventory->GetSlots()[SlotIndex]))
	{
		return ECataclysmCellLook::Empty;
	}

	// ASKED OF THE INVENTORY AND NOT REMEMBERED BY THE SCREEN. A slot number is
	// all a hold is, and INDEX_NONE never equals a valid index, so nothing held
	// means nothing lifted without a second test.
	return SlotIndex == Inventory->HeldSlot() ? ECataclysmCellLook::Lifted
											  : ECataclysmCellLook::Full;
}

FString UCataclysmInventoryScreen::PressLineFor(ECataclysmWearResult Result, const FString& WithoutRoom)
{
	switch (Result)
	{
	case ECataclysmWearResult::Worn:
	case ECataclysmWearResult::Swapped:
	case ECataclysmWearResult::TakenOff:
	case ECataclysmWearResult::PickedUp:
	case ECataclysmWearResult::PutDown:
	case ECataclysmWearResult::Exchanged:
		return FString(); // It did what was asked, and the screen shows that.
	default:
		return UCataclysmWearing::Explain(Result, WithoutRoom);
	}
}

bool UCataclysmInventoryScreen::PressLineIsShown(const FString& Line, double PostedAt, double Now)
{
	return !Line.IsEmpty() && Now >= PostedAt && Now < PostedAt + PressLineSeconds;
}

FString UCataclysmInventoryScreen::TextShownFor(const FString& Text,
												ECataclysmCellLook Look)
{
	return Look == ECataclysmCellLook::Lifted ? FString() : Text;
}

FVector2D UCataclysmInventoryScreen::HeldItemTopLeftFor(const FVector2D& Cursor, const FVector2D& SizePx)
{
	return Cursor - SizePx / 2.0;
}
