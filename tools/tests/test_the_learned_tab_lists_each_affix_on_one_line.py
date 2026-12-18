"""THE LEARNED TAB'S AFFIX LIST IS 696 PX WIDE, AND EVERY AFFIX NAME FITS ON ONE LINE IN IT (the owner, 2026-12-18).

On the Learned tab only, the card column, which holds the affix list, is 696 px and the actions column, which holds the
enchantment list, 560 px; every other tab keeps 380 / 560 / the rest. The owner named the narrow affix list on
2026-12-18, which outranks `5_learned.png`'s 560: at 560 the longest names wrapped beside their pips.

A line of the list (`WBP_CraftLine`) is the name at the row size, then 12 px, then either the known tier's seven pips or
the grey note "dismantle a piece that has it" at the note size. It sits inside the card's frame and padding, and beside
the card scroll box's bar. Measured with the font the screen ships, Selawik, through Pillow's `getlength`.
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
LFS_POINTER_START = b"version https://git-lfs.github.com/spec/"

# THE NOTE, `UCataclysmForgeLayout::LearnedNote`, and the gap before it or the pips (`pad(right, left=12.0)`).
NOTE = "dismantle a piece that has it"
GAP_BEFORE_RIGHT = 12
# THE SCROLL BAR'S ALLOWANCE, A JUDGEMENT: `UScrollBox`'s bar is 9 px thick with 2 px of padding each side, 13 px; 16 is
# allowed so a bar a few pixels wider still leaves the names on one line.
SCROLL_BAR_ALLOWANCE = 16


def inside_width(column: int) -> int:
    """What a card line has in a card column `column` px wide: less the frame and padding each side, and the bar."""
    return column - 2 * (spec.CARD_PADDING_X + spec.CARD_FRAME) - SCROLL_BAR_ALLOWANCE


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


def test_the_check_would_fail_at_the_old_560() -> None:
    """The same measure at the card's 560 does not fit, so the check above measures something."""
    row_font, note_font = fonts()
    width, name = widest_line(row_font, note_font)
    assert width > inside_width(spec.COLUMN_WIDTHS[1]), f"{name!r} fits at 560 too; the check could not fail."
