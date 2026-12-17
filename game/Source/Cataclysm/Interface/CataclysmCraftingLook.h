// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmInventoryScreen.h"

/**
 * How the crafting screen looks: one place for its colours and sizes, so its tabs read alike and the merchant can take
 * the same look later. Crafting slice 1, issue #2919; the five mock images the coordinating session approved on
 * 2026-12-16 are the target.
 *
 * EVERY COLOUR COMES FROM THE INVENTORY SCREEN'S CONSTANTS (`UCataclysmInventoryScreen`): its panel, its edge and its
 * ink. Nothing here writes a colour of its own as a hex string, so the two screens cannot drift apart
 * (`tools/tests/test_the_crafting_screen_takes_its_colours_from_the_inventory_screen.py`). The shades below are those
 * colours at a lower opacity, or mixed with each other.
 *
 * A NAMED NAMESPACE AND NOT AN ANONYMOUS ONE: the module is built as a unity build, which joins its .cpp files, and two
 * anonymous namespaces holding one name collide (`tools/tests/test_no_two_files_share_an_anonymous_helper.py`). Every
 * size here is a look, and a judgement, read off the mocks at 1920 by 1080.
 */
namespace CataclysmCraftingLook
{
	constexpr float TitleFontPx = 26.0f;
	constexpr float TabFontPx = 18.0f;
	constexpr float HeadingFontPx = 12.0f;
	constexpr float RowFontPx = 16.0f;
	constexpr float ReasonFontPx = 13.0f;
	constexpr float PreviewFontPx = 15.0f;
	constexpr float ButtonFontPx = 18.0f;
	constexpr float GoldFontPx = 18.0f;

	constexpr float ColumnGapPx = 24.0f;
	constexpr float CardPaddingPx = 18.0f;
	constexpr float RowGapPx = 4.0f;
	constexpr float HeadingGapPx = 12.0f;
	constexpr float ButtonPaddingPx = 10.0f;
	constexpr float RulePx = 1.0f;

	/** What share of the screen's width each column takes: the pieces, the item card, the actions. */
	constexpr float PiecesShare = 0.22f;
	constexpr float CardShare = 0.32f;
	constexpr float ActionsShare = 0.46f;

	/** The opacity of a heading and of a row that cannot be pressed, over the ink. */
	constexpr float HeadingOpacity = 0.6f;
	constexpr float GreyedOpacity = 0.42f;

	inline FLinearColor Panel() { return UCataclysmInventoryScreen::PanelColour(); }
	inline FLinearColor Edge() { return UCataclysmCombatOverlay::ColourFromHex(UCataclysmInventoryScreen::PanelEdgeHex); }
	inline FLinearColor Ink() { return UCataclysmInventoryScreen::InkColour(); }

	inline FLinearColor InkAt(float Opacity)
	{
		FLinearColor Out = Ink();
		Out.A = Opacity;
		return Out;
	}

	inline FLinearColor Heading() { return InkAt(HeadingOpacity); }
	inline FLinearColor Greyed() { return InkAt(GreyedOpacity); }

	/** A button's face: the panel lifted towards the edge by `Share`, so it is one of the two colours and no third. */
	inline FLinearColor Face(float Share) { return FLinearColor::LerpUsingHSV(Panel(), Edge(), Share); }
	inline FLinearColor ButtonNormal() { return Face(0.35f); }
	inline FLinearColor ButtonHovered() { return Face(0.6f); }
	inline FLinearColor ButtonPressed() { return Face(0.15f); }
}
