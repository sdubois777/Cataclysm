"""The crafting screen's look takes every colour from the inventory screen's constants.

Crafting slice 1, issue #2919. `CataclysmCraftingLook.h` is the one place the crafting screen's colours and sizes are
written, and it writes no colour of its own: its panel, edge and ink are `UCataclysmInventoryScreen`'s, and every
other shade is one of those at a lower opacity or mixed between them. Before it, the pause screen and the interface
generator each copied the inventory's colours by hand, which is how two screens drift apart.
"""

import re
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
LOOK = REPO / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmCraftingLook.h"
WIDGET = REPO / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmForgeWidget.cpp"


def _code(path):
    """The file without its comments, so a colour named only in a comment does not count."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def test_the_look_reads_the_inventory_screens_panel_edge_and_ink():
    code = _code(LOOK)
    for source in (
        "UCataclysmInventoryScreen::PanelColour()",
        "UCataclysmInventoryScreen::PanelEdgeHex",
        "UCataclysmInventoryScreen::InkColour()",
    ):
        assert source in code, f"CataclysmCraftingLook.h no longer reads {source}"


def test_the_look_writes_no_colour_of_its_own():
    code = _code(LOOK)
    hexes = re.findall(r'"[0-9A-Fa-f]{6}(?:[0-9A-Fa-f]{2})?"', code)
    literals = re.findall(r"FLinearColor\s*\(\s*[0-9.]+f?\s*,", code)
    assert not hexes, f"CataclysmCraftingLook.h writes colours of its own: {hexes}"
    assert not literals, f"CataclysmCraftingLook.h writes colours of its own: {literals}"


def test_the_forge_screen_takes_its_colours_from_the_look():
    """The widget builds its columns with the look's colours and writes none of its own."""
    code = _code(WIDGET)
    assert '#include "Interface/CataclysmCraftingLook.h"' in code
    assert "Look::Edge()" in code and "Look::Ink()" in code and "Look::Panel()" in code
    assert not re.findall(r"FLinearColor\s*\(\s*[0-9.]+f?\s*,", code), "CataclysmForgeWidget.cpp writes a colour"
    assert not re.findall(r'"[0-9A-Fa-f]{6}"', code), "CataclysmForgeWidget.cpp writes a hex colour"
