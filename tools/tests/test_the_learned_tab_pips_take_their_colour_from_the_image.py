"""THE LEARNED TAB'S PIPS TAKE THEIR COLOUR FROM THE IMAGE, NOT THE BRUSH (the forge's mock comparison, 2026-12-18).

Slate multiplies an image's brush tint by the image's own colour, and `UCataclysmCraftLine` sets only the image's colour:
ink for a known tier, `pip_empty` for the rest. Until 2026-12-18 the generator gave the brush `pip_empty` too, so a known
tier drew ink times `pip_empty`, a dark grey, and an unknown one `pip_empty` squared, nearly black -- what the owner's
capture of the Learned tab showed where `5_learned.png` draws white and grey. The brush must be solid white, and the
image's colour `pip_empty` until the C++ sets it.

The generator runs only inside the Unreal editor, so this reads its source rather than running it.
"""

from __future__ import annotations

import ast
import pathlib

REPO = pathlib.Path(__file__).resolve().parents[2]
GENERATOR = REPO / "tools" / "generate_crafting_screen_assets.py"

# THE OLD BRUSH, the shape this test exists to refuse. Kept as text so the check below can be shown to fire on it.
OLD_BRUSH = 'pip.set_editor_property("brush", solid(colour("pip_empty")))'


def pip_property_calls(source: str) -> dict[str, str]:
    """Each `pip.set_editor_property(<name>, <value>)` in the generator, by the property's name, with its value's source."""
    found: dict[str, str] = {}
    for node in ast.walk(ast.parse(source)):
        if not (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)):
            continue
        if node.func.attr != "set_editor_property" or not isinstance(node.func.value, ast.Name):
            continue
        if node.func.value.id != "pip" or len(node.args) != 2 or not isinstance(node.args[0], ast.Constant):
            continue
        found[node.args[0].value] = ast.get_source_segment(source, node.args[1]) or ""
    return found


def brush_is_white(calls: dict[str, str]) -> bool:
    return calls.get("brush", "").replace(" ", "") == "solid(unreal.LinearColor(1.0,1.0,1.0,1.0))"


def test_the_pip_brush_is_solid_white() -> None:
    calls = pip_property_calls(GENERATOR.read_text(encoding="utf-8"))
    assert "brush" in calls, "No `pip.set_editor_property(\"brush\", ...)` in the generator; read how pips are made."
    assert brush_is_white(calls), f"The pip's brush is {calls['brush']!r}; Slate multiplies it into every pip's colour."


def test_the_pip_image_starts_in_the_empty_colour() -> None:
    calls = pip_property_calls(GENERATOR.read_text(encoding="utf-8"))
    assert calls.get("color_and_opacity", "").replace(" ", "") == 'colour("pip_empty")', calls


def test_the_check_refuses_the_old_brush() -> None:
    """The check above would have failed on the generator before 2026-12-18, whose brush was `pip_empty`."""
    old = "pip = None\n" + OLD_BRUSH + "\n"
    assert not brush_is_white(pip_property_calls(old))
    assert OLD_BRUSH not in GENERATOR.read_text(encoding="utf-8")
