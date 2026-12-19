"""EVERY SCROLLING LIST ON THE FORGE'S AND THE MERCHANT'S SCREENS ENDS ITS ROWS AN INSET BEFORE ITS SCROLL BAR.

Ruled by the coordinating session on 2026-12-18, after the owner's capture of the Learned tab: its note "dismantle a
piece that has it" ended six pixels before the scroll bar and read as cut, though it was whole. Every row's words end
`spec.SCROLL_TEXT_INSET` before the bar, rows made at run time included.

WHERE IT IS TAKEN was ruled the same day, after run 4's mock comparison found the chosen piece's ground 24 px narrower
(346 against the mock's 380) while the pieces' list carried the inset on its slot: a piece and an action row take it
INSIDE their ground, after their own padding, so a chosen row's ground still reaches the bar; the merchant's lines and
the two grey notes, which have no such ground, take it on their scroll-box slot; and the headings, lines and texts
placed among the pieces and the actions take it on their own slot.

THE FRAMED ITEM CARD (`CardFrame`) DOES NOT TAKE IT ON ITS SLOT, ruled 2026-12-18: its frame reaches the column's right
edge, x 1081 at 1920 by 1080 as the mocks draw it, where run 2's captures had it 24 px short at 1057. Its words keep
their gap inside the frame, its padding of CARD_PADDING_X + CARD_FRAME, 20 + 1. On the forge's Learned tab the card
is a list with no frame and no padding, and there `UCataclysmForgeWidget::BuildCard` gives it the inset as its own
right padding, so that list's text still ends 24 before the bar. The merchant's screen shares the generated card, and
its C++ still puts the inset back on the slot, as ruled: the merchant's card is left as it was.

Two writers set that padding, on purpose: the generator, so the Blueprints show it, and the C++ on every refresh
(`UCataclysmForgeLayout::InsetFromScrollBar`), so it holds on a screen whose Blueprints were generated before it. This
checks both, and with the same figures. The Unreal test
`Cataclysm.ForgeMockMatch.EveryScrollingListEndsItsTextAnInsetBeforeTheScrollBar` measures the result on the screens,
and that every chosen row's ground reaches the bar.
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
PIECE_CPP = INTERFACE / "CataclysmCraftPiece.cpp"
ACTION_ROW_CPP = INTERFACE / "CataclysmCraftActionRow.cpp"
LOOK_H = INTERFACE / "CataclysmCraftingLook.h"

# WHAT EACH SCREEN'S SCROLL BOXES HOLD, by the names the generator gives them and the C++ binds: on the slot, the
# widgets with no ground that should reach the bar; by row, the lists of pieces and actions, whose rows have one.
FORGE_ON_SLOT: set[str] = set()
MERCHANT_ON_SLOT = {"ListNote", "InfoBox", "ColumnNote"}
# THE FRAMED CARD, both screens': no inset on its slot in the generator (above).
FRAMED_CARD = "CardFrame"
FORGE_BY_ROW = {"PieceBox", "ActionBox"}
MERCHANT_BY_ROW = {"PieceBox"}
# The two grey notes keep their own padding inside the inset.
NOTES = {"ListNote", "ColumnNote"}


def generator_source() -> str:
    return GENERATOR.read_text(encoding="utf-8")


def scroll_children() -> dict[str, str]:
    """Every widget the generator adds to a scroll box, with the line that adds it and the four after it."""
    lines = generator_source().splitlines()
    scrolls = {match.group(1) for line in lines
               for match in [re.search(r'add\(blueprint, unreal\.ScrollBox, "(\w+)"', line)] if match}
    held: dict[str, str] = {}
    for index, line in enumerate(lines):
        match = re.search(r'(?:add\(blueprint, unreal\.\w+|quiet\(blueprint), "(\w+)", "(\w+)"', line)
        if match and match.group(2) in scrolls:
            held.setdefault(match.group(1), "")
            held[match.group(1)] += "\n".join(lines[index:index + 5]) + "\n"
    return held


def insets_on_its_slot(text: str) -> bool:
    first = text.splitlines()[0]
    variable = re.match(r"\s*(\w+) = ", first)
    return "SCROLL_TEXT_INSET" in first or (
        variable is not None and f"pad({variable.group(1)}, right=spec.SCROLL_TEXT_INSET)" in text)


def test_the_inset_is_the_ruled_24() -> None:
    assert spec.SCROLL_TEXT_INSET == 24


def test_the_generator_finds_the_scroll_boxes_this_names() -> None:
    """A control: the reading above finds the five scroll boxes' contents, so the checks below are not over nothing."""
    assert set(scroll_children()) == FORGE_ON_SLOT | MERCHANT_ON_SLOT | FORGE_BY_ROW | MERCHANT_BY_ROW | {FRAMED_CARD}


def test_the_generator_insets_on_their_slot_what_has_no_ground() -> None:
    held = scroll_children()
    faults = [name for name in sorted(FORGE_ON_SLOT | MERCHANT_ON_SLOT) if not insets_on_its_slot(held[name])]
    assert not faults, "Not inset from the scroll bar by spec.SCROLL_TEXT_INSET on its slot: " + ", ".join(faults)


def test_the_generator_leaves_the_slot_of_a_list_with_grounds_alone() -> None:
    """The run 4 fault: the inset on the pieces' slot narrowed the chosen piece's ground with it."""
    held = scroll_children()
    faults = [name for name in sorted(FORGE_BY_ROW | MERCHANT_BY_ROW) if insets_on_its_slot(held[name])]
    assert not faults, "Inset on the slot, which narrows a chosen row's ground: " + ", ".join(faults)


def test_the_generator_gives_the_framed_card_s_slot_no_inset() -> None:
    """The frame reaches its column's right edge: with the inset on the slot it ended 24 px short of the mocks' 1081."""
    held = scroll_children()[FRAMED_CARD]
    assert not insets_on_its_slot(held), held
    assert "SCROLL_TEXT_INSET" not in held, held
    assert "    pad(card, right=0.0)\n" in held, held


def test_the_framed_card_keeps_its_words_20_and_1_inside_its_frame() -> None:
    """The gap the slot no longer gives is the card's own padding, CARD_PADDING_X + CARD_FRAME on each side."""
    assert (spec.CARD_PADDING_X, spec.CARD_FRAME) == (20, 1)
    held = scroll_children()[FRAMED_CARD]
    assert ("card.set_padding(unreal.Margin(spec.CARD_PADDING_X + spec.CARD_FRAME, "
            "spec.CARD_PADDING_Y + spec.CARD_FRAME,") in held, held
    assert held.count("spec.CARD_PADDING_X + spec.CARD_FRAME") == 2, held


def test_the_generator_insets_a_piece_and_an_action_row_inside_their_ground() -> None:
    source = generator_source()
    for wanted in (
        "pad(row, spec.PIECE_PADDING_X, spec.PIECE_PADDING_Y, spec.PIECE_PADDING_X + spec.SCROLL_TEXT_INSET,",
        "pad(lines, spec.ACTION_PADDING_X, spec.ACTION_PADDING_Y, spec.ACTION_PADDING_X + spec.SCROLL_TEXT_INSET, 0.0)",
        "pad(header, left=spec.ACTION_PADDING_X, right=spec.ACTION_PADDING_X + spec.SCROLL_TEXT_INSET,",
        'row = add(blueprint, unreal.HorizontalBox, "PieceRow", "PieceStack")',
        'lines = add(blueprint, unreal.VerticalBox, "RowLines", "RowStack")',
    ):
        assert source.count(wanted) == 1, wanted


def test_a_note_keeps_its_own_padding_inside_the_inset() -> None:
    assert "(spec.QUIET_PADDING_X if right else 0.0) + inset, spec.QUIET_PADDING_Y)" in generator_source()


def test_the_cpp_holds_the_specifications_paddings() -> None:
    look = LOOK_H.read_text(encoding="utf-8")
    assert f"constexpr float PiecePaddingXPx = {spec.PIECE_PADDING_X:.1f}f;" in look
    assert f"constexpr float ActionPaddingXPx = {spec.ACTION_PADDING_X:.1f}f;" in look


def test_the_cpp_insets_on_their_slot_what_has_no_ground() -> None:
    faults = []
    for path, held in ((FORGE_CPP, FORGE_ON_SLOT), (MERCHANT_CPP, MERCHANT_ON_SLOT)):
        source = path.read_text(encoding="utf-8")
        for name in sorted(held):
            call = (f"UCataclysmForgeLayout::InsetFromScrollBar({name}, CataclysmCraftingLook::QuietPaddingXPx);"
                    if name in NOTES else f"UCataclysmForgeLayout::InsetFromScrollBar({name});")
            if call not in source:
                faults.append(f"{path.name}: {call}")
    assert not faults, "Missing:\n" + "\n".join(faults)


def test_the_forge_s_cpp_clears_the_framed_card_s_slot() -> None:
    """For a screen generated while the card's slot carried the inset; and no call puts it back."""
    source = FORGE_CPP.read_text(encoding="utf-8")
    assert source.count("UCataclysmForgeLayout::SetRightPadding(CardFrame, 0.0f);") == 1
    assert "InsetFromScrollBar(CardFrame" not in source


def test_the_learned_tab_s_card_keeps_the_inset_as_its_own_padding() -> None:
    """With no frame and no slot inset there, the Learned list's text would reach the bar without this."""
    source = FORGE_CPP.read_text(encoding="utf-8")
    assert source.count(
        "CardFrame->SetPadding(bLearned ? FMargin(0.0f, 0.0f, CataclysmCraftingLook::ScrollTextInsetPx, 0.0f)") == 1
    assert f"constexpr float ScrollTextInsetPx = {spec.SCROLL_TEXT_INSET:.1f}f;" in LOOK_H.read_text(encoding="utf-8")


def test_the_merchant_s_cpp_clears_its_card_s_slot_as_the_forge_s_does() -> None:
    """Every framed item card reaches its column's edge, the merchant's included (ruled 2026-12-18, consistency)."""
    source = MERCHANT_CPP.read_text(encoding="utf-8")
    assert source.count("UCataclysmForgeLayout::SetRightPadding(CardFrame, 0.0f);") == 1
    assert "UCataclysmForgeLayout::InsetFromScrollBar(CardFrame);" not in source


def test_the_cpp_clears_the_slot_of_a_list_with_grounds() -> None:
    """For a screen generated while the lists carried the inset on their slot."""
    faults = []
    for path, held in ((FORGE_CPP, FORGE_BY_ROW), (MERCHANT_CPP, MERCHANT_BY_ROW)):
        source = path.read_text(encoding="utf-8")
        for name in sorted(held):
            if f"UCataclysmForgeLayout::SetRightPadding({name}, 0.0f);" not in source:
                faults.append(f"{path.name}: {name}")
            if f"UCataclysmForgeLayout::InsetFromScrollBar({name});" in source:
                faults.append(f"{path.name}: {name} inset on its slot")
    assert not faults, "\n".join(faults)


def test_the_cpp_insets_each_row_of_a_list_with_grounds() -> None:
    piece = PIECE_CPP.read_text(encoding="utf-8")
    assert "UCataclysmForgeLayout::InsetFromScrollBar(PieceRow, CataclysmCraftingLook::PiecePaddingXPx);" in piece
    row = ACTION_ROW_CPP.read_text(encoding="utf-8")
    assert "UCataclysmForgeLayout::InsetFromScrollBar(RowLines, Look::ActionPaddingXPx);" in row
    forge = FORGE_CPP.read_text(encoding="utf-8")
    # The two piece headings, the Learned tab's and the worn and carried ones; the action header; every action-list row
    # but an action row; and the Dismantle tab's lines.
    assert forge.count("UCataclysmForgeLayout::InsetFromScrollBar(Heading);") == 2
    assert "UCataclysmForgeLayout::InsetFromScrollBar(ActionHeader, CataclysmCraftingLook::ActionPaddingXPx);" in forge
    assert "Made->IsA<UCataclysmCraftActionRow>() ? 0.0f : Look::ScrollTextInsetPx;" in forge
    assert "Look::ScrollTextInsetPx, 0.0f));" in forge
    merchant = MERCHANT_CPP.read_text(encoding="utf-8")
    assert merchant.count("UCataclysmForgeLayout::InsetFromScrollBar(Heading);") == 1


def test_the_cpp_sets_the_inset_rather_than_adding_it() -> None:
    """Called on every refresh, so an added inset would grow each time."""
    source = LAYOUT_CPP.read_text(encoding="utf-8")
    assert "SetRightPadding(Widget, CataclysmCraftingLook::ScrollTextInsetPx + OwnRightPx);" in source
    assert "Padding.Right = RightPx;" in source
