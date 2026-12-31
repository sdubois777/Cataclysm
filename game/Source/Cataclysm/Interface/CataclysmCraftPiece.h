// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interface/CataclysmChoiceButton.h"
#include "CataclysmCraftPiece.generated.h"

class UImage;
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

	/** The price drawn after the slot and level, and its colour, for a test; empty when none shows. Crafting slice 5. */
	FString PriceShown() const;
	FLinearColor PriceColourShown() const;

	/** The colour the slot and level are drawn in, for a test: grey, or the edge colour on a bought stock piece. */
	FLinearColor WhereColourShown() const;

	/** The base whose picture the row asks for, and whether one is drawn, for a test. 2026-12-31. */
	FName PictureBase() const { return Base; }
	bool IsPictureShown() const;

	/** How large the picture is, and how much room it takes from the name. */
	static constexpr float ItemPicturePx = 30.0f;
	static constexpr float ItemPictureGapPx = 8.0f;
	/** The same on a piece that stands on two lines, and how far each of its lines is moved from the middle. */
	static constexpr float ItemPictureOnTwoLinesPx = 44.0f;
	static constexpr float HalfALinePx = 10.0f;

	/**
	 * Whether the name has a line of its own, above the slot, the level and the price: on every piece that is sold, bought or gone, so a
	 * merchant's lists are even. On ONE line a weapon's name ran into "One-handed weapon +3 \u00B7 1,100 gold" and neither could be read
	 * (seen in a picture of 2026-12-31). A forge's piece has no price and keeps its one line.
	 */
	bool StandsOnTwoLines() const { return bGone || !Price.IsEmpty(); }

protected:
	virtual void RefreshDisplay() override;

	/** Asks for the picture until it is loaded. */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** The slot and level, at the row's right. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WhereLabel;

	/** The chosen piece's ground and frame. Hidden, not collapsed, on every other piece, so no row moves. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PieceGround;

	/** The merchant's price, after the slot and level, in gold (crafting slice 5). Collapsed while there is none, so the
	 *  forge's rows draw as they did. Optional, so a piece built before slice 5 still binds. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PriceLabel;

	/** The row of words over the ground, whose right padding keeps them `CataclysmCraftingLook::ScrollTextInsetPx` from
	 *  the scroll bar while the ground keeps the list's whole width (2026-12-18). Optional: an older piece lacks it. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PieceRow;

private:
	/** Shows the base's picture at the row's left and moves the words aside for it. */
	void RefreshItemPicture();

	/** Made the first time a piece has a picture. It lies over the row and not in it, so the asset needs no change. */
	UPROPERTY(Transient)
	TObjectPtr<UImage> ItemPicture;

	/** The padding the asset gave the words, read once: negative until then. */
	float WordsLeftPx = -1.0f;
	float WordsTopPx = 0.0f;
	float WordsBottomPx = 0.0f;

	/** The size the picture was last given. */
	float PictureIsPx = 0.0f;

	FName Base;
	FString Where;
	FString Price;
	bool bGone = false;
	FLinearColor NameColour = FLinearColor::White;
};
