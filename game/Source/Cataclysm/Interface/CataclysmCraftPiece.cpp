// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftPiece.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmItemPictures.h"

void UCataclysmCraftPiece::SetPiece(const FCataclysmForgeEntry& Entry, bool bInChosen)
{
	Base = Entry.Base;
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

bool UCataclysmCraftPiece::IsPictureShown() const
{
	return ItemPicture != nullptr && ItemPicture->GetVisibility() != ESlateVisibility::Collapsed;
}

void UCataclysmCraftPiece::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshItemPicture();
}

void UCataclysmCraftPiece::RefreshItemPicture()
{
	UOverlaySlot* const Words = PieceRow ? Cast<UOverlaySlot>(PieceRow->Slot) : nullptr;
	UOverlay* const Over = Words ? Cast<UOverlay>(PieceRow->GetParent()) : nullptr;
	if (!Over || !WidgetTree)
	{
		return;
	}
	UTexture2D* const Its = FCataclysmItemPictures::PictureFor(Base);
	if (WordsLeftPx < 0.0f)
	{
		WordsLeftPx = Words->GetPadding().Left;
		WordsTopPx = Words->GetPadding().Top;
		WordsBottomPx = Words->GetPadding().Bottom;
	}
	const float LargePx = StandsOnTwoLines() ? ItemPictureOnTwoLinesPx : ItemPicturePx;
	if (Its && !ItemPicture)
	{
		ItemPicture = WidgetTree->ConstructWidget<UImage>();
		UOverlaySlot* const Left = Over->AddChildToOverlay(ItemPicture);
		Left->SetHorizontalAlignment(HAlign_Left);
		Left->SetVerticalAlignment(VAlign_Center);
		Left->SetPadding(FMargin(WordsLeftPx, 0.0f, 0.0f, 0.0f));
	}
	const bool bShown = ItemPicture && FCataclysmItemPictures::Show(ItemPicture, Its);
	if (ItemPicture && PictureIsPx != LargePx)
	{
		PictureIsPx = LargePx;
		ItemPicture->SetDesiredSizeOverride(FVector2D(LargePx, LargePx));
	}
	const float ApartPx = StandsOnTwoLines() ? HalfALinePx : 0.0f;
	const FMargin Is = Words->GetPadding();
	const FMargin Wanted(WordsLeftPx + (bShown ? LargePx + ItemPictureGapPx : 0.0f), WordsTopPx + ApartPx, Is.Right,
						 WordsBottomPx + ApartPx);
	if (Is != Wanted)
	{
		Words->SetPadding(Wanted);
	}
}

void UCataclysmCraftPiece::RefreshDisplay()
{
	Super::RefreshDisplay();
	RefreshItemPicture();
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
	// TWO LINES OUT OF ONE ROW: every text keeps its place in the row and is drawn half a line higher or lower, and `RefreshItemPicture`
	// makes the row that much higher. The asset stays as it is.
	const float ApartPx = StandsOnTwoLines() ? HalfALinePx : 0.0f;
	if (ChoiceLabel)
	{
		ChoiceLabel->SetRenderTranslation(FVector2D(0.0, -ApartPx));
	}
	for (UTextBlock* const Below : {WhereLabel.Get(), PriceLabel.Get()})
	{
		if (Below)
		{
			Below->SetRenderTranslation(FVector2D(0.0, ApartPx));
		}
	}
	if (PieceGround)
	{
		PieceGround->SetVisibility(IsChosen() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
