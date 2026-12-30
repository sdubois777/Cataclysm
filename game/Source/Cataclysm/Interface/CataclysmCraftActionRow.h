// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interface/CataclysmChoiceButton.h"
#include "CataclysmCraftActionRow.generated.h"

class UTextBlock;
class UWidget;
struct FCataclysmCraftRow;

/**
 * One action in the crafting screen's right-hand column, the approved mocks' `.act`: the action's words, the material it
 * takes with the count held, its gold and its days, in four columns under the header ACTION / MATERIAL (HELD) / GOLD /
 * DAYS; a lifted, framed ground while it waits on its confirm (`.act.sel`); and, when it cannot be done now, its words
 * greyed with the reason on a smaller line under them (`.act.off`, `.why`). `WBP_CraftActionRow`, made and styled by
 * `tools/generate_crafting_screen_assets.py`. Crafting screen slice 2b.
 *
 * A CHOICE BUTTON, so a press raises `OnChoiceClicked` with the row's button name and the forge screen handles it as it
 * did when the row was a plain choice button. A row that cannot be done is still pressed: its press says why, as it did
 * before. The column header is part of `WBP_CraftingScreen`, above the column's scroll box, so it does not scroll.
 */
UCLASS()
class CATACLYSM_API UCataclysmCraftActionRow : public UCataclysmChoiceButton
{
	GENERATED_BODY()

public:
	/** Shows this action row: its words, its cost from `Row.Cost`, chosen while it waits on its confirm. */
	void SetRow(const FCataclysmCraftRow& Row);

	/** What the row draws, for a test: each column's words, the reason line and whether it shows, the action's colour,
	 *  and whether the ground shows. */
	FString ActionShown() const;
	FString MaterialShown() const;
	FString GoldShown() const;
	FString DaysShown() const;
	FString ReasonShown() const;
	bool IsReasonShown() const;
	FLinearColor ActionColourShown() const;
	bool IsGroundShown() const;

protected:
	virtual void RefreshDisplay() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MaterialLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GoldLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DaysLabel;

	/** Why the action cannot be done now, under its words; collapsed when it can. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ReasonLabel;

	/** The waiting row's ground and frame. Hidden, not collapsed, on every other row, so no row moves. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> RowGround;

	/** The words and columns over the ground, whose right padding keeps them `CataclysmCraftingLook::ScrollTextInsetPx`
	 *  from the scroll bar while the ground keeps the list's whole width (2026-12-18). Optional: an older row lacks it. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> RowLines;

private:
	FString Material;
	FString Gold;
	FString Days;
	FString Reason;

	/** Drawn greyed: a row of the add-an-affix list that cannot be chosen, with its note and no reason line, or an action
	 *  that cannot be done now, with or without a reason line of its own. */
	bool bGreyed = false;

	/** A row of the Enchanter's list: see `FCataclysmCraftRow::bAcrossTheColumns`. */
	bool bAcrossTheColumns = false;

	/** Gives the cost columns' room to the words, and leaves the note as wide as it is. For good: a row is made new each
	 *  time the list is drawn. */
	void GiveTheColumnsRoomToTheWords();
};
