"""The crafting screen's font, Selawik, is in the repository with its licence, and has every character the screen prints.

WHY. The coordinating session's answer B, 2026-12-17: use Selawik if its licence is the SIL Open Font License and it
covers every glyph the crafting screen prints, otherwise Roboto. A character a font lacks is drawn as an empty box in
the game, and nothing else notices. The Open Font License lets the font ship only with its licence beside it.

WHAT IS READ AS "PRINTED": printable ASCII; every non-ASCII character in a `TEXT("...")` literal of the forge, crafting,
dismantling and merchant C++, written as itself or as a `\\u` escape; every non-ASCII character in the game's data files, which supply affix, enchantment and
operation names; and the middle dot the mocks put between a piece's details. ONE EXCEPTION, stated and checked: the
arrow (U+2192) appears only in `ForgeOperations.csv`'s `Note` column, which the game does not read.

THE FONT FILES ARE GIT LFS FILES. A checkout without LFS, continuous integration's, holds pointer text instead; the
coverage test then skips and says so, and the licence and file checks still run.
"""
from __future__ import annotations

import csv
import pathlib
import re
import struct
import sys

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))

import crafting_screen_spec as spec  # noqa: E402

FONT_DIR = REPO / spec.FONT_SOURCE_DIR
LICENCE = FONT_DIR / "OFL.txt"
LFS_POINTER_START = b"version https://git-lfs.github.com/spec/"
SOURCE = REPO / "game" / "Source" / "Cataclysm"
DATA = REPO / "game" / "Data"

ARROW = "→"
MIDDLE_DOT = "·"


def mapped_code_points(font: bytes) -> set[int]:
    """The code points a TrueType font's character map gives a glyph, from its format 4 and format 12 subtables."""
    tables = {font[12 + 16 * i:16 + 16 * i]: struct.unpack(">I", font[20 + 16 * i:24 + 16 * i])[0]
              for i in range(struct.unpack(">H", font[4:6])[0])}
    base = tables[b"cmap"]
    points: set[int] = set()
    for i in range(struct.unpack(">H", font[base + 2:base + 4])[0]):
        start = base + struct.unpack(">I", font[base + 8 + 8 * i:base + 12 + 8 * i])[0]
        kind = struct.unpack(">H", font[start:start + 2])[0]
        if kind == 4:
            count = struct.unpack(">H", font[start + 6:start + 8])[0] // 2
            ends = struct.unpack(f">{count}H", font[start + 14:start + 14 + 2 * count])
            firsts = struct.unpack(f">{count}H", font[start + 16 + 2 * count:start + 16 + 4 * count])
            deltas = struct.unpack(f">{count}h", font[start + 16 + 4 * count:start + 16 + 6 * count])
            offsets_at = start + 16 + 6 * count
            offsets = struct.unpack(f">{count}H", font[offsets_at:offsets_at + 2 * count])
            for k in range(count):
                for point in range(firsts[k], ends[k] + 1):
                    if point == 0xFFFF:
                        continue
                    if offsets[k] == 0:
                        glyph = (point + deltas[k]) & 0xFFFF
                    else:
                        at = offsets_at + 2 * k + offsets[k] + 2 * (point - firsts[k])
                        glyph = struct.unpack(">H", font[at:at + 2])[0]
                        glyph = (glyph + deltas[k]) & 0xFFFF if glyph else 0
                    if glyph:
                        points.add(point)
        elif kind == 12:
            for k in range(struct.unpack(">I", font[start + 12:start + 16])[0]):
                first, last, _ = struct.unpack(">III", font[start + 16 + 12 * k:start + 28 + 12 * k])
                points.update(range(first, last + 1))
    return points


def printed_characters() -> set[str]:
    printed = {chr(c) for c in range(0x20, 0x7F)} | {MIDDLE_DOT}
    for path in SOURCE.glob("**/*.cpp"):
        if re.search(r"Forge|Craft|Dismantl|Merchant", path.name):
            for literal in re.findall(r'TEXT\("((?:[^"\\]|\\.)*)"\)', path.read_text(encoding="utf-8")):
                printed |= {c for c in literal if ord(c) > 0x7E}
                # A CHARACTER WRITTEN AS AN ESCAPE, `TEXT("\u00D7")`, as the merchant's C++ writes the middle dot and
                # the multiplication sign so its source stays ASCII (crafting slice 5).
                printed |= {chr(int(code, 16)) for code in re.findall(r"\\u([0-9A-Fa-f]{4})", literal)}
    for path in DATA.glob("*.csv"):
        printed |= {c for c in path.read_text(encoding="utf-8") if ord(c) > 0x7E}
    return printed - {ARROW}


def font_bytes(file_name: str) -> bytes:
    path = FONT_DIR / file_name
    assert path.is_file(), f"{path.relative_to(REPO)} does not exist; tools/crafting_screen_spec.py names it."
    return path.read_bytes()


def test_the_licence_is_beside_the_fonts_and_is_the_open_font_licence() -> None:
    assert LICENCE.is_file(), f"{LICENCE.relative_to(REPO)} does not exist. The font may ship only with its licence."
    text = LICENCE.read_text(encoding="utf-8")
    assert "Reserved Font Name Selawik" in text
    assert "SIL Open Font License, Version 1.1" in text


@pytest.mark.parametrize("weight", sorted(spec.FONTS))
def test_each_weight_has_its_font_file(weight: str) -> None:
    data = font_bytes(spec.FONTS[weight][0])
    assert data.startswith(LFS_POINTER_START) or data[:4] == b"\x00\x01\x00\x00", (
        f"{spec.FONTS[weight][0]} is neither a TrueType file nor a Git LFS pointer to one.")


def test_the_arrow_is_only_in_a_column_the_game_does_not_read() -> None:
    """The one exception to coverage stays true: the arrow appears only in ForgeOperations.csv's Note column, and no
    C++ reads that column."""
    for path in DATA.glob("*.csv"):
        with path.open(encoding="utf-8", newline="") as handle:
            for row in csv.DictReader(handle):
                for column, value in row.items():
                    if value and ARROW in value:
                        assert (path.name, column) == ("ForgeOperations.csv", "Note"), (
                            f"The arrow is in {path.name}'s {column} column; Selawik has no arrow glyph.")
    # The files that use the operation row's type, and in them a field read `.Note` or `->Note` that is not a call.
    users = [p for p in SOURCE.glob("**/*.cpp") if "FCataclysmForgeOperationRow" in p.read_text(encoding="utf-8")]
    assert users, "No C++ names FCataclysmForgeOperationRow; read where the forge operations are loaded."
    readers = [p.name for p in users
               if re.search(r"(?:\.|->)Note\b(?!\s*\()", p.read_text(encoding="utf-8"))]
    assert not readers, f"{readers} may read a forge operation's Note, which holds an arrow Selawik cannot draw."


@pytest.mark.parametrize("weight", sorted(spec.FONTS))
def test_each_weight_draws_every_character_the_screen_prints(weight: str) -> None:
    data = font_bytes(spec.FONTS[weight][0])
    if data.startswith(LFS_POINTER_START):
        pytest.skip(f"{spec.FONTS[weight][0]} is a Git LFS pointer in this checkout; its glyphs cannot be read here.")
    printed = printed_characters()
    assert len(printed) > 95, "Fewer characters than printable ASCII were collected; read how they are gathered."
    missing = sorted(c for c in printed if ord(c) not in mapped_code_points(data))
    assert not missing, f"{spec.FONTS[weight][0]} has no glyph for: {[f'U+{ord(c):04X}' for c in missing]}"


def test_a_character_written_as_an_escape_is_read_as_printed() -> None:
    """The merchant's C++ writes the multiplication sign only as `TEXT("\\u00D7")` (crafting slice 5), in the Sell
    tab's "tier 2 x 100 = 200". If the escapes were not read, the coverage test above would not ask for it."""
    layout = (SOURCE / "Interface" / "CataclysmMerchantLayout.cpp").read_text(encoding="utf-8")
    assert 'TEXT("\\u00D7")' in layout, "CataclysmMerchantLayout.cpp no longer writes the sign as an escape."
    assert "\u00D7" in printed_characters(), "A character written as an escape is not read as printed."
