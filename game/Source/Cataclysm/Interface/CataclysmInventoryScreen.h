// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmInventoryScreen.generated.h"

struct FCataclysmCarriedSlot;
class UCataclysmInventoryComponent;
class UDataTable;
enum class ECataclysmInventoryTab : uint8;
enum class ECataclysmRarity : uint8;
enum class ECataclysmWearResult : uint8;

/**
 * How one carried cell is drawn. Issue #878.
 *
 * THREE AND NOT TWO, because a held item does not leave its slot. Before this,
 * a cell was either empty or full, and the slot an item had been picked up from
 * was full -- so the grid looked exactly the same whether something was on the
 * cursor or not. `UCataclysmInventoryComponent::HeldSlot` says why the item
 * stays where it is.
 */
UENUM()
enum class ECataclysmCellLook : uint8
{
	/** Nothing in the slot. */
	Empty,

	/** Something in the slot, and it is not on the cursor. */
	Full,

	/** Something in the slot that is on the cursor: drawn as the place it was lifted from. */
	Lifted,
};

/**
 * Every judgement the carried inventory screen makes, outside the widget.
 *
 * WHY IT IS A SEPARATE CLASS FROM UCataclysmInventoryWidget, which is the same
 * reason UCataclysmCombatOverlay is separate from ACataclysmHUD. The automation
 * test command in tools/unreal_build.py passes -nullrhi, so nothing that reaches
 * the screen can be watched by a test. A widget does not move that wall; issue
 * #650 says so outright. Everything here is a static function over plain values,
 * so all of it is covered while the drawing itself stays uncovered.
 *
 * WHAT IS HERE is everything that is a judgement about the game or a measure of the screen: where the bag's grid lies, which cells a
 * held piece would take, what a slot's label says, what colour and how thick its frame is, and what the lines round the grid read.
 * Issues #731, #735, #734, #878 and, since 2026-12-31, #880: the bag is a grid and a piece is as large as its base says.
 */
UCLASS()
class CATACLYSM_API UCataclysmInventoryScreen : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	//~ Layout, in the interface's own units. THE WHOLE SCREEN IS MADE FOR 1920 BY 1080 of them and shrunk as one where there is
	//~ less room (`UCataclysmFigureArea::FitToTheScreen`), so a cell is 48 pixels at 1080 high at every interface size.

	/** One cell of the bag. A piece is as many of them wide and high as its base's row says. */
	static constexpr float CellPx = 48.0f;

	/**
	 * The panel, and where in it the bag's grid begins. The worn gear stands to the left of the grid, round the figure
	 * (`UCataclysmGearPanel::PlaceOf`). `tools/inventory_pictures.py` reads these for the panel's picture.
	 */
	static constexpr float PanelWidthPx = 1650.0f;
	static constexpr float PanelHeightPx = 778.0f;
	static constexpr float BagLeftPx = 672.0f;
	static constexpr float BagTopPx = 58.0f;

	/** By how much the panel's picture stands over the panel on every side: the bronze corners. */
	static constexpr float PanelPictureOverPx = 3.0f;

	/** The sort button, by the panel. */
	static constexpr float SortLeftPx = 1512.0f;
	static constexpr float SortTopPx = 650.0f;
	static constexpr float SortWidthPx = 120.0f;
	static constexpr float SortHeightPx = 38.0f;

	/** Clear space between a stack's cell and the next, and a panel's inner edge: other screens use the two as well. */
	static constexpr float CellGapPx = 6.0f;
	static constexpr float PanelPaddingPx = 18.0f;

	/** The materials tab and the gems tab: twelve cells across, and as wide as the bag's grid with the gap between two. */
	static constexpr int32 StackColumns = 12;
	static constexpr float StackCellPx = 74.0f;

	/** A piece that stands beside the bag is drawn in a square of this size, in rows under the grid. */
	static constexpr float BesideCellPx = 42.0f;
	static constexpr int32 BesideColumns = 18;

	/** Where the piece that stands `Index`th beside the bag is drawn, by the grid's top left corner. */
	static FVector2D BesidePlaceFor(int32 Index);

	/**
	 * The cell the top left corner of a held piece comes to when the cursor is at `InTheGrid` (by the grid's corner): the piece's
	 * middle is on the cursor, and the nearest cell is meant. False when the cursor is not over the grid.
	 */
	static bool LandingCornerFor(const FVector2D& InTheGrid, FIntPoint Size, FIntPoint& OutCorner);

	/** The part of a held piece's cells that lies in the grid, in its pixels: what is coloured while it is held. */
	static FBox2f LandingBoxFor(FIntPoint Corner, FIntPoint Size);

	/** Green when it can be put down there, white when it would change places with one piece, red when it does not fit. */
	static FLinearColor LandingColourFor(bool bFits, bool bOnAnother);

	//~ Type sizes, in points.

	/** How large a cell's words are, as a share of its shorter side, and the smallest they are drawn. */
	static constexpr float LabelFontShareOfCell = 0.13f;
	static constexpr int32 SmallestLabelFontPx = 9;

	/** The font size of a cell's words, for a cell whose shorter side is this long. */
	static int32 LabelFontSizeFor(float SidePx);

	/** The same for how many are in a stack. */
	static constexpr float QuantityFontShareOfCell = 0.16f;
	static int32 QuantityFontSizeFor(float SidePx);

	/** The tabs' names and the gold. */
	static constexpr int32 HeaderFontPx = 16;

	/** The help and the count under the bag. */
	static constexpr int32 FootFontPx = 11;

	/** The two columns of a comparison's tooltip. `FCataclysmItemTooltipPanel` uses it. */
	static constexpr int32 ComparisonFontPx = 12;

	//~ What a cell says.

	/**
	 * What a slot's cell is labelled with.
	 *
	 * FOR GEAR, THE ITEM BASE'S OWN NAME and not the whole item name. A cell is
	 * about a hundred pixels across and `Cataclysmic Greatsword of Malice` is
	 * not going into it, while `Greatsword` is exactly what an icon would say in
	 * a game that had one. The rarity that the full name opens with is already
	 * on the cell, as the frame's colour. Issue
	 * #733 is the tooltip that carries the rest.
	 *
	 * FOR A MATERIAL, THE MATERIAL'S OWN NAME, which is short for the same
	 * reason: `Corrupted Mote`, not `Tier 1 material`.
	 *
	 * @return empty for an empty slot, and empty for an item or a material the
	 *         tables do not hold, which is the same answer a drop's name gives
	 */
	static FString LabelFor(const FCataclysmCarriedSlot& Slot,
							const UDataTable* BaseTable,
							const UDataTable* CraftingMaterialTable);

	/**
	 * How many are stacked in this slot, as a player reads it.
	 *
	 * ONLY FOR A MATERIAL, AND ONLY WHEN THERE IS MORE THAN ONE. Gear does not
	 * stack, so a count on it would always say 1 and mean nothing; a single
	 * material reads the same way. This is what every game in the genre does
	 * with a stack count.
	 *
	 * @return empty when there is no number worth drawing
	 */
	static FString QuantityTextFor(const FCataclysmCarriedSlot& Slot);

	/**
	 * The two colours a slot's cell is drawn in: its frame's, and its ground's at the strongest place, the lower edge.
	 *
	 * THE HUES OF THE DROPS ON THE FLOOR, because it is the same item (the Interface Colour section of `docs/Cataclysm_GDD_v2.md`
	 * names "inventory frames" beside item names and the marker over a drop), AND FAR DULLER: a hundred of them stand side by side
	 * here. The owner, 2026-12-31, on the first drawing: "everything looks a bit too... bright and shiny/cartoony". So no ground
	 * is brighter than 30 of 255 or more saturated than 0.35, and no frame more saturated than 0.55. ONE TABLE HOLDS THEM ALL,
	 * `CataclysmCellColours` in the .cpp: a row for each rarity, and one for each tier of a crafting material.
	 */
	struct FCellColours
	{
		FLinearColor Frame;
		FLinearColor Ground;
	};

	/** The colours of what a slot holds; a slot that holds nothing has the quiet frame, and no ground. */
	static FCellColours CellColoursFor(const FCataclysmCarriedSlot& Slot, const UDataTable* CraftingMaterialTable);

	/** The same for a rarity alone, for a list of gear. */
	static FCellColours CellColoursOf(ECataclysmRarity Rarity);

	/**
	 * How thick a frame is, in the screen's own units: one line of the monitor, and two from 1440 lines on. `Scale` is what the
	 * interface is drawn at there. ONE THICKNESS FOR EVERY RARITY since 2026-12-31: the tool tip names the rarity in words.
	 */
	static float FrameThicknessFor(float Scale);

	/** What the line under the bag says: "27 pieces, 121 of 240 cells used". */
	static FString CountLineFor(const UCataclysmInventoryComponent* Inventory);

	/** And what stands there instead while pieces stand beside the bag; empty while none does. */
	static FString BesideLineFor(int32 Beside);

	/** The one line of help under the bag. */
	static const TCHAR* HelpLine;

	/** What the sort button said: nothing when it did it, and why not when the pieces do not fit in that order. */
	static FString SortLineFor(bool bSorted);

	//~ The materials tab and the gems tab. Issue #2849, the owner's ruling of 2026-11-22: "One cell per kind, no limit
	//~ (Recommended)". The gear tab's name stands first.

	/**
	 * The name of the materials tab or the gems tab with how many kinds it holds: "Materials (12)", "Gems (3)". And "Gear".
	 */
	static FString TabNameFor(ECataclysmInventoryTab Tab, int32 KindsHeld);

	/** A tab's name in ink when it is the tab shown, and in the quiet ink when it is not. */
	static FLinearColor TabColourFor(bool bShown);

	/**
	 * Every crafting material the materials tab shows, one cell each, held or not: the table's rows by tier, lowest
	 * first, and within a tier in the table's own order. Q1 of #2849: the tab "always shows all 27 materials (by
	 * tier)". Empty for no table.
	 */
	static TArray<FName> MaterialTabOrder(const UDataTable* CraftingMaterialTable);

	/** What a material's cell says: its name, whether any is held or not. */
	static FString MaterialTabLabelFor(FName Material, const UDataTable* CraftingMaterialTable);

	/** How many of a material the cell says are held, nought included: "0", "1", "34". */
	static FString MaterialTabCountFor(int32 Held);

	//~ The gems tab's pages. The coordinating session, 2026-11-22: 28 gems at 8 rarities is 224 stacks, which is
	//~ reachable in play, and a tab whose bottom rows ran off the screen would hide gems. The screen code has no scroll
	//~ box, so the tab pages: "Previous", "Page N of M", "Next".

	/** How many gem stacks one page shows: six rows, which with the pager is as high as the bag's grid. */
	static constexpr int32 GemStacksPerPage = StackColumns * 6;

	/** How many pages `Stacks` gem stacks fill at `PerPage` a page: at least 1, so an empty tab is page 1 of 1. */
	static int32 GemPageCount(int32 Stacks, int32 PerPage);

	/** `Page` held inside 1 to `Pages`: a page past the last, as when stacks are spent, shows the last. */
	static int32 ClampGemPage(int32 Page, int32 Pages);

	/** The place in the gems tab of the first stack page `Page` shows: page 1 starts at 0. */
	static int32 GemPageStart(int32 Page, int32 PerPage);

	/** "Page 2 of 6". */
	static FString GemPageText(int32 Page, int32 Pages);

	//~ What is on the cursor. Issue #878.

	/**
	 * Which carried slot is drawn under the cursor, or INDEX_NONE for none.
	 *
	 * NOTHING IS DRAWN UNLESS SOMETHING IS HELD AND THE HELD SLOT HOLDS
	 * SOMETHING. The second half is not a formality. The hold is a slot number,
	 * and a slot can be emptied without the hold being let go of: a stack of a
	 * material spent to nothing (`RemoveMaterial`), the bag emptied whole
	 * (`RemoveEverything`) or replaced (`RestoreSlots`). An empty frame
	 * following the mouse would say the player is holding a thing they are
	 * not. Wearing the held item is not one of these: since issue #878
	 * `UCataclysmWearing::WearFromCarried` lets go of it.
	 *
	 * @return the held slot when it holds something, otherwise INDEX_NONE,
	 *         including for a null inventory
	 */
	static int32 HeldSlotToDraw(const UCataclysmInventoryComponent* Inventory);

	/**
	 * How a carried cell is drawn: empty, full, or lifted onto the cursor.
	 *
	 * LIFTED APPLIES TO EXACTLY ONE CELL, the held slot, and only while it
	 * holds something. Put the item down, or let go of it by closing the
	 * screen, and the cell is full again (or empty, if it went elsewhere).
	 *
	 * @return Empty for a null inventory and for an index outside the bag, so a
	 *         caller can draw every cell without asking first
	 */
	static ECataclysmCellLook CellLookFor(
		const UCataclysmInventoryComponent* Inventory, int32 SlotIndex);

	/**
	 * How much of its frame's colour a lifted cell keeps.
	 *
	 * A JUDGEMENT, NOT A MEASUREMENT, and play should settle it. Low enough that
	 * a lifted cell cannot be mistaken for a full one at a glance; high enough
	 * that the item's rarity can still be made out,
	 * so the player can see where the item came from and where a press puts it
	 * back. Without its frame a lifted cell would look like an empty one, which
	 * it is not: the item is still in it, and a save taken now writes it there.
	 */
	static constexpr float LiftedFrameOpacity = 0.35f;

	/**
	 * What a cell's label or count shows, given what it would show when full.
	 *
	 * NOTHING ON A LIFTED CELL. The name is on the cursor now; drawing it in the
	 * grid as well is exactly what made the grid look untouched. Everything
	 * else shows what it was given.
	 */
	static FString TextShownFor(const FString& Text, ECataclysmCellLook Look);

	/**
	 * Where the top left corner of the item drawn under the cursor goes, in the same space as the cursor position given.
	 *
	 * CENTRED ON THE CURSOR, as `LandingCornerFor` takes it. NOT CLAMPED TO THE SCREEN: an item kept on screen while the cursor went
	 * on would stop marking the point a press acts on.
	 */
	static FVector2D HeldItemTopLeftFor(const FVector2D& Cursor, const FVector2D& SizePx);

	//~ What a press said. Issue #837, slice 3.

	/**
	 * The line the screen shows for what a press on it did: the sentence `UCataclysmWearing::Explain` gives, or nothing
	 * when the press did what was asked (worn, swapped, taken off, picked up, put down, exchanged).
	 *
	 * THE OWNER'S Q6 OF 2026-11-24 (issue #837 comment 7150408605): the last weapon's refusal is shown on the inventory
	 * screen, where until then it reached only the log. Every press that did not do what was asked is shown the same
	 * way, so a press that changed nothing no longer looks like a press that missed. THE SAME RESULTS THE LOG LINE
	 * NAMES, so the screen and the log never disagree: a drop on the floor is said in both, as it was logged before.
	 */
	static FString PressLineFor(ECataclysmWearResult Result, const FString& WithoutRoom = FString());

	/** How long the line stays, in seconds: long enough to read a sentence of two clauses. A judgement. */
	static constexpr double PressLineSeconds = 4.0;

	/**
	 * Whether the line posted at `PostedAt` is still shown at `Now`, world seconds both: a line that says something,
	 * for `PressLineSeconds`.
	 */
	static bool PressLineIsShown(const FString& Line, double PostedAt, double Now);


	//~ Colours. Six-digit hex, the same form UCataclysmCombatOverlay uses.

	/**
	 * The panel behind the grid.
	 *
	 * NEARLY BLACK AND NEARLY OPAQUE. This screen stops the player looking at
	 * the dungeon rather than sitting beside it, and a panel the floor shows
	 * through would put a lava texture behind an Everyday frame, which is the
	 * contrast problem the drop names already work around.
	 */
	static const TCHAR* PanelHex;

	/** How much of the world the panel hides. */
	static constexpr float PanelOpacity = 0.94f;

	/**
	 * The panel's own edge, and the rule under the header line.
	 *
	 * WITHOUT AN EDGE THE PANEL STOPS WHERE THE GAME STOPS BEING VISIBLE, which
	 * is not a boundary a player can see against a dark dungeon floor. Measured
	 * at 2.43:1 against the panel: quieter than an empty cell's frame on
	 * purpose, so the edge does not compete with the grid inside it.
	 */
	static const TCHAR* PanelEdgeHex;



	/**
	 * The inside of a cell, within its frame.
	 *
	 * A CELL IS DRAWN AS TWO FILLED RECTANGLES: one in the frame's colour, and a
	 * smaller one on top of it. That is how a hollow frame of any thickness is
	 * drawn with no image asset, and the smaller one has to be filled or the
	 * frame's colour shows through the whole cell.
	 */
	static const TCHAR* CellInteriorHex;

	/** The frame of a slot holding nothing: quieter than any rarity's. */
	static const TCHAR* EmptyFrameHex;

	/** What the merchant and the forge write a line in that cannot be pressed (`CataclysmCraftingLook.h`). */
	static const TCHAR* EmptyCellHex;

	/**
	 * The colour every piece of text on this screen is drawn in.
	 *
	 * THE FRAME CARRIES THE RARITY AND THE LABEL DOES NOT, since issue #734. A
	 * cell's label used to be drawn in the item's own colour, and two things
	 * were wrong with that. Ascendant purple measured **3.95:1** against the
	 * panel, below the 4.5:1 WCAG 2.1 asks for ordinary text, so one of the
	 * thirteen labels failed outright. And the thirteen ranged from 3.95:1 to
	 * 19.27:1, so cells side by side were lit very differently for no reason a
	 * player could use.
	 *
	 * THE COLOUR IS NOT LOST, it moves: the frame carries it, and the ground is tinted with it.
	 *
	 * THE DESIGN ASKS FOR EXACTLY THIS. The Interface Colour section of
	 * `docs/Cataclysm_GDD_v2.md` says rarity colours appear on "item names,
	 * inventory frames and the marker over a drop on the ground". A cell's frame
	 * is the inventory surface it names; the label inside a cell stands in for
	 * an icon, which in this genre carries no text at all.
	 *
	 * AND IT IS WHAT THE GENRE DID AFTER THE SAME COMPLAINT. Diablo IV reduced
	 * the brightness and saturation of its item icon backgrounds and moved the
	 * rarity signal onto the border decoration, after players reported the icons
	 * unintelligible and rare and legendary indistinguishable without hovering.
	 * `docs/DECISIONS.md` carries the sources.
	 *
	 * Measured at 17.00:1 against the panel.
	 */
	static const TCHAR* InkHex;

	/** The help and the count under the bag, a tab that is not open and a word that does nothing now ("Next" on the last page). */
	static const TCHAR* QuietInkHex;

	/**
	 * The panel's colour, `PanelHex` at `PanelOpacity`, and the ink's, `InkHex`: what the screen's widgets are drawn
	 * in. HERE SINCE ISSUE #2807 so the item tooltip panel the bag and the ground hover share is drawn in the same
	 * colours; until then they were file-local helpers in `CataclysmInventoryWidget.cpp`, which now return these.
	 */
	static FLinearColor PanelColour();
	static FLinearColor InkColour();

};
