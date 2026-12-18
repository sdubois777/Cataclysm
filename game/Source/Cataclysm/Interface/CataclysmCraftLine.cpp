// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftLine.h"

#include "Components/Image.h"
#include "Components/PanelWidget.h"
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
	// THE TIER AS DRAWN: the pips filled in the ink, counted, not the tier the line was given.
	for (int32 Index = 0; ArePipsShown() && Index < TierPips->GetChildrenCount(); ++Index)
	{
		const UImage* Pip = PipAt(Index);
		Shown.Tier += Pip != nullptr && Pip->GetColorAndOpacity().Equals(CataclysmCraftingLook::Ink()) ? 1 : 0;
	}
	return Shown;
}

UImage* UCataclysmCraftLine::PipAt(int32 Index) const
{
	// A PIP IS AN IMAGE INSIDE A SIZE BOX of the pip's size (`make_craft_line`), or an image placed directly.
	UWidget* Child = TierPips != nullptr ? TierPips->GetChildAt(Index) : nullptr;
	if (const UPanelWidget* Box = Cast<UPanelWidget>(Child))
	{
		Child = Box->GetChildrenCount() > 0 ? Box->GetChildAt(0) : nullptr;
	}
	return Cast<UImage>(Child);
}

bool UCataclysmCraftLine::ArePipsShown() const
{
	return TierPips != nullptr && TierPips->GetVisibility() != ESlateVisibility::Collapsed
		&& TierPips->GetVisibility() != ESlateVisibility::Hidden;
}

FLinearColor UCataclysmCraftLine::LeftColourShown() const
{
	return LeftLabel ? LeftLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

bool UCataclysmCraftLine::IsRuleShown() const
{
	return LineRule != nullptr && LineRule->GetVisibility() != ESlateVisibility::Collapsed
		&& LineRule->GetVisibility() != ESlateVisibility::Hidden;
}

float UCataclysmCraftLine::LeftFontPointsShown() const
{
	return LeftLabel ? static_cast<float>(LeftLabel->GetFont().Size) : 0.0f;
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
	const bool bTier = Line.Kind == ECataclysmCraftLineKind::Tier;
	const bool bUnlearned = Line.Kind == ECataclysmCraftLineKind::Unlearned;
	if (LeftLabel)
	{
		LeftLabel->SetText(FText::FromString(Line.Left));
		LeftLabel->SetColorAndOpacity(FSlateColor(bHeading ? Look::Heading()
			: bEnchantment ? Look::Enchantment()
			: bUnlearned ? Look::Greyed()
			: Look::Ink()));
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
	// THE KNOWN TIER'S PIPS, on a learned affix's line only: the first `Tier` in the ink, the rest the empty pip's grey.
	if (TierPips)
	{
		TierPips->SetVisibility(bTier ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		for (int32 Index = 0; Index < TierPips->GetChildrenCount(); ++Index)
		{
			if (UImage* Pip = PipAt(Index))
			{
				Pip->SetColorAndOpacity(Index < Line.Tier ? Look::Ink() : Look::PipEmpty());
			}
		}
	}
}
