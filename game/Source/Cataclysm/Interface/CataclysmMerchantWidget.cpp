// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmMerchantWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Framework/Application/SlateApplication.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmCraftLine.h"
#include "Interface/CataclysmCraftPiece.h"
#include "Interface/CataclysmCraftTab.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmMerchant.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"

void UCataclysmMerchantWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (TitleLabel)
	{
		TitleLabel->SetText(FText::FromString(UCataclysmMerchantLayout::Title));
	}
	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCataclysmMerchantWidget::HandleCloseClicked);
	}
	if (CancelButton)
	{
		CancelButton->OnClicked.AddUniqueDynamic(this, &UCataclysmMerchantWidget::HandleCancelClicked);
	}
	if (ConfirmButton)
	{
		ConfirmButton->OnClicked.AddUniqueDynamic(this, &UCataclysmMerchantWidget::HandleConfirmClicked);
	}
	Refresh();
}

const UObject* UCataclysmMerchantWidget::Context() const
{
	if (WorldContextForTests)
	{
		return WorldContextForTests;
	}
	return GetOwningPlayer() != nullptr ? static_cast<const UObject*>(GetOwningPlayer()) : this;
}

bool UCataclysmMerchantWidget::IsShiftHeld() const
{
	if (ShiftHeldForTests.IsSet())
	{
		return ShiftHeldForTests.GetValue();
	}
	// NOT HELD WITHOUT SLATE: a commandlet or a server has no keyboard, so nothing there trades by accident.
	return FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsShiftDown();
}

bool UCataclysmMerchantWidget::Press(const FString& Command)
{
	bool bDone = false;
	if (Command.StartsWith(TEXT("Tab:")))
	{
		const FString Wanted = Command.RightChop(4);
		for (const ECataclysmMerchantTab Each : UCataclysmMerchantLayout::Tabs())
		{
			if (Wanted.Equals(UCataclysmMerchantLayout::TabName(Each).Replace(TEXT(" "), TEXT("")), ESearchCase::IgnoreCase))
			{
				// A PIECE CHOSEN ON ANOTHER TAB IS LET GO: its index means a different piece here.
				if (Each != ShownTab)
				{
					Chosen = INDEX_NONE;
				}
				ShownTab = Each;
				Message.Reset();
				bDone = true;
			}
		}
	}
	else if (Command.StartsWith(TEXT("ShiftPiece:")))
	{
		bDone = ClickPiece(FCString::Atoi(*Command.RightChop(11)), /*bShiftHeld*/ true);
	}
	else if (Command.StartsWith(TEXT("Piece:")))
	{
		bDone = ClickPiece(FCString::Atoi(*Command.RightChop(6)), /*bShiftHeld*/ false);
	}
	else if (Command == TEXT("ShiftConfirm"))
	{
		bDone = TradeChosen(/*bShiftHeld*/ true);
	}
	else if (Command == TEXT("Confirm"))
	{
		bDone = TradeChosen(/*bShiftHeld*/ false);
	}
	else if (Command == TEXT("Cancel"))
	{
		bDone = Chosen != INDEX_NONE;
		Chosen = INDEX_NONE;
		Message.Reset();
	}
	else if (Command == TEXT("Close"))
	{
		Chosen = INDEX_NONE;
		Message.Reset();
		if (ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(GetOwningPlayer()))
		{
			Controller->ToggleMerchant();
		}
		bDone = true;
	}
	Refresh();
	return bDone;
}

bool UCataclysmMerchantWidget::ClickPiece(int32 Index, bool bShiftHeld)
{
	if (!ChoosePiece(Index))
	{
		return false;
	}
	return bShiftHeld ? TradeChosen(/*bShiftHeld*/ true) : true;
}

bool UCataclysmMerchantWidget::ChoosePiece(int32 Index)
{
	if (!ShownEntries.IsValidIndex(Index))
	{
		return false;
	}
	if (ShownEntries[Index].bGone)
	{
		Message = UCataclysmMerchant::BoughtAlreadyRefusal;
		return false;
	}
	Chosen = Index;
	Message.Reset();
	return true;
}

bool UCataclysmMerchantWidget::TradeChosen(bool bShiftHeld)
{
	if (!ShownEntries.IsValidIndex(Chosen))
	{
		Message = UCataclysmMerchantLayout::ConfirmIdleText(ShownTab) + TEXT(" first.");
		return false;
	}
	// THE SHIFT GATE, the one place it is checked (the owner, 2026-12-17).
	if (!bShiftHeld)
	{
		Message = UCataclysmMerchantLayout::HoldShiftText(ShownTab) + TEXT(".");
		return false;
	}
	int64 Gold = 0;
	FString Said;
	bool bTraded = false;
	switch (ShownTab)
	{
	case ECataclysmMerchantTab::Buy:
		bTraded = UCataclysmMerchant::Buy(Context(), Chosen, Gold, Said);
		break;
	case ECataclysmMerchantTab::BuyBack:
		bTraded = UCataclysmMerchant::BuyBack(Context(), Chosen, Gold, Said);
		break;
	case ECataclysmMerchantTab::Sell:
	default:
		bTraded = ShownCells.IsValidIndex(Chosen) && UCataclysmMerchant::Sell(Context(), ShownCells[Chosen], Gold, Said);
		break;
	}
	Message = Said;
	if (bTraded)
	{
		// THE LIST HAS MOVED: a sold piece has left it, a sale has gone to Buy back.
		Chosen = INDEX_NONE;
	}
	return bTraded;
}

int64 UCataclysmMerchantWidget::PriceAt(int32 Index) const
{
	return ShownPrices.IsValidIndex(Index) ? ShownPrices[Index] : 0;
}

void UCataclysmMerchantWidget::Refresh()
{
	// THE LISTS' INSET FROM THEIR SCROLL BARS (2026-12-18): what each of the three scroll boxes holds, the two grey notes
	// keeping their own padding inside it. THE PIECES take it row by row, a piece inside its ground and the heading on
	// its slot, so the chosen piece's ground keeps the list's whole width; the list's own slot is set to none, for a
	// screen generated while it carried it (`UCataclysmForgeWidget::RefreshDisplay`). Here rather than in
	// `NativeConstruct`, which a test's screen never receives.
	UCataclysmForgeLayout::SetRightPadding(PieceBox, 0.0f);
	UCataclysmForgeLayout::InsetFromScrollBar(ListNote, CataclysmCraftingLook::QuietPaddingXPx);
	// THE FRAMED CARD REACHES ITS COLUMN'S EDGE, as the forge's does and as the merchant's mocks draw it (ruled
	// 2026-12-18, for consistency): no inset on its slot; its own padding, 20 + 1, keeps its words off the edge.
	UCataclysmForgeLayout::SetRightPadding(CardFrame, 0.0f);
	UCataclysmForgeLayout::InsetFromScrollBar(InfoBox);
	UCataclysmForgeLayout::InsetFromScrollBar(ColumnNote, CataclysmCraftingLook::QuietPaddingXPx);

	const UObject* World = Context();
	const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(World);
	const UCataclysmInventoryComponent* Bag = Character != nullptr ? Character->GetInventory() : nullptr;
	if (ShownTab == ECataclysmMerchantTab::Buy)
	{
		// A CHARACTER WITH NO STOCK YET gets its first one now, one tier above its own (crafting slice 5).
		UCataclysmMerchant::EnsureStockFor(World);
	}
	const ACataclysmPlayerState* State =
		Character != nullptr ? Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;

	int64 Held = 0;
	const bool bGoldKnown = UCataclysmGameInstance::GoldHeldBy(World, Held);
	// WHAT CAN BE USED, and on one more line what the run's tier has not opened (2026-12-30).
	GoldWords = bGoldKnown
		? UCataclysmGameInstance::WithTheGoldClosedLine(World, UCataclysmMerchantLayout::GoldText(Held))
		: FString();

	ShownEntries.Reset();
	ShownPrices.Reset();
	ShownCells.Reset();
	TArray<const FCataclysmItem*> Items;
	StockTier = State != nullptr ? State->GetMerchantStockTier() : 0;
	int32 SalesKept = 0;
	switch (ShownTab)
	{
	case ECataclysmMerchantTab::Buy:
		if (State != nullptr)
		{
			const int64 Price = UCataclysmMerchant::BuyPriceAt(StockTier);
			const TArray<FCataclysmMerchantStockPiece>& Stock = State->GetMerchantStock();
			for (int32 Index = 0; Index < Stock.Num(); ++Index)
			{
				ShownEntries.Add(UCataclysmMerchantLayout::StockEntryFor(Stock[Index], Index, Price));
				ShownPrices.Add(Price);
				Items.Add(&Stock[Index].Item);
			}
		}
		break;
	case ECataclysmMerchantTab::BuyBack:
		if (State != nullptr)
		{
			const TArray<FCataclysmMerchantSale>& Sales = State->GetMerchantBuyBack();
			SalesKept = Sales.Num();
			for (int32 Index = 0; Index < Sales.Num(); ++Index)
			{
				ShownEntries.Add(UCataclysmMerchantLayout::SaleEntryFor(Sales[Index], Index));
				ShownPrices.Add(Sales[Index].Price);
				Items.Add(&Sales[Index].Item);
			}
		}
		break;
	case ECataclysmMerchantTab::Sell:
	default:
		for (const int32 Cell : UCataclysmMerchant::CarriedPiecesOf(Character))
		{
			const FCataclysmItem* Item = Bag != nullptr ? Bag->ItemAt(Cell) : nullptr;
			if (Item != nullptr)
			{
				// WHAT THE SALE PAYS THIS CHARACTER, which its `gold_gain` can make 0 (drawbacks slice 2).
				const int64 Paid = UCataclysmMerchant::SalePayOf(this, *Item);
				ShownEntries.Add(UCataclysmMerchantLayout::SellEntryFor(*Item, ShownEntries.Num(), Paid));
				ShownPrices.Add(Paid);
				ShownCells.Add(Cell);
				Items.Add(Item);
			}
		}
		break;
	}
	if (!ShownEntries.IsValidIndex(Chosen) || ShownEntries[Chosen].bGone)
	{
		Chosen = INDEX_NONE;
	}

	ListHeadingWords = UCataclysmMerchantLayout::ListHeading(ShownTab, StockTier, SalesKept);
	ListNoteWords = UCataclysmMerchantLayout::ListNote(ShownTab);
	HintWords = UCataclysmMerchantLayout::HintText(ShownTab);
	ShownCard = FCataclysmCraftCard();
	ShownInfo.Reset();
	ShownPreview.Reset();
	ColumnNoteWords.Reset();
	if (Chosen != INDEX_NONE)
	{
		const FCataclysmItem& Item = *Items[Chosen];
		const int64 Price = PriceAt(Chosen);
		switch (ShownTab)
		{
		case ECataclysmMerchantTab::Buy:
			ShownCard = UCataclysmMerchantLayout::UnknownCardFor(Item);
			ShownInfo = UCataclysmMerchantLayout::BuyLinesFor(Item, StockTier);
			break;
		case ECataclysmMerchantTab::BuyBack:
			ShownCard = UCataclysmMerchantLayout::CardFor(Item, /*bSold*/ true);
			ShownInfo = UCataclysmMerchantLayout::BuyBackLinesFor(Item, Price);
			break;
		case ECataclysmMerchantTab::Sell:
		default:
			ShownCard = UCataclysmMerchantLayout::CardFor(Item, /*bSold*/ false);
			ShownInfo = UCataclysmMerchantLayout::SellLinesFor(Item, Price);
			break;
		}
		ColumnNoteWords = UCataclysmMerchantLayout::ColumnNote(ShownTab);
		// A STOCK PIECE IS NAMED BY ITS BASE ("Greatsword"); a carried or sold one with its level ("Band of Ash +0").
		const FString& PieceName =
			ShownTab == ECataclysmMerchantTab::Buy ? ShownEntries[Chosen].Name : ShownEntries[Chosen].Label;
		ShownPreview = UCataclysmMerchantLayout::PreviewFor(ShownTab, PieceName, Price, Held);
		ConfirmWords = UCataclysmMerchantLayout::ConfirmText(ShownTab, Price);
	}
	else
	{
		ConfirmWords = UCataclysmMerchantLayout::ConfirmIdleText(ShownTab);
	}

	DrawTabs();
	DrawList();
	DrawCard();
	DrawInfo();
	DrawPreview();
}

void UCataclysmMerchantWidget::DrawTabs()
{
	if (GoldLabel)
	{
		GoldLabel->SetText(FText::FromString(GoldWords));
	}
	TSubclassOf<UCataclysmCraftTab> TabWidgetClass = TabClass.LoadSynchronous();
	if (TabRow == nullptr || !TabWidgetClass)
	{
		return;
	}
	TabRow->ClearChildren();
	for (const ECataclysmMerchantTab Each : UCataclysmMerchantLayout::Tabs())
	{
		if (UCataclysmCraftTab* TabButton = CreateWidget<UCataclysmCraftTab>(this, TabWidgetClass))
		{
			TabButton->SetChoice(UCataclysmMerchantLayout::TabButtonNameFor(Each),
								 FText::FromString(UCataclysmMerchantLayout::TabName(Each)),
								 /*bChosen*/ Each == ShownTab, /*bAvailable*/ true);
			TabButton->OnChoiceClicked.AddDynamic(this, &UCataclysmMerchantWidget::HandleTabClicked);
			TabRow->AddChild(TabButton);
		}
	}
}

void UCataclysmMerchantWidget::DrawList()
{
	if (ListNote)
	{
		ListNote->SetText(FText::FromString(ListNoteWords));
	}
	if (PieceBox == nullptr)
	{
		return;
	}
	PieceBox->ClearChildren();
	TSubclassOf<UCataclysmCraftPiece> PieceWidgetClass = PieceClass.LoadSynchronous();
	TSubclassOf<UCataclysmCraftLine> LineWidgetClass = LineClass.LoadSynchronous();
	if (!PieceWidgetClass || !LineWidgetClass)
	{
		return;
	}
	if (UCataclysmCraftLine* Heading = CreateWidget<UCataclysmCraftLine>(this, LineWidgetClass))
	{
		FCataclysmCraftLine Words;
		Words.Kind = ECataclysmCraftLineKind::Heading;
		Words.Left = ListHeadingWords;
		Heading->SetLine(Words);
		PieceBox->AddChild(Heading);
		UCataclysmForgeLayout::InsetFromScrollBar(Heading);
	}
	for (int32 Index = 0; Index < ShownEntries.Num(); ++Index)
	{
		if (UCataclysmCraftPiece* Piece = CreateWidget<UCataclysmCraftPiece>(this, PieceWidgetClass))
		{
			Piece->SetPiece(ShownEntries[Index], /*bChosen*/ Index == Chosen);
			Piece->OnChoiceClicked.AddDynamic(this, &UCataclysmMerchantWidget::HandlePieceClicked);
			PieceBox->AddChild(Piece);
		}
	}
}

void UCataclysmMerchantWidget::DrawCard()
{
	if (CardFrame)
	{
		CardFrame->SetVisibility(Chosen != INDEX_NONE ? ESlateVisibility::SelfHitTestInvisible
													  : ESlateVisibility::Hidden);
	}
	if (CardName)
	{
		CardName->SetText(FText::FromString(ShownCard.Name));
		CardName->SetColorAndOpacity(FSlateColor(ShownCard.NameColour));
	}
	if (CardSub)
	{
		CardSub->SetText(FText::FromString(ShownCard.Sub));
	}
	if (CardLines == nullptr)
	{
		return;
	}
	CardLines->ClearChildren();
	TSubclassOf<UCataclysmCraftLine> LineWidgetClass = LineClass.LoadSynchronous();
	for (const FCataclysmCraftLine& Each : ShownCard.Lines)
	{
		if (UCataclysmCraftLine* Line = LineWidgetClass ? CreateWidget<UCataclysmCraftLine>(this, LineWidgetClass) : nullptr)
		{
			Line->SetLine(Each);
			CardLines->AddChild(Line);
		}
	}
}

void UCataclysmMerchantWidget::DrawInfo()
{
	if (ColumnNote)
	{
		ColumnNote->SetText(FText::FromString(ColumnNoteWords));
	}
	if (InfoBox == nullptr)
	{
		return;
	}
	InfoBox->ClearChildren();
	TSubclassOf<UCataclysmCraftLine> LineWidgetClass = LineClass.LoadSynchronous();
	for (const FCataclysmCraftLine& Each : ShownInfo)
	{
		// A 1 PX EDGE RULE OVER THE SUM, the mocks' `.sum { border-top: 1px }`. The sum line hides its own rule
		// (`UCataclysmCraftLine`); this one is drawn above it, as the mocks draw it.
		if (Each.Kind == ECataclysmCraftLineKind::Sum && WidgetTree != nullptr)
		{
			if (UBorder* Rule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass()))
			{
				Rule->SetBrushColor(CataclysmCraftingLook::Edge());
				Rule->SetPadding(FMargin(0.0f, 1.0f, 0.0f, 0.0f));
				// THE MOCK'S `margin-top: 6px` over the rule.
				if (UVerticalBoxSlot* RuleSlot = Cast<UVerticalBoxSlot>(InfoBox->AddChild(Rule)))
				{
					RuleSlot->SetPadding(FMargin(0.0f, CataclysmCraftingLook::SumMarginTopPx, 0.0f, 0.0f));
				}
			}
		}
		if (UCataclysmCraftLine* Line = LineWidgetClass ? CreateWidget<UCataclysmCraftLine>(this, LineWidgetClass) : nullptr)
		{
			Line->SetLine(Each);
			InfoBox->AddChild(Line);
		}
	}
}

void UCataclysmMerchantWidget::DrawPreview()
{
	UWidget* Rows[PreviewRowCount] = {PreviewRow1, PreviewRow2, PreviewRow3, PreviewRow4, PreviewRow5};
	UTextBlock* Keys[PreviewRowCount] = {PreviewKey1, PreviewKey2, PreviewKey3, PreviewKey4, PreviewKey5};
	UTextBlock* Values[PreviewRowCount] = {PreviewValue1, PreviewValue2, PreviewValue3, PreviewValue4, PreviewValue5};
	for (int32 Index = 0; Index < PreviewRowCount; ++Index)
	{
		const bool bUsed = ShownPreview.IsValidIndex(Index);
		if (Rows[Index])
		{
			Rows[Index]->SetVisibility(bUsed ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
		if (Keys[Index])
		{
			Keys[Index]->SetText(FText::FromString(bUsed ? ShownPreview[Index].Key : FString()));
		}
		if (Values[Index])
		{
			Values[Index]->SetText(FText::FromString(bUsed ? ShownPreview[Index].Value : FString()));
		}
	}
	if (ShiftHint)
	{
		ShiftHint->SetText(FText::FromString(HintWords));
	}
	if (MessageLabel)
	{
		MessageLabel->SetText(FText::FromString(Message));
		MessageLabel->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed
													  : ESlateVisibility::SelfHitTestInvisible);
	}
	if (ConfirmLabel)
	{
		ConfirmLabel->SetText(FText::FromString(ConfirmWords));
	}
}

void UCataclysmMerchantWidget::HandleTabClicked(FName ButtonName)
{
	ECataclysmMerchantTab Tab;
	if (UCataclysmMerchantLayout::TabForButton(ButtonName, Tab))
	{
		Press(TEXT("Tab:") + UCataclysmMerchantLayout::TabName(Tab).Replace(TEXT(" "), TEXT("")));
	}
}

void UCataclysmMerchantWidget::HandlePieceClicked(FName ButtonName)
{
	const int32 Index = UCataclysmMerchantLayout::PieceIndexForButton(ButtonName);
	if (Index != INDEX_NONE)
	{
		// SHIFT IS READ AT THE CLICK, from the keyboard (or a test's answer), and the press says which it was.
		Press(FString::Printf(TEXT("%s:%d"), IsShiftHeld() ? TEXT("ShiftPiece") : TEXT("Piece"), Index));
	}
}

void UCataclysmMerchantWidget::HandleConfirmClicked()
{
	Press(IsShiftHeld() ? TEXT("ShiftConfirm") : TEXT("Confirm"));
}

void UCataclysmMerchantWidget::HandleCancelClicked()
{
	Press(TEXT("Cancel"));
}

void UCataclysmMerchantWidget::HandleCloseClicked()
{
	Press(TEXT("Close"));
}

// ---- What the bound widgets show, for a test of the generated `WBP_Merchant`.

int32 UCataclysmMerchantWidget::TabsInTheRowForTests() const
{
	return TabRow ? TabRow->GetChildrenCount() : -1;
}

int32 UCataclysmMerchantWidget::UnderlinedTabForTests() const
{
	if (!TabRow)
	{
		return -1;
	}
	int32 Found = -1;
	for (int32 Index = 0; Index < TabRow->GetChildrenCount(); ++Index)
	{
		const UCataclysmCraftTab* CraftTab = Cast<UCataclysmCraftTab>(TabRow->GetChildAt(Index));
		if (CraftTab && CraftTab->IsUnderlined())
		{
			if (Found != -1)
			{
				return -2;
			}
			Found = Index;
		}
	}
	return Found;
}

FString UCataclysmMerchantWidget::ConfirmLabelForTests() const
{
	return ConfirmLabel ? ConfirmLabel->GetText().ToString() : FString();
}

FString UCataclysmMerchantWidget::PiecePriceForTests(int32 Index) const
{
	// THE NTH PIECE ROW, past the heading line the list opens with.
	int32 Seen = 0;
	for (int32 Child = 0; PieceBox != nullptr && Child < PieceBox->GetChildrenCount(); ++Child)
	{
		if (const UCataclysmCraftPiece* Piece = Cast<UCataclysmCraftPiece>(PieceBox->GetChildAt(Child)))
		{
			if (Seen++ == Index)
			{
				return Piece->PriceShown();
			}
		}
	}
	return FString();
}

int32 UCataclysmMerchantWidget::PreviewRowsShownForTests() const
{
	const UWidget* Rows[PreviewRowCount] = {PreviewRow1, PreviewRow2, PreviewRow3, PreviewRow4, PreviewRow5};
	int32 Shown = 0;
	for (const UWidget* Row : Rows)
	{
		if (Row == nullptr)
		{
			return -1;
		}
		Shown += Row->GetVisibility() != ESlateVisibility::Collapsed ? 1 : 0;
	}
	return Shown;
}
