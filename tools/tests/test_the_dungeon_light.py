"""The dungeon level is built with the numbers of `tools/dungeon_light.py`, and those keep the three rules written there.

WHAT IT CANNOT CHECK: whether `game/Content/Maps/L_Dungeon.umap` was built again after a number changed. The level is a binary file. The generator
logs the light it set.
"""

from __future__ import annotations

import ast
import pathlib
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))
import dungeon_light as light  # noqa: E402

MAP_SCRIPT = REPO_ROOT / "tools" / "generate_dungeon_map.py"


def calls(name: str) -> list[ast.Call]:
    """Every call of a method of that name in the level's generator, read as code, so that a comment naming it does not count."""
    tree = ast.parse(MAP_SCRIPT.read_text(encoding="utf-8"))
    return [n for n in ast.walk(tree) if isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute) and n.func.attr == name]


def numbers_used(call: ast.Call) -> set[str]:
    return {n.attr for n in ast.walk(call) if isinstance(n, ast.Attribute) and isinstance(n.value, ast.Name) and n.value.id == "light"}


def test_the_level_takes_every_number_of_the_light_from_one_place():
    assert [numbers_used(c) for c in calls("set_intensity")] == [{"SUN_INTENSITY"}, {"SKY_INTENSITY"}]
    assert [numbers_used(c) for c in calls("set_light_color")] == [{"SUN_COLOUR"}, {"SKY_COLOUR"}]
    assert {"SUN_YAW", "SUN_PITCH"} in [numbers_used(c) for c in calls("Rotator")]


def test_the_sunlight_goes_to_the_lower_right_and_comes_from_above():
    assert 90.0 < light.SUN_YAW < 180.0
    assert 0.0 < light.SUN_PITCH < 90.0


def test_no_part_of_a_lights_colour_is_above_one():
    # The engine stores a light's colour in bytes, so more than 1 would be cut off without a word.
    for colour in (light.SUN_COLOUR, light.SKY_COLOUR):
        assert len(colour) == 3 and all(0.0 < part <= 1.0 for part in colour)


def test_the_sun_is_weaker_than_the_engines_own_and_the_sky_stronger():
    assert 0.0 < light.SUN_INTENSITY < 10.0
    assert light.SKY_INTENSITY > 1.0
