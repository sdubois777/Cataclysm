// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftLine.h"

#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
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

float UCataclysmCraftLine::RightFontPointsShown() const
{
	return RightLabel ? static_cast<float>(RightLabel->GetFont().Size) : 0.0f;
}

FLinearColor UCataclysmCraftLine::RightColourShown() const
{
	return RightLabel ? RightLabel->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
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
	// THE MERCHANT'S TWO KINDS (crafting slice 5): the rarity chances, smaller and closer (`.odds .row`), and the Sell
	// price (`.sum`), its price in gold and larger, with no rule under it.
	const bool bOdds = Line.Kind == ECataclysmCraftLineKind::Odds;
	const bool bSum = Line.Kind == ECataclysmCraftLineKind::Sum;
	if (LeftLabel)
	{
		LeftLabel->SetText(FText::FromString(Line.Left));
		const FLinearColor KindColour = bHeading ? Look::Heading()
			: bEnchantment ? Look::Enchantment()
			: bUnlearned ? Look::Greyed()
			: Look::Ink();
		LeftLabel->SetColorAndOpacity(FSlateColor(Line.LeftColour.Get(KindColour)));
		FSlateFontInfo Font = LeftLabel->GetFont();
		Font.Size = Look::Points(bHeading ? Look::HeadingFontPx : bOdds ? Look::OddsFontPx : Look::RowFontPx);
		Font.LetterSpacing = bHeading ? Look::HeadingLetterSpacing : 0;
		LeftLabel->SetFont(Font);
	}
	if (RightLabel)
	{
		RightLabel->SetText(FText::FromString(Line.Right));
		RightLabel->SetColorAndOpacity(FSlateColor(bEnchantment ? Look::Drawback() : bSum ? Look::Gold() : Look::Grey()));
		FSlateFontInfo Font = RightLabel->GetFont();
		Font.Size = Look::Points(bEnchantment ? Look::RowFontPx : bSum ? Look::SumPriceFontPx : Look::NoteFontPx);
		RightLabel->SetFont(Font);
	}
	if (LineRule)
	{
		LineRule->SetVisibility(bHeading || bSum ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (UVerticalBoxSlot* RowSlot = LineRow ? Cast<UVerticalBoxSlot>(LineRow->Slot) : nullptr)
	{
		const float RowPadding = bOdds ? Look::OddsPaddingPx : bSum ? Look::SumPaddingPx : Look::LinePaddingPx;
		RowSlot->SetPadding(FMargin(0.0f, RowPadding, 0.0f, RowPadding));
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
