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

protected:
	virtual void NativeConstruct() override;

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

	FCataclysmCraftLine Line;
};
