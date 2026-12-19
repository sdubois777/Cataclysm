// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmForgeLayout.h"
#include "CataclysmCraftCardRow.generated.h"

class UTextBlock;
class UWidget;

/**
 * One pressable line of the crafting screen's item card: an affix on the Forge tab, a socket on the Jeweler tab (the
 * owner, 2026-12-18, "Forge views approved, include Jeweler and Enchanter"; `7_forge_item.png`, `8_forge_affix.png`,
 * `9_jeweler_socket.png`). The line's words at the left, its grey note and an arrow at the right (`.part .arrow`), a
 * one-pixel rule under it; and, while it is the part selected, the lifted ground and ink outline of `.part.picked`, the
 * arrow in the ink. `WBP_CraftCardRow`, made and styled by `tools/generate_crafting_screen_assets.py`.
 *
 * A CHOICE BUTTON, so a press raises `OnChoiceClicked` with the line's button name
 * (`UCataclysmForgeLayout::CardButtonNameFor`) and the forge screen selects that part.
 */
UCLASS()
class CATACLYSM_API UCataclysmCraftCardRow : public UCataclysmChoiceButton
{
	GENERATED_BODY()

public:
	/** Shows this card line as a pressable row, selected or not. */
	void SetCardLine(const FCataclysmCraftLine& InLine, FName ButtonName, bool bInPicked);

	/** The line shown, read back from the widget as `UCataclysmCraftLine::LineShown` reads a plain line. */
	FCataclysmCraftLine LineShown() const;

	/** Whether the selected part's ground and outline show, and the arrow's words and colour, for a test. */
	bool IsPickedGroundShown() const;
	FString ArrowShown() const;
	FLinearColor ArrowColourShown() const;

protected:
	virtual void RefreshDisplay() override;

	/** The line's note, "tier 3, roll 86%" or "empty", at the right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NoteLabel;

	/** The arrow after the note, which says the line can be pressed. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ArrowLabel;

	/** The selected part's ground and outline. Hidden, not collapsed, on every other line, so no line moves. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CardRowGround;

private:
	FCataclysmCraftLine Line;
};
