// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interface/CataclysmChoiceButton.h"
#include "CataclysmCraftPiece.generated.h"

class UTextBlock;
class UWidget;
struct FCataclysmForgeEntry;

/**
 * One piece in the crafting screen's item list, the approved mocks' `.piece`: its name in its rarity's colour at the
 * left, its slot and level in grey at the right, and a lifted, framed ground while it is the piece chosen.
 * `WBP_CraftPiece`, made and styled by `tools/generate_crafting_screen_assets.py`. Crafting screen slice 2a.
 *
 * A CHOICE BUTTON, so a press raises `OnChoiceClicked` with the piece's button name and the forge screen handles it as
 * it did when a piece was a plain choice button.
 */
UCLASS()
class CATACLYSM_API UCataclysmCraftPiece : public UCataclysmChoiceButton
{
	GENERATED_BODY()

public:
	/** Shows this piece, chosen or not. */
	void SetPiece(const FCataclysmForgeEntry& Entry, bool bInChosen);

	/** What the row draws, for a test: the name, its colour, the slot and level, and whether the ground shows. */
	FString NameShown() const;
	FLinearColor NameColourShown() const;
	FString WhereShown() const;
	bool IsGroundShown() const;

protected:
	virtual void RefreshDisplay() override;

	/** The slot and level, at the row's right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WhereLabel;

	/** The chosen piece's ground and frame. Hidden, not collapsed, on every other piece, so no row moves. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PieceGround;

private:
	FString Where;
	FLinearColor NameColour = FLinearColor::White;
};
