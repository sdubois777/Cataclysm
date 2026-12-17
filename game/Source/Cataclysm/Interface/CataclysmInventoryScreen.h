// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmInventoryScreen.generated.h"

struct FCataclysmCarriedSlot;
class UCataclysmInventoryComponent;
class UDataTable;
enum class ECataclysmInventoryTab : uint8;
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
 * WHAT MOVED OUT OF HERE WHEN THE SCREEN BECAME A WIDGET, issue #735. Where the
 * panel sits, where each of the 48 cells sits, how a long label breaks into
 * lines, and whether a point is over the panel were all arithmetic this class
 * did because a canvas draw has no layout. Slate does all four properly:
 * UUniformGridPanel places the cells, UTextBlock wraps by measured width rather
 * than by counting characters, and a widget knows its own geometry. Deleting
 * them was the point of the port rather than a loss of cover.
 *
 * WHAT DID NOT MOVE is everything that is a judgement about the game rather than
 * about layout: what a slot's label says, what colour and how thick its frame is,
 * what the header line reads, and the one layout rule Slate cannot know -- that a
 * cell is square and that twelve of them have to fit the viewport.
 *
 * WHAT THIS SCREEN IS AND IS NOT. It is issue #731 as ported by issue #735: the
 * four rows of twelve, the contents of each slot, and a key that opens and closes
 * it. It shows and does nothing else. Moving an item between slots, dropping one,
 * equipping one (issue #46), a tooltip carrying the item's whole name (issue
 * #733), sorting and the stash (issue #529) are all elsewhere. How it looks is
 * issue #734.
 */
UCLASS()
class CATACLYSM_API UCataclysmInventoryScreen : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	//~ Layout, in pixels at an unscaled viewport.

	/**
	 * The largest a cell is drawn, whatever the viewport can afford.
	 *
	 * WITHOUT A CEILING THE GRID GROWS WITH THE SCREEN and on a wide monitor 48
	 * cells would each be the size of a playing card, which is not more
	 * readable, only bigger. Every game in the genre fixes its slot size and
	 * lets the surrounding space grow instead.
	 */
	static constexpr float MaxCellPx = 112.0f;

	/** Clear space between one cell and the next, in both directions. */
	static constexpr float CellGapPx = 6.0f;

	/** Clear space between the panel's edge and the grid inside it. */
	static constexpr float PanelPaddingPx = 18.0f;

	/**
	 * Room reserved above the grid for the line saying how full the bag is.
	 *
	 * A FIGURE RATHER THAN THE HEADER'S ACTUAL HEIGHT. The header is a text
	 * block in a vertical box and Slate sizes it from its font, so nothing has
	 * to be told how tall it is. CellSizeFor still has to reserve the space
	 * before any of it exists, because it answers how big a cell can be.
	 */
	static constexpr float HeaderHeightPx = 32.0f;

	/**
	 * The largest share of the viewport the panel may take, each way.
	 *
	 * THE GRID HAS TO FIT ON THE SCREEN AND IT IS TWELVE CELLS WIDE, which is
	 * three times as wide as it is tall. Width is therefore what binds on an
	 * ordinary monitor and height never is, but both are checked so that no
	 * viewport shape puts a cell off the edge.
	 */
	static constexpr float PanelWidthShare = 0.86f;
	static constexpr float PanelHeightShare = 0.72f;

	/**
	 * How big one cell is for a viewport of this size.
	 *
	 * THE ONE LAYOUT RULE SLATE CANNOT WORK OUT. A UUniformGridPanel makes every
	 * cell the same size and it sizes them from their contents, so a long item
	 * name would make all 48 wider and push the grid off the edge. Each cell is
	 * therefore given an exact size, and this is where that size comes from: a
	 * square, no bigger than MaxCellPx, and small enough that twelve of them plus
	 * the padding fit inside the panel's share of the viewport.
	 *
	 * THE SMALLER OF WHAT THE WIDTH AND THE HEIGHT ALLOW, capped at MaxCellPx,
	 * and never below one pixel. The floor is not a readable size and is not
	 * meant to be: it only stops a viewport too small to hold the padding from
	 * producing a negative cell, which Slate would treat as an error.
	 */
	static float CellSizeFor(float ViewportWidth, float ViewportHeight);

	/**
	 * How big one cell is, in Slate units, for a viewport measured in PHYSICAL PIXELS whose interface scale is
	 * `ViewportScale` (`UWidgetLayoutLibrary::GetViewportScale`, or `UCataclysmHudScale::For`).
	 *
	 * CellSizeFor WORKS IN SLATE UNITS, because every figure in it -- the padding, the gaps, the header, the ceiling --
	 * is applied as one. The viewport is therefore turned into Slate units before it is asked. Until 2026-12-16 the
	 * widget asked it with physical pixels, and the engine multiplied the answer by the scale again, so the panel took a
	 * smaller share of the screen below 1080 and a larger one above it. At 1920x1080, and on any screen whose scale is
	 * 1.0, the two readings agree, so nothing changed there.
	 * `Cataclysm.HudScale.TheInventoryTakesTheSameShareOfTheScreenAtEveryHeight` checks it.
	 */
	static float CellSizeForViewport(float ViewportWidthPx, float ViewportHeightPx, float ViewportScale);

	/**
	 * How many further columns of cells sit beside the carried grid.
	 *
	 * THE PANEL OF WORN GEAR, issue #831, which is three columns: the
	 * armour head to foot, the eight rings, and the two weapon slots.
	 *
	 * IT IS STATED HERE BECAUSE CellSizeFor HAS TO FIT THEM. A cell size
	 * worked out for twelve columns and then used for fifteen makes a
	 * panel wider than the share of the viewport it was given, and on a
	 * small window that runs off the edge.
	 *
	 * Cataclysm.GearPanel.TheScreenReservesRoomForEveryGearColumn checks
	 * this against UCataclysmGearPanel::Columns, so the two cannot drift.
	 */
	static constexpr int32 ColumnsBeside = 3;

	/**
	 * The smallest a cell is allowed to be.
	 *
	 * A FRAME IS DRAWN AS PADDING INSIDE ITS CELL, so a cell smaller than
	 * twice the thickest frame has no interior left for its label. The
	 * thickest is 8 pixels, on a Cataclysmic item and on a tier 5 material,
	 * so 20 leaves four pixels of interior at the very worst.
	 *
	 * IT USED TO BE ONE PIXEL, which was a guard against a negative cell
	 * rather than a readable size, and it was harmless while the panel held
	 * twelve columns. Adding the three of the worn gear panel (issue #831)
	 * made a 400 by 300 window produce a cell of 14.9, and a Cataclysmic
	 * item in one would have been a solid square of colour with the label
	 * squeezed to nothing.
	 *
	 * A WINDOW TOO SMALL FOR THE PANEL NOW OVERFLOWS RATHER THAN SHRINKING
	 * BELOW THIS, and that is the deliberate trade. Both are wrong at a
	 * window that small; a panel running past the edge can at least be
	 * read where it is visible, and a cell with no interior cannot be read
	 * anywhere. The smallest window this actually costs anything at is
	 * below 640 wide, and at 1024 by 768 the cell is 50 pixels.
	 */
	static constexpr float SmallestCellPx = 20.0f;

	//~ Type sizes, in points.

	/**
	 * How much of a cell's height its label's font takes.
	 *
	 * IN PROPORTION TO THE CELL, so the same words fit whatever the viewport is
	 * and the grid reads the same at every resolution. A fixed size would fit a
	 * whole name on a wide monitor and two letters on a small one.
	 */
	static constexpr float LabelFontShareOfCell = 0.13f;

	/** The smallest a label is drawn, below which it is not text any more. */
	static constexpr int32 SmallestLabelFontPx = 6;

	/** The font size a cell's label is drawn at, for a cell of this size. */
	static int32 LabelFontSizeFor(float CellPx);

	/**
	 * How much of a cell's height a stack count's font takes.
	 *
	 * LARGER THAN THE LABEL'S, deliberately. How many of a material are carried
	 * is one of the two things this screen exists to show, and at the label's
	 * size the figure sat in a corner small enough to miss. It is also a figure
	 * rather than a word, so it needs less room to be read.
	 */
	static constexpr float QuantityFontShareOfCell = 0.16f;

	/** The font size a stack count is drawn at, for a cell of this size. */
	static int32 QuantityFontSizeFor(float CellPx);

	/**
	 * The font size the header line is drawn at.
	 *
	 * FIXED, WHERE A CELL'S LABEL SCALES WITH ITS CELL. The header is one line
	 * and its band is a fixed HeaderHeightPx, so shrinking it with the grid
	 * would make it unreadable on a small viewport for no gain in room.
	 */
	static constexpr int32 HeaderFontPx = 16;

	/**
	 * The font size a carried item's comparison tooltip is drawn at. Issue #832.
	 *
	 * A JUDGEMENT, NOT A MEASUREMENT: smaller than the header, because the tooltip holds two columns of a dozen lines
	 * or more, and fixed, because a tooltip is not laid out in the grid. Slate's own text tooltip, which every other
	 * cell still shows, sets its own size; a widget tooltip has to state one.
	 */
	static constexpr int32 ComparisonFontPx = 12;

	//~ What a cell says.

	/**
	 * What a slot's cell is labelled with.
	 *
	 * FOR GEAR, THE ITEM BASE'S OWN NAME and not the whole item name. A cell is
	 * about a hundred pixels across and `Cataclysmic Greatsword of Malice` is
	 * not going into it, while `Greatsword` is exactly what an icon would say in
	 * a game that had one. The rarity that the full name opens with is already
	 * on the cell twice over, as the frame's colour and its thickness. Issue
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
	 * The colour a slot's frame is drawn in.
	 *
	 * THE SAME TWO PALETTES THE DROPS ON THE FLOOR USE, because it is the same
	 * item. The Interface Colour section of `docs/Cataclysm_GDD_v2.md` names
	 * "inventory frames" as one of the three surfaces the gear rarity ramp
	 * appears on, alongside item names and the marker over a drop.
	 *
	 * @return the empty-cell colour for a slot holding nothing, so a caller can
	 *         draw every one of the 48 without asking first
	 */
	static FLinearColor ColourFor(const FCataclysmCarriedSlot& Slot,
								  const UDataTable* GearRarityTable,
								  const UDataTable* CraftingMaterialTable,
								  const UDataTable* MaterialTierTable);

	/**
	 * How thick a slot's frame is, in pixels.
	 *
	 * THE SECOND CHANNEL, AND THE SAME LADDER THE DROP NAMES USE. The Interface
	 * Colour section requires that "the frame and the drop marker must differ by
	 * shape or motion as well as by colour", because a player who cannot
	 * separate two hues still has to separate two rarities, and the ramp puts
	 * green, yellow, orange and red on four adjacent rungs. This calls
	 * UCataclysmDropPickup::NameBorderThicknessFor rather than holding a second
	 * ladder that could disagree with it.
	 *
	 * @return EmptyCellBorderPx for a slot holding nothing. An empty cell still
	 *         has a frame, because the empty slots are what tell a player how
	 *         much room is left.
	 */
	static int32 BorderThicknessFor(const FCataclysmCarriedSlot& Slot,
									const UDataTable* CraftingMaterialTable);

	/**
	 * The line above the grid: how many of the slots are used, and what is
	 * on the cursor.
	 *
	 * WHY WHAT IS HELD IS SAID HERE. A held item does not leave its slot, so
	 * the grid looks identical whether something is held or not and a player
	 * who pressed once could not tell. Issue #853.
	 *
	 * IT BEGAN AS A STAND-IN FOR DRAWING IT UNDER THE CURSOR, and it stays
	 * now that the item is drawn there (issue #878, HeldSlotToDraw below). The
	 * line says by name what the drawn cell says only as a short label and a
	 * colour, and it is the one of the two a test can read: the drawing cannot
	 * be checked here, because the automation command passes -nullrhi.
	 *
	 * AND THE GOLD BALANCE, since issue #2742: the project owner asked on
	 * 2026-11-18 for "the player's total gold" to be shown "somewhere in the
	 * inventory screen". It goes between the count and what is held:
	 * "Carried    12 / 48        1,234 gold        holding Quality Helm".
	 *
	 * @param HeldName  what is on the cursor, from LabelFor. Empty when
	 *                  nothing is held, which says nothing rather than saying
	 *                  "holding nothing"
	 * @param Gold      the balance as `UCataclysmGameInstance::GoldBalanceText`
	 *                  gives it, "1,234 gold"; empty when there is no balance to
	 *                  read, which says nothing rather than a 0 that is untrue
	 */
	static FString HeaderTextFor(int32 Used, int32 Capacity,
								 const FString& HeldName = FString(),
								 const FString& Gold = FString());

	//~ The materials tab and the gems tab. Issue #2849, the owner's ruling of 2026-11-22: "One cell per kind, no limit
	//~ (Recommended)". The header line above is the gear tab's name; these two names stand beside it.

	/**
	 * The name of the materials tab or the gems tab with how many kinds it holds: "Materials (12)", "Gems (3)". Empty
	 * for the gear tab, whose name is `HeaderTextFor`'s line.
	 */
	static FString TabNameFor(ECataclysmInventoryTab Tab, int32 KindsHeld);

	/** A tab's name in ink when it is the tab shown, and in the empty cell's colour when it is not. */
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

	/**
	 * How many gem stacks one page shows: rows of twelve, as many rows as the materials tab uses for `MaterialKinds`
	 * materials, so the gems tab is never taller than the materials tab. 27 materials use 3 rows: 36 stacks a page.
	 */
	static int32 GemStacksPerPage(int32 MaterialKinds);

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
	 * that the item's rarity and the frame's thickness can still be made out,
	 * so the player can see where the item came from and where a press puts it
	 * back. Without its frame a lifted cell would look like an empty one, which
	 * it is not: the item is still in it, and a save taken now writes it there.
	 */
	static constexpr float LiftedFrameOpacity = 0.35f;

	/**
	 * The frame colour a cell is drawn in, given the colour of what it holds.
	 *
	 * A LIFTED CELL KEEPS ITS COLOUR AND ITS THICKNESS AND IS DIMMED: the same
	 * hue, at LiftedFrameOpacity of the alpha it had. A full or an empty cell is
	 * drawn in the colour it was given.
	 *
	 * @param ItemColour  what ColourFor gives for the slot
	 */
	static FLinearColor FrameColourFor(const FLinearColor& ItemColour,
									   ECataclysmCellLook Look);

	/**
	 * What a cell's label or count shows, given what it would show when full.
	 *
	 * NOTHING ON A LIFTED CELL. The name is on the cursor now; drawing it in the
	 * grid as well is exactly what made the grid look untouched. Everything
	 * else shows what it was given.
	 */
	static FString TextShownFor(const FString& Text, ECataclysmCellLook Look);

	/**
	 * Where the top left corner of the item drawn under the cursor goes, in
	 * the same space as the cursor position given.
	 *
	 * CENTRED ON THE CURSOR. A press puts the item down in the cell under the
	 * cursor, so an item drawn centred on it sits over the cell it will land
	 * in, which is the question a player holding something is asking. A
	 * JUDGEMENT: one search found nothing published about where Path of Exile,
	 * Last Epoch or Diablo draw a held item relative to the pointer, so it is
	 * not read off the genre. `docs/DECISIONS.md` says so.
	 *
	 * NOT CLAMPED TO THE SCREEN. The design does not ask for it, and an item
	 * kept on screen while the cursor went on would stop marking the point a
	 * press acts on. At the very edge half of it is off screen, which is where
	 * the cursor is.
	 *
	 * @param CellPx  the size a cell is drawn at, from CellSizeFor; a negative
	 *                size is treated as nought
	 */
	static FVector2D HeldItemTopLeftFor(const FVector2D& Cursor, float CellPx);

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
	static FString PressLineFor(ECataclysmWearResult Result);

	/** How long the line stays, in seconds: long enough to read a sentence of two clauses. A judgement. */
	static constexpr double PressLineSeconds = 4.0;

	/**
	 * Whether the line posted at `PostedAt` is still shown at `Now`, world seconds both: a line that says something,
	 * for `PressLineSeconds`.
	 */
	static bool PressLineIsShown(const FString& Line, double PostedAt, double Now);

	/**
	 * How far below the top of the screen the line is drawn, centred across it. ABOVE THE PANEL, which is centred and
	 * at most `PanelHeightShare` of the height tall, so the band above it is at least 14% of the screen: 151 units at
	 * 1080, and the line and its backing take under 90 from the top. Below the panel the heads-up display's skill bar
	 * is drawn, and a widget is drawn over it.
	 */
	static constexpr float PressLineTopPx = 48.0f;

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

	/** How thick the panel's edge is. */
	static constexpr float PanelEdgePx = 2.0f;

	/** How thick the line under the header is. */
	static constexpr float HeaderRulePx = 1.0f;

	/**
	 * The inside of a cell, within its frame.
	 *
	 * A CELL IS DRAWN AS TWO FILLED RECTANGLES: one in the frame's colour, and a
	 * smaller one on top of it. That is how a hollow frame of any thickness is
	 * drawn with no image asset, and the smaller one has to be filled or the
	 * frame's colour shows through the whole cell.
	 */
	static const TCHAR* CellInteriorHex;

	/**
	 * How opaque a cell's interior is over the frame beneath it.
	 *
	 * SO AN OCCUPIED CELL IS FAINTLY TINTED WITH ITS OWN COLOUR. Twelve per cent
	 * of the frame's colour reaches the middle of the cell, which is what makes
	 * a full cell and an empty one differ by more than a thin outline. Issue
	 * #734 asked for that separation; this is where it comes from.
	 *
	 * IT WAS 6% BY ACCIDENT BEFORE THIS. The interior borrowed PanelOpacity,
	 * which is the share of the world the panel hides and has nothing to do with
	 * how much of a frame should show through. The two are separate decisions
	 * and are now separate values.
	 *
	 * THE INK STAYS READABLE OVER IT. The lightest frame is Quality white, and
	 * twelve per cent of white over the panel measures 12.4:1 against the ink,
	 * well above the 4.5:1 WCAG 2.1 asks for ordinary text.
	 */
	static constexpr float CellInteriorOpacity = 0.88f;

	/**
	 * The frame around a slot holding nothing.
	 *
	 * RAISED FROM `#3A4149`, WHICH MEASURED 1.86:1 AGAINST THE PANEL. WCAG 2.1
	 * asks 3:1 for the boundary of a user interface component, and below it the
	 * three empty rows read as one flat rectangle rather than as 36 places an
	 * item could go, which defeats the reason empty cells are drawn at all. This
	 * measures 3.20:1.
	 *
	 * STILL PLAINLY NOT A RARITY. It is a desaturated slate, no rung of either
	 * palette is near it, and an empty cell carries no label.
	 */
	static const TCHAR* EmptyCellHex;

	/** The frame thickness of a slot holding nothing. The thinnest there is. */
	static constexpr int32 EmptyCellBorderPx = 1;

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
	 * THE COLOUR IS NOT LOST, it moves. The frame carries it, its thickness
	 * carries the rung, and CellInteriorOpacity lets it tint the whole cell --
	 * which is more coloured area than the letters ever were.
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

	/**
	 * The panel's colour, `PanelHex` at `PanelOpacity`, and the ink's, `InkHex`: what the screen's widgets are drawn
	 * in. HERE SINCE ISSUE #2807 so the item tooltip panel the bag and the ground hover share is drawn in the same
	 * colours; until then they were file-local helpers in `CataclysmInventoryWidget.cpp`, which now return these.
	 */
	static FLinearColor PanelColour();
	static FLinearColor InkColour();

	/** Clear space between a cell's frame and the label inside it. */
	static constexpr float LabelPaddingPx = 3.0f;
};
