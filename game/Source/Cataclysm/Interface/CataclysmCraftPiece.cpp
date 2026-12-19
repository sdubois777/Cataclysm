// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftPiece.h"

#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"

void UCataclysmCraftPiece::SetPiece(const FCataclysmForgeEntry& Entry, bool bInChosen)
{
	Where = Entry.Where;
	Price = Entry.Price;
	bGone = Entry.bGone;
	NameColour = Entry.Colour;
	SetChoice(Entry.ButtonName, FText::FromString(Entry.Name), bInChosen, /*bAvailable*/ true);
}

FString UCataclysmCraftPiece::NameShown() const
{
	return ChoiceLabel ? ChoiceLabel->GetText().ToString() : FString();
}

FLinearColor UCataclysmCraftPiece::NameColourShown() const
{
	return ChoiceLabel ? ChoiceLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

FString UCataclysmCraftPiece::WhereShown() const
{
	return WhereLabel ? WhereLabel->GetText().ToString() : FString();
}

FString UCataclysmCraftPiece::PriceShown() const
{
	return PriceLabel != nullptr && PriceLabel->GetVisibility() != ESlateVisibility::Collapsed
		? PriceLabel->GetText().ToString()
		: FString();
}

FLinearColor UCataclysmCraftPiece::PriceColourShown() const
{
	return PriceLabel ? PriceLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

FLinearColor UCataclysmCraftPiece::WhereColourShown() const
{
	return WhereLabel ? WhereLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

bool UCataclysmCraftPiece::IsGroundShown() const
{
	return PieceGround != nullptr && PieceGround->GetVisibility() != ESlateVisibility::Hidden
		&& PieceGround->GetVisibility() != ESlateVisibility::Collapsed;
}

void UCataclysmCraftPiece::RefreshDisplay()
{
	Super::RefreshDisplay();
	// THE WORDS KEPT CLEAR OF THE SCROLL BAR, INSIDE THE GROUND, which keeps the list's whole width (2026-12-18).
	UCataclysmForgeLayout::InsetFromScrollBar(PieceRow, CataclysmCraftingLook::PiecePaddingXPx);
	// THE NAME IN ITS RARITY'S COLOUR, chosen or not: the mocks mark the chosen piece by its ground, not its words.
	// A BOUGHT STOCK PIECE (`.piece.gone`, crafting slice 5) is drawn whole in the edge colour.
	if (ChoiceLabel)
	{
		ChoiceLabel->SetColorAndOpacity(FSlateColor(bGone ? CataclysmCraftingLook::Edge() : NameColour));
	}
	if (WhereLabel)
	{
		WhereLabel->SetText(FText::FromString(Where));
		WhereLabel->SetColorAndOpacity(FSlateColor(bGone ? CataclysmCraftingLook::Edge() : CataclysmCraftingLook::Grey()));
	}
	if (PriceLabel)
	{
		PriceLabel->SetText(FText::FromString(Price));
		PriceLabel->SetColorAndOpacity(FSlateColor(bGone ? CataclysmCraftingLook::Edge() : CataclysmCraftingLook::Gold()));
		PriceLabel->SetVisibility(Price.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (PieceGround)
	{
		PieceGround->SetVisibility(IsChosen() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
