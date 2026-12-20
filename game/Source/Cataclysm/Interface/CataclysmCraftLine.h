// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Interface/CataclysmForgeLayout.h"
#include "CataclysmCraftLine.generated.h"

class UImage;
class UPanelWidget;
class UTextBlock;
class UWidget;

/**
 * One line of the crafting screen's item card, or a heading of its item list: the approved mocks' `.head` and
 * `.card .row`. Words at the left and a note at the right, a one-pixel rule under a line. `WBP_CraftLine`, made and
 * styled by `tools/generate_crafting_screen_assets.py`; the colours and sizes that change with the line's kind are set
 * here, from `CataclysmCraftingLook`. Crafting screen slice 2a.
 */
UCLASS()
class CATACLYSM_API UCataclysmCraftLine : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows this line. */
	void SetLine(const FCataclysmCraftLine& InLine);

	/** The line shown, for a test, as its words read back from the widget. */
	FCataclysmCraftLine LineShown() const;

	/** The colour the words at the left are drawn in, for a test. */
	FLinearColor LeftColourShown() const;

	/** Whether the seven tier pips are shown, for a test: only on a `Tier` line. */
	bool ArePipsShown() const;

	/** Whether the rule under the line is shown, for a test: on every line but a heading. */
	bool IsRuleShown() const;

	/** The size of the words at the left, in font points, for a test. */
	float LeftFontPointsShown() const;

	/** The size of the words at the right, in font points, and their colour, for a test. Crafting slice 5. */
	float RightFontPointsShown() const;
	FLinearColor RightColourShown() const;

	//~ AN ENCHANTMENT'S DRAWBACK, BESIDE ITS BENEFIT OR ON THE LINE BELOW IT (the owner's report, 2026-12-19: a long
	//~ benefit and a long drawback drew over each other, because `RightLabel` does not wrap and takes its whole width).

	/** The gap between the benefit and a drawback beside it: `RightLabel`'s left slot padding, as
	 *  `tools/generate_crafting_screen_assets.py` (`make_craft_line`) builds it. */
	static constexpr float DrawbackGapPx = 12.0f;

	/** Whether a drawback of `DrawbackPx` fits beside a benefit of `BenefitPx` on one line of a row `RowPx` wide: the
	 *  two texts' widths, unwrapped, and the gap between them, at most the row's width. */
	static bool DrawbackFitsBeside(float BenefitPx, float DrawbackPx, float RowPx);

	/** Places an enchantment line's drawback for a row `RowPx` wide, measuring both texts in their own fonts with
	 *  Slate's font measure. Does nothing on any other line, on one with no drawback, or when Slate has no renderer to
	 *  measure with, which leaves the drawback where it is. `NativeTick` calls it whenever the row's width changes. */
	void ArrangeDrawback(float RowPx);

	/** The same decision for stated widths, without the font measure, for a test. */
	void ArrangeDrawbackFor(float BenefitPx, float DrawbackPx, float RowPx);

	/** Whether the drawback is shown on its own line under the benefit, and that line's words and colour, for a test. */
	bool IsDrawbackBelow() const;
	FString DrawbackBelowShown() const;
	FLinearColor DrawbackBelowColourShown() const;

	/** Whether `RightLabel` is laid out, for a test. */
	bool IsRightShown() const;

	/** Also makes the drawback's own line, before Slate builds the widget, so it is laid out under `LineRow`. */
	virtual bool Initialize() override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LeftLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RightLabel;

	/** The rule under a line. Collapsed under a heading, which the mocks draw with none. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> LineRule;

	/**
	 * The seven pips of a learned affix's known tier, the Learned tab's (`5_learned.png`): seven small squares, filled in
	 * the ink up to the tier and the empty pip's grey after it. Squares, not a character: the screen's font, Selawik,
	 * has no square glyph. Collapsed on every other kind of line.
	 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> TierPips;

	/** The row holding the words, whose padding above and below an `Odds` and a `Sum` line change (crafting slice 5).
	 *  Optional: a line built before slice 5 lacks the name and keeps the padding it was built with. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LineRow;

private:
	void RefreshDisplay();

	/** The pip at `Index` of `TierPips`: the image inside its size box. */
	UImage* PipAt(int32 Index) const;

	/** Makes `DrawbackBelow` the first time it is needed, in `LineStack` under `LineRow`. Nothing without `LineRow`. */
	void MakeDrawbackBelow();

	/** Whether this line is an enchantment with a drawback and has a line below to move it to. */
	bool HasADrawbackToPlace() const;

	/** Shows the drawback beside the benefit in `RightLabel`, or under it with `RightLabel` collapsed. */
	void ShowDrawbackBeside(bool bBeside);

	FCataclysmCraftLine Line;

	/** THE DRAWBACK'S OWN LINE under the benefit, made here rather than in `WBP_CraftLine`, so the asset is unchanged: in
	 *  the drawback's colour and font, wrapping, at the benefit's indent of 0. Collapsed on every other kind of line. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DrawbackBelow;

	/** `RightLabel`'s visibility as the asset built it, restored whenever it is shown. */
	ESlateVisibility RightShownVisibility = ESlateVisibility::SelfHitTestInvisible;
	bool bRightShownVisibilityKept = false;

	/** The row width the drawback was last placed for; below 0 until it has been placed for one. */
	float ArrangedForRowPx = -1.0f;
};
