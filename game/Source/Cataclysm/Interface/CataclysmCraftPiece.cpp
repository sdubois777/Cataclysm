// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftPiece.h"

#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Interface/CataclysmForgeLayout.h"

void UCataclysmCraftPiece::SetPiece(const FCataclysmForgeEntry& Entry, bool bInChosen)
{
	Where = Entry.Where;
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

bool UCataclysmCraftPiece::IsGroundShown() const
{
	return PieceGround != nullptr && PieceGround->GetVisibility() != ESlateVisibility::Hidden
		&& PieceGround->GetVisibility() != ESlateVisibility::Collapsed;
}

void UCataclysmCraftPiece::RefreshDisplay()
{
	Super::RefreshDisplay();
	// THE NAME IN ITS RARITY'S COLOUR, chosen or not: the mocks mark the chosen piece by its ground, not its words.
	if (ChoiceLabel)
	{
		ChoiceLabel->SetColorAndOpacity(FSlateColor(NameColour));
	}
	if (WhereLabel)
	{
		WhereLabel->SetText(FText::FromString(Where));
	}
	if (PieceGround)
	{
		PieceGround->SetVisibility(IsChosen() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
