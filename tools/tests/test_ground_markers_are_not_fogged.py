"""Both materials a warning on the ground is drawn with are built with "Apply Fogging" off. Issue #3251.

Necrotic Ground covers a floor in fog. A new material takes the colour of the level's fog, and by the arithmetic in the
issue that would replace 33 to 55 percent of a marker's colour. `Cataclysm.MarkerFog.` reads the two built assets. This
reads the two scripts that build them, so a script that loses the setting is noticed before its asset is next built.
"""
from __future__ import annotations

import ast
import pathlib

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
GENERATORS = ("generate_telegraph_material.py", "generate_hazard_ground_material.py")
FOGGING = "use_translucency_vertex_fog"


def values_given_to_fogging(source: str) -> list[object]:
    """Every value the script's code sets "Apply Fogging" to. Comments and docstrings are not code and do not count."""
    tree = ast.parse(source)
    names = {node.targets[0].id for node in tree.body
             if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name)
             and isinstance(node.value, ast.Constant) and node.value.value == FOGGING}
    found: list[object] = []
    for node in ast.walk(tree):
        if not isinstance(node, ast.Call) or len(node.args) < 2:
            continue
        called = node.func.attr if isinstance(node.func, ast.Attribute) else getattr(node.func, "id", "")
        if called not in ("set_editor_property", "set_and_check"):
            continue
        name, value = node.args[-2], node.args[-1]
        named = (isinstance(name, ast.Constant) and name.value == FOGGING) or (
            isinstance(name, ast.Name) and name.id in names)
        if named and isinstance(value, ast.Constant):
            found.append(value.value)
    return found


@pytest.mark.parametrize("generator", GENERATORS)
def test_the_script_turns_fogging_off(generator: str) -> None:
    source = (ROOT / "tools" / generator).read_text(encoding="utf-8")
    assert values_given_to_fogging(source) == [False], (
        f"{generator} does not set {FOGGING} to False exactly once, so the fog would colour what it builds")


def test_a_script_that_only_mentions_it_is_not_enough() -> None:
    """The control."""
    assert values_given_to_fogging(f"# {FOGGING} is False\n") == []
    assert values_given_to_fogging(f'material.set_editor_property("{FOGGING}", True)\n') == [True]
