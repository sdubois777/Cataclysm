// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Character/CataclysmPassiveTree.h"
#include "Player/CataclysmBuildRespec.h"
#include "CataclysmPassiveTreeWidget.generated.h"

class UButton;
class ACataclysmPlayerState;
class UCanvasPanel;
class UCataclysmChoiceButton;
class UDataTable;
class UPanelWidget;
class UTextBlock;

/**
 * The passive class tree screen: see the points, and spend them.
 *
 * `docs/Cataclysm_GDD_v2.md`, the Passive Class Trees section. Part of issue #50.
 *
 * THE SECOND SCREEN BUILT THE WAY `docs/DECISIONS.md` DECIDED ON 2026-08-24, and
 * the same split as the character creator: the logic and the state here in C++,
 * where a diff shows them and a headless test can reach them, and the layout in
 * `WBP_PassiveTree` under `game/Content/Interface/`.
 *
 * WHAT IT DRAWS, STATED PLAINLY: the tree as a graph, each node at its authored
 * position and a line along each edge, fitted to the panel, zoomed by the wheel
 * and panned by a drag (issue #937; it was a list before that). SINCE
 * 2026-11-24 EACH NODE IS A MARK SIZED BY ITS KIND -- an ordinary node, a larger
 * keystone, a wide vow -- so the shape a tree is laid out in reads on screen.
 * A spent node shows its count on its mark; the node hovered or last selected
 * shows its name and count beside its mark. Every node was a 150 by 44 labelled
 * box until then, and the boxes hid the shape.
 *
 * WHY EVERY FUNCTION WORKS WITH NO WIDGETS AT ALL. The automation command in
 * `tools/unreal_build.py` passes `-nullrhi` and runs with no editor, so a test
 * can construct this class but cannot give it a Blueprint, and every bound
 * pointer is therefore null in a test. Each is checked before it is touched.
 *
 * WHAT A SPENT POINT IS WORTH IS NOT SHOWN, THOUGH 26 NODES NOW HAVE A NUMBER.
 * Each row carries the node's own description, which is the sentence a player
 * reads; the screen does not say which nodes are backed by an authored effect
 * and which are still words only. That is worth showing and is not built:
 * 26 of the 293 nodes grant something, so a player spending on one of the other
 * 267 gets nothing and the screen gives them no way to tell. Issues #936 and
 * #939.
 */
UCLASS()
class CATACLYSM_API UCataclysmPassiveTreeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Which tree is being looked at. Empty until one is chosen. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	FString GetShownTree() const { return ShownTree; }

	/**
	 * Look at this tree, which must be one the screen lists (`ListedTrees`).
	 *
	 * A TREE THE SCREEN DOES NOT LIST IS REFUSED: false, one line in the log, and the tree shown stays as it was. Ruled
	 * by the coordinating session, 2026-11-28 (issue #2984). Until then any tree could be looked at, so a player could
	 * read what another weapon's trees offered; the owner chose to list only the trees the character has access to.
	 *
	 * @return false for a name no tree has, or a tree the screen does not list
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool ShowTree(const FString& Tree);

	/** Every tree there is, in alphabetical order. The screen lists only `ListedTrees` of them. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	TArray<FString> AllTrees() const;

	/**
	 * The trees the screen lists, in alphabetical order: those whose damage type is on a worn weapon, and those
	 * holding points. The project owner, 2026-11-28 (issue #2984). `ACataclysmPlayerState::ListedTrees`; none with no
	 * player state.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	TArray<FString> ListedTrees() const;

	/** What the screen says when it lists no tree: no weapon worn and no point spent. Ruled 2026-11-28 (#2984). */
	static const TCHAR* NoTreeListedText;

	/** Which of them this character's damage type unlocks. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	TArray<FString> ReachableTrees() const;

	/** The nodes of the tree being looked at, in the order shown. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	TArray<FName> ShownNodes() const;

	/**
	 * Put a point into a node, and redraw.
	 *
	 * @return false and changes nothing when the character has no player state,
	 *         or when the spend was refused. `RefusalText` then says why.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool SpendInto(FName Node);

	/** Take one of a capstone's three options, and redraw. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool ChooseOption(FName Node, int32 Option);

	/**
	 * What clicking a node on the graph means.
	 *
	 * TWO THINGS A CLICK CAN MEAN, AND UNTIL ISSUE #1064 IT ONLY EVER MEANT ONE.
	 * `HandleNodeClicked` called `SpendInto` and nothing else, so clicking a
	 * capstone always tried to spend a point -- which is refused until one of
	 * its three options is taken. Nothing on the screen ever called
	 * `ChooseOption`, so no capstone in any tree could be taken from the screen
	 * at all. The project owner crossed the first capstone's threshold and found
	 * it still drawn as locked.
	 *
	 * A CLICK ON A CAPSTONE THAT HAS OPENED NOW OFFERS ITS THREE OPTIONS instead
	 * of spending, and a click on anything else spends as it always did. Since
	 * 2026-12-02 the options are left by the list's Back entry; a click on another
	 * node still leaves them too, and spends into that node as it always did.
	 *
	 * IT NEVER COMMITS A CHOICE. The choice is permanent -- every capstone's own
	 * description says so -- so a player has to see the three names and pick
	 * one, which is a second click.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT. `HandleNodeClicked` is private and bound by
	 * reflection to a button that no headless test can press, which is why a
	 * click path that could never take a capstone went unnoticed: the two
	 * existing screen tests call `SpendInto` and `ChooseOption` directly and
	 * neither goes near the decision between them.
	 *
	 * @return true when the click did something -- a point was spent, or the
	 *         options were opened
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool TouchNode(FName Node);

	/**
	 * The capstone whose three options are being shown, or none.
	 *
	 * WHERE THEY ARE SHOWN. In the tree list, in place of the tree names,
	 * because that is the only other list of buttons on this screen and building
	 * a third would be more machinery than the decision needs. Clicking any node
	 * on the graph puts the tree names back.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	FName GetCapstoneAwaitingAChoice() const { return ChoosingOptionFor; }

	/**
	 * Press the tree list's entry carrying `Value`, as a click on it does: a tree's name shows that tree, an option
	 * asks before it is taken, Confirm takes it, Cancel goes back to the three options, and Back goes back to the tree
	 * names choosing and spending nothing.
	 *
	 * A CAPSTONE'S OPTION IS ASKED ABOUT BEFORE IT IS TAKEN, AND THE OPTIONS CAN BE LEFT, since 2026-12-02. The project
	 * owner: "yeah do the same with the class passive capstones as well. All of these screens will change at a later
	 * point, but for testing it would be nice. Right now when you pick a capstone, it doesn't let you exit the capstone
	 * options and you have to click a random passive node to get back to the screen with all of the class options so
	 * you can spec into another tree". On this screen taking the option is the purchase -- it spends the capstone's
	 * point with it (issue #1075) -- so the question, "Buy <capstone> with <option>?", is asked on the option's press.
	 * An option the rules would refuse, and any option of a capstone whose option is already taken, is not asked about:
	 * the press goes straight to `ChooseOption`, which says why or does nothing new.
	 *
	 * PUBLIC SO A TEST CAN PRESS IT; `HandleTreeClicked` is bound by reflection to buttons no headless test can reach.
	 *
	 * @return true when the press did what it names: a tree shown, a question asked, the option taken, or a Cancel or
	 *         Back that had something to leave
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool PressListEntry(FName Value);

	/**
	 * A press of the Respec button (`FCataclysmRespecButton`): the first asks, naming the days and the dungeons whose
	 * timers run out within them; the second gives every point of every class tree back and takes the days off the run.
	 * Any other press on this screen cancels it. `RefusalText` says what either has to say. 2026-12-21.
	 *
	 * @return true only on the press that respecced
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	bool PressRespec();

	/** Whether the Respec button is waiting for its second press. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	bool IsAwaitingTheSecondRespecPress() const { return RespecPresses.IsAwaitingTheSecondPress(); }

	/** What the Respec button says. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	FText RespecText() const { return RespecPresses.Label(State()); }

	/** The option of `GetCapstoneAwaitingAChoice` whose taking is being asked about, or 0. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	int32 GetOptionAwaitingConfirmation() const { return ConfirmingOption; }

	/** What the tree list holds right now, in order: the listed trees, or a capstone's options and Back, or Confirm,
	 *  Cancel and Back while an option's taking is asked about. A headless test has no list to read. */
	TArray<FName> ListValues() const;

	/**
	 * What is drawn under `Node`'s mark: its taken option's name, "(not yet active)" after it while the capstone's point
	 * is not in. Empty for a node that is not a capstone or whose option is not taken. The owner, 2026-12-02.
	 */
	FString ChosenOptionCaptionFor(FName Node) const;

	/**
	 * A capstone option as a value the tree list's buttons can carry, and back.
	 *
	 * ONE LIST AND ONE HANDLER CARRY BOTH, so the two kinds of value have to be
	 * told apart. A tree's value is its name out of the node table's `Tree`
	 * column -- Masochist, Bulwark -- and an option's begins with a space, which
	 * no tree name can. `OptionFromValue` answers 0 for anything that is not an
	 * option, which is every tree.
	 */
	static FName OptionValue(int32 Option);
	static int32 OptionFromValue(FName Value);

	/**
	 * What the button for `Capstone`'s `Option` says while its options are on offer: its number and name, "(nothing is
	 * written here)" for an option with no name, and for a named option with no row in `EffectTable` the name marked
	 * "(not built yet: it does nothing)" (`UCataclysmPassiveTree::MarkedNotBuiltYet`). The War vow options' second
	 * slice, 2026-11-25. Static, so a headless test reads the label the list draws without the list, which only a
	 * Widget Blueprint has.
	 */
	static FString OptionLabelFor(const UDataTable* NodeTable, const UDataTable* EffectTable, FName Capstone,
								  int32 Option);

	//~ What the screen says.

	/** How many points are earned, spent and left. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	FText PointsText() const;

	/** Which tree is shown, how much is in it, and whether it is reachable. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	FText TreeText() const;

	/** Why the last spend was refused, or empty. Cleared by a spend that works. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	FText RefusalText() const { return FText::FromString(LastRefusal); }

	/** Rewrite every bound widget from the current state. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	void RefreshDisplay();

	/** Use these tables rather than the generated ones. For tests. */
	void SetTables(const UDataTable* InNodeTable, const UDataTable* InEdgeTable);

	//~ Looking around the tree.

	/**
	 * How far the view is scaled. One draws the tree at its authored size.
	 *
	 * FITTED TO THE PANEL WHEN A TREE IS FIRST SHOWN, rather than starting at
	 * one. The Masochist tree is 3,600 units across and a panel is about 2,400
	 * pixels, so a zoom of one would put a third of it off each side and the
	 * player would open the screen looking at the middle of a limb.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	float GetZoom() const { return Zoom; }

	/** Which point of the tree sits in the middle of the panel. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Passives")
	FVector2D GetFocus() const { return Focus; }

	/** Scale the view by this many mouse wheel notches. Positive zooms in. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	void ZoomBy(float Notches);

	/** Move the view by this many pixels of the panel. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	void PanBy(FVector2D Pixels);

	/**
	 * Put the whole of the tree being shown inside the panel.
	 *
	 * WHAT OPENING THE SCREEN DOES, and what the F key does afterwards. A player
	 * who has panned into a limb needs a way back that does not involve
	 * scrolling until something familiar appears.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Passives")
	void FitToTree();

	/**
	 * Move two texts out from under a tree into a column beside it, `TextColumnWidth` wide: `AlwaysSeen` at its top, at most
	 * `AlwaysSeenMostHeight` high, and `Scrolled` in what is left. Each scrolls by itself when it is longer: a respec's warning
	 * names every dungeon whose time runs out meanwhile, which can be more lines than the column has. The empire tree's
	 * screen uses it too. Issue #1080: under the tree, every line of a capstone's options was height taken from the tree, so
	 * it shrank as they opened.
	 *
	 * BEFORE THE SCREEN IS FIRST DRAWN, so from `NativeOnInitialized`: a panel already drawn does not show such a change.
	 * False, and nothing moved, when `Tree` does not stand in a vertical box, which is how the two Blueprints place it.
	 */
	static bool PutTextBesideTheTree(class UWidget* Tree, class UWidget* AlwaysSeen, class UWidget* Scrolled);

	/**
	 * Show `Scrolled`, a text `PutTextBesideTheTree` placed, from its first line when it describes something else than last
	 * time: a scroll box keeps its place when its text changes, so another capstone's options would open part way down.
	 * `What` names what it describes now and `Last` what it described before, which this keeps. Nothing for the same thing,
	 * so pressing an option leaves the reader where they are.
	 */
	static void ShowFromTheTopWhenItIsAnother(class UWidget* Scrolled, const FString& What, FString& Last);

	/**
	 * Put a taken option's name under its capstone's mark, moved sideways where an edge of the panel would cut it off while
	 * the mark is in the panel. The empire tree's screen uses it too.
	 */
	static void PlaceNameUnderAMark(class UTextBlock& Name, const FVector2D& MarkCentre, const FVector2D& MarkSize,
									double PanelWidth);

	/**
	 * Put a node's name beside its mark: to the right, or to the left where the panel's right edge would cut it off, since
	 * the panel draws nothing outside itself. The empire tree's screen uses it too.
	 */
	static void PlaceNameBesideAMark(class UTextBlock& Name, const FVector2D& MarkCentre, const FVector2D& MarkSize,
									 double PanelWidth);

	/** How wide that column is, and how far from the tree, in the units of a 1080 screen. */
	static constexpr float TextColumnWidth = 400.0f;
	static constexpr float TextColumnGap = 24.0f;

	/** The most height the text that is always seen takes: about half the column at the largest interface size, 150%. */
	static constexpr float AlwaysSeenMostHeight = 240.0f;

	//~ UUserWidget
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;

	/**
	 * Fit the tree again when the panel it is drawn on has changed size.
	 * Issue #1078.
	 *
	 * THE ONLY THING ON THIS SCREEN THAT NEEDS A FRAME. Everything else happens
	 * because a player clicked, and a panel's size changes without anybody
	 * clicking: a window can be resized, and until issue #1080 the description
	 * stood below the tree and took height from it. `FitToTree` used to run when a different tree
	 * was shown and at no other time, so the graph kept a zoom that no longer
	 * fitted and the panel, which clips to its own bounds, hid whatever fell
	 * outside -- buttons included, which cannot then be pressed.
	 */
	virtual void NativeTick(const FGeometry& MyGeometry,
							float InDeltaTime) override;

	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry,
									  const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry,
										   const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry,
									 const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry,
										 const FPointerEvent& Event) override;
	//~ End UUserWidget

	/**
	 * Read and write this player state rather than the owning player's.
	 *
	 * FOR TESTS, AND THE ENGINE LEAVES NO OTHER WAY. `CreateWidget` refuses a
	 * controller that is not a LOCAL player controller -- "Only Local Player
	 * Controllers can be assigned to widgets" -- and a world built by
	 * `UWorld::CreateWorld` has no game instance, so it can have no local
	 * player. Without this the only thing a headless test could reach is a
	 * widget with no character behind it, and every question this screen answers
	 * is a question about a character.
	 *
	 * IT IS NOT A SECOND SOURCE OF TRUTH. Whatever it is given is the same
	 * player state the owning player would have supplied, and it is only
	 * consulted when there is no owning player.
	 */
	void SetPlayerStateForTests(ACataclysmPlayerState* InState);

	/**
	 * Say how big the panel the tree is drawn on is, instead of asking Slate.
	 * Issue #1078. A size of zero puts it back to asking.
	 *
	 * WHY IT IS NEEDED. A headless test has no geometry, so `CanvasSize` answers
	 * the same stated guess every time and the panel can never appear to change
	 * size -- which is exactly the thing that has to change for the refit to be
	 * worth anything. See the field for the longer version.
	 */
	void SetPanelSizeForTests(FVector2D Size);

	/**
	 * Describe `Button` as this screen describes a tree's button (`bIsTree`) or
	 * a node's, for the character shown. Issue #2064.
	 *
	 * WHY IT IS NEEDED. A headless test has no Widget Blueprint, so the panels
	 * the buttons live in never exist and no button of this screen's can be
	 * reached. This runs the same function the panels run, on a button the test
	 * made, so what it decides is tested and where it is drawn is not.
	 */
	void DescribeButtonForTests(class UCataclysmChoiceButton& Button, FName Value,
								bool bIsTree);

	/**
	 * FOR TESTS: the effect table a node's "not built yet" tool tip reads instead of the loaded one, null for the loaded
	 * one. Since the War weapon skills' slice WS1 (issue #2972, 2026-11-28) gave Colossus its row, no node in the loaded
	 * table is without one, so the test hands the screen a copy with a node's rows taken out.
	 */
	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> EffectTableForTests;

	/** How big the tree's panel is right now, in pixels. For tests. */
	FVector2D PanelSize() const { return CanvasSize(); }

	/** The panel size the current zoom was fitted against. For tests. */
	FVector2D FittedAgainstSize() const { return FittedAgainst; }

	/** How far the view is scaled right now. For tests. */
	float CurrentZoom() const { return Zoom; }

	/**
	 * The name drawn beside the node hovered or last selected, "Shield Mastery  2/3", or empty when none is. Since
	 * 2026-11-24. With "(N add nothing)" after it for a node whose points add nothing, which its mark has no room for.
	 */
	FString NodeNameCaptionText() const;

	/** Where that name's left edge sits on the panel, halfway up it, or zero when no node is captioned. For tests. */
	FVector2D NodeNameCaptionPositionForTests() const;

	/**
	 * Hover `Node` as the cursor would. For tests: the hover handler is bound by reflection to a button no headless
	 * test can reach, as `TouchNode` is public for the click.
	 */
	void HoverNodeForTests(FName Node) { HandleNodeHovered(Node); }

protected:
	/** Where the tree-selector buttons go. Filled by this class. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> TreeBox;

	/**
	 * Where the tree is drawn: one mark per node (a button sized by the node's kind), one line per edge, and the
	 * name of the node hovered or selected.
	 *
	 * A CANVAS PANEL AND NOT A LIST, since issue #937. Every node is placed at
	 * its own authored position, scaled and panned, so the tree keeps the shape
	 * it was drawn in. Which limb a node is on and how far it is from the trunk
	 * are decisions made in `C:\Projects\PassiveTreeCreator`, and a list threw
	 * all of that away.
	 *
	 * THE DESIGNER PLACES THE PANEL AND THIS CLASS FILLS IT. Where the panel
	 * sits, how big it is and what is around it are layout; where a node lands
	 * inside it is arithmetic that no designer could do by hand for 74 nodes.
	 * `UCataclysmPassiveTreeLayout` is that arithmetic and it is covered by
	 * tests.
	 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> GraphCanvas;

	/** Earned, spent and left. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PointsLabel;

	/** Which tree, how much is in it, whether it can be spent in. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TreeLabel;

	/** Why the last thing tried was refused. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RefusalLabel;

	/** What the node under the cursor says it does. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionLabel;

	/** Gives every class passive point back for days of the run, on its second press. 2026-12-21. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RespecButton;

	/** What the Respec button says: its days, and whether it waits for a second press. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RespecLabel;

	/**
	 * The screen's heading. `BindWidgetOptional` because a heading is
	 * decoration, and it is the only optional one for that reason.
	 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleLabel;

	/** What one entry in either list is drawn as. See the character creator's
	 *  property of the same shape for why this is a soft path. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Passives")
	TSoftClassPtr<UCataclysmChoiceButton> ChoiceButtonClass =
		TSoftClassPtr<UCataclysmChoiceButton>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_ChoiceButton.WBP_ChoiceButton_C")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Passives")
	FText Title = NSLOCTEXT("Cataclysm", "PassiveTitle", "Passive tree");

	/**
	 * The colour a dependency line between two nodes is drawn in.
	 *
	 * QUIET ON PURPOSE. The lines are structure and the nodes are the thing
	 * being read, so a line as bright as a node would compete with the words it
	 * is there to connect. `EditAnywhere`, so a designer opening the Blueprint
	 * owns the actual colour: which colour it is is a look, and that a line is
	 * quieter than a node is the judgement.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Passives")
	FLinearColor EdgeColour = FLinearColor(0.35f, 0.39f, 0.44f, 1.0f);

private:
	/** Bound to every tree-selector button. */
	UFUNCTION()
	void HandleTreeClicked(FName Tree);

	/** Bound to every node button. */
	UFUNCTION()
	void HandleNodeClicked(FName Node);


	/**
	 * Bound to every node button's hover.
	 *
	 * READING A NODE MUST NOT COST A POINT. A node is far too small at a
	 * fitted zoom to hold its own description, so the description beside the
	 * tree follows the cursor instead. Spending stays on the click.
	 */
	UFUNCTION()
	void HandleNodeHovered(FName Node);

	/** Bound to the Respec button. */
	UFUNCTION()
	void HandleRespecClicked();

	/** The listed tree the screen opens on, or none (`UCataclysmPassiveTree::TreeToOpenOn`). */
	FString TreeToOpenOn() const;

	const UDataTable* NodeTable() const;
	const UDataTable* EdgeTable() const;

	/** The owning character's player state, the one given for a test, or null. */
	ACataclysmPlayerState* State() const;

	/** `ChoiceButtonClass` loaded, or null with one complaint in the log. */
	UClass* LoadedChoiceButtonClass();

	/** Empty a panel and refill it, or update what is already in it. */
	void FillPanel(UPanelWidget* Panel, const TArray<FName>& Values,
				   bool bTrees);

	/**
	 * Place one button per node and one line per edge on the canvas.
	 *
	 * REBUILT WHEN THE TREE CHANGES AND MOVED WHEN THE VIEW DOES. Making 74
	 * buttons and 69 lines is work for a click; moving them is work for a drag,
	 * which happens every frame the mouse is down. So the two are separate.
	 */
	void BuildGraph();

	/** Move every node and edge already on the canvas to where it now belongs. */
	void PlaceGraph();

	/** What one node's button should say and whether it can take a point. */
	void DescribeNodeButton(class UCataclysmChoiceButton& Button, FName Node);

	/** One tree's button in the tree list: its name, whether it is the one
	 *  shown, and dimmed with the reason when it is a class not chosen. */
	void DescribeTreeButton(class UCataclysmChoiceButton& Button, FName Tree);

	/** Why this character may not spend in `Tree` because its damage type's
	 *  class is another one, or empty. Issue #2064. */
	FString ClassRefusalFor(const FString& Tree) const;

	/** The canvas's size in pixels, or a sensible guess before it has one. */
	FVector2D CanvasSize() const;

	FString ShownTree;
	FString LastRefusal;

	/** The Respec button's two presses. */
	FCataclysmRespecButton RespecPresses = FCataclysmRespecButton(ECataclysmBuildRespec::ClassPassives);

	/** The last node a spend was tried on, so its description can be shown. */
	FName LastTouched;

	/** What the description described last, for `ShowFromTheTopWhenItIsAnother`. */
	FString LastDescribed;

	/** And what the refusal's text said last. */
	FString LastRefusalShown;

	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> Nodes;

	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> Edges;

	UPROPERTY(Transient)
	TSubclassOf<UCataclysmChoiceButton> ResolvedChoiceButtonClass;

	UPROPERTY(Transient)
	TObjectPtr<ACataclysmPlayerState> StateForTests;

	bool bComplainedAboutTheChoiceButtonClass = false;

	/** How far the view is scaled, and what is in the middle of it. */
	float Zoom = 1.0f;
	FVector2D Focus = FVector2D::ZeroVector;

	/**
	 * The panel size the current zoom was worked out against. Issue #1078.
	 *
	 * ZERO MEANS NEVER FITTED, which is a size no panel has, so the first tick
	 * after the screen opens fits against the real geometry rather than against
	 * the guess `CanvasSize` answers before Slate has laid anything out.
	 */
	FVector2D FittedAgainst = FVector2D::ZeroVector;

	/**
	 * A panel size to use instead of asking Slate. Zero means ask. Issue #1078.
	 *
	 * NO HEADLESS TEST HAS GEOMETRY. The automation command passes `-nullrhi`,
	 * no widget is ever laid out, and `CanvasSize` therefore answers its stated
	 * guess for ever -- the same number every time, so nothing a test did could
	 * make the panel change size and nothing could check what happens when it
	 * does. That is the whole behaviour this exists to make checkable.
	 *
	 * THE SAME SHAPE AS `SetPlayerStateForTests` above and for the same reason:
	 * one thing the screen cannot get for itself in a test, supplied from
	 * outside, with the code under test unchanged.
	 */
	FVector2D PanelSizeForTests = FVector2D::ZeroVector;

	/** Which tree the canvas currently holds widgets for. Empty for none. */
	FString BuiltTree;

	/**
	 * How big a node's mark may be drawn in the tree on the canvas, as a factor (`MarkScaleFor`).
	 *
	 * WORKED OUT ONCE WHEN THE TREE IS BUILT, because it walks every pair
	 * of nodes and does not change while one tree is being looked at.
	 */
	float BuiltMarkScale = 1.0f;

	/**
	 * The name of the node hovered or last selected, drawn beside its mark. Since 2026-11-24.
	 *
	 * ONE LABEL FOR THE WHOLE CANVAS, MOVED TO WHICHEVER NODE IS `LastTouched`, rather than a name per node: 74 names
	 * at once are the boxes the marks replaced. Added after the nodes, so it is drawn over them, and hit-test
	 * invisible, so it never takes a click meant for a mark under it.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NodeNameLabel;

	/** Write the name of `LastTouched` into `NodeNameLabel` and put it beside that node's mark. */
	void PlaceNodeName();

	/** One label per capstone of the tree shown, under its mark, for its taken option. The owner, 2026-12-02. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ChosenOptionLabels;

	/** The capstone each of `ChosenOptionLabels` is for. */
	TArray<FName> ChosenOptionLabelNodes;

	/** Write each capstone's taken option under its mark, or hide the label when none is taken. */
	void PlaceChosenOptionLabels();

	/**
	 * The option of `ChoosingOptionFor` whose taking is being asked about, or 0. Since 2026-12-02.
	 *
	 * CLEARED BY ANY CLICK ON THE GRAPH and by every entry of the list but the option that sets it.
	 */
	int32 ConfirmingOption = 0;

	/**
	 * True while a press of one of the tree list's own buttons is being handled, and a rebuild of the list then
	 * wanted: the rebuild waits for the next frame (`NativeTick`), since emptying the list under its own child's click
	 * tears down the widget whose event is still being dispatched. Since 2026-12-02, when Back, Confirm and Cancel
	 * became entries that change what the list holds.
	 */
	bool bPressingTheList = false;
	bool bListRebuildPending = false;

	/**
	 * The capstone whose three options are in the tree list, or NAME_None.
	 * Issue #1064. See `GetCapstoneAwaitingAChoice`.
	 *
	 * CLEARED BY A CLICK ON ANY NODE, which puts the tree names back, and since
	 * 2026-12-02 by the list's own Back entry. Emptying a panel from inside its
	 * own child's click handler tears down the Slate widget whose event is still
	 * being dispatched, which is the hazard `FillPanel` already warns about, so a
	 * press of the list's own entry that changes the list leaves the rebuild to
	 * the next frame (`bPressingTheList`).
	 *
	 * AN OPTION TAKEN BY CONFIRM PUTS THE TREE NAMES BACK, since 2026-12-02. A
	 * press of an option of a capstone whose option is already taken leaves the
	 * list alone: the values do not change, and `FillPanel` rebuilds only when
	 * they differ, so the buttons are relabelled in place.
	 */
	UPROPERTY(Transient)
	FName ChoosingOptionFor;

	/** The node each button on the canvas is for, in the order they were made. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UCataclysmChoiceButton>> NodeButtons;

	UPROPERTY(Transient)
	TArray<FName> NodeButtonNames;

	/** The edge images, and which two nodes each joins. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UImage>> EdgeImages;

	TArray<TPair<FName, FName>> EdgeEnds;

	/** Where the mouse was when a drag began. Panning is a drag. */
	FVector2D DragFrom = FVector2D::ZeroVector;
	bool bDragging = false;
};
