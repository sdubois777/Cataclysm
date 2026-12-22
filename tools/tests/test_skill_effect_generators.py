"""The scripts that build our own skill effects, the pictures they start from and the code that plays them name the same things.

The scripts run inside the editor and import `unreal`, so they are read here and not run. What they build is checked by
looking at it: `tools/effect_shots.py`.
"""
from __future__ import annotations

import ast
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
MATERIALS = ROOT / "tools" / "generate_effect_materials.py"
SYSTEMS = ROOT / "tools" / "generate_skill_effects.py"
PLAYED = (ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillVisuals.cpp").read_text(encoding="utf-8")


def constant(path: pathlib.Path, name: str):
    for node in ast.parse(path.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and getattr(node.targets[0], "id", "") == name:
            return node.value
    raise AssertionError(f"{path.name} has no {name}")


def emitters() -> list[tuple[str, dict[str, object]]]:
    """Every emitter's settings. A place written with `disc(...)` is left out, because it is calculated."""
    found = []
    for table in ("LAYER", "GLOW"):
        value = constant(SYSTEMS, table)
        assert isinstance(value, ast.Dict)
        for name, spec in zip(value.keys, value.values, strict=True):
            assert isinstance(spec, ast.Dict)
            found.append((f"{table} {ast.literal_eval(name)}", {
                ast.literal_eval(key): ast.literal_eval(one) for key, one in zip(spec.keys, spec.values, strict=True)
                if not isinstance(one, ast.Call)}))
    return found


def test_each_picture_a_material_uses_is_committed():
    pictures = ast.literal_eval(constant(MATERIALS, "PICTURES"))
    for name in pictures:
        assert (ROOT / "game" / "SourceArt" / "Effects" / f"{name}.png").is_file(), name
    for name, (shape, noise, numbers) in ast.literal_eval(constant(MATERIALS, "INSTANCES")).items():
        assert {shape, noise} <= set(pictures), name
        assert set(numbers) <= set(ast.literal_eval(constant(MATERIALS, "SCALARS"))), name
        assert pictures[noise], f"{name}: a noise has to repeat at its edges, or its sliding shows a seam"


def test_each_emitter_wears_a_material_the_other_script_builds():
    built = {*ast.literal_eval(constant(MATERIALS, "INSTANCES")), "M_FX_Haze"}
    for name, spec in emitters():
        assert spec["material"] in built, name


def test_nothing_is_constant_over_a_particles_life():
    """`docs/Niagara_Conventions.md` section 5A: at least two of size, colour, alpha and rotation change."""
    for name, spec in emitters():
        assert "{age}" in str(spec["alpha"]) and "{age}" in str(spec["grow"]), name


def test_what_ends_by_itself_and_what_lasts_are_not_mixed():
    for name, spec in emitters():
        assert ("burst" in spec, "rate" in spec) == ((True, False) if name.startswith("LAYER") else (False, True)), name


def test_the_game_plays_the_two_systems_the_script_builds():
    folder = ast.literal_eval(constant(SYSTEMS, "FOLDER"))
    names = constant(SYSTEMS, "SYSTEMS")
    assert isinstance(names, ast.Dict)
    built = {f"{folder}/{ast.literal_eval(key)}" for key in names.keys}
    assert built == set(re.findall(r'TEXT\("(/Game/Effects/Systems/Skills/\w+)\.', PLAYED))
