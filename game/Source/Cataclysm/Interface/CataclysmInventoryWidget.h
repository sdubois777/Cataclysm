// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "CataclysmInventoryWidget.generated.h"

class ACataclysmComparisonStandIn;
class ACataclysmFigureStage;
class UAbilitySystemComponent;
class UBorder;
class UCanvasPanel;
class UCanvasPanelSlot;
class UCataclysmEquipmentComponent;
class UCataclysmFigureArea;
class UCataclysmInventoryComponent;
class UDataTable;
enum class ECataclysmCellLook : uint8;
class UImage;
class USizeBox;
class UTextBlock;
class UUniformGridPanel;

/**
 * The widgets of one piece or one stack: what has to be written to when what it holds changes. KEPT AS POINTERS rather than looked up
 * by name, because the refresh goes through every one of them.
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

	/** The item's colour, rising from the lower edge behind its picture. */
	UPROPERTY()
	TObjectPtr<UImage> Ground = nullptr;

	/** The item's one picture over all its cells (`FCataclysmItemPictures`). Collapsed for whatever has none. 2026-12-31. */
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
 * The inventory: the bag's grid on the right, and on the left the player's figure with the worn gear round it. Issues #731, #831, #880.
 *
 * THE WIDGET TREE IS BUILT IN C++, in RebuildWidget, and there is no widget Blueprint (the owner's choice of 2026-08-19: a `.uasset`
 * cannot be reviewed in a diff). IN RebuildWidget AND NOT IN NativeConstruct, which runs after the Slate root has been taken, so that a
 * tree built there never appears. Every place and size is a named constant of `UCataclysmInventoryScreen` or `UCataclysmGearPanel`, for a
 * screen of 1920 by 1080, and the whole is shrunk where there is less room.
 *
 * A PIECE IS ONE WIDGET OVER ALL ITS CELLS, and the empty cells are one picture (`T_Inventory_Grid`), not 240 widgets. The panel, its worn
 * iron edge and the sunk places of the slots are one picture too (`T_Inventory_Panel`, `tools/inventory_pictures.py`).
 *
 * WHAT IS WRITTEN EVERY FRAME is the piece on the cursor and the cells under it. Everything else is written when what is carried, worn
 * or held has changed, and four times a second for pictures that have come in since.
 *
 * THE WIDGET ITSELF IS NOT HIT-TESTABLE AND ITS PIECES ARE. SelfHitTestInvisible exempts this widget and not its children, so a piece can
 * be hovered and shows its tool tip. The click still reaches the game: a UBorder binds no mouse handler, so the event carries on to the
 * viewport, where the controller asks `CursorIsOverPanel` and then what lies there. Only the figure takes the mouse itself, to be turned.
 *
 * NOTHING HERE DECIDES ANYTHING: colours, words, sizes and which cells a held piece takes are static functions of the two classes above
 * and of the bag, which a test can ask.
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
	 * The number of the piece the cursor is over, in the grid or beside the bag, or INDEX_NONE. Asked of Slate's own geometry, which
	 * is empty until the widget has been painted; the automation command passes -nullrhi, so no test reaches it.
	 */
	int32 CarriedSlotUnderCursor(const FVector2D& ViewportPoint) const;

	/** Whether the cursor is over the grid while `Held` is on it, and the cell that piece's top left corner would come to. */
	bool LandingCornerUnderCursor(const FVector2D& ViewportPoint, const FCataclysmItem& Held, FIntPoint& OutCorner) const;

	/** Whether the cursor is over the sort button, which is there on the gear tab. */
	bool SortUnderCursor(const FVector2D& ViewportPoint) const;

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
	 * Shows what a piece's widget holds: its item's picture alone when the base has one, and otherwise the words. The name of an item
	 * with a picture is in its tool tip.
	 *
	 * @param Base  the item's base, or none for a material, a gem and a piece that is on the cursor
	 * @param Cells  the piece's cells, which choose between the square and the upright picture
	 * @param RoomPx  the room inside the frame, which the picture fills as far as its shape allows
	 */
	static void ShowContents(const FCataclysmInventoryCellWidgets& Widgets, FName Base, FIntPoint Shaped, const FVector2D& RoomPx,
							 const FString& Words);

	/** The line last given to `ShowPressLine`, shown or not. */
	const FString& LastPressLine() const { return PressLineText; }

	/**
	 * The actor a comparison gathers stats onto, spawned the first time one is
	 * needed and kept until the screen goes. Issue #832. Null with no world.
	 * Public so a test can ask what a closed screen leaves of it.
	 */
	ACataclysmComparisonStandIn* StandInForComparing();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** The figure's stage is made when the screen opens and gone when it closes. */
	virtual void NativeConstruct() override;

	/** Refreshes from whatever the possessed pawn carries and wears. A native UUserWidget does tick. */
	virtual void NativeTick(const FGeometry& MyGeometry,
							float InDeltaTime) override;

	/** Destroys the comparison's stand-in, which lives only as long as the screen. Issue #832. */
	virtual void NativeDestruct() override;

private:
	/** What a refresh reads, each table once. */
	struct FTables;

	/** Builds everything. Runs once. */
	void BuildTree();

	/** The stacks' tabs, their pager and the lines and the button under the bag. Called from BuildTree. */
	void BuildStacks(UCanvasPanel* Board);
	void BuildFoot(UCanvasPanel* Board);

	/** Puts a widget at a place on a canvas. */
	static UCanvasPanelSlot* PutOn(UCanvasPanel* Canvas, UWidget* Widget, const FVector2D& At, const FVector2D& SizePx, int32 Above = 0);

	UTextBlock* MakeText(const TCHAR* Name, const FString& Words, int32 FontPx, const FLinearColor& Colour);

	/**
	 * The widgets of one piece or stack, built and not yet placed anywhere.
	 *
	 * @param bTakesPartInHitTesting  false for the piece on the cursor. Every widget of it is then made SelfHitTestInvisible one by
	 *        one: it is drawn exactly where the cursor is, and the piece beneath would never be hovered.
	 */
	FCataclysmInventoryCellWidgets MakeCell(bool bTakesPartInHitTesting);

	/** Writes a piece or a stack: colour, frame, ground, picture or words, and count. */
	void WriteCell(const FCataclysmInventoryCellWidgets& Widgets, const FCataclysmCarriedSlot& Carried, ECataclysmCellLook Look,
				   FIntPoint Shaped, const FVector2D& SizePx, const FTables& Tables) const;

	/** The pieces of the bag and those beside it, in the grid. A widget for each number, made when the bag first has one more. */
	void RefreshPieces(const UCataclysmInventoryComponent* Inventory, const FTables& Tables);

	/** Makes the tool tip of the piece under the mouse, when that is another one or what is worn has changed. The other pieces have none. */
	void TellOfThePieceUnderTheMouse(const UCataclysmInventoryComponent* Inventory, UCataclysmEquipmentComponent* Equipment,
									 const UAbilitySystemComponent* Abilities);

	/** The worn gear. `bToolTips` only when what is worn has changed: a new tool tip every frame never shows. Issue #1192. */
	void RefreshGear(const UCataclysmEquipmentComponent* Equipment, const FTables& Tables, bool bToolTips);

	/** Which of these the cursor is over, or INDEX_NONE. One that is not shown is passed over: it keeps the place it had. */
	int32 IndexOfCellUnderCursor(
		const TArray<FCataclysmInventoryCellWidgets>& From,
		const FVector2D& ViewportPoint) const;

	/** Whether the cursor is over a widget as it was last painted. */
	bool IsUnderCursor(const UWidget* Widget, const FVector2D& ViewportPoint) const;

	/** The bag of the pawn this screen's player has. */
	const UCataclysmInventoryComponent* InventoryOfThePawn() const;

	/** Moves the held piece to the cursor and colours the cells it would take. Called from NativeTick, every frame. */
	void PlaceHeldItem(const UCataclysmInventoryComponent* Inventory);

	/**
	 * Fills the materials tab or the gems tab, whichever is shown, and the two tab names. Issue #2849.
	 *
	 * THE GEMS TAB PAGES: one page of cells, `UCataclysmInventoryScreen::GemStacksPerPage`, built once, showing the
	 * stacks of the page shown; the cells past the last stack are hidden. The materials tab has one cell per crafting
	 * material, built once.
	 */
	void RefreshStacks(const UCataclysmInventoryComponent* Inventory, const FTables& Tables, bool bToolTips);

	/** Writes one stack's cell, and its tool tip when `bToolTip`. */
	void WriteStackCell(const FCataclysmInventoryCellWidgets& Widgets, const FCataclysmCarriedSlot& Stack, const FTables& Tables,
						bool bToolTip);

	/** The panel behind everything. What CursorIsOverPanel measures. */
	UPROPERTY()
	TObjectPtr<UBorder> Panel = nullptr;

	/** The pictures of the screen's own, each laid over plain colour and shown when it has loaded. */
	UPROPERTY()
	TObjectPtr<UImage> PanelPicture = nullptr;

	UPROPERTY()
	TObjectPtr<UImage> GridPicture = nullptr;

	UPROPERTY()
	TObjectPtr<UImage> VeilPicture = nullptr;

	UPROPERTY()
	TObjectPtr<UImage> SortPicture = nullptr;

	/** Where the figure stands and is turned, and its stage while the screen is open. */
	UPROPERTY()
	TObjectPtr<UCataclysmFigureArea> FigureArea = nullptr;

	TWeakObjectPtr<ACataclysmFigureStage> FigureStage;

	/** What a press said, above the panel, and its backing. Issue #837, slice 3. At no opacity while nothing is shown. */
	UPROPERTY()
	TObjectPtr<UBorder> PressLineBacking = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> PressLine = nullptr;

	/** The line `ShowPressLine` was given, and the world second it was. */
	FString PressLineText;
	double PressLinePostedAt = 0.0;

	/** The names of the three tabs in `ECataclysmInventoryTab`'s order, each with the line under it that shows which is open. */
	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> TabNames;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> TabLines;

	UPROPERTY()
	TObjectPtr<UTextBlock> Gold = nullptr;

	/** Under the bag: the help and the count, or in their place what stands beside the bag; and the sort button. */
	UPROPERTY()
	TObjectPtr<UTextBlock> Help = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> Count = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> BesideLine = nullptr;

	UPROPERTY()
	TObjectPtr<UBorder> SortButton = nullptr;

	/** The bag's grid and everything on it; the pieces beside the bag lie on it too, under the grid. */
	UPROPERTY()
	TObjectPtr<UCanvasPanel> BagGrid = nullptr;

	/** One for each entry of `UCataclysmInventoryComponent::GetSlots`, collapsed for an empty one. */
	UPROPERTY()
	TArray<FCataclysmInventoryCellWidgets> Cells;

	/** The worn gear, one for each ECataclysmGearSlot in its order. */
	UPROPERTY()
	TArray<FCataclysmInventoryCellWidgets> GearCells;

	/** The cells the held piece would take. */
	UPROPERTY()
	TObjectPtr<UImage> Landing = nullptr;

	/**
	 * The piece on the cursor, over everything else. Issue #878. BUILT ONCE and shown by opacity, so lifting a piece and putting it
	 * down creates no widget; and in neither list above, so the cursor never finds it.
	 */
	UPROPERTY()
	FCataclysmInventoryCellWidgets HeldCell;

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

	/** The gems tab's page shown, from 1, and the one last drawn. */
	int32 GemPage = 1;
	int32 LastGemPageDrawn = 0;

	/** The tab whose grid is shown. */
	ECataclysmInventoryTab Shown = ECataclysmInventoryTab::Gear;

	/**
	 * What was last written: whose bag, `ChangeCount` of the bag and of the worn gear, what was held, the slot a floor switched off, the
	 * tab shown, the screen's scale, and how many loads had ended. A refresh with the same eight writes nothing.
	 */
	struct FWritten
	{
		TWeakObjectPtr<const UCataclysmInventoryComponent> Bag;
		int32 Carried = 0;
		int32 Worn = 0;
		int32 Held = INDEX_NONE;
		ECataclysmGearSlot Disabled = ECataclysmGearSlot::Count;
		ECataclysmInventoryTab Tab = ECataclysmInventoryTab::Gear;
		float Scale = 0.0f;
		int32 LoadsEnded = 0;
	};
	FWritten Written;

	/** Whether anything was written yet. The first refresh writes everything. */
	bool bWritten = false;

	/** Seconds since anything was written: pictures come in one after the other while the screen is open. */
	float SinceWritten = 0.0f;

	/** The piece whose tool tip was made: its number, what it was, and `ChangeCount` of the gear it is compared with. */
	struct FTip
	{
		int32 Piece = INDEX_NONE;
		FCataclysmItem Item;
		int32 Worn = 0;
		/** Whether a piece was lifted then: no words are shown meanwhile. */
		bool bLifted = false;
	};
	FTip Tip;

	/** Where the held piece would land, worked out when the cell under it or the bag changes. */
	struct FLanding
	{
		int32 Held = INDEX_NONE;
		int32 Carried = INDEX_NONE;
		FIntPoint Corner = FIntPoint(INDEX_NONE, INDEX_NONE);
	};
	FLanding Landed;

	/** See `StandInForComparing`. Weak, because a level change destroys it with the world. */
	TWeakObjectPtr<ACataclysmComparisonStandIn> ComparisonStandIn;
};
