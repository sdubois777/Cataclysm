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
const TCHAR* UCataclysmInventoryScreen::EmptyCellHex = TEXT("5A6470");
const TCHAR* UCataclysmInventoryScreen::InkHex = TEXT("F5F0EA");

namespace
{
	// NAMED `Grid...` AND NOT `Rows` AND `Columns`, WHICH IS NOT A STYLE
	// PREFERENCE. An anonymous namespace is file scope to the compiler and
	// MODULE scope to a unity build, which concatenates several .cpp files into
	// one translation unit. `Rows` is an ordinary parameter name in this module
	// -- `UCataclysmEnemyModifiers` alone takes `const TArray<FName>& Rows` nine
	// times, and `UCataclysmDropRoll::RollEnchantments` has a lambda that does
	// -- and any of those landing in the same blob as this file hides this
	// constant. Unreal builds with warnings as errors, so the module then stops
	// compiling, in a file nobody edited.
	//
	// IT HAD ALREADY STOPPED. `development` did not compile at 82f9276 for
	// exactly this collision, between this file and
	// `UCataclysmDropRoll::RollEnchantments`, which is issue #1462.
	//
	// IT IS FIXED FROM BOTH ENDS, ON PURPOSE. Pull request #1473 renamed that
	// lambda's parameter to `CandidateRows`, which removes one of the thirteen
	// declarations named `Rows` in this module; this renames what all thirteen
	// would shadow, so none of them can collide with it. Either alone unblocks
	// the build. Both together are what stops the next one.
	//
	// WHY NOBODY SAW IT SOONER, AND IT IS THE PART WORTH REMEMBERING. The build
	// log says `Using 'git status' to determine working set for adaptive
	// non-unity build`. **A file you have modified is compiled on its own**,
	// where nothing else declares the same names, so a session editing either
	// file builds green every time. The collision appears only once the tree is
	// clean and the files are merged into one translation unit. Continuous
	// integration does not compile C++ at all -- that is issue #20 -- so nothing
	// else catches it. Issue #1469 carries the guard that would.

	/** Twelve. Read from the store rather than copied, so there is one answer. */
	constexpr int32 GridColumns = UCataclysmInventoryComponent::Columns;

	/** Four. */
	constexpr int32 GridRows = UCataclysmInventoryComponent::Rows;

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

float UCataclysmInventoryScreen::CellSizeFor(float ViewportWidth,
											 float ViewportHeight)
{
	// WHAT IS LEFT FOR THE CELLS THEMSELVES once the panel's share of the
	// viewport has given up its padding, its header and the gaps between cells.
	// EVERY COLUMN THE PANEL HOLDS, not only the carried grid's twelve.
	// The panel of worn gear sits beside it and its columns come out of the
	// same width. Issue #831.
	constexpr int32 AllColumns = GridColumns + ColumnsBeside;
	const float AcrossWidth = ViewportWidth * PanelWidthShare
		- PanelPaddingPx * 2.0f - CellGapPx * (AllColumns - 1);
	const float DownHeight = ViewportHeight * PanelHeightShare
		- PanelPaddingPx * 2.0f - HeaderHeightPx - CellGapPx * (GridRows - 1);

	const float Fits = FMath::Min(AcrossWidth / AllColumns,
								  DownHeight / GridRows);

	// THE FLOOR IS A READABLE SIZE RATHER THAN A GUARD AGAINST A NEGATIVE
	// ONE. See SmallestCellPx: a frame is padding inside its cell, so a cell
	// under twice the thickest frame has no interior left for its label.
	return FMath::Clamp(Fits, SmallestCellPx, MaxCellPx);
}

float UCataclysmInventoryScreen::CellSizeForViewport(const float ViewportWidthPx, const float ViewportHeightPx,
													 const float ViewportScale)
{
	// A SCALE OF NOTHING IS TREATED AS 1.0, which is what a viewport the engine has not measured yet reports.
	const float Scale = ViewportScale > UE_KINDA_SMALL_NUMBER ? ViewportScale : 1.0f;
	return CellSizeFor(ViewportWidthPx / Scale, ViewportHeightPx / Scale);
}

int32 UCataclysmInventoryScreen::LabelFontSizeFor(float CellPx)
{
	// ROUNDED TO A WHOLE POINT, because a font size is a point size and Slate
	// caches a face per size. A size that changed by a fraction as the window
	// resized would rebuild the atlas for no visible gain.
	const int32 Sized = FMath::RoundToInt(FMath::Max(0.0f, CellPx)
										  * LabelFontShareOfCell);
	return FMath::Max(SmallestLabelFontPx, Sized);
}

int32 UCataclysmInventoryScreen::QuantityFontSizeFor(float CellPx)
{
	const int32 Sized = FMath::RoundToInt(FMath::Max(0.0f, CellPx)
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

FLinearColor UCataclysmInventoryScreen::ColourFor(
	const FCataclysmCarriedSlot& Slot, const UDataTable* GearRarityTable,
	const UDataTable* CraftingMaterialTable,
	const UDataTable* MaterialTierTable)
{
	if (UCataclysmInventoryComponent::SlotIsEmpty(Slot))
	{
		return UCataclysmCombatOverlay::ColourFromHex(EmptyCellHex);
	}

	if (HoldsGear(Slot))
	{
		return UCataclysmDropSpawner::ColourFor(GearRarityTable,
												RarityOfCarried(Slot.Item));
	}

	// A GEM IN ITS RARITY'S COLOUR, as gear is: "Gems have the same rarity tiers as gear". Issue #46, slice G2.
	if (!Slot.Gem.IsNone())
	{
		return UCataclysmDropSpawner::ColourFor(GearRarityTable, Slot.GemRarity);
	}

	return UCataclysmDropRoll::MaterialColourFor(
		MaterialTierTable,
		UCataclysmDropRoll::MaterialTierOf(CraftingMaterialTable,
										   Slot.Material));
}

int32 UCataclysmInventoryScreen::BorderThicknessFor(
	const FCataclysmCarriedSlot& Slot, const UDataTable* CraftingMaterialTable)
{
	if (UCataclysmInventoryComponent::SlotIsEmpty(Slot))
	{
		return EmptyCellBorderPx;
	}

	if (HoldsGear(Slot))
	{
		return UCataclysmDropPickup::NameBorderThicknessFor(
			RarityOfCarried(Slot.Item));
	}

	// AND ITS RARITY'S BORDER, as gear's. Issue #46, slice G2.
	if (!Slot.Gem.IsNone())
	{
		return UCataclysmDropPickup::NameBorderThicknessFor(Slot.GemRarity);
	}

	return UCataclysmDropPickup::NameBorderThicknessForMaterialTier(
		UCataclysmDropRoll::MaterialTierOf(CraftingMaterialTable,
										   Slot.Material));
}

FString UCataclysmInventoryScreen::HeaderTextFor(int32 Used, int32 Capacity,
												 const FString& HeldName,
												 const FString& Gold)
{
	// BOTH FIGURES, NOT A FRACTION OR A BAR. The number that matters when the
	// bag fills is how many slots are left, and the design makes a full bag a
	// choice about what to leave on the floor rather than a state to avoid.
	//
	// AND THE GOLD BALANCE AFTER THEM, when there is one to show. Issue #2742,
	// the owner's request of 2026-11-18.
	const FString Counted = Gold.IsEmpty()
		? FString::Printf(TEXT("Carried    %d / %d"), Used, Capacity)
		: FString::Printf(TEXT("Carried    %d / %d        %s"), Used, Capacity, *Gold);

	// NOTHING SAID WHEN NOTHING IS HELD. A line reading "holding nothing" is
	// there every time the screen is open and tells the player something they
	// already know.
	if (HeldName.IsEmpty())
	{
		return Counted;
	}

	return FString::Printf(TEXT("%s        holding %s"), *Counted, *HeldName);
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
		return FString();
	}
}

FLinearColor UCataclysmInventoryScreen::TabColourFor(bool bShown)
{
	return bShown ? InkColour() : UCataclysmCombatOverlay::ColourFromHex(EmptyCellHex);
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

int32 UCataclysmInventoryScreen::GemStacksPerPage(int32 MaterialKinds)
{
	const int32 Columns = UCataclysmInventoryComponent::Columns;
	const int32 Rows = FMath::Max(1, (FMath::Max(0, MaterialKinds) + Columns - 1) / Columns);
	return Rows * Columns;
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

FLinearColor UCataclysmInventoryScreen::FrameColourFor(
	const FLinearColor& ItemColour, ECataclysmCellLook Look)
{
	if (Look != ECataclysmCellLook::Lifted)
	{
		return ItemColour;
	}

	// THE SAME HUE, DIMMED. The frame's thickness is left alone by the caller,
	// so the rarity is still there to read in both channels, only quieter.
	FLinearColor Dimmed = ItemColour;
	Dimmed.A *= LiftedFrameOpacity;
	return Dimmed;
}

FString UCataclysmInventoryScreen::PressLineFor(ECataclysmWearResult Result)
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
		return UCataclysmWearing::Explain(Result);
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

FVector2D UCataclysmInventoryScreen::HeldItemTopLeftFor(const FVector2D& Cursor,
														 float CellPx)
{
	// HALF A CELL UP AND HALF A CELL LEFT, which puts the cursor in the middle
	// of the drawn item.
	const double HalfCell = static_cast<double>(FMath::Max(0.0f, CellPx)) * 0.5;
	return Cursor - FVector2D(HalfCell, HalfCell);
}
