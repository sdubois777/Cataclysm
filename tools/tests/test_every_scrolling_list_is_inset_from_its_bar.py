"""EVERY SCROLLING LIST ON THE FORGE'S AND THE MERCHANT'S SCREENS ENDS ITS ROWS AN INSET BEFORE ITS SCROLL BAR.

Ruled by the coordinating session on 2026-12-18, after the owner's capture of the Learned tab: its note "dismantle a
piece that has it" ended six pixels before the scroll bar and read as cut, though it was whole. What each scroll box
holds takes `spec.SCROLL_TEXT_INSET` as the right padding of its slot, so every row in it ends that far before the bar,
rows made at run time included.

Two writers set that padding, on purpose: the generator, so the Blueprints show it, and the C++ on every refresh
(`UCataclysmForgeLayout::InsetFromScrollBar`), so it holds on a screen whose Blueprints were generated before it. This
checks both name every widget a scroll box holds, and with the same figures. The Unreal test
`Cataclysm.ForgeMockMatch.EveryScrollingListEndsItsTextAnInsetBeforeTheScrollBar` measures the result on the screens.
"""

from __future__ import annotations

import pathlib
import re
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))

import crafting_screen_spec as spec  # noqa: E402

GENERATOR = REPO / "tools" / "generate_crafting_screen_assets.py"
INTERFACE = REPO / "game" / "Source" / "Cataclysm" / "Interface"
FORGE_CPP = INTERFACE / "CataclysmForgeWidget.cpp"
MERCHANT_CPP = INTERFACE / "CataclysmMerchantWidget.cpp"
LAYOUT_CPP = INTERFACE / "CataclysmForgeLayout.cpp"

# WHAT EACH SCREEN'S SCROLL BOXES HOLD, by the names the generator gives them and the C++ binds.
FORGE_HELD = {"PieceBox", "CardFrame", "ActionBox"}
MERCHANT_HELD = {"PieceBox", "ListNote", "CardFrame", "InfoBox", "ColumnNote"}
# The two grey notes keep their own padding inside the inset.
NOTES = {"ListNote", "ColumnNote"}


def generator_lines() -> list[str]:
    return GENERATOR.read_text(encoding="utf-8").splitlines()


def scroll_children() -> dict[str, str]:
    """Every widget the generator adds to a scroll box, with the line that adds it and the two after it."""
    lines = generator_lines()
    scrolls = {match.group(1) for line in lines
               for match in [re.search(r'add\(blueprint, unreal\.ScrollBox, "(\w+)"', line)] if match}
    held: dict[str, str] = {}
    for index, line in enumerate(lines):
        match = re.search(r'(?:add\(blueprint, unreal\.\w+|quiet\(blueprint), "(\w+)", "(\w+)"', line)
        if match and match.group(2) in scrolls:
            held[match.group(1)] = "\n".join(lines[index:index + 5])
    return held


def test_the_inset_is_the_ruled_24() -> None:
    assert spec.SCROLL_TEXT_INSET == 24


def test_the_generator_finds_the_scroll_boxes_this_names() -> None:
    """A control: the reading above finds the five scroll boxes' contents, so the checks below are not over nothing."""
    assert set(scroll_children()) == FORGE_HELD | MERCHANT_HELD


def test_the_generator_insets_everything_a_scroll_box_holds() -> None:
    faults = []
    for name, text in sorted(scroll_children().items()):
        first = text.splitlines()[0]
        variable = re.match(r"\s*(\w+) = ", first)
        inset_here = "SCROLL_TEXT_INSET" in first
        inset_after = variable is not None and f"pad({variable.group(1)}, right=spec.SCROLL_TEXT_INSET)" in text
        if not (inset_here or inset_after):
            faults.append(f"{name}: {first.strip()}")
    assert not faults, "Not inset from the scroll bar by spec.SCROLL_TEXT_INSET:\n" + "\n".join(faults)


def test_a_note_keeps_its_own_padding_inside_the_inset() -> None:
    source = GENERATOR.read_text(encoding="utf-8")
    assert "(spec.QUIET_PADDING_X if right else 0.0) + inset, spec.QUIET_PADDING_Y)" in source


def test_the_cpp_insets_everything_a_scroll_box_holds() -> None:
    faults = []
    for path, held in ((FORGE_CPP, FORGE_HELD), (MERCHANT_CPP, MERCHANT_HELD)):
        source = path.read_text(encoding="utf-8")
        for name in sorted(held):
            call = (f"UCataclysmForgeLayout::InsetFromScrollBar({name}, CataclysmCraftingLook::QuietPaddingXPx);"
                    if name in NOTES else f"UCataclysmForgeLayout::InsetFromScrollBar({name});")
            if call not in source:
                faults.append(f"{path.name}: {call}")
    assert not faults, "Missing:\n" + "\n".join(faults)


def test_the_cpp_sets_the_inset_rather_than_adding_it() -> None:
    """Called on every refresh, so an added inset would grow each time."""
    source = LAYOUT_CPP.read_text(encoding="utf-8")
    assert "Padding.Right = CataclysmCraftingLook::ScrollTextInsetPx + OwnRightPx;" in source
