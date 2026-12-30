// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmInventoryScreen.h"

/**
 * The colours and sizes the crafting screen's C++ sets while it runs: a tab's two colours, a heading's and a greyed
 * row's words, and their sizes. Everything else about how the screen looks is in its Widget Blueprints, written by
 * `tools/generate_crafting_screen_assets.py` from `tools/crafting_screen_spec.py`.
 *
 * THE MOCKS' PALETTE (`docs/DECISIONS.md`, 2026-12-17, the crafting screen built to match the approved mocks). Its
 * panel, edge, ink and greyed grey are the inventory screen's (`UCataclysmInventoryScreen`), read from there. The
 * mocks add a grey for headings and the tabs not shown; it is written here once, and
 * `tools/tests/test_the_crafting_screen_takes_its_colours_from_the_mocks.py` checks every colour here against the
 * specification's.
 *
 * SIZES ARE THE MOCKS' PIXELS, turned into Slate font points by `PxToPoints`. A Slate font size is in points at 96 dots
 * an inch, so one point is 4/3 of a pixel and a 16 px line is 12 points. That is read from the engine's convention and
 * measured from a capture in crafting screen slice 1, not assumed to be exact.
 *
 * A NAMED NAMESPACE AND NOT AN ANONYMOUS ONE: the module is built as a unity build, which joins its .cpp files, and two
 * anonymous namespaces holding one name collide (`tools/tests/test_no_two_files_share_an_anonymous_helper.py`).
 */
namespace CataclysmCraftingLook
{
	/** Slate points per CSS pixel: 72 / 96. */
	constexpr float PxToPoints = 0.75f;

	/** The mocks' `.head`, `.why` and `.row` text, in pixels. */
	constexpr float HeadingFontPx = 13.0f;
	constexpr float ReasonFontPx = 13.0f;
	constexpr float RowFontPx = 16.0f;

	/** The mocks' `.row .t`, the grey note at a card line's right, in pixels. Crafting screen slice 2a. */
	constexpr float NoteFontPx = 14.0f;

	/** The space between a line's words and its note, which `WBP_CraftLine` is built with; the Enchanter's list keeps it too. */
	constexpr float NoteGapPx = 12.0f;

	/** The mocks' `.head` letter spacing, 1 px at 13 px, in the thousandths of an em Slate counts in. */
	constexpr int32 HeadingLetterSpacing = 77;

	/** The merchant's rarity chances (`.odds .row`): 15 px words and 4 px above and below, against a line's 16 and 6.
	 *  Crafting slice 5. */
	constexpr float OddsFontPx = 15.0f;
	constexpr float OddsPaddingPx = 4.0f;

	/** A line's own padding above and below (`.row`), which `WBP_CraftLine` is built with. */
	constexpr float LinePaddingPx = 6.0f;

	/** The merchant's Sell price line (`.sum`): 8 px above and below, the price at 18 px. Crafting slice 5. */
	constexpr float SumPaddingPx = 8.0f;
	constexpr float SumPriceFontPx = 18.0f;

	/** The space over the Sell price line's rule (`.sum`'s `margin-top`). Crafting slice 5. */
	constexpr float SumMarginTopPx = 6.0f;

	/** THE CARD COLUMN'S WIDTH on every tab but Learned (`COLUMN_WIDTHS[1]` in `tools/crafting_screen_spec.py`), and the
	 *  Learned tab's two right-hand columns: its affix list in the card's place, and its enchantment list. The owner
	 *  named the narrow affix list on 2026-12-18, which outranks `5_learned.png`'s 560 (`LEARNED_CARD_COLUMN_WIDTH`,
	 *  `LEARNED_ACTIONS_COLUMN_WIDTH` in the specification). Off the Learned tab the actions column fills the rest. */
	constexpr float CardColumnPx = 560.0f;
	constexpr float LearnedCardColumnPx = 696.0f;
	constexpr float LearnedActionsColumnPx = 560.0f;

	/** The space above a heading and under a row, in pixels: the mocks' `.head` margin and a row's gap. */
	constexpr float HeadingGapPx = 10.0f;
	constexpr float RowGapPx = 4.0f;

	/** THE RIGHT INSET OF EVERY SCROLLING LIST on the forge's and the merchant's screens (`SCROLL_TEXT_INSET` in the
	 *  specification), ruled by the coordinating session on 2026-12-18 after the owner's capture of the Learned tab: its
	 *  note "dismantle a piece that has it" ended six pixels before the scroll bar and read as cut. IT IS TAKEN INSIDE A
	 *  ROW'S GROUND, not around it (the same session, after the mock comparison of run 4 found the chosen piece's ground
	 *  24 px narrower): a piece's and an action row's words take it inside their ground, a line and a text row as
	 *  their own right padding, and the card, the merchant's lines and the grey notes, which have no ground, on their
	 *  scroll-box slot (`UCataclysmForgeLayout::InsetFromScrollBar`). */
	constexpr float ScrollTextInsetPx = 24.0f;

	/** A grey note's own padding at each side (`.quiet`, `QUIET_PADDING_X`): the merchant's two notes in a scroll box
	 *  keep it inside the inset above. */
	constexpr float QuietPaddingXPx = 10.0f;

	/** A piece's and an action row's own padding at each side, inside their ground (`PIECE_PADDING_X`,
	 *  `ACTION_PADDING_X`), which the inset above is added to at the right; the action column header's too. */
	constexpr float PiecePaddingXPx = 10.0f;
	constexpr float ActionPaddingXPx = 10.0f;

	/** The mocks' grey: headings, a tab not shown, a piece's slot and level. */
	inline const TCHAR* GreyHex = TEXT("8A949F");

	/** The mocks' `.ench` and `.neg`: an enchantment's benefit and its drawback on the item card. Slice 2a. */
	inline const TCHAR* EnchantmentHex = TEXT("9FC3E0");
	inline const TCHAR* DrawbackHex = TEXT("C98A80");
	// An empty pip of a learned affix's known tier, the Learned tab's (`5_learned.png`), measured from the mock.
	inline const TCHAR* PipEmptyHex = TEXT("3A424C");
	// An action row's material, gold and days (`.act .m`). Slice 2b.
	inline const TCHAR* MaterialHex = TEXT("B8BEC6");
	// A price (`.price`), the gold held's colour. Crafting slice 5.
	inline const TCHAR* GoldHex = TEXT("C8B078");
	// What the days will do (`.warn`), and the merchant's "Hold Shift" and refusals. Crafting slice 5.
	inline const TCHAR* WarnHex = TEXT("D8B56A");
	// The plain button's face (`.btn.plain`), and its face under the cursor (`plain_hover`).
	inline const TCHAR* LiftHex = TEXT("1C2228");
	inline const TCHAR* PlainHoverHex = TEXT("262E36");

	inline FLinearColor Panel() { return UCataclysmInventoryScreen::PanelColour(); }
	inline FLinearColor Edge() { return UCataclysmCombatOverlay::ColourFromHex(UCataclysmInventoryScreen::PanelEdgeHex); }
	inline FLinearColor Ink() { return UCataclysmInventoryScreen::InkColour(); }
	inline FLinearColor Grey() { return UCataclysmCombatOverlay::ColourFromHex(GreyHex); }

	/** A row that cannot be pressed, and its reason: the inventory's empty-cell grey, the mocks' `.off`. */
	inline FLinearColor Greyed() { return UCataclysmCombatOverlay::ColourFromHex(UCataclysmInventoryScreen::EmptyCellHex); }
	inline FLinearColor Heading() { return Grey(); }
	inline FLinearColor Enchantment() { return UCataclysmCombatOverlay::ColourFromHex(EnchantmentHex); }
	inline FLinearColor Drawback() { return UCataclysmCombatOverlay::ColourFromHex(DrawbackHex); }
	inline FLinearColor PipEmpty() { return UCataclysmCombatOverlay::ColourFromHex(PipEmptyHex); }
	inline FLinearColor Material() { return UCataclysmCombatOverlay::ColourFromHex(MaterialHex); }
	inline FLinearColor Gold() { return UCataclysmCombatOverlay::ColourFromHex(GoldHex); }
	inline FLinearColor Warn() { return UCataclysmCombatOverlay::ColourFromHex(WarnHex); }
	inline FLinearColor Lift() { return UCataclysmCombatOverlay::ColourFromHex(LiftHex); }
	inline FLinearColor PlainHover() { return UCataclysmCombatOverlay::ColourFromHex(PlainHoverHex); }

	inline float Points(float Px) { return Px * PxToPoints; }
}
