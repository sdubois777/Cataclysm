// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Interface/CataclysmMerchantLayout.h"
#include "CataclysmMerchantWidget.generated.h"

class UButton;
class UCataclysmCraftLine;
class UCataclysmCraftPiece;
class UCataclysmCraftTab;
class UPanelWidget;
class UTextBlock;
class UWidget;

/**
 * The merchant's screen: three tabs, Sell, Buy and Buy back, in the crafting screen's three columns -- the list, the
 * piece's card, and what the trade is -- with a preview and Cancel and confirm under them. Crafting slice 5, the owner's
 * approval of 2026-12-17 of the three mocks (`docs/DECISIONS.md`). Opened by the empire map's "Merchant" button.
 *
 * SHIFT + CLICK TRADES; A PLAIN CLICK ONLY CHOOSES (the owner, 2026-12-17: "It's easy to accidentally click
 * something"). A plain click on a piece chooses it; a plain click on the confirm button trades nothing and says "Hold
 * Shift and click to sell". Shift + click on a piece, or on the confirm button, trades. EVERY TRADE GOES THROUGH
 * `TradeChosen`, which is where Shift is checked, so a keyboard press of a focused button cannot trade without it
 * either. Shift is read from Slate at the moment of the click (`IsShiftHeld`); a test replaces only that read.
 *
 * ONLY CARRIED PIECES ARE SOLD (`UCataclysmMerchant::CarriedPiecesOf`). A STOCK PIECE SHOWS ONLY ITS BASE until it is
 * bought. A SALE CAN BE BOUGHT BACK until the next walk begins, at the price it sold for.
 *
 * THE LAYOUT IS `WBP_Merchant`, built by `tools/generate_crafting_screen_assets.py` with the forge's tab, piece and
 * line assets, and every word is `UCataclysmMerchantLayout`'s. EVERY CLICK GOES THROUGH `Press`, so a headless test,
 * which has no Blueprint and so no buttons, presses the same commands the buttons do.
 */
UCLASS()
class CATACLYSM_API UCataclysmMerchantWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//~ UUserWidget
	virtual void NativeConstruct() override;
	//~ End UUserWidget

	/**
	 * What a click does, by the command its button carries:
	 *   "Tab:Sell", "Tab:Buy", "Tab:BuyBack"  shows that tab; a piece chosen on another is let go;
	 *   "Piece:N", "ShiftPiece:N"             chooses the Nth piece of the list; with Shift, trades it at once;
	 *   "Confirm", "ShiftConfirm"             trades the piece chosen with Shift; without, says to hold Shift;
	 *   "Cancel"                              lets the piece chosen go;
	 *   "Close"                               closes the screen.
	 * "Piece:N" and "Confirm" are plain clicks and "ShiftPiece:N" and "ShiftConfirm" are Shift + clicks, whatever the
	 * keyboard holds; a button's own click reads the keyboard instead (`HandlePieceClicked`, `HandleConfirmClicked`).
	 * @return whether it did anything: a tab shown, a piece chosen, a trade made, the screen closed
	 */
	bool Press(const FString& Command);

	/** Read the character again and redraw everything. Keeps the tab, and the piece chosen while it is there. */
	void Refresh();

	/** The world to act in when there is no owning player: a headless test's. */
	void SetWorldContextForTests(UObject* Context) { WorldContextForTests = Context; }

	/** Replaces the read of Slate's Shift key, and only that read, for a test. */
	void SetShiftHeldForTests(bool bHeld) { ShiftHeldForTests = bHeld; }

	/** The handlers the buttons call, not copies of them, for a test: a click on a piece, and on the confirm button. */
	void ClickPieceForTests(int32 Index) { HandlePieceClicked(UCataclysmMerchantLayout::PieceButtonNameFor(Index)); }
	void ClickConfirmForTests() { HandleConfirmClicked(); }

	// ---- What the screen shows, for a test and the captures.

	ECataclysmMerchantTab Tab() const { return ShownTab; }
	int32 ChosenIndex() const { return Chosen; }
	const TArray<FCataclysmForgeEntry>& Entries() const { return ShownEntries; }
	const FCataclysmCraftCard& Card() const { return ShownCard; }
	const TArray<FCataclysmCraftLine>& InfoLines() const { return ShownInfo; }
	const TArray<FCataclysmMerchantPreviewRow>& Preview() const { return ShownPreview; }
	const FString& GoldText() const { return GoldWords; }
	const FString& ListHeadingText() const { return ListHeadingWords; }
	const FString& ListNoteText() const { return ListNoteWords; }
	const FString& ColumnNoteText() const { return ColumnNoteWords; }
	const FString& HintText() const { return HintWords; }
	const FString& ConfirmText() const { return ConfirmWords; }
	const FString& MessageText() const { return Message; }

	/** WHAT THE BOUND WIDGETS SHOW, for a test of the generated `WBP_Merchant`; -1 or empty on a screen made with
	 *  `NewObject`, which has none: the tabs in the row, which one is underlined (-2 for more than one), the confirm's
	 *  label, the price the Nth piece row draws, and how many preview rows are shown. */
	int32 TabsInTheRowForTests() const;
	int32 UnderlinedTabForTests() const;
	FString ConfirmLabelForTests() const;
	FString PiecePriceForTests(int32 Index) const;
	int32 PreviewRowsShownForTests() const;

	/** The most preview rows a tab uses: Sell's five. */
	static constexpr int32 PreviewRowCount = 5;

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleLabel;

	/** Holds one `WBP_CraftTab` per tab, made here. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> TabRow;

	/** The gold held, at the top right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GoldLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CloseButton;

	/** The list: its heading as a `WBP_CraftLine`, then a `WBP_CraftPiece` per piece, filled at run time. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> PieceBox;

	/** The grey note under the list. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ListNote;

	/** The card's frame; hidden while no piece is chosen. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CardFrame;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CardName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CardSub;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> CardLines;

	/** The right-hand column's heading and lines: what the piece sells for, how it was rolled, or its buy back. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> InfoBox;

	/** The grey note under those lines. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ColumnNote;

	/** The preview, five rows of a grey key and its value; the rows a tab does not use are collapsed. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow3;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow4;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PreviewRow5;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey3;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey4;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewKey5;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue1;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue2;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue3;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue4;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewValue5;

	/** "A plain click only chooses a piece. Shift + click ...", right-aligned above the buttons. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ShiftHint;

	/** A refusal, "Hold Shift and click to sell", or what a trade did; collapsed while empty. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CancelButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ConfirmLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Merchant")
	TSoftClassPtr<UCataclysmCraftTab> TabClass =
		TSoftClassPtr<UCataclysmCraftTab>(FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftTab.WBP_CraftTab_C")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Merchant")
	TSoftClassPtr<UCataclysmCraftPiece> PieceClass =
		TSoftClassPtr<UCataclysmCraftPiece>(FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftPiece.WBP_CraftPiece_C")));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Merchant")
	TSoftClassPtr<UCataclysmCraftLine> LineClass =
		TSoftClassPtr<UCataclysmCraftLine>(FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftLine.WBP_CraftLine_C")));

private:
	/** The world to act in: the test's, or the owning player's. */
	const UObject* Context() const;

	/** Whether Shift is held now: the test's answer, or Slate's modifier keys; not held without Slate. */
	bool IsShiftHeld() const;

	/**
	 * THE ONE PLACE A TRADE IS MADE, for the piece chosen on the tab shown. Without Shift it trades nothing and says "Hold
	 * Shift and click to ..." where a refusal shows. With Shift it sells, buys or buys back through `UCataclysmMerchant`.
	 * @return whether a trade was made
	 */
	bool TradeChosen(bool bShiftHeld);

	/** Chooses the Nth piece of the list, or says why it cannot be chosen. */
	bool ChoosePiece(int32 Index);

	/** A piece's click: chooses it, and with Shift trades it. */
	bool ClickPiece(int32 Index, bool bShiftHeld);

	/** The price of the Nth piece of the list on the tab shown. */
	int64 PriceAt(int32 Index) const;

	void DrawTabs();
	void DrawList();
	void DrawCard();
	void DrawInfo();
	void DrawPreview();

	UFUNCTION()
	void HandleTabClicked(FName ButtonName);

	UFUNCTION()
	void HandlePieceClicked(FName ButtonName);

	UFUNCTION()
	void HandleConfirmClicked();

	UFUNCTION()
	void HandleCancelClicked();

	UFUNCTION()
	void HandleCloseClicked();

	ECataclysmMerchantTab ShownTab = ECataclysmMerchantTab::Sell;
	int32 Chosen = INDEX_NONE;

	/** On the Sell tab, the bag's cell of each piece listed, in list order. */
	TArray<int32> ShownCells;

	TArray<FCataclysmForgeEntry> ShownEntries;

	/** What each piece listed costs or sells for, in list order. */
	TArray<int64> ShownPrices;
	FCataclysmCraftCard ShownCard;
	TArray<FCataclysmCraftLine> ShownInfo;
	TArray<FCataclysmMerchantPreviewRow> ShownPreview;
	int32 StockTier = 0;
	FString GoldWords;
	FString ListHeadingWords;
	FString ListNoteWords;
	FString ColumnNoteWords;
	FString HintWords;
	FString ConfirmWords;
	FString Message;
	TOptional<bool> ShiftHeldForTests;

	UPROPERTY(Transient)
	TObjectPtr<UObject> WorldContextForTests;
};
