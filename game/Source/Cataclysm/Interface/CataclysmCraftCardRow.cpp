// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftCardRow.h"

#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Interface/CataclysmCraftingLook.h"

void UCataclysmCraftCardRow::SetCardLine(const FCataclysmCraftLine& InLine, FName ButtonName, bool bInPicked)
{
	Line = InLine;
	SetChoice(ButtonName, FText::FromString(InLine.Left), bInPicked, /*bAvailable*/ true);
}

FCataclysmCraftLine UCataclysmCraftCardRow::LineShown() const
{
	FCataclysmCraftLine Shown;
	Shown.Kind = Line.Kind;
	Shown.Left = ChoiceLabel ? ChoiceLabel->GetText().ToString() : FString();
	Shown.Right = NoteLabel ? NoteLabel->GetText().ToString() : FString();
	Shown.AffixIndex = Line.AffixIndex;
	Shown.SocketIndex = Line.SocketIndex;
	return Shown;
}

bool UCataclysmCraftCardRow::IsPickedGroundShown() const
{
	return CardRowGround != nullptr && CardRowGround->GetVisibility() != ESlateVisibility::Hidden
		&& CardRowGround->GetVisibility() != ESlateVisibility::Collapsed;
}

FString UCataclysmCraftCardRow::ArrowShown() const
{
	return ArrowLabel ? ArrowLabel->GetText().ToString() : FString();
}

FLinearColor UCataclysmCraftCardRow::ArrowColourShown() const
{
	return ArrowLabel ? ArrowLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

void UCataclysmCraftCardRow::RefreshDisplay()
{
	namespace Look = CataclysmCraftingLook;
	Super::RefreshDisplay();
	// THE WORDS IN THE INK, selected or not, as the mocks draw them: the selected line is marked by its ground and its
	// arrow (`.part.picked`), not its words.
	if (ChoiceLabel)
	{
		ChoiceLabel->SetColorAndOpacity(FSlateColor(Look::Ink()));
	}
	if (NoteLabel)
	{
		NoteLabel->SetText(FText::FromString(Line.Right));
		NoteLabel->SetColorAndOpacity(FSlateColor(Look::Grey()));
	}
	if (ArrowLabel)
	{
		// THE ARROW IS U+203A, which Selawik draws; the mock's U+25B8 is not in the font
		// (tools/tests/test_the_crafting_font_ships_with_its_licence_and_covers_the_screen.py).
		ArrowLabel->SetText(FText::FromString(TEXT("\u203A")));
		ArrowLabel->SetColorAndOpacity(FSlateColor(IsChosen() ? Look::Ink() : Look::Greyed()));
	}
	if (CardRowGround)
	{
		CardRowGround->SetVisibility(IsChosen() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
