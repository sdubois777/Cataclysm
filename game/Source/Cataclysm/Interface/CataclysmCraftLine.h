// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Interface/CataclysmForgeLayout.h"
#include "CataclysmCraftLine.generated.h"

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

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LeftLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RightLabel;

	/** The rule under a line. Collapsed under a heading, which the mocks draw with none. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> LineRule;

private:
	void RefreshDisplay();

	FCataclysmCraftLine Line;
};
