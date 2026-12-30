"""The crafting screen's colours are the approved mocks', written once, and the inventory screen's where they overlap.

`tools/crafting_screen_spec.py` holds the mocks' style sheet as numbers; `tools/generate_crafting_screen_assets.py`
writes them into the screen's Widget Blueprints. The few colours the C++ sets while the screen runs are in
`CataclysmCraftingLook.h`. This checks the three agree, so the screen cannot show one grey in its Blueprint and
another in a row the C++ greys out.

It replaced `test_the_crafting_screen_takes_its_colours_from_the_inventory_screen.py` when the screen took the mocks'
whole palette rather than only the inventory screen's panel, edge and ink (`docs/DECISIONS.md`, 2026-12-17).
"""
from __future__ import annotations

import ast
import pathlib
import re
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools"))

import crafting_screen_spec as spec  # noqa: E402

INTERFACE = REPO / "game" / "Source" / "Cataclysm" / "Interface"
LOOK = INTERFACE / "CataclysmCraftingLook.h"
INVENTORY = INTERFACE / "CataclysmInventoryScreen.cpp"
INVENTORY_HEADER = INTERFACE / "CataclysmInventoryScreen.h"
WIDGET = INTERFACE / "CataclysmForgeWidget.cpp"
TAB = INTERFACE / "CataclysmCraftTab.cpp"
PIECE = INTERFACE / "CataclysmCraftPiece.cpp"
LINE = INTERFACE / "CataclysmCraftLine.cpp"
# The merchant's screen, crafting slice 5, which draws with the crafting screen's look.
MERCHANT = INTERFACE / "CataclysmMerchantWidget.cpp"
MERCHANT_LAYOUT = INTERFACE / "CataclysmMerchantLayout.cpp"
GENERATOR = REPO / "tools" / "generate_crafting_screen_assets.py"


def _code(path: pathlib.Path) -> str:
    """The C++ without comments, so a colour named only in a comment does not count."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def _inventory_hex(name: str) -> str:
    found = re.search(rf'UCataclysmInventoryScreen::{name}\s*=\s*TEXT\("([0-9A-Fa-f]{{6}})"\)', _code(INVENTORY))
    assert found, f"CataclysmInventoryScreen.cpp no longer defines {name} as a hex string."
    return found.group(1).upper()


def test_the_inventory_screens_colours_are_the_mocks() -> None:
    """The mocks took the panel, edge, ink and empty-cell grey from the inventory screen; they must still match."""
    for inventory_name, mock_name in (("PanelHex", "panel"), ("PanelEdgeHex", "edge"), ("InkHex", "ink"),
                                      ("EmptyCellHex", "off")):
        assert _inventory_hex(inventory_name) == spec.COLOURS[mock_name], (
            f"The inventory screen's {inventory_name} is {_inventory_hex(inventory_name)}, the mocks' {mock_name} is "
            f"{spec.COLOURS[mock_name]}.")
    opacity = re.search(r"PanelOpacity\s*=\s*([0-9.]+)f", _code(INVENTORY_HEADER))
    assert opacity and float(opacity.group(1)) == spec.PANEL_OPACITY


def test_every_colour_the_look_writes_is_the_mocks() -> None:
    code = _code(LOOK)
    hexes = [h.upper() for h in re.findall(r'TEXT\("([0-9A-Fa-f]{6})"\)', code)]
    assert hexes, "CataclysmCraftingLook.h writes no colour, so this checks nothing; read how it is written."
    stray = [h for h in hexes if h not in (*spec.COLOURS.values(), spec.HOVER_COLOURS["plain_hover"])]
    assert not stray, f"CataclysmCraftingLook.h writes colours the mocks do not have: {stray}"
    assert not re.findall(r"FLinearColor\s*\(\s*[0-9.]+f?\s*,", code), "CataclysmCraftingLook.h writes a float colour"
    for source in ("UCataclysmInventoryScreen::PanelColour()", "UCataclysmInventoryScreen::PanelEdgeHex",
                   "UCataclysmInventoryScreen::InkColour()", "UCataclysmInventoryScreen::EmptyCellHex"):
        assert source in code, f"CataclysmCraftingLook.h no longer reads {source}"


def test_the_look_says_the_mocks_grey_and_the_pixel_to_point_scale() -> None:
    code = _code(LOOK)
    grey = re.search(r'GreyHex\s*=\s*TEXT\("([0-9A-Fa-f]{6})"\)', code)
    assert grey and grey.group(1).upper() == spec.COLOURS["grey"]
    scale = re.search(r"PxToPoints\s*=\s*([0-9.]+)f", code)
    assert scale and float(scale.group(1)) == spec.PX_TO_POINTS
    for name, key in (("HeadingFontPx", "heading"), ("ReasonFontPx", "reason"), ("RowFontPx", "row"),
                      ("NoteFontPx", "note"), ("OddsFontPx", "odds"), ("SumPriceFontPx", "sum_price")):
        found = re.search(rf"{name}\s*=\s*([0-9.]+)f", code)
        assert found and float(found.group(1)) == spec.FONT_PX[key], f"{name} is not the mocks' {key} size"
    # THE PADDING A LINE OF EACH KIND IS DRAWN WITH, which the C++ sets while the screen runs (crafting slice 5).
    for name, value in (("LinePaddingPx", spec.LINE_PADDING_Y), ("OddsPaddingPx", spec.ODDS_PADDING_Y),
                        ("SumPaddingPx", spec.SUM_PADDING_Y), ("SumMarginTopPx", spec.SUM_MARGIN_TOP)):
        found = re.search(rf"{name}\s*=\s*([0-9.]+)f", code)
        assert found and float(found.group(1)) == value, f"{name} is not the specification's {value}"
    spacing = re.search(r"HeadingLetterSpacing\s*=\s*([0-9]+)", code)
    assert spacing and int(spacing.group(1)) == spec.HEADING_LETTER_SPACING


def test_the_trees_and_the_skills_page_use_the_plain_buttons_look() -> None:
    """White words on the engine's light gray button could hardly be read (2026-12-30): every button these screens make in
    a list, and every one of their own, is given the forge's plain look. The trees' marks have a colour of their own."""
    code = _code(LOOK)
    for name, value in (("LiftHex", spec.COLOURS["lift"]), ("PlainHoverHex", spec.HOVER_COLOURS["plain_hover"])):
        found = re.search(rf'{name}\s*=\s*TEXT\("([0-9A-Fa-f]{{6}})"\)', code)
        assert found and found.group(1).upper() == value, f"{name} is not the specification's {value}"
    for screen, lists, own in (("EmpireTree", 1, ("RespecButton", "CloseButton")), ("PassiveTree", 1, ("RespecButton",)),
                               ("SkillAssignment", 2, ("ClearButton",))):
        source = _code(INTERFACE / f"Cataclysm{screen}Widget.cpp")
        assert source.count("Button->SetPlainFace();") == lists, f"{screen}: a list's buttons are not dressed"
        for name in own:
            assert f"UCataclysmChoiceButton::GivePlainFace({name});" in source, f"{screen}: {name} is not dressed"


def test_the_screen_and_its_tab_write_no_colour_of_their_own() -> None:
    for path in (WIDGET, TAB, PIECE, LINE, MERCHANT, MERCHANT_LAYOUT):
        code = _code(path)
        assert not re.findall(r"FLinearColor\s*\(\s*[0-9.]+f?\s*,", code), f"{path.name} writes a colour"
        assert not re.findall(r'"[0-9A-Fa-f]{6}"', code), f"{path.name} writes a hex colour"


def test_the_generator_names_only_the_specifications_colours() -> None:
    """Every `colour("<name>")` the generator asks for is one the specification has."""
    tree = ast.parse(GENERATOR.read_text(encoding="utf-8"))
    asked = {
        node.args[0].value for node in ast.walk(tree)
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id == "colour"
        and node.args and isinstance(node.args[0], ast.Constant)
    }
    asked |= {
        node.args[3].value for node in ast.walk(tree)
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id == "style_text"
        and len(node.args) > 3 and isinstance(node.args[3], ast.Constant)
    }
    # A FRAME NAMES ITS FILL AND EDGE COLOURS, `framed("card", "edge", ...)`, since crafting screen slice 2b.
    asked |= {
        argument.value for node in ast.walk(tree)
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id == "framed"
        for argument in node.args[:2] if isinstance(argument, ast.Constant)
    }
    known = set(spec.COLOURS) | set(spec.HOVER_COLOURS)
    assert len(asked) >= 8, f"Read only {sorted(asked)} from the generator; read how it names colours."
    assert asked <= known, f"The generator asks for colours the specification lacks: {sorted(asked - known)}"


def test_the_specifications_linear_colours_are_the_engines() -> None:
    """`linear` is the curve `FLinearColor(FColor)` uses: sRGB 128 is 0.2158605 linear, 0 is 0 and 255 is 1."""
    assert spec.linear("000000") == (0.0, 0.0, 0.0, 1.0)
    assert spec.linear("FFFFFF")[:3] == (1.0, 1.0, 1.0)
    assert abs(spec.linear("808080")[0] - 0.2158605) < 1e-6
