"""THE PROGRESSIVE FORGE'S NEW WIDGETS ARE GENERATED WHERE THE MOCKS PUT THEM (the owner, 2026-12-18: "Forge views
approved, include Jeweler and Enchanter, before checkboxes"; `7_forge_item.png`, `8_forge_affix.png`,
`9_jeweler_socket.png`).

Two things the generator adds for those views, which `test_the_crafting_screen_is_generated_with_its_bindings.py`
checks only by name:

- THE ACTIONS COLUMN'S HEAD, `ViewHead`, holding the view's title and Back on one line and the affix's facts under
  them. It sits under the column header and above the scroll box, as `.crumb` does in the mocks: put inside the scroll
  box it would scroll away with a long list, and put above the header it would sit between the rule and the header.
- THE PRESSABLE CARD LINE, `WBP_CraftCardRow`: its arrow is a character the screen's font draws, in the mocks' `off`
  grey, and its selected ground is framed in the ink, as `.part.picked` is.

The generator runs only inside the Unreal editor, so this reads its source rather than running it.
"""

from __future__ import annotations

import ast
import pathlib
import sys

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = REPO / "tools" / "generate_crafting_screen_assets.py"
FONT = REPO / "game" / "SourceArt" / "Fonts" / "Selawik" / "selawk.ttf"
sys.path.insert(0, str(REPO / "tools"))

import crafting_screen_spec as spec  # noqa: E402

sys.path.insert(0, str(REPO / "tools" / "tests"))

from test_the_crafting_font_ships_with_its_licence_and_covers_the_screen import (  # noqa: E402
    LFS_POINTER_START,
    mapped_code_points,
)


def function(name: str) -> ast.FunctionDef:
    for node in ast.parse(GENERATOR.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.FunctionDef) and node.name == name:
            return node
    raise AssertionError(f"generate_crafting_screen_assets.py has no function {name}().")


def added_in_order(node: ast.AST) -> list[tuple[str, str]]:
    """Each `add(blueprint, unreal.<Type>, "<Name>", "<Parent>")` and each helper call that names the actions column,
    in source order, as (name, parent). A helper call is listed under the helper's name."""
    found: list[tuple[int, int, str, str]] = []
    for call in ast.walk(node):
        if not (isinstance(call, ast.Call) and isinstance(call.func, ast.Name)):
            continue
        args = call.args
        if call.func.id == "add" and len(args) >= 4 and isinstance(args[2], ast.Constant) and isinstance(args[3], ast.Constant):
            found.append((call.lineno, call.col_offset, args[2].value, args[3].value))
        elif call.func.id == "view_head" and len(args) >= 2 and isinstance(args[1], ast.Constant):
            found.append((call.lineno, call.col_offset, "view_head()", args[1].value))
    return [(name, parent) for _, _, name, parent in sorted(found)]


def column_order(made: list[tuple[str, str]]) -> list[str]:
    return [name for name, parent in made if parent == "ActionsColumn"]


def test_the_view_head_sits_between_the_column_header_and_the_scroll_box() -> None:
    order = column_order(added_in_order(function("make_crafting_screen")))
    for name in ("ActionHeader", "view_head()", "ActionScroll"):
        assert name in order, f"make_crafting_screen() adds {order} to the actions column; {name} is missing."
    assert order.index("ActionHeader") < order.index("view_head()") < order.index("ActionScroll"), (
        f"The actions column is {order}; the view's head belongs under the column header and above the scroll box.")


def test_the_view_head_holds_the_title_back_and_the_facts() -> None:
    made = dict(added_in_order(function("view_head")))
    assert made.get("ViewTitleLabel") == "ViewCrumb" and made.get("ViewBackButton") == "ViewCrumb", (
        f"view_head() adds {made}; the title and Back share the crumb line, as `.crumb` draws them.")
    assert made.get("ViewCrumb") == "ViewHead" and made.get("ViewNoteLabel") == "ViewHead", (
        f"view_head() adds {made}; the facts line sits under the crumb, inside the head.")


def test_the_check_refuses_a_head_inside_the_scroll_box() -> None:
    """The order check above fires on a column whose head was put after the scroll box."""
    wrong = [("ActionHeader", "ActionsColumn"), ("ActionScroll", "ActionsColumn"), ("view_head()", "ActionsColumn")]
    order = column_order(wrong)
    assert not order.index("ActionHeader") < order.index("view_head()") < order.index("ActionScroll")


def test_the_card_rows_arrow_is_a_character_the_font_draws() -> None:
    node = function("make_craft_card_row")
    arrows = [
        call.args[1].value for call in ast.walk(node)
        if isinstance(call, ast.Call) and isinstance(call.func, ast.Name) and call.func.id == "style_text"
        and len(call.args) >= 4 and isinstance(call.args[0], ast.Name) and call.args[0].id == "arrow"
        and isinstance(call.args[1], ast.Constant)
    ]
    assert len(arrows) == 1, f"make_craft_card_row() styles the arrow {len(arrows)} times; read how it is written."
    data = FONT.read_bytes()
    if data.startswith(LFS_POINTER_START):
        pytest.skip(f"{FONT.name} is a Git LFS pointer in this checkout; its glyphs cannot be read here.")
    drawn = mapped_code_points(data)
    assert all(ord(character) in drawn for character in arrows[0]), (
        f"The arrow {arrows[0]!r} is not in {FONT.name}; the mock's U+25B8 is not, which is why U+203A is used.")
    assert ord("\u25b8") not in drawn, "CONTROL: the font now draws the mock's own arrow; use it."


def test_the_card_rows_ground_is_framed_in_the_ink_and_its_arrow_is_off_grey() -> None:
    source = ast.get_source_segment(GENERATOR.read_text(encoding="utf-8"), function("make_craft_card_row")) or ""
    assert 'framed("lift", "ink", spec.CARD_ROW_FRAME)' in source, "`.part.picked` is the lifted ground, outlined in ink."
    assert 'spec.FONT_PX["note"], "off")' in source, "`.part .arrow` is the mocks' #5A6470, the `off` colour."
    assert spec.COLOURS["off"] == "5A6470" and spec.COLOURS["lift"] == "1C2228"
