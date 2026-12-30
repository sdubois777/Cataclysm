// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Styling/SlateBrush.h"
#include "CataclysmForgeWidget.generated.h"

/**
 * A craft's plan, its options' effect, and the refusal a press would give now: the rules' refusal first, then the
 * plan's, then the options'. A row's columns and its first press both read one, from the same function, so they cannot
 * disagree. Crafting screen slice 2b. A craft no option applies to (a dismantle, a cleanse) leaves `Effect` empty.
 */
template <typename PlanType>
struct TCataclysmForgeQuote
{
	PlanType Plan;
	FCataclysmForgeOptionEffect Effect;
	FString Refusal;
};

class UBorder;
class UButton;
class UCheckBox;
class UEditableTextBox;
class UHorizontalBox;
class UCataclysmChoiceButton;
class UCataclysmCraftActionRow;
class UCataclysmCraftCardRow;
class UCataclysmCraftLine;
class UCataclysmCraftPiece;
class UCataclysmCraftTab;
class UPanelWidget;
class USizeBox;
class UTextBlock;
class UVerticalBox;

/**
 * The Cataclysmic Forge's screen: every worn and carried piece of gear, the piece chosen and what raising it takes, an
 * Upgrade button, and a Combine button for each level of upgrade stone held. The owner's ruling of 2026-11-19, "build
 * it next"; the coordinating session's rulings of the same day, g and h.
 *
 * THE CLASS TREE SCREEN'S SHAPE: the logic and state here in C++, where a headless test reaches them, and the layout in
 * `WBP_CraftingScreen` (below). Every word is `UCataclysmForgeLayout`'s and every craft is
 * `UCataclysmForgeCraft`'s, which saves, passes the days and says the PLAY LOOP lines.
 *
 * OPENED FROM THE EMPIRE MAP'S "Forge" BUTTON, until the capital's Smith exists. It opens during a walk too, to be read;
 * every craft there is refused with `UCataclysmForgeCraft::WalkRefusal` (ruling g).
 *
 * AN UPGRADE TAKES TWO PRESSES (ruling h): the first says what it costs ("Press again to upgrade to +3: ..."), the
 * second does it, and any other press cancels. A worn piece whose upgrade would cross the Consumption Threshold asks
 * that question instead on the second press, and a third does it (ruling e). A Combine is one press: it changes no item
 * and costs no day.
 *
 * EVERY CRAFT THAT COSTS DAYS SAYS WHAT THEY WILL DO AND WHAT THEY DID, issue #2857, the owner's ruling of 2026-11-22:
 * its first press ends with the dungeons whose timers run out within its days, the city each would hit and the day; the
 * press that does it ends with what the days did when they did anything -- the dungeons resolved, the cities hit and by
 * how much, the cities fallen, any surge. Nothing is added when there is nothing to say.
 *
 * TABS, CRAFTING SLICE 1 (issue #2919, the coordinating session's rulings of 2026-12-17): Forge, Enchanter, Jeweler and
 * Dismantle, each showing only its families of action (`UCataclysmForgeLayout::FamiliesOn`), in three columns -- the
 * pieces, the item card, the actions -- with a preview and Cancel and confirm buttons under the actions. A tab only
 * chooses what is shown: every press still goes to `HandleActionClicked`, unchanged. The confirm button is the second
 * press, and names the action and what it will charge before it is pressed. A family with nothing to offer shows its
 * heading and the reason, greyed.
 *
 * THE LAYOUT IS `WBP_CraftingScreen`, the approved mocks built as a styled Widget Blueprint by
 * `tools/generate_crafting_screen_assets.py`, which rebuilds it on every run (`docs/DECISIONS.md`, 2026-12-17, the owner:
 * "I want these ones to be built the correct fancy way so they look good"). Every part this class fills is a
 * `BindWidget`; the tabs are `WBP_CraftTab`s and the rows are made here. Learned is the fifth tab: the item slots in
 * the pieces column, the chosen slot's affixes with their known tier in the card's place, and the enchantments learned
 * in the actions column (`5_learned.png`).
 *
 * EVERY FUNCTION WORKS WITH NO WIDGETS AT ALL, for the class tree screen's reason: the automation command passes
 * `-nullrhi`, so a test can make this class but not its Blueprint, and every bound pointer is null in a test.
 */
UCLASS()
class CATACLYSM_API UCataclysmForgeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//~ UUserWidget
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	//~ End UUserWidget

	/** Rebuild every list and line from the character's gear and stones. Keeps the piece chosen while it is there. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Forge")
	void RefreshDisplay();

	// ----------------------------------------------------------------------
	// Test seams
	// ----------------------------------------------------------------------

	/** The world a test's character plays in, used in place of this widget's own, which a headless test lacks. */
	void SetWorldContextForTests(UObject* Context) { WorldContextForTests = Context; }

	/** The pieces listed, as the screen lists them. */
	const TArray<FCataclysmForgeEntry>& Entries() const { return ShownEntries; }

	/** The combine levels shown. */
	const TArray<int32>& CombineLevels() const { return ShownCombineLevels; }

	/** The piece chosen, and whether one is. */
	bool HasChosen() const { return bHasChosen; }
	FCataclysmForgeTarget Chosen() const { return ChosenTarget; }

	FString StonesText() const { return Stones; }
	FString DetailText() const { return Detail; }
	FString MessageText() const { return Message; }
	FString UpgradeText() const { return UpgradeWords; }

	/** The handlers the buttons call, not copies of them. */
	void ClickPieceForTests(FName ButtonName) { HandlePieceClicked(ButtonName); }
	void ClickUpgradeForTests() { HandleActionClicked(UCataclysmForgeLayout::UpgradeButtonName()); }
	void ClickCombineForTests(int32 Level) { HandleActionClicked(UCataclysmForgeLayout::CombineButtonNameFor(Level)); }
	void ClickSocketActionForTests(FName ButtonName) { HandleActionClicked(ButtonName); }

	/** The socket actions shown for the piece chosen. Issue #46, slice G4. */
	const TArray<FCataclysmForgeSocketAction>& SocketActionsShown() const { return ShownSocketActions; }

	/** The socket additions and type changes shown for the piece chosen. Issue #46, slice G9. */
	const TArray<FCataclysmForgeSocketWorkAction>& SocketWorkActionsShown() const { return ShownSocketWorkActions; }

	/** The affix crafts shown for the piece chosen, and a press of one. Issue #47, slice F1. */
	const TArray<FCataclysmForgeAffixAction>& AffixActionsShown() const { return ShownAffixActions; }
	void ClickAffixActionForTests(FName ButtonName) { HandleActionClicked(ButtonName); }

	/** The shifts and the add-an-affix chooser shown for the piece chosen, and a press of one. Issue #47, slice F2. */
	const TArray<FCataclysmForgeAffixChangeAction>& AffixChangeActionsShown() const { return ShownAffixChangeActions; }
	void ClickAffixChangeActionForTests(FName ButtonName) { HandleActionClicked(ButtonName); }

	/** THE ADD-AN-AFFIX LIST (2026-12-18, the owner's request): whether it is open in the actions column, its rows, the
	 *  affix chosen from it (None for none), and a press of the add row or of a row of the list, by the handler. */
	bool IsAddAffixListOpen() const { return bAddAffixListOpen; }
	const TArray<FCataclysmAddAffixChoice>& AddAffixChoicesShown() const { return ShownAddAffixChoices; }
	FName AddAffixPickedForTests() const { return AddAffixPicked; }
	void ClickAddAffixRowForTests() { HandleActionClicked(UCataclysmForgeLayout::AddAffixButtonName()); }
	void ClickActionForTests(FName ButtonName) { HandleActionClicked(ButtonName); }

	/** THE ENCHANTER'S LIST (2026-12-30, the owner's request): whether it is open, every enchantment in it, those the filter
	 *  and the search leave, its filters, the one chosen from it (None for none), the text typed as the box would send it,
	 *  and the box itself, null on a screen made with `NewObject`. */
	bool IsEnchantmentListOpen() const { return bEnchantmentListOpen; }
	const TArray<FCataclysmEnchantmentChoice>& EnchantmentChoicesListed() const { return EnchantmentChoices; }
	const TArray<FCataclysmEnchantmentChoice>& EnchantmentChoicesShown() const { return ShownEnchantmentChoices; }
	ECataclysmEnchantmentFilter EnchantmentFilterForTests() const { return EnchantmentFilter; }
	FName EnchantmentPickedForTests() const { return EnchantmentPicked; }
	void TypeEnchantmentSearchForTests(const FString& Typed) { HandleEnchantmentSearchChanged(FText::FromString(Typed)); }
	UEditableTextBox* EnchantmentSearchBoxForTests() const { return EnchantmentSearchBox; }
	bool IsEnchantmentFinderShownForTests() const;

	/** The damage-type crafts shown for the weapon chosen, and a press of one. Issue #47, slice F4. */
	const TArray<FCataclysmForgeDamageTypeAction>& DamageTypeActionsShown() const { return ShownDamageTypeActions; }
	void ClickDamageTypeActionForTests(FName ButtonName) { HandleActionClicked(ButtonName); }

	/** The bases of the chosen piece's kind on the Forge tab, the one it has first. Change Base, 2026-12-30. */
	const TArray<FCataclysmForgeBaseAction>& BaseActionsShown() const { return ShownBaseActions; }

	/** The imprints and drawback changes shown for the piece chosen. Issue #47, slice F3. */
	const TArray<FCataclysmForgeEnchantmentAction>& EnchantmentActionsShown() const { return ShownEnchantmentActions; }

	/** The residue tools' buttons shown, the options asked, and a press of one. Issue #47, slice F5. */
	const TArray<FCataclysmForgeOptionAction>& OptionActionsShown() const { return ShownOptionActions; }

	/** The dismantle button shown for the piece chosen, none or one. Issue #2848, slice S2. */
	const TArray<FCataclysmForgeOptionAction>& DismantleActionsShown() const { return ShownDismantleActions; }
	FCataclysmForgeCraftOptions OptionsForTests() const { return Options; }
	void ClickOptionForTests(FName ButtonName) { HandleActionClicked(ButtonName); }

	/** The gem combines shown, and a press of one. Issue #46, slice G6. */
	const TArray<FCataclysmForgeGemCombineAction>& GemCombinesShown() const { return ShownGemCombines; }
	void ClickGemCombineForTests(FName ButtonName) { HandleActionClicked(ButtonName); }

	/** The tab shown, the rows it shows, and a press of a tab. Crafting slice 1, issue #2919. */
	ECataclysmCraftTab Tab() const { return ShownTab; }
	const TArray<FCataclysmCraftRow>& RowsShown() const { return ShownRows; }
	void SelectTabForTests(ECataclysmCraftTab InTab) { HandleTabClicked(UCataclysmForgeLayout::TabButtonNameFor(InTab)); }

	/** The confirm button's words, whether a craft waits on it, and a press of it or of Cancel. Crafting slice 1. */
	FString ConfirmText() const { return ConfirmWords; }

	/** WHAT THE BOUND WIDGETS SHOW, for a test of the generated `WBP_CraftingScreen` (crafting screen slice 1). A
	 *  screen made with `NewObject` has none of them, so these read empty, -1 and -1 there: the words on the confirm
	 *  button's label; how many tabs the tab row holds; and which of them is underlined, or -2 when more than one is. */
	FText ConfirmLabelTextForTests() const;
	int32 TabsInTheRowForTests() const;
	int32 UnderlinedTabForTests() const;

	/** WHAT THE ITEM LIST AND THE ITEM CARD SHOW, for a test of the generated screen (crafting screen slice 2a), read
	 *  back from their widgets; empty on a screen made with `NewObject`. The list: one entry per row, a heading's words,
	 *  or a piece's "name | slot and level", with " | chosen" while its ground shows. The colour a piece's name is drawn
	 *  in, by its place in the list, transparent for a heading. The card's name and grey line, and its lines. */
	TArray<FString> PieceListForTests() const;
	FLinearColor PieceNameColourForTests(int32 Index) const;
	FString CardNameForTests() const;
	FLinearColor CardNameColourForTests() const;
	FString CardSubForTests() const;
	TArray<FCataclysmCraftLine> CardLinesForTests() const;

	/** The card the screen holds for the piece chosen, as `UCataclysmForgeLayout::CardFor` made it, with a weapon's
	 *  DAMAGE TYPES section after it (2026-12-18). */
	const FCataclysmCraftCard& Card() const { return ShownCard; }

	/** The words under the card's sections (`DetailLabel`): no longer the forge's sentence about raising the piece, which
	 *  `DetailText` still holds for the tests (the forge's mock comparison, 2026-12-18). */
	FString CardNoteText() const { return CardNote; }

	/** THE DISMANTLE TAB'S VIEW (`4_dismantle.png`), drawn in the actions column's place for a piece that can be
	 *  dismantled; empty otherwise. `UCataclysmForgeLayout::DismantleLinesFor`. */
	const TArray<FCataclysmCraftLine>& DismantleLinesShown() const { return ShownDismantleLines; }

	/** THE FOOT'S PREVIEW and what the days will bring, for the action waiting on its confirm, or the Dismantle tab's two
	 *  lines; and how many preview rows the generated screen shows (-1 with no bound widgets). */
	const TArray<FCataclysmForgePreviewRow>& Preview() const { return ShownPreview; }
	FString PreviewWarningText() const { return PreviewWarning; }
	int32 PreviewRowsShownForTests() const;

	/** The card column's width as the generated screen's `CardColumn` holds it, and whether the actions column has a
	 *  width of its own and what it is; -1 with no bound widgets. The Learned tab's widths, the owner's of 2026-12-18. */
	float CardColumnWidthForTests() const;
	float ActionsColumnWidthForTests() const;

	/** Whether the confirm button can be pressed: a craft waits on it, or the Dismantle tab offers its dismantle. */
	bool IsConfirmPressable() const;

	/** WHAT THE LEARNED TAB SHOWS, for a test of the generated screen, read back from its widgets: the colour of the
	 *  card's line at `Index`'s words, whether the card's frame is drawn, whether the confirm and Cancel are shown, and
	 *  the words under the actions. The item slot whose affixes the tab lists. */
	FLinearColor CardLineLeftColourForTests(int32 Index) const;

	/** The colour of the right-hand column's row at `Index` when it is drawn as text or as a line, read back from
	 *  `ActionBox`; transparent for a button or no row. The Learned tab's enchantments are lines (slice 2b). */
	FLinearColor ActionTextColourForTests(int32 Index) const;

	/** The right-hand column's row at `Index` when it is a `WBP_CraftLine`, as the Learned tab's enchantments are; null
	 *  otherwise. For a test. */
	const UCataclysmCraftLine* ActionLineForTests(int32 Index) const;

	/** The action row for `ButtonName`, read back from `ActionBox`; null when there is none. Crafting screen slice 2b. */
	const UCataclysmCraftActionRow* ActionRowForTests(FName ButtonName) const;

	/** Whether the actions' column header shows. */
	bool IsActionHeaderShownForTests() const;
	bool IsCardFrameShownForTests() const;
	bool AreConfirmButtonsShownForTests() const;
	FString MessageShownForTests() const;
	FString LearnedSlot() const { return ChosenSlot; }

	bool IsConfirmWaiting() const { return bUpgradeAsked || !PendingSocketAction.IsNone(); }
	void ConfirmForTests() { HandleConfirmClicked(); }
	void CancelForTests() { HandleCancelClicked(); }

	/** The gold held, as the screen's top line shows it. */
	FString GoldText() const { return GoldWords; }

	/** DISMANTLING BY RARITY (2026-12-18): the rarities ticked, as the game instance keeps them; a box's change, by the
	 *  handler the boxes call (box 0 is "All rarities", box 1 + a rarity's value is that rarity's); and the button under
	 *  the boxes -- the pieces it would take now, its words, why it cannot be pressed (empty when it can), and a press. */
	uint8 TickedRarities() const;
	void ChangeRarityBoxForTests(int32 Box, bool bTicked) { ChangeRarityBox(Box, bTicked); }
	const FCataclysmForgeDismantleBatch& DismantleBatchShown() const { return ShownBatch; }
	FString DismantleCheckedText() const { return DismantleCheckedWords; }
	FString DismantleCheckedRefusalText() const { return DismantleCheckedRefusal; }
	void ClickDismantleCheckedForTests() { HandleActionClicked(UCataclysmForgeLayout::DismantleCheckedButtonName()); }

	/** What the bound widgets show of it, for a test of the generated screen: how many boxes `RarityBoxes` holds, and
	 *  whether the button is enabled; -1 and false on a screen made with `NewObject`. */
	int32 RarityBoxesShownForTests() const;
	bool IsDismantleCheckedEnabledForTests() const;

	/** THE PROGRESSIVE FORGE AND JEWELER (the owner, 2026-12-18; `7_forge_item.png`, `8_forge_affix.png`,
	 *  `9_jeweler_socket.png`): the affix selected on the Forge tab's card and the socket selected on the Jeweler tab's,
	 *  by their place on the piece (INDEX_NONE for none); a press of a card line by its button name
	 *  (`UCataclysmForgeLayout::CardButtonNameFor`), by the handler; and the actions column's head: its title, the note
	 *  under it and whether Back is offered, as the screen computes them and as the bound widgets show them. */
	int32 SelectedAffixForTests() const { return SelectedAffix; }
	int32 SelectedSocketForTests() const { return SelectedSocket; }
	void ClickCardRowForTests(FName ButtonName) { HandleCardRowClicked(ButtonName); }
	FString ViewTitleText() const { return ViewTitle; }
	FString ViewNoteText() const { return ViewNote; }
	bool IsViewBackOffered() const { return bViewBack; }
	FString ViewTitleShownForTests() const;
	bool IsViewHeadShownForTests() const;

	/** The card line widgets that can be pressed, by button name, and whether the selected one's outline shows; null for
	 *  none. Read back from `CardLines`, so empty on a screen made with `NewObject`. */
	const UCataclysmCraftCardRow* CardRowForTests(FName ButtonName) const;

	/** THE ENCHANTER'S DAMAGE-TYPE LIST (the owner, 2026-12-18), the add-an-affix list's pattern: whether it is open, the
	 *  types it lists, and the type chosen from it (None for none). */
	bool IsDamageTypeListOpen() const { return bDamageTypeListOpen; }
	const TArray<FName>& DamageTypeChoicesShown() const { return ShownDamageTypesOpen; }
	FName DamageTypePickedForTests() const { return DamageTypePicked; }

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleLabel;

	/** The upgrade stones held. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StonesLabel;

	/** The item list: a `WBP_CraftLine` heading for what is worn and what is carried, and a `WBP_CraftPiece` per piece,
	 *  filled at run time. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> PieceBox;

	/** THE ITEM CARD (crafting screen slice 2a): the piece's name in its rarity's colour, a grey line under it, and its
	 *  sections, one `WBP_CraftLine` each, filled at run time. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CardName;

	/** The card's framed ground. On the Learned tab its frame and ground are not drawn: the mock's middle column there
	 *  is a list, not a card. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> CardFrame;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CardSub;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> CardLines;

	/** Under the card's sections: what raising the piece takes, the affix the chooser would add, its damage types. The
	 *  words the card's sections already show are not repeated here; `Detail` still holds them all, for the tests. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DetailLabel;

	/** The Upgrade button and one Combine button per level held, filled at run time. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ActionBox;

	/** The actions' column header, ACTION / MATERIAL (HELD) / GOLD / DAYS, above `ActionBox`'s scroll box; collapsed on a
	 *  tab that offers no action. Crafting screen slice 2b. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ActionHeader;

	/** A refusal, a question asked before a press, or what a press did. Not shown while the preview shows the action
	 *  waiting, whose question it would repeat; shown again for the threshold question and after the craft. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageLabel;

	/** THE FOOT'S PREVIEW (`1_forge.png`, `4_dismantle.png`): three rows of a grey key and its value, the unused ones
	 *  collapsed, and what the days will bring in the warning colour. The forge's mock comparison, 2026-12-18. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow3;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey3;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue3;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewWarn;

	/** The card column, 560 wide, and the actions column's box, which fills the rest: on the Learned tab 696 and 560
	 *  (the owner, 2026-12-18; `UCataclysmForgeLayout::CardColumnWidthFor`, `ActionsColumnWidthFor`). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> CardColumn;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> ActionsColumnBox;

	/** Closes the screen (`ACataclysmPlayerController::ToggleForge`). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CloseButton;

	/** Holds one `WBP_CraftTab` per tab, made here. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> TabRow;

	/** The gold held, at the top right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GoldLabel;

	/** The second press of the craft waiting, named with what it charges (`UCataclysmForgeLayout::ConfirmButtonText`). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ConfirmLabel;

	/** Cancels the craft waiting. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CancelButton;

	/** THE ACTIONS COLUMN'S HEAD (the owner, 2026-12-18; `.crumb` and `.facts` in `7_forge_item.png`,
	 *  `8_forge_affix.png` and `9_jeweler_socket.png`): "The whole piece", a selected affix's words or "Socket 2, Utility,
	 *  empty" at the left, Back at the right while a part is selected, and the affix's tier, roll and learned tier under
	 *  them. Collapsed when there is nothing to title. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ViewHead;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ViewTitleLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ViewBackButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ViewNoteLabel;

	/** DISMANTLING BY RARITY (2026-12-18), under the carried pieces on the Dismantle tab and collapsed on every other:
	 *  `RarityBoxes` holds "All rarities" and one box per rarity, made here once each in `ECataclysmRarity`'s order with
	 *  its words in the rarity's colour; then the button, its words, and why it cannot be pressed, greyed under it. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> RarityPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> RarityBoxes;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> DismantleCheckedButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DismantleCheckedLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DismantleCheckedReason;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Forge")
	TSoftClassPtr<UCataclysmChoiceButton> ChoiceButtonClass =
		TSoftClassPtr<UCataclysmChoiceButton>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_ChoiceButton.WBP_ChoiceButton_C")));

	/** One tab: its name, underlined while it is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Forge")
	TSoftClassPtr<UCataclysmCraftTab> TabClass =
		TSoftClassPtr<UCataclysmCraftTab>(FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftTab.WBP_CraftTab_C")));

	/** One piece in the item list: its name in its rarity's colour, its slot and level. Crafting screen slice 2a. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Forge")
	TSoftClassPtr<UCataclysmCraftPiece> PieceClass =
		TSoftClassPtr<UCataclysmCraftPiece>(FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftPiece.WBP_CraftPiece_C")));

	/** One line of the item card, or a heading of the item list. Crafting screen slice 2a. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Forge")
	TSoftClassPtr<UCataclysmCraftLine> LineClass =
		TSoftClassPtr<UCataclysmCraftLine>(FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftLine.WBP_CraftLine_C")));

	/** One action row, with its material, gold and days, and the column header. Crafting screen slice 2b. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Forge")
	TSoftClassPtr<UCataclysmCraftActionRow> ActionRowClass = TSoftClassPtr<UCataclysmCraftActionRow>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftActionRow.WBP_CraftActionRow_C")));

	/** One pressable line of the item card: an affix on the Forge tab, a socket on the Jeweler tab (the owner,
	 *  2026-12-18). Every other line is a `WBP_CraftLine`. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Forge")
	TSoftClassPtr<UCataclysmCraftCardRow> CardRowClass = TSoftClassPtr<UCataclysmCraftCardRow>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftCardRow.WBP_CraftCardRow_C")));

private:
	UFUNCTION()
	void HandlePieceClicked(FName ButtonName);

	UFUNCTION()
	void HandleActionClicked(FName ButtonName);

	UFUNCTION()
	void HandleCloseClicked();

	/** A tab's press: shows its rows, and cancels a press waiting on its confirm. Crafting slice 1. */
	UFUNCTION()
	void HandleTabClicked(FName ButtonName);

	/** The confirm button: the second press of the craft waiting on it, or nothing when none waits. Crafting slice 1. */
	UFUNCTION()
	void HandleConfirmClicked();

	/** The cancel button: any other press cancels, and this one does nothing else. Crafting slice 1. */
	UFUNCTION()
	void HandleCancelClicked();

	/** A press of a card line: selects that affix or socket, or, pressed again, returns to the opening view. */
	UFUNCTION()
	void HandleCardRowClicked(FName ButtonName);

	/** The head's Back: returns to the opening view, as `UCataclysmForgeLayout::ViewBackButtonName`'s press does. */
	UFUNCTION()
	void HandleViewBackClicked();

	/** Leaves the affix or socket view for the opening view. */
	void ClearSelection();

	/** Any rarity box's change: finds the box whose state differs from the rarities ticked and changes that one. */
	UFUNCTION()
	void HandleRarityBoxChanged(bool bIsChecked);

	/** The button under the boxes, a press of `UCataclysmForgeLayout::DismantleCheckedButtonName`. */
	UFUNCTION()
	void HandleDismantleCheckedClicked();

	/** A box ticked or unticked, box 0 being "All rarities": keeps the rarities ticked on the game instance, cancels the
	 *  press waiting on the confirm, and refreshes. */
	void ChangeRarityBox(int32 Box, bool bTicked);

	/** Keeps the rarities ticked: on the game instance when there is one of this project's, and here. */
	void KeepTickedRarities(uint8 Ticked);

	/** The boxes, made once, ticked as the rarities are; the button's words, reason and state; shown on the Dismantle
	 *  tab only. */
	void BuildRarityBoxes();

	/** What is typed in the Enchanter's search box, at every key. Only the list is made again, so the box keeps the keys. */
	UFUNCTION()
	void HandleEnchantmentSearchChanged(const FText& Typed);

	/**
	 * The search box and the filters' row, made once under the actions column's head and above what scrolls. MADE HERE AND
	 * NOT IN `WBP_CraftingScreen`, and before the screen is first drawn, so from `NativeOnInitialized`: a panel already
	 * drawn puts a new child last whatever its place.
	 */
	void MakeEnchantmentFinder();

	/** The finder shown while the list is open, its filters as tabs with the one in use underlined. */
	void BuildEnchantmentFinder();

	/** What the filter and the search leave of the list, for a list open now. */
	void NarrowEnchantments();

	/** The rows of the Enchanter's list, in place of the tab's families. */
	void ComposeEnchantmentListRows();

	/** The rows of the Forge tab's selected affix and the Jeweler tab's selected socket, in place of the tab's families. */
	void ComposeAffixViewRows();
	void ComposeSocketViewRows();

	/**
	 * "RESIDUE OPTION" and the Chaos Stabilizer's and the Tainted Shards' rows, on or off, after the action rows of every
	 * view whose crafts add residue -- the Forge's affix view, the Jeweler's and the Enchanter's -- as `8_forge_affix.png`
	 * draws it. Each reads and writes the one `Options`, so every tab shows what the next craft will use (the coordinating
	 * session's ruling, 2026-12-18: a toggle on one tab must not change another tab's craft unseen).
	 */
	void AddResidueOptionRows();

	/** The actions column's head on the bound widgets. */
	void DrawViewHead();

	/**
	 * What the craft whose first press was just made will charge, kept for the confirm button's words: the craft's gold
	 * and the options', and its days after them, as `UCataclysmForgeCraft` charges them. Crafting slice 1.
	 */
	void SetPendingCost(int64 Gold, int32 Days);

	/** The rows the tab shown shows, from the lists `RefreshDisplay` filled, and the confirm button's words. */
	void ComposeRows();

	/** Under the heading of CHANGE BASE: when every base's row, from `First` on, is refused with the same words, says them
	 *  once above the rows and takes them off each. The rows stay greyed with their price. */
	void SayTheBasesRefusalOnce(int32 First, int32& Reasons);

	/** What the action row `ButtonName` costs now, from the quote its first press uses; not costed for any other row. */
	FCataclysmForgeRowCost RowCostFor(FName ButtonName) const;

	/** The affix the add-an-affix chooser has chosen to add, for `AffixChange`; None for a shift. */
	FName AddingFor(const FCataclysmForgeAffixChangeAction& AffixChange) const;

	//~ ONE QUOTE PER CRAFT, the lines each press ran before slice 2b, moved here unchanged.
	TCataclysmForgeQuote<FCataclysmForgeSocketing> QuoteSocketing(const FCataclysmForgeSocketAction& Socketing) const;
	TCataclysmForgeQuote<FCataclysmForgeSocketWork> QuoteSocketWork(const FCataclysmForgeSocketWorkAction& SocketWork) const;
	TCataclysmForgeQuote<FCataclysmForgeAffixWork> QuoteAffixWork(const FCataclysmForgeAffixAction& AffixWork) const;
	TCataclysmForgeQuote<FCataclysmForgeAffixChange> QuoteAffixChange(const FCataclysmForgeAffixChangeAction& AffixChange,
																	  FName Adding) const;
	TCataclysmForgeQuote<FCataclysmForgeDismantle> QuoteDismantle() const;
	TCataclysmForgeQuote<FCataclysmForgeCleanse> QuoteCleanse() const;
	TCataclysmForgeQuote<FCataclysmForgeDamageTypeWork> QuoteDamageTypeWork(
		const FCataclysmForgeDamageTypeAction& DamageTypeWork) const;
	TCataclysmForgeQuote<FCataclysmForgeEnchantmentWork> QuoteEnchantmentWork(
		const FCataclysmForgeEnchantmentAction& EnchantmentWork) const;
	TCataclysmForgeQuote<FCataclysmForgeBaseChange> QuoteBaseChange(const FCataclysmForgeBaseAction& BaseChange) const;
	TCataclysmForgeQuote<FCataclysmForgeUpgrade> QuoteUpgrade() const;


	/** The press that would do the upgrade, after the first asked; any other press cancels it. */
	void CancelThePendingUpgrade();

	/** The world context crafts are done in: the test's, or this widget's own. */
	const UObject* Context() const;

	/**
	 * A first press's warning: the dungeons whose timers run out within the days the craft would spend, the city each
	 * would hit and the day (`UCataclysmEmpireMapLayout::TimersRunningOutText`); empty when none does. Issue #2857.
	 */
	FString TimersRunningOutIn(int32 Days) const;

	/**
	 * A craft's message's last part: what the days it spent did, after a space (`UCataclysmGameInstance::
	 * CapitalDaysAccount`); empty when they did nothing it names, or none passed. Issue #2857.
	 */
	FString WhatTheDaysDid() const;

	void BuildPieceButtons();

	/** The foot's preview for the action waiting, from `Action`, its row's words (`ComposeRows`). */
	void ComposePreview(const FString& Action);

	/** The preview's rows and warning on the bound widgets, and the two columns' widths for the tab shown. */
	void DrawPreview();
	void SetColumnWidths();

	/** The item card's name, grey line and sections (crafting screen slice 2a). */
	void BuildCard();
	void BuildActionButtons();
	void WriteLines();

	TArray<FCataclysmForgeEntry> ShownEntries;
	TArray<int32> ShownCombineLevels;
	TArray<FCataclysmForgeSocketAction> ShownSocketActions;
	TArray<FCataclysmForgeSocketWorkAction> ShownSocketWorkActions;
	TArray<FCataclysmForgeAffixAction> ShownAffixActions;
	TArray<FCataclysmForgeEnchantmentAction> ShownEnchantmentActions;
	TArray<FCataclysmForgeAffixChangeAction> ShownAffixChangeActions;
	TArray<FCataclysmForgeDamageTypeAction> ShownDamageTypeActions;

	/** The bases of the chosen piece's kind, the one it has first. Change Base, 2026-12-30. */
	TArray<FCataclysmForgeBaseAction> ShownBaseActions;

	/** The residue tools' buttons, and the options the next craft on the chosen piece uses. Issue #47, slice F5. */
	TArray<FCataclysmForgeOptionAction> ShownOptionActions;

	/** The dismantle button, kept apart from the residue tools' so their count is unchanged. Issue #2848, slice S2. */
	TArray<FCataclysmForgeOptionAction> ShownDismantleActions;
	FCataclysmForgeCraftOptions Options;
	int32 ShardsHeldNow = 0;
	TArray<FCataclysmForgeGemCombineAction> ShownGemCombines;

	/**
	 * The affixes the chosen piece can take that the character has learned, and the one the chooser shows among them.
	 * Issue #47, slice F2; crafting slice 3, issue #2919, which fixed the tier at 1 and so removed the tier chooser.
	 */
	TArray<FName> AddableAffixes;
	int32 AddAffixChosen = 0;

	/** THE ADD-AN-AFFIX LIST (2026-12-18): open or not, the affix chosen from it (None until one is), its rows, and a
	 *  press of the add row made by the confirm or by a choice, which does the craft rather than open the list. */
	bool bAddAffixListOpen = false;
	FName AddAffixPicked;
	TArray<FCataclysmAddAffixChoice> ShownAddAffixChoices;
	bool bAddAffixPressGoesThrough = false;

	/** THE ENCHANTER'S DAMAGE-TYPE LIST (the owner, 2026-12-18), as the add-an-affix list: open or not, the type chosen
	 *  from it (None until one is), the types it lists -- those with a skill for the weapon that it lacks -- and a press of
	 *  the chooser row made by the confirm or by a choice, which does the craft rather than open the list. */
	bool bDamageTypeListOpen = false;
	FName DamageTypePicked;
	TArray<FName> ShownDamageTypesOpen;
	bool bDamageTypePressGoesThrough = false;

	/** THE PROGRESSIVE VIEWS (the owner, 2026-12-18): the affix selected on the Forge tab and the socket selected on the
	 *  Jeweler tab, INDEX_NONE for none; the selected affix as rolled, whether the piece is Exalted, and each affix's
	 *  known tier, for the affix view's words; and the actions column's head. A craft keeps the selection by its place
	 *  on the piece: no craft removes an affix or a socket, and one that changes it (a shift, a socket's type) leaves the
	 *  view on the changed part. */
	int32 SelectedAffix = INDEX_NONE;
	int32 SelectedSocket = INDEX_NONE;
	FCataclysmRolledAffix SelectedRolled;
	bool bShownExalted = false;
	TArray<int32> ShownKnownTiers;
	bool bShownFilledSocket = false;
	FString ViewTitle;
	FString ViewNote;
	bool bViewBack = false;

	/** DISMANTLING BY RARITY: what the button would take now, its words and refusal, the rarities ticked when there is
	 *  no game instance of this project's, and the boxes made, "All rarities" first. */
	FCataclysmForgeDismantleBatch ShownBatch;
	FString DismantleCheckedWords;
	FString DismantleCheckedRefusal;
	uint8 LocalTickedRarities = 0;

	/** True while the boxes are ticked to match the rarities, so no change is read from them meanwhile. */
	bool bSyncingRarityBoxes = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCheckBox>> RarityChecks;

	/** The Dismantle tab's view, the foot's preview and its warning (the forge's mock comparison, 2026-12-18). */
	TArray<FCataclysmCraftLine> ShownDismantleLines;
	TArray<FCataclysmForgePreviewRow> ShownPreview;
	FString PreviewWarning;

	/**
	 * The enchantments the chosen piece can take that the character has learned (crafting slice 4, issue #2919), and THE
	 * ENCHANTER'S LIST of them (2026-12-30), as the damage-type list: open or not, the one chosen from it (None until one
	 * is), a press of its row made by the confirm or by a choice; then the list whole, what the filter and the search leave
	 * of it, and how many of those rows are shown.
	 */
	TArray<FName> OfferedEnchantments;
	bool bEnchantmentListOpen = false;
	FName EnchantmentPicked;
	bool bEnchantmentPressGoesThrough = false;
	TArray<FCataclysmEnchantmentChoice> EnchantmentChoices;
	TArray<FCataclysmEnchantmentChoice> ShownEnchantmentChoices;
	ECataclysmEnchantmentFilter EnchantmentFilter = ECataclysmEnchantmentFilter::All;
	FString EnchantmentSearch;
	int32 EnchantmentRowsShown = 0;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> EnchantmentFinder;
	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> EnchantmentSearchBox;
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> EnchantmentFilterRow;

	/** The socket action whose first press was made; its second press does it. None for none. Issue #46, slice G4. */
	FName PendingSocketAction;
	FCataclysmForgeTarget ChosenTarget;
	bool bHasChosen = false;

	/** The first press of Upgrade was made for the piece chosen; the next does it. */
	bool bUpgradeAsked = false;

	/** The threshold question was asked for the piece chosen; the next press crosses. */
	bool bThresholdAsked = false;

	FString Stones;
	FString Detail;

	/** The card for the piece chosen, and the words under its sections (`DetailLabel`). Crafting screen slice 2a. */
	FCataclysmCraftCard ShownCard;
	FString CardNote;
	FString Message;
	FString UpgradeWords;

	/** The tab shown, its rows, and the confirm's cost and words. Crafting slice 1, issue #2919. */
	ECataclysmCraftTab ShownTab = ECataclysmCraftTab::Forge;

	/** THE LEARNED TAB: every affix with its known tier, the item slots they name, and the slot whose affixes are
	 *  listed. The card frame's brush and padding as the Blueprint sets them, kept to put back off the Learned tab. */
	TArray<FCataclysmLearnedAffix> ShownLearned;
	TArray<FString> ShownSlots;
	TArray<FCataclysmLearnedEnchantment> ShownEnchantments;
	FString ChosenSlot;
	FSlateBrush CardFrameBrush;
	FMargin CardFramePadding;
	bool bCardFrameKept = false;
	TArray<FCataclysmCraftRow> ShownRows;
	int64 PendingGold = 0;
	int32 PendingDays = 0;
	FString ConfirmWords;
	FString GoldWords;

	UPROPERTY(Transient)
	TObjectPtr<UObject> WorldContextForTests;
};
