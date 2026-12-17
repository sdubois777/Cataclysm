// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftLine.h"

#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Interface/CataclysmCraftingLook.h"

void UCataclysmCraftLine::SetLine(const FCataclysmCraftLine& InLine)
{
	Line = InLine;
	RefreshDisplay();
}

FCataclysmCraftLine UCataclysmCraftLine::LineShown() const
{
	FCataclysmCraftLine Shown;
	Shown.Kind = Line.Kind;
	Shown.Left = LeftLabel ? LeftLabel->GetText().ToString() : FString();
	Shown.Right = RightLabel ? RightLabel->GetText().ToString() : FString();
	return Shown;
}

FLinearColor UCataclysmCraftLine::LeftColourShown() const
{
	return LeftLabel ? LeftLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

void UCataclysmCraftLine::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshDisplay();
}

void UCataclysmCraftLine::RefreshDisplay()
{
	namespace Look = CataclysmCraftingLook;
	const bool bHeading = Line.Kind == ECataclysmCraftLineKind::Heading;
	const bool bEnchantment = Line.Kind == ECataclysmCraftLineKind::Enchantment;
	if (LeftLabel)
	{
		LeftLabel->SetText(FText::FromString(Line.Left));
		LeftLabel->SetColorAndOpacity(FSlateColor(bHeading ? Look::Heading() : bEnchantment ? Look::Enchantment() : Look::Ink()));
		FSlateFontInfo Font = LeftLabel->GetFont();
		Font.Size = Look::Points(bHeading ? Look::HeadingFontPx : Look::RowFontPx);
		Font.LetterSpacing = bHeading ? Look::HeadingLetterSpacing : 0;
		LeftLabel->SetFont(Font);
	}
	if (RightLabel)
	{
		RightLabel->SetText(FText::FromString(Line.Right));
		RightLabel->SetColorAndOpacity(FSlateColor(bEnchantment ? Look::Drawback() : Look::Grey()));
		FSlateFontInfo Font = RightLabel->GetFont();
		Font.Size = Look::Points(bEnchantment ? Look::RowFontPx : Look::NoteFontPx);
		RightLabel->SetFont(Font);
	}
	if (LineRule)
	{
		LineRule->SetVisibility(bHeading ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}
