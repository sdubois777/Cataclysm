// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftLine.h"

#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Rendering/SlateRenderer.h"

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

bool UCataclysmCraftLine::Initialize()
{
	const bool bFirstInitialize = Super::Initialize();
	MakeDrawbackBelow();
	return bFirstInitialize;
}

void UCataclysmCraftLine::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshDisplay();
}

bool UCataclysmCraftLine::IsRightShown() const
{
	return RightLabel != nullptr && RightLabel->GetVisibility() != ESlateVisibility::Collapsed
		&& RightLabel->GetVisibility() != ESlateVisibility::Hidden;
}

bool UCataclysmCraftLine::IsDrawbackBelow() const
{
	return DrawbackBelow != nullptr && DrawbackBelow->GetVisibility() != ESlateVisibility::Collapsed
		&& DrawbackBelow->GetVisibility() != ESlateVisibility::Hidden;
}

FString UCataclysmCraftLine::DrawbackBelowShown() const
{
	return IsDrawbackBelow() ? DrawbackBelow->GetText().ToString() : FString();
}

FLinearColor UCataclysmCraftLine::DrawbackBelowColourShown() const
{
	return DrawbackBelow ? DrawbackBelow->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

bool UCataclysmCraftLine::DrawbackFitsBeside(float BenefitPx, float DrawbackPx, float RowPx)
{
	return BenefitPx + DrawbackGapPx + DrawbackPx <= RowPx;
}

bool UCataclysmCraftLine::HasADrawbackToPlace() const
{
	return Line.Kind == ECataclysmCraftLineKind::Enchantment && !Line.Right.IsEmpty() && RightLabel != nullptr
		&& DrawbackBelow != nullptr;
}

void UCataclysmCraftLine::ArrangeDrawback(float RowPx)
{
	if (!HasADrawbackToPlace() || LeftLabel == nullptr || RowPx <= 0.0f || !FSlateApplication::IsInitialized()
		|| !FSlateApplication::Get().GetRenderer())
	{
		return;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	// BOTH TEXTS UNWRAPPED, each in the font its label draws it in: the benefit at the left, the drawback at the right.
	const float BenefitPx = static_cast<float>(Measure->Measure(LeftLabel->GetText().ToString(), LeftLabel->GetFont()).X);
	const float DrawbackPx = static_cast<float>(Measure->Measure(Line.Right, RightLabel->GetFont()).X);
	ArrangeDrawbackFor(BenefitPx, DrawbackPx, RowPx);
	ArrangedForRowPx = RowPx;
}

void UCataclysmCraftLine::ArrangeDrawbackFor(float BenefitPx, float DrawbackPx, float RowPx)
{
	if (HasADrawbackToPlace())
	{
		ShowDrawbackBeside(DrawbackFitsBeside(BenefitPx, DrawbackPx, RowPx));
	}
}

void UCataclysmCraftLine::ShowDrawbackBeside(bool bBeside)
{
	if (RightLabel)
	{
		RightLabel->SetVisibility(bBeside ? RightShownVisibility : ESlateVisibility::Collapsed);
	}
	if (DrawbackBelow)
	{
		DrawbackBelow->SetVisibility(bBeside ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UCataclysmCraftLine::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// THE ROW'S WIDTH AS LAST LAID OUT. It does not depend on where the drawback is, because the stack gives the row its
	// whole width either way, so placing the drawback cannot change the width it was placed for.
	if (HasADrawbackToPlace() && LineRow)
	{
		const float RowPx = static_cast<float>(LineRow->GetCachedGeometry().GetLocalSize().X);
		if (RowPx > 0.0f && !FMath::IsNearlyEqual(RowPx, ArrangedForRowPx, 0.5f))
		{
			ArrangeDrawback(RowPx);
		}
	}
}

void UCataclysmCraftLine::MakeDrawbackBelow()
{
	if (RightLabel && !bRightShownVisibilityKept)
	{
		RightShownVisibility = RightLabel->GetVisibility();
		bRightShownVisibilityKept = true;
	}
	UPanelWidget* Stack = LineRow ? LineRow->GetParent() : nullptr;
	if (DrawbackBelow != nullptr || Stack == nullptr || WidgetTree == nullptr)
	{
		return;
	}
	DrawbackBelow = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DrawbackBelowLabel"));
	DrawbackBelow->SetAutoWrapText(true);
	DrawbackBelow->SetVisibility(ESlateVisibility::Collapsed);
	Stack->InsertChildAt(Stack->GetChildIndex(LineRow) + 1, DrawbackBelow);
	if (UVerticalBoxSlot* Placed = Cast<UVerticalBoxSlot>(DrawbackBelow->Slot))
	{
		Placed->SetHorizontalAlignment(HAlign_Fill);
		Placed->SetPadding(FMargin(0.0f, 0.0f, 0.0f, CataclysmCraftingLook::LinePaddingPx));
	}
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
	// THE DRAWBACK'S PLACE. An enchantment with a drawback starts with it on the line below, so a line not yet laid out
	// never draws the two texts over each other; `NativeTick` moves it beside the benefit once the row's width is known
	// and both fit. Every other line keeps `RightLabel` as the asset built it.
	MakeDrawbackBelow();
	ArrangedForRowPx = -1.0f;
	if (DrawbackBelow)
	{
		DrawbackBelow->SetText(FText::FromString(bEnchantment ? Line.Right : FString()));
		DrawbackBelow->SetColorAndOpacity(FSlateColor(Look::Drawback()));
		if (RightLabel)
		{
			DrawbackBelow->SetFont(RightLabel->GetFont());
		}
	}
	ShowDrawbackBeside(!HasADrawbackToPlace());
	// A LINE ALREADY LAID OUT, given new words, is placed at once for the width it has, rather than a frame later.
	if (HasADrawbackToPlace() && LineRow)
	{
		ArrangeDrawback(static_cast<float>(LineRow->GetCachedGeometry().GetLocalSize().X));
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
