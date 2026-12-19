"""THE LEARNED TAB'S AFFIX LIST IS 696 PX WIDE, AND EVERY AFFIX NAME FITS ON ONE LINE IN IT (the owner, 2026-12-18).

On the Learned tab only, the card column, which holds the affix list, is 696 px and the actions column, which holds the
enchantment list, 560 px; every other tab keeps 380 / 560 / the rest. The owner named the narrow affix list on
2026-12-18, which outranks `5_learned.png`'s 560: at 560 the longest names wrapped beside their pips.

A line of the list (`WBP_CraftLine`) is the name at the row size, then 12 px, then either the known tier's seven pips or
the grey note "dismantle a piece that has it" at the note size. ON THE LEARNED TAB THE CARD HAS NO FRAME AND NO PADDING
but the list's scroll inset on the right (`UCataclysmForgeWidget::BuildCard`); until 2026-12-18 this test took the
other tabs' 21 px each side off as well. The list's content keeps `spec.SCROLL_TEXT_INSET` clear of the scroll box's bar, and the bar has
its allowance. Measured with the font the screen ships, Selawik, through Pillow's `getlength`. The Unreal test
`Cataclysm.ForgeMockMatch.EveryAffixNameFitsOnOneLineOfTheLearnedList` measures the same lines through Slate.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest
from PIL import ImageFont

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))

import crafting_screen_spec as spec  # noqa: E402

FONT = REPO / spec.FONT_SOURCE_DIR / "selawk.ttf"
AFFIXES = REPO / "game" / "Data" / "Affixes.csv"
LOOK_H = REPO / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmCraftingLook.h"
LAYOUT_CPP = REPO / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmForgeLayout.cpp"
WIDGET_CPP = REPO / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmForgeWidget.cpp"
LFS_POINTER_START = b"version https://git-lfs.github.com/spec/"

# THE NOTE, `UCataclysmForgeLayout::LearnedNote`, and the gap before it or the pips (`pad(right, left=12.0)`).
NOTE = "dismantle a piece that has it"
GAP_BEFORE_RIGHT = 12
# THE SCROLL BAR'S ALLOWANCE, A JUDGEMENT: `UScrollBox`'s bar is 9 px thick with 2 px of padding each side, 13 px; 16 is
# allowed so a bar a few pixels wider still leaves the names on one line.
SCROLL_BAR_ALLOWANCE = 16


# THE LEARNED TAB'S CARD PADDING, each side: none (`BuildCard`); checked against the C++ below.
LEARNED_CARD_PADDING = 0


def inside_width(column: int) -> int:
    """What a line of the Learned tab's affix list has in a column `column` px wide: less the card's padding there,
    which is none, the list's inset from its scroll bar, and the bar."""
    return column - 2 * LEARNED_CARD_PADDING - spec.SCROLL_TEXT_INSET - SCROLL_BAR_ALLOWANCE


def right_part_width(note_font: ImageFont.FreeTypeFont) -> float:
    pips = spec.PIP_COUNT * spec.PIP_SIZE + (spec.PIP_COUNT - 1) * spec.PIP_GAP
    return max(note_font.getlength(NOTE), pips)


def affix_names() -> list[str]:
    with AFFIXES.open(encoding="utf-8", newline="") as handle:
        return sorted({row["AffixName"] for row in csv.DictReader(handle) if row["AffixName"]})


def fonts() -> tuple[ImageFont.FreeTypeFont, ImageFont.FreeTypeFont]:
    if FONT.read_bytes().startswith(LFS_POINTER_START):
        pytest.skip(f"{FONT.name} is a Git LFS pointer in this checkout; it cannot be measured here.")
    return ImageFont.truetype(str(FONT), spec.FONT_PX["row"]), ImageFont.truetype(str(FONT), spec.FONT_PX["note"])


def widest_line(row_font: ImageFont.FreeTypeFont, note_font: ImageFont.FreeTypeFont) -> tuple[float, str]:
    name = max(affix_names(), key=row_font.getlength)
    return row_font.getlength(name) + GAP_BEFORE_RIGHT + right_part_width(note_font), name


def test_the_specification_names_the_learned_tabs_two_widths() -> None:
    assert spec.LEARNED_CARD_COLUMN_WIDTH == 696
    assert spec.LEARNED_ACTIONS_COLUMN_WIDTH == 560
    assert spec.COLUMN_WIDTHS == (380, 560)


def test_the_cpp_holds_the_specifications_widths() -> None:
    look = LOOK_H.read_text(encoding="utf-8")
    widths = dict(re.findall(r"constexpr float (\w+ColumnPx) = ([0-9.]+)f;", look))
    assert float(widths["CardColumnPx"]) == spec.COLUMN_WIDTHS[1], widths
    assert float(widths["LearnedCardColumnPx"]) == spec.LEARNED_CARD_COLUMN_WIDTH, widths
    assert float(widths["LearnedActionsColumnPx"]) == spec.LEARNED_ACTIONS_COLUMN_WIDTH, widths
    # AND THE INSET EVERY SCROLLING LIST TAKES FROM ITS BAR, with the grey notes' own padding the merchant keeps inside
    # it (2026-12-18).
    insets = dict(re.findall(r"constexpr float (ScrollTextInsetPx|QuietPaddingXPx) = ([0-9.]+)f;", look))
    assert float(insets["ScrollTextInsetPx"]) == spec.SCROLL_TEXT_INSET, insets
    assert float(insets["QuietPaddingXPx"]) == spec.QUIET_PADDING_X, insets


def test_the_learned_tab_takes_the_cards_padding_away() -> None:
    """`LEARNED_CARD_PADDING` is the code's: the Learned tab's card has no padding but the list's inset from its scroll
    bar, on the right, which `inside_width` takes off once (2026-12-18: the card's slot no longer carries it)."""
    assert ("CardFrame->SetPadding(bLearned ? FMargin(0.0f, 0.0f, CataclysmCraftingLook::ScrollTextInsetPx, 0.0f)"
            in WIDGET_CPP.read_text(encoding="utf-8"))
    assert LEARNED_CARD_PADDING == 0


def test_the_layout_gives_the_learned_widths_on_the_learned_tab_only() -> None:
    layout = LAYOUT_CPP.read_text(encoding="utf-8")
    assert re.search(r"Tab == ECataclysmCraftTab::Learned \? CataclysmCraftingLook::LearnedCardColumnPx\s*"
                     r": CataclysmCraftingLook::CardColumnPx;", layout)
    assert "Tab == ECataclysmCraftTab::Learned ? CataclysmCraftingLook::LearnedActionsColumnPx : 0.0f;" in layout


def test_the_note_is_the_one_the_layout_writes() -> None:
    assert f'return TEXT("{NOTE}");' in LAYOUT_CPP.read_text(encoding="utf-8")


def test_every_affix_name_fits_on_one_line_at_696() -> None:
    row_font, note_font = fonts()
    names = affix_names()
    assert len(names) > 50, "Fewer affix names than expected were read; read how Affixes.csv is gathered."
    width, name = widest_line(row_font, note_font)
    room = inside_width(spec.LEARNED_CARD_COLUMN_WIDTH)
    assert width <= room, f"{name!r} needs {width:.0f} px of a line {room} px wide on the Learned tab."


# A COLUMN THE WIDEST LINE CANNOT FIT, for the control below: the width the Unreal test's guard proof narrows the column
# to. Not the old 560: with the Learned tab's real padding, none, the widest line, about 516 px, fits in 560's 520.
NARROW_CONTROL_WIDTH = 480


def test_the_check_would_fail_at_a_narrow_column() -> None:
    """The same measure at 480 does not fit, so the check above measures something."""
    row_font, note_font = fonts()
    width, name = widest_line(row_font, note_font)
    room = inside_width(NARROW_CONTROL_WIDTH)
    assert width > room, f"{name!r} needs {width:.0f} px and fits in {room} too; the check could not fail."
