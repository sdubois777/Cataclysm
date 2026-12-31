// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "CataclysmInventoryWidget.generated.h"

class ACataclysmComparisonStandIn;
class UAbilitySystemComponent;
class UBorder;
class UCataclysmEquipmentComponent;
class UCataclysmInventoryComponent;
class UDataTable;
class UImage;
class USizeBox;
class UTextBlock;
class UUniformGridPanel;
class UVerticalBox;

/**
 * One cell of the carried grid: the widgets that have to be written to when
 * what is in that slot changes.
 *
 * KEPT AS A STRUCT OF POINTERS RATHER THAN LOOKED UP BY NAME EACH TIME. The
 * refresh runs every frame the screen is open and walks all 48; searching the
 * widget tree for a name 48 times a frame would be a lookup for something that
 * cannot move.
 */
USTRUCT()
struct FCataclysmInventoryCellWidgets
{
	GENERATED_BODY()

	/** Sets the cell's exact size, so a long name cannot widen the whole grid. */
	UPROPERTY()
	TObjectPtr<USizeBox> Size = nullptr;

	/** Filled with the frame's colour and padded by its thickness. */
	UPROPERTY()
	TObjectPtr<UBorder> Frame = nullptr;

	/** Filled with the cell's interior colour, on top of the frame. */
	UPROPERTY()
	TObjectPtr<UBorder> Interior = nullptr;

	/** The item's picture, filling the cell (`FCataclysmItemPictures`). Collapsed for whatever has none. 2026-12-31. */
	UPROPERTY()
	TObjectPtr<UImage> Picture = nullptr;

	/** What the slot holds, wrapped and cut to fit. Empty while the cell shows the item's picture. */
	UPROPERTY()
	TObjectPtr<UTextBlock> Label = nullptr;

	/** How many are stacked, in the bottom right corner. Empty for gear. */
	UPROPERTY()
	TObjectPtr<UTextBlock> Quantity = nullptr;
};

/**
 * The carried inventory as a widget: 48 cells in four rows of twelve.
 *
 * IT SHIPS NO CONTENT ASSET. The widget tree is built in C++, in RebuildWidget,
 * and there is no widget Blueprint anywhere under `game/Content`. The project
 * owner chose that over a generated asset on 2026-08-19, for the reason
 * `Interface/CataclysmCombatOverlay.h` already records: a `.uasset` is binary, it
 * cannot be reviewed in a diff, and the editor rewrites it when merely opened
 * (issue #140). The cost is that nothing here can be moved around in the editor;
 * every size and colour is a named constant on UCataclysmInventoryScreen.
 *
 * IN RebuildWidget AND NOT IN NativeConstruct OR NativeOnInitialized.
 * NativeConstruct runs after the Slate root has already been taken, so a tree
 * built there never appears. NativeOnInitialized runs early enough, but
 * UUserWidget::Initialize only calls it when the widget has a valid player
 * context, which depends on how it was created. RebuildWidget always runs, and
 * UUserWidget::Initialize has created WidgetTree before it does.
 *
 * A HOLLOW FRAME OF ANY THICKNESS, WITH NO IMAGE ASSET. Each cell is a border
 * filled with the frame's colour, padded inward by the frame's thickness, holding
 * a second border filled with the cell's interior colour. FSlateColorBrush fills
 * a rectangle with a colour and no texture, so the two together draw an outline
 * whose width is the padding. That is what carries the rarity as a thickness, and
 * the Interface Colour section of `docs/Cataclysm_GDD_v2.md` requires it.
 *
 * THE WIDGET ITSELF IS NOT HIT-TESTABLE AND ITS CELLS ARE. It used to be
 * HitTestInvisible, which applies to the whole subtree, so that Slate never
 * consumed a mouse event: letting a widget eat the click would also stop the
 * character walking, and whether that happens depends on the input mode and on
 * which widgets are hit-testable, none of which can be tested here because the
 * automation command passes -nullrhi. The controller's existing guard, which the
 * project owner has played, was kept instead and asks CursorIsOverPanel.
 *
 * THAT MADE THE TOOL TIPS OF ISSUE #733 IMPOSSIBLE TO SHOW, and it was found
 * after they had merged. A Slate tool tip is only offered on a widget that takes
 * part in hit testing, so the text was being set on all 48 cells every time the
 * contents changed and Slate had no reason to ask for any of it. Nothing failed:
 * the tests cover the wording, which was correct.
 *
 * SelfHitTestInvisible EXEMPTS THIS WIDGET AND NOT ITS CHILDREN, so a cell can
 * be hovered. The click still reaches the game -- a UBorder binds no mouse
 * handler, so SBorder::OnMouseButtonDown returns unhandled and the event carries
 * on to the viewport -- and CursorIsOverPanel is untouched.
 *
 * NOTHING HERE DECIDES ANYTHING. What a cell says, what colour and how thick its
 * frame is, how big a cell is and what the header reads are all static functions
 * on UCataclysmInventoryScreen, for the reason that class's header gives.
 */
UCLASS()
class CATACLYSM_API UCataclysmInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * Writes what the inventory holds into the widgets.
	 *
	 * SAFE TO CALL WITH NO INVENTORY, which is what a pawn that is not the
	 * player character has. Every cell then reads as empty rather than keeping
	 * what the last pawn was carrying.
	 *
	 * THE EQUIPMENT IS NOT CONST SINCE ISSUE #832, because a carried item's
	 * tooltip compares it with what wearing it would replace, and
	 * `UCataclysmEquipmentComponent::PreviewEquip` finds that by running `Equip`
	 * and putting everything back. Nothing worn changes and nothing is announced.
	 *
	 * @param Abilities  the character's ability system, for the floor's stat
	 *                   lines the comparison copies; may be null
	 */
	void Refresh(const UCataclysmInventoryComponent* Inventory,
				 UCataclysmEquipmentComponent* Equipment,
				 const UAbilitySystemComponent* Abilities = nullptr);

	/**
	 * Which carried slot the cursor is over, or INDEX_NONE.
	 *
	 * ASKED OF SLATE'S OWN GEOMETRY rather than of arithmetic this class
	 * does. Every cell knows where it was last painted, so the question is a
	 * loop and a containment test; the port in issue #735 deleted the
	 * arithmetic that used to answer it and there is no reason to bring it
	 * back.
	 *
	 * IT CANNOT BE TESTED HERE, and neither can CursorIsOverPanel beside it:
	 * a cached geometry is empty until the widget has been painted and the
	 * automation command passes -nullrhi. What happens once a slot is named
	 * is UCataclysmWearing, which is covered.
	 */
	int32 CarriedSlotUnderCursor(const FVector2D& ViewportPoint) const;

	/**
	 * Which of the three tab names in the header the cursor is over. Issue #2849. False when it is over none; the
	 * controller then asks the cells, as before.
	 */
	bool TabUnderCursor(const FVector2D& ViewportPoint, ECataclysmInventoryTab& OutTab) const;

	/** Shows one tab's grid and hides the other two. Issue #2849. The gear tab is shown when the screen is first built. */
	void ShowTab(ECataclysmInventoryTab Tab);

	/** The tab whose grid is shown. */
	ECataclysmInventoryTab ShownTab() const { return Shown; }

	/**
	 * Whether the cursor is over the gems tab's "Previous" (-1) or "Next" (+1). False on any other tab, and over
	 * anything else. The coordinating session's ruling of 2026-11-22: the gems tab pages rather than running off the
	 * screen.
	 */
	bool GemPagerUnderCursor(const FVector2D& ViewportPoint, int32& OutStep) const;

	/** Turns the gems tab `Step` pages on (-1 back), held to its first and last page at the next refresh. */
	void TurnGemPage(int32 Step);

	/** The gems tab's page shown, from 1. */
	int32 ShownGemPage() const { return GemPage; }

	/**
	 * Which worn gear slot the cursor is over, or ECataclysmGearSlot::Count.
	 */
	ECataclysmGearSlot GearSlotUnderCursor(const FVector2D& ViewportPoint) const;

	/**
	 * Whether the panel covers a point, given in viewport pixels.
	 *
	 * WHY THE WIDGET HAS TO ANSWER. The left mouse button orders a move and the
	 * cursor trace passes behind anything drawn over the world, so without this
	 * a click on a cell would send the character walking to whatever floor lies
	 * under the panel. Issue #731 built that guard on the canvas and issue #735
	 * moved the question here without changing the controller's side of it.
	 *
	 * FROM THE PANEL'S OWN GEOMETRY rather than from arithmetic repeated
	 * alongside the drawing, which is what a widget makes possible.
	 *
	 * @return false until the panel has been painted at least once, because a
	 *         widget has no cached geometry before then. That is the single
	 *         frame between a key press and a mouse click.
	 */
	bool CursorIsOverPanel(const FVector2D& ViewportPoint) const;

	/**
	 * Shows what a press on the screen did, above the panel, for `UCataclysmInventoryScreen::PressLineSeconds` from
	 * `Now` (world seconds); an empty line takes the one shown away. Issue #837, slice 3: the owner's Q6 has the last
	 * weapon's refusal shown here. The controller's `ReportInventoryPress` calls it with
	 * `UCataclysmInventoryScreen::PressLineFor`, which decides the words.
	 */
	void ShowPressLine(const FString& Line, double Now);

	/**
	 * Shows what a cell holds: its item's picture alone when the base has one, and otherwise the words. The name of an item
	 * with a picture is in its tool tip. Called every frame for every cell and for the item on the cursor. 2026-12-31.
	 *
	 * @param Base  the item's base, or none for an empty cell, a material, a gem and a cell whose item is on the cursor
	 */
	static void ShowContents(const FCataclysmInventoryCellWidgets& Widgets, FName Base, const FString& Words);

	/** The line last given to `ShowPressLine`, shown or not. */
	const FString& LastPressLine() const { return PressLineText; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/**
	 * Refreshes the grid from whatever the possessed pawn is carrying.
	 *
	 * EVERY FRAME THE SCREEN IS OPEN, rather than when the inventory changes.
	 * UCataclysmInventoryComponent reports no change to anything, and giving it
	 * a delegate to satisfy one screen is a wider change than this issue.
	 * Nothing here allocates: 48 cells have their text and colour written, and
	 * Slate does nothing when a value has not moved.
	 *
	 * A NATIVE UUserWidget DOES TICK. UUserWidget::UpdateCanTick turns ticking on
	 * for any class that is not a widget Blueprint, which this is not.
	 */
	virtual void NativeTick(const FGeometry& MyGeometry,
							float InDeltaTime) override;

	/** Destroys the comparison's stand-in, which lives only as long as the screen. Issue #832. */
	virtual void NativeDestruct() override;

private:
	/** Builds the panel, the header and the 48 cells. Runs once. */
	void BuildTree();

	/** Builds one cell and records the widgets the refresh writes to. */
	/**
	 * One cell, built into a grid at a row and column, appended to a list.
	 *
	 * THE ROW AND COLUMN COME FROM THE CALLER because the two grids place
	 * their cells by different rules. The carried grid runs its 48 slots
	 * across twelve columns in order; the panel of worn gear puts the armour
	 * in one column, the eight rings in another and the weapons in a third,
	 * which is UCataclysmGearPanel::PlacementFor.
	 */
	void BuildCell(UUniformGridPanel* Grid, int32 Row, int32 Column,
				   TArray<FCataclysmInventoryCellWidgets>& Into);

	/**
	 * The widgets of one cell, built and not yet placed anywhere.
	 *
	 * SHARED BY THE GRIDS AND THE ITEM ON THE CURSOR, so the held item is drawn
	 * by exactly the widgets a cell is. Issue #878.
	 *
	 * @param bTakesPartInHitTesting  false for the item on the cursor. Every
	 *        widget of that cell is then made SelfHitTestInvisible one by one,
	 *        because it is drawn on top of the grid exactly where the cursor
	 *        is: a hit-testable one would be the widget under the cursor all the
	 *        time it is held, and the cell beneath would never show its tool tip.
	 */
	FCataclysmInventoryCellWidgets MakeCell(bool bTakesPartInHitTesting);

	/**
	 * Writes the item on the cursor: what it looks like, or that nothing is
	 * drawn. Called from Refresh, every frame, and cheap: one cell's colour,
	 * frame and text, and never a tool tip. Issue #878.
	 */
	void RefreshHeldItem(const UCataclysmInventoryComponent* Inventory,
						 const UDataTable* Bases, const UDataTable* Rarities,
						 const UDataTable* Materials, const UDataTable* Tiers,
						 bool bResized, float CellPx, float LabelFontPx,
						 float QuantityFontPx);

	/**
	 * Moves the item on the cursor to the cursor. Called from NativeTick after
	 * Refresh, because it needs the widget's geometry and Refresh has none.
	 *
	 * A RENDER TRANSLATION AND NOT A LAYOUT CHANGE. Moving it changes where it is
	 * painted and nothing about the panel's layout, so following the mouse every
	 * frame costs no layout pass and touches no other cell.
	 */
	void PlaceHeldItem(const FGeometry& MyGeometry);

	/** Which cell of a list the cursor is over, or INDEX_NONE. */
	int32 IndexOfCellUnderCursor(
		const TArray<FCataclysmInventoryCellWidgets>& From,
		const FVector2D& ViewportPoint) const;

	/**
	 * The actor a comparison gathers stats onto, spawned the first time one is
	 * needed and kept until the screen goes. Issue #832. Null with no world.
	 */
	ACataclysmComparisonStandIn* StandInForComparing();

	/**
	 * A carried item's comparison tooltip: two columns of text on the panel's
	 * colour. Issue #832.
	 *
	 * ITS OWN BACKGROUND, because a widget handed to `SetToolTip` is shown with
	 * none: `UWidget::SetToolTip` wraps it in an `SToolTip` whose border image
	 * is null, where a text tooltip gets Slate's own box.
	 */
	UWidget* MakeComparisonToolTip(const FString& Left, const FString& Right);

	/** Builds the panel of worn gear into a column. Called from BuildTree. */
	void BuildGearPanel(UVerticalBox* Into);

	/**
	 * Fills the materials tab and the gems tab, and the two tab names. Called from Refresh. Issue #2849.
	 *
	 * THE GEMS TAB PAGES: one page of cells, `UCataclysmInventoryScreen::GemStacksPerPage`, built once, showing the
	 * stacks of the page shown; the cells past the last stack are hidden. The materials tab has one cell per crafting
	 * material, built once.
	 */
	void RefreshStacks(const UCataclysmInventoryComponent* Inventory, const UDataTable* Rarities,
					   const UDataTable* Materials, const UDataTable* Tiers, const UDataTable* Bases,
					   const UDataTable* Affixes, const UDataTable* PositiveEnchantments,
					   const UDataTable* NegativeEnchantments, bool bResized, float CellPx, float LabelFontPx,
					   float QuantityFontPx, bool bContentsChanged);

	/** Writes one stack's cell: its frame, name, count and tool tip. The tool tip only when `bToolTip`. */
	void WriteStackCell(const FCataclysmInventoryCellWidgets& Widgets, const FCataclysmCarriedSlot& Stack,
						const UDataTable* Rarities, const UDataTable* Materials, const UDataTable* Tiers,
						const UDataTable* Bases, const UDataTable* Affixes, const UDataTable* PositiveEnchantments,
						const UDataTable* NegativeEnchantments, bool bResized, float CellPx, float LabelFontPx,
						float QuantityFontPx, bool bToolTip);

	/**
	 * Fills the panel of worn gear. Called from Refresh.
	 *
	 * @param bWornChanged  whether what is worn has changed since the last
	 *                      refresh. ONLY THE TOOL TIP TEXT IS GATED ON IT. The
	 *                      colour, the border thickness and the label are cheap
	 *                      and are written every frame as before; the tool tip
	 *                      is the one thing that must not be. Issue #1192.
	 */
	void RefreshGear(const UCataclysmEquipmentComponent* Equipment,
					 const UDataTable* Bases, const UDataTable* Affixes,
					 const UDataTable* Rarities, const UDataTable* Materials,
					 const UDataTable* Tiers,
					 const UDataTable* PositiveEnchantments,
					 const UDataTable* NegativeEnchantments, bool bResized,
					 float CellPx, float LabelFontPx, bool bWornChanged);

	/** The panel behind everything. What CursorIsOverPanel measures. */
	UPROPERTY()
	TObjectPtr<UBorder> Panel = nullptr;

	/** What a press said, above the panel, and its backing. Issue #837, slice 3. At no opacity while nothing is shown. */
	UPROPERTY()
	TObjectPtr<UBorder> PressLineBacking = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> PressLine = nullptr;

	/** The line `ShowPressLine` was given, and the world second it was. */
	FString PressLineText;
	double PressLinePostedAt = 0.0;

	/** The line above the grid saying how many slots are used. */
	UPROPERTY()
	TObjectPtr<UTextBlock> Header = nullptr;

	/**
	 * One entry per slot, in the same order as
	 * UCataclysmInventoryComponent::GetSlots. Always 48 long once built.
	 */
	UPROPERTY()
	TArray<FCataclysmInventoryCellWidgets> Cells;

	/**
	 * The panel of worn gear, one entry per ECataclysmGearSlot in its order.
	 *
	 * INDEXED BY THE ENUM'S VALUE, which holds because the cells are built by
	 * walking UCataclysmGearSlots::AllSlots, and that is built from 0 upwards.
	 */
	UPROPERTY()
	TArray<FCataclysmInventoryCellWidgets> GearCells;

	/**
	 * The item on the cursor, drawn as one more cell over everything else.
	 * Issue #878.
	 *
	 * BUILT ONCE WITH THE REST OF THE TREE AND NEVER REBUILT. It is shown by
	 * opacity rather than added and removed, so picking an item up and putting
	 * it down creates no widget, and it is in neither Cells nor GearCells, so
	 * the cursor's own cell is never what CarriedSlotUnderCursor answers.
	 */
	UPROPERTY()
	FCataclysmInventoryCellWidgets HeldCell;

	/** The line above the panel of worn gear. */
	UPROPERTY()
	TObjectPtr<UTextBlock> GearHeader = nullptr;

	/**
	 * THE THREE TABS, issue #2849, the owner's ruling of 2026-11-22. `Header` is the gear tab's name (it still says how
	 * many of the 48 are used); these are the other two, beside it in the same line, so the panel is no taller.
	 */
	UPROPERTY()
	TObjectPtr<UTextBlock> MaterialsTab = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> GemsTab = nullptr;

	/**
	 * The three grids, one shown at a time. `CarriedGearGrid` holds `Cells`. NOT `GearGrid`: that is the name of the
	 * worn-gear panel's local grid in `BuildGearPanel`'s body, and a member of the same name is hidden by it, which the
	 * build refuses (C4458; window inv-w1's first build, 2026-11-24).
	 */
	UPROPERTY()
	TObjectPtr<UUniformGridPanel> CarriedGearGrid = nullptr;

	UPROPERTY()
	TObjectPtr<UUniformGridPanel> MaterialGrid = nullptr;

	UPROPERTY()
	TObjectPtr<UUniformGridPanel> GemGrid = nullptr;

	/** One cell per crafting material, in `MaterialOrder`'s order. */
	UPROPERTY()
	TArray<FCataclysmInventoryCellWidgets> MaterialCells;

	/** The materials, by tier, that `MaterialCells` show: `UCataclysmInventoryScreen::MaterialTabOrder`. */
	TArray<FName> MaterialOrder;

	/** The gems tab's cells: one page of them, `UCataclysmInventoryScreen::GemStacksPerPage` long. */
	UPROPERTY()
	TArray<FCataclysmInventoryCellWidgets> GemCells;

	/** The gems tab's pager under its grid: "Previous", "Page N of M", "Next". Shown only on the gems tab. */
	UPROPERTY()
	TObjectPtr<UWidget> GemPager = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> GemPrevious = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> GemPageLine = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> GemNext = nullptr;

	/** The gems tab's page shown, from 1. */
	int32 GemPage = 1;

	/** The page last drawn, so a page turned redraws its cells' tool tips once and not every frame. */
	int32 LastGemPageDrawn = 0;

	/** The tab whose grid is shown. */
	ECataclysmInventoryTab Shown = ECataclysmInventoryTab::Gear;

	/**
	 * The cell size the widgets were last set to.
	 *
	 * KEPT SO THE REFRESH CAN SKIP THE RESIZE. A cell's size and its label's
	 * font size follow the viewport, which changes when the window is resized
	 * and at no other time. Writing 48 size overrides and 96 font sizes every
	 * frame would rebuild Slate's font atlas for a value that had not moved.
	 */
	float LastCellPx = 0.0f;

	/**
	 * What UCataclysmInventoryComponent::ChangeCount read last refresh.
	 *
	 * A tool tip's text is rebuilt only when this moves. Refresh runs from
	 * NativeTick and walks all 48 cells, and a tool tip is a dozen table
	 * lookups and a string join, so rebuilding them every frame would be a
	 * lot of work for something that changes when the player picks
	 * something up. Issue #733.
	 *
	 * AND WHEN WHAT IS WORN CHANGES, since issue #832: a carried item's tooltip
	 * compares it with what is worn, so a change to either makes it stale. Never
	 * every frame, which issue #1192 says why.
	 */
	int32 LastChangeCount = 0;

	/**
	 * Whether tool tips have been built at all since the tree was made.
	 *
	 * NEEDED SEPARATELY FROM THE COUNT, because a fresh widget and a fresh
	 * inventory both start at zero, so the first refresh would see no
	 * change and leave all 48 cells with no tool tip at all.
	 */
	bool bToolTipsBuilt = false;

	/**
	 * What UCataclysmEquipmentComponent::ChangeCount read last refresh.
	 *
	 * THE WORN GEAR'S EQUIVALENT OF LastChangeCount ABOVE, and the reason it
	 * exists is not saved work. Setting a tool tip's text builds a new tool tip
	 * object, and Slate reads a new object as a changed tool tip, so setting it
	 * every frame closes and re-opens the pop-up window every frame and never
	 * lets it fade in. Hovering worn gear showed nothing at all. Issue #1192.
	 */
	int32 LastGearChangeCount = 0;

	/**
	 * Whether the worn gear's tool tips have been built at all.
	 *
	 * NEEDED SEPARATELY FROM THE COUNT, for the same reason bToolTipsBuilt is:
	 * a fresh widget and a character wearing its starting gear both begin at
	 * zero, so the first refresh would see no change and leave all nineteen
	 * cells with no tool tip.
	 */
	bool bGearToolTipsBuilt = false;

	/** See `StandInForComparing`. Weak, because a level change destroys it with the world. */
	TWeakObjectPtr<ACataclysmComparisonStandIn> ComparisonStandIn;
};
