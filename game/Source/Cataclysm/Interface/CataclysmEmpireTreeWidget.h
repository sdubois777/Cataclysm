// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Character/CataclysmPassiveTree.h"
#include "CataclysmEmpireTreeWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UCataclysmChoiceButton;
class UDataTable;
class UImage;
class UPanelWidget;
class UTextBlock;
struct FCataclysmEmpireTreeNodeRow;
struct FCataclysmHeldEmpireTree;

/**
 * The empire upgrade tree screen: see the bank and the tree, buy points, choose a centre capstone's option, respec.
 * Issue #2741, slice 2. `docs/Cataclysm_GDD_v2.md`, Empire-Wide Upgrades.
 *
 * THE CLASS TREE SCREEN'S SHAPE (`UCataclysmPassiveTreeWidget`): the logic and state here in C++, where a headless test
 * reaches them, and the layout in `WBP_EmpireTree`, made by `tools/generate_interface_assets.py`. The arithmetic and
 * every word are `UCataclysmEmpireTreeLayout`'s.
 *
 * THE WHOLE TREE, DRAWN AS THE OWNER BUILT IT, since 2026-11-27 (the owner: "not the beautiful circle json with 4
 * quadrants we built with the passivetreebuilder"). One drawing on the canvas holds every node at the tree file's own
 * position, every edge, and the builder's rings, lines and labels (`DT_EmpireTreeDecorations`). A node is a mark sized
 * by its kind, as on the class tree screen, saying only its spent count, with its name and count beside it on hover.
 * The mouse wheel zooms, the right button pans, and F fits the view. The list offers the whole tree and each branch,
 * each with its points; a branch's view fits the same drawing to that branch. A click on a centre capstone that has
 * opened puts its three options in the list in place of the views.
 *
 * A CHOSEN OPTION IS ON THE SCREEN, AND ITS PURCHASE IS ASKED ABOUT, since 2026-12-02. The owner bought Foundations of
 * the Empire's point not knowing The Aegis of Hope had been chosen on an earlier visit, and ruled "yes, show the chosen
 * option and confirm". Each centre capstone shows its chosen option under its mark, "(not yet active)" until its point
 * is bought, and on its tool tip and hover name; a click to buy that point asks first, with Confirm and Cancel in the
 * list. The options list ends with Back, which leaves it for the views choosing and spending nothing; until then the
 * only way out was a click on another node, which bought a point there. `docs/DECISIONS.md`.
 *
 * IT READS ONE THING AND CHANGES IT THROUGH THREE. The tree and bank are `UCataclysmGameInstance::EmpireTreeHeldBy`'s
 * -- the lethality mode's, or a Solo Self-Found character's own -- and every change goes through
 * `BuyEmpireTreePoint`, `ChooseEmpireTreeOption` or `RespecEmpireTree`, which save, say the PLAY LOOP lines, and refuse
 * during a walk (`EmpireTreeChangeRefusal`). So the screen holds no tree of its own and asks no question about which
 * record holds it.
 *
 * IT OPENS DURING A WALK, TO BE READ. The coordinating session's S2 of 2026-11-18: the map it opens from opens in a
 * dungeon too, and the walk refusal is the line it shows there, under the branch, whenever nothing else was refused.
 *
 * RESPEC TAKES TWO PRESSES, S1 of the same day: the first says what it costs ("Press again to respec: 5 days of the
 * run"), the second does it, and any other press cancels. A respec the rules would refuse says so on the first press
 * and asks for no second. THE BUTTON IS HERE UNTIL THE TRAINER EXISTS: the design puts respec at the capital's Trainer
 * ("Respec class passive skill points, respec attribute points, and respec the empire upgrade tree. Each costs days."),
 * which is not built.
 *
 * EVERY FUNCTION WORKS WITH NO WIDGETS AT ALL, for the class tree screen's reason: the automation command passes
 * `-nullrhi`, so a test can make this class but not its Blueprint, and every bound pointer is null in a test.
 */
UCLASS()
class CATACLYSM_API UCataclysmEmpireTreeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Which view is shown: `UCataclysmEmpireTreeLayout::WholeTreeView`, a branch's name, or
	 *  `UCataclysmEmpireTree::CentreBranch`. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FString GetShownBranch() const { return ShownBranch; }

	/** Show this view: fit the drawing to the whole tree or to one branch. Clears the last refusal and the respec's
	 *  first press. @return false for a name no view has. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	bool ShowBranch(const FString& Branch);

	/** The nodes drawn: every node of the tree, whichever view is shown, branch by branch in
	 *  `UCataclysmEmpireTree::BranchNames`'s order and each in the order `UCataclysmEmpireTree::NodesIn` gives. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	TArray<FName> ShownNodes() const;

	/** Buy one point in a node through the game instance, and redraw. `RefusalText` says why when refused. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	bool BuyPoint(FName Node);

	/** Choose one of a centre capstone's options through the game instance, and redraw. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	bool ChooseOption(FName Node, int32 Option);

	/** Take Imperial Prowess's extra option -- one more option of an earlier centre milestone -- through the game
	 *  instance, and redraw. Issue #2741 slice 8. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	bool ChooseExtraOption(FName Node, int32 Option);

	/** Whether the options in the list are offered as Imperial Prowess's extra option rather than as the choice. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	bool IsChoosingAnExtraOption() const { return bChoosingExtraOption; }

	/**
	 * What a click on a node means: on a bought keystone that offers a choice (Auto-Loot, 2026-12-30), its options are put
	 * in the list, and buying it does the same; on a centre capstone that has opened and awaits a choice, its three options are put
	 * in the list (and nothing is bought); on an earlier centre milestone while Imperial Prowess's extra option is open
	 * there, its options are put in the list as that extra option (issue #2741 slice 8); on a centre capstone whose option
	 * is chosen and whose point the rules would sell, the list asks "Buy <capstone> with <option>?" with Confirm and
	 * Cancel, and nothing is bought (the owner, 2026-12-02); on any other node, a point is bought. Public so a test can
	 * drive the click, for the reason `UCataclysmPassiveTreeWidget::TouchNode` gives.
	 *
	 * @return true when a point was bought, the options were put in the list, or the purchase was asked about
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	bool TouchNode(FName Node);

	/**
	 * A press of the Respec button. The first press asks for a second, saying what it costs; the second respecs through
	 * `UCataclysmGameInstance::RespecEmpireTree`. A respec the rules refuse is refused on the first press.
	 *
	 * SINCE ISSUE #2857 the first press also says, in `RefusalText`'s line, which dungeons' timers run out within the
	 * respec's days (`UCataclysmEmpireMapLayout::TimersRunningOutText`), and the second what those days did when they did
	 * anything (`UCataclysmGameInstance::CapitalDaysAccount`), as the forge's crafts do.
	 *
	 * A SECOND PRESS ON ANOTHER DAY OF THE RUN ASKS AGAIN, and opening the screen again cancels the first press, as on the
	 * two screens of `FCataclysmRespecButton`. 2026-12-21.
	 *
	 * @return true only on the press that respecced
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	bool PressRespec();

	/** Whether the Respec button is waiting for its second press. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	bool IsAwaitingTheSecondRespecPress() const { return bAwaitingTheSecondRespecPress; }

	/** The node whose options are in the list, a centre capstone or Auto-Loot, or none. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FName GetCapstoneAwaitingAChoice() const { return ChoosingOptionFor; }

	/**
	 * What a press of one of the list's entries does: a view shows it; an option is chosen, and its capstone's point is
	 * then asked about at once, or the line says why it cannot be bought now (since 2026-12-03, the owner's "Choose, then
	 * ask at once"); Imperial Prowess's extra option is taken and asks nothing; Back leaves a capstone's options for the
	 * views, choosing and spending nothing; Confirm buys the capstone point asked about, and Cancel puts the views back
	 * without buying it, the option still chosen.
	 *
	 * PUBLIC SO A TEST CAN PRESS THE LIST, for the reason `TouchNode` is: `HandleBranchClicked` is bound by reflection to
	 * buttons no headless test can reach, and is one line calling this.
	 *
	 * @return true when the press did what its entry names; false for a refused choice or purchase, or an entry the
	 *         list does not hold now
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	bool PressListEntry(FName Value);

	/**
	 * The centre capstone whose point the list is asking whether to buy ("Buy Foundations of the Empire with The Aegis of
	 * Hope?", with Confirm and Cancel), or none. The owner, 2026-12-02: "yes, show the chosen option and confirm".
	 *
	 * SET BY A CLICK ON A CENTRE CAPSTONE WITH AN OPTION CHOSEN AND ITS POINT NOT BOUGHT, or by a press of one of its
	 * options in the list, chosen or chosen again (since 2026-12-03), when the purchase would be allowed
	 * (`UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint`). A purchase the rules refuse asks nothing: the
	 * click shows the refusal at once, as any other node's does. CLEARED BY ANY OTHER PRESS: another node, a view,
	 * Respec, Back, Cancel or Confirm.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FName GetPurchaseAwaitingConfirmation() const { return ConfirmingPurchaseOf; }

	/** What the list holds now, in order: the six views; a capstone's three options and Back; or Confirm and Cancel. For
	 *  tests, and what `FillList` draws. */
	TArray<FName> ListValues() const;

	/**
	 * What is drawn under a centre capstone's mark: its chosen option's name, "(not yet active)" after it while the
	 * capstone's point is not bought (`UCataclysmPassiveTreeLayout::ChosenOptionCaption`). Empty for a node that is no
	 * centre capstone, or one with no option chosen. Shown whether or not the point is bought, so a choice made on an
	 * earlier visit is on the screen (the owner bought Foundations of the Empire's point on 2026-12-02 not knowing The
	 * Aegis of Hope had been chosen on 2026-11-30).
	 */
	FString ChosenOptionCaptionFor(FName Node) const;

	/** A capstone option as a value the list's buttons can carry, and back; `UCataclysmPassiveTreeWidget`'s scheme. */
	static FName OptionValue(int32 Option);
	static int32 OptionFromValue(FName Value);

	//~ What the screen says, through `UCataclysmEmpireTreeLayout`.

	/** The bank, or why there is no tree to show. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FText BankText() const;

	/** The view shown and the points in it and in the tree. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FText BranchText() const;

	/**
	 * Why the last thing tried was refused; when nothing was, the walk refusal during a walk; else empty. A Respec press
	 * puts its warning and its account of the days here too (`PressRespec`, issue #2857).
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FText RefusalText() const;

	/** What the Respec button says. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FText RespecText() const;

	/** What the line under the branch says about the last node touched or hovered, or the capstone being decided. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FText DescriptionText() const;

	/** The days a respec would take off the run now: the run's death cost; 0 with no run, and 0 while the free respec
	 *  is unused. */
	int32 RespecDaysNow() const;

	/** Whether the next respec of the tree the character playing has is free: the one of 2026-12-30, unused. */
	bool HasAFreeRespec() const;

	/** Rewrite every bound widget from the current state. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	void RefreshDisplay();

	/** Use these tables rather than the generated ones. For tests. A null decoration table means the generated one. */
	void SetTables(const UDataTable* InNodeTable, const UDataTable* InEdgeTable,
				   const UDataTable* InDecorationTable = nullptr);

	//~ Looking around the view, as on the class tree screen.

	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	float GetZoom() const { return Zoom; }

	UFUNCTION(BlueprintPure, Category = "Cataclysm|EmpireTree")
	FVector2D GetFocus() const { return Focus; }

	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	void ZoomBy(float Notches);

	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	void PanBy(FVector2D Pixels);

	/** Put the whole of the view shown inside the panel: every node and the outermost ring for the whole tree, one
	 *  branch's nodes for a branch. What opening the screen does, what choosing a view does, and what F does. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|EmpireTree")
	void FitToBranch();

	/** Where a node's mark sits on the panel, its centre, at the current zoom and focus: `NodeCentreOnPanel`, the
	 *  function that places the button. For tests. */
	FVector2D NodeScreenPositionForTests(FName Node) const;

	/** How big a node's mark is drawn on the panel now: `MarkSizeOnPanel`, the function that sizes the button. For
	 *  tests. */
	FVector2D NodeMarkSizeForTests(FName Node) const;

	/** What is drawn beside the mark of the node hovered or selected: its name and count, or nothing. */
	FString NodeNameCaptionText() const;

	//~ UUserWidget
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	//~ End UUserWidget

	/**
	 * Read the tree of the character playing in this world rather than in the owning player's. FOR TESTS: a widget a
	 * headless test makes has no owning player, and `EmpireTreeHeldBy` needs a world with a character in it.
	 */
	void SetWorldContextForTests(UObject* InContext);

	/** Say how big the panel is instead of asking Slate. For tests; zero puts it back to asking. */
	void SetPanelSizeForTests(FVector2D Size);

	/** How the node buttons for the view shown are described, for a test that made its own button. */
	void DescribeNodeButtonForTests(UCataclysmChoiceButton& Button, FName Node);

	/** What the cursor over a node's mark does, for a test: the description is of that node, and nothing is bought. */
	void HoverNodeForTests(FName Node);

protected:
	/** Where the six views' buttons go, each with its points, or a capstone's three options while one is being decided. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> BranchBox;

	/** Where the view is drawn: one button per node, one line per edge. Filled by this class. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> GraphCanvas;

	/** The bank. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BankLabel;

	/** The view and the points in it. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BranchLabel;

	/** What the node under the cursor, or the last touched, says. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionLabel;

	/** Why the last thing tried was refused. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RefusalLabel;

	/** The Respec button, and the words on it. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RespecButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RespecLabel;

	/** Closes the screen (`ACataclysmPlayerController::ToggleEmpireTree`). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CloseButton;

	/** The screen's background, which this class makes opaque and the preview's colour. Optional: the screen works
	 *  without one, and a Widget Blueprint made before 2026-11-27 has it under this name. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Backdrop;

	/** The screen's heading, decoration and so optional, as on the class tree screen. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleLabel;

	/** What one entry in either list is drawn as, and each node. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|EmpireTree")
	TSoftClassPtr<UCataclysmChoiceButton> ChoiceButtonClass =
		TSoftClassPtr<UCataclysmChoiceButton>(FSoftObjectPath(TEXT("/Game/Interface/WBP_ChoiceButton.WBP_ChoiceButton_C")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|EmpireTree")
	FText Title = NSLOCTEXT("Cataclysm", "EmpireTreeTitle", "Empire upgrade tree");

	/** The colour an edge is drawn in, quieter than a node, as on the class tree screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|EmpireTree")
	FLinearColor EdgeColour = FLinearColor(0.35f, 0.39f, 0.44f, 1.0f);

	/** The name beside the mark of the node hovered or selected, added after the nodes so it is drawn over them. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NodeNameLabel;

	/** One label under each centre capstone's mark, saying its chosen option (`ChosenOptionCaptionFor`), and the capstone
	 *  each is for. Plain text made here, as `NodeNameLabel` is: no Widget Blueprint holds them. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ChosenOptionLabels;

	UPROPERTY(Transient)
	TArray<FName> ChosenOptionLabelNodes;

private:
	UFUNCTION()
	void HandleBranchClicked(FName Value);

	UFUNCTION()
	void HandleNodeClicked(FName Node);

	UFUNCTION()
	void HandleNodeHovered(FName Node);

	UFUNCTION()
	void HandleRespecClicked();

	UFUNCTION()
	void HandleCloseClicked();

	const UDataTable* NodeTable() const;
	const UDataTable* EdgeTable() const;
	const UDataTable* DecorationTable() const;

	/** The points spent in a view: the whole tree's, or one branch's. */
	int32 SpentInView(const FString& View) const;

	/** What `EmpireTreeHeldBy` is asked with: the test's context, else this widget. */
	const UObject* Context() const;

	/** The tree held, as `EmpireTreeHeldBy` answers it; false with nothing held. */
	bool Held(FCataclysmHeldEmpireTree& OutHeld) const;

	/** The tree held, or an empty one when there is none. */
	const FCataclysmPassiveAllocation& Allocation() const;

	/** `ChoiceButtonClass` loaded, or null with one complaint in the log. */
	UClass* LoadedChoiceButtonClass();

	/** Fill the list with the six views, or with a capstone's three options while one is being decided. */
	void FillList();

	/** Make the drawing once: the rings, lines and labels, one line per edge, one button per node, and the name. */
	void BuildGraph();

	/** Move everything drawn to where it belongs at the current zoom and focus, and relabel the nodes. */
	void PlaceGraph();

	/** Put the name of the node hovered or selected beside its mark. */
	void PlaceNodeName();

	/** Where a node's mark is centred on the panel: its file position through the one focus and zoom every node shares.
	 *  The only place a node is placed, so a test reads what the screen does. */
	FVector2D NodeCentreOnPanel(const FCataclysmEmpireTreeNodeRow& Row) const;

	/** How big a node's mark is on the panel: its kind's mark, the whole tree's mark scale, and the zoom. */
	FVector2D MarkSizeOnPanel(const FCataclysmEmpireTreeNodeRow& Row) const;

	/** One node's label, whether it is drawn dimmed, and the reason on its tool tip. */
	void DescribeNodeButton(UCataclysmChoiceButton& Button, FName Node);

	/** The canvas's size in pixels, the test's, or a sensible guess before Slate has laid it out. */
	FVector2D CanvasSize() const;

	FString ShownBranch;
	FString LastRefusal;
	FName LastTouched;
	/** What the description described last, for `UCataclysmPassiveTreeWidget::ShowFromTheTopWhenItIsAnother`. */
	FString LastDescribed;
	/** And what the refusal's text said last. */
	FString LastRefusalShown;
	bool bAwaitingTheSecondRespecPress = false;

	/** The run's day when the first press of Respec asked. */
	int32 RespecAskedOnDay = INDEX_NONE;

	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> Nodes;

	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> Edges;

	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> Decorations;

	UPROPERTY(Transient)
	TSubclassOf<UCataclysmChoiceButton> ResolvedChoiceButtonClass;

	UPROPERTY(Transient)
	TObjectPtr<UObject> ContextForTests;

	bool bComplainedAboutTheChoiceButtonClass = false;

	float Zoom = 1.0f;
	FVector2D Focus = FVector2D::ZeroVector;
	FVector2D FittedAgainst = FVector2D::ZeroVector;
	FVector2D PanelSizeForTests = FVector2D::ZeroVector;

	/** Whether the canvas holds the drawing, and how large the marks may be drawn (`MarkScaleFor`). Built once: every
	 *  view draws the same tree. */
	bool bGraphBuilt = false;
	float BuiltMarkScale = 1.0f;

	UPROPERTY(Transient)
	FName ChoosingOptionFor;

	/** Whether `ChoosingOptionFor`'s options are offered as Imperial Prowess's extra option. Issue #2741 slice 8. */
	UPROPERTY(Transient)
	bool bChoosingExtraOption = false;

	/** See `GetPurchaseAwaitingConfirmation`. */
	UPROPERTY(Transient)
	FName ConfirmingPurchaseOf;

	/** Whether a click on a capstone with this node should ask before buying: a centre capstone, an option chosen, its
	 *  point not bought, and a purchase the rules would allow. */
	bool AsksBeforeBuying(FName Node) const;

	/** Put the chosen option's name under each centre capstone's mark. */
	void PlaceChosenOptionLabels();

	/** Write the description of the node shown now, from its first line when it is another node. */
	void ShowDescription();

	/**
	 * Whether the press being handled came from one of the list's own buttons, and whether the list must be rebuilt on
	 * the next frame because of it.
	 *
	 * BACK, CONFIRM AND CANCEL CHANGE WHAT THE LIST HOLDS, and the list is the panel their button lives in. Emptying a
	 * panel from inside its own child's click tears down the widget whose event is still being dispatched (the hazard
	 * `FillList` was written around), so a press from the list marks the rebuild and `NativeTick` does it.
	 */
	bool bPressingTheList = false;
	bool bListRebuildPending = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCataclysmChoiceButton>> NodeButtons;

	UPROPERTY(Transient)
	TArray<FName> NodeButtonNames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> EdgeImages;

	TArray<TPair<FName, FName>> EdgeEnds;

	/** The rings and lines, one straight piece each, and their two ends in the tree's units and thickness. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> DecorationPieces;

	TArray<TPair<FVector2D, FVector2D>> DecorationPieceEnds;
	TArray<float> DecorationPieceThickness;

	/** The labels, each with its centre in the tree's units and its size. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> DecorationLabels;

	TArray<FVector2D> DecorationLabelCentres;
	TArray<float> DecorationLabelSizes;

	FVector2D DragFrom = FVector2D::ZeroVector;
	bool bDragging = false;
};
