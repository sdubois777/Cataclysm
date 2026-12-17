// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interface/CataclysmChoiceButton.h"
#include "CataclysmCraftTab.generated.h"

class UWidget;

/**
 * One tab of the crafting screen: its name as text, and a line under it while it is the tab shown. The approved mocks'
 * tab, `WBP_CraftTab`, made and styled by `tools/generate_crafting_screen_assets.py`.
 *
 * A CHOICE BUTTON WITH AN UNDERLINE. Pressing it raises `OnChoiceClicked` with the tab's button name, as every choice
 * button does, so the forge screen handles a tab exactly as it did when a tab was a plain choice button. The words are
 * the inventory screen's ink when the tab is shown and the mocks' grey when it is not.
 */
UCLASS()
class CATACLYSM_API UCataclysmCraftTab : public UCataclysmChoiceButton
{
	GENERATED_BODY()

public:
	UCataclysmCraftTab();

	/** Whether the underline is showing, for a test. */
	bool IsUnderlined() const;

protected:
	virtual void RefreshDisplay() override;

	/** The line under the tab shown. Hidden, not collapsed, on every other tab, so the tabs do not move. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TabUnderline;
};
