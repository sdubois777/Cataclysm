// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCraftTab.h"

#include "Components/Widget.h"
#include "Interface/CataclysmCraftingLook.h"

UCataclysmCraftTab::UCataclysmCraftTab()
{
	// THE MOCKS' TWO TAB COLOURS: ink for the tab shown, grey for the others (`make_mocks.py`, `.tab` and `.tab.on`).
	ChosenColour = CataclysmCraftingLook::Ink();
	PlainColour = CataclysmCraftingLook::Grey();
	UnavailableColour = CataclysmCraftingLook::Grey();
}

bool UCataclysmCraftTab::IsUnderlined() const
{
	return TabUnderline != nullptr && TabUnderline->GetVisibility() != ESlateVisibility::Hidden
		&& TabUnderline->GetVisibility() != ESlateVisibility::Collapsed;
}

void UCataclysmCraftTab::RefreshDisplay()
{
	Super::RefreshDisplay();
	if (TabUnderline)
	{
		TabUnderline->SetVisibility(IsChosen() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
