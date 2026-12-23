"""The scripts that build our own skill effects, the pictures they start from and the code that plays them name the same things.

The scripts run inside the editor and import `unreal`, so they are read here and not run. What they build is checked by
looking at it: `tools/effect_shots.py`.
"""
from __future__ import annotations

import importlib.util
import pathlib
import re
import sys
from unittest import mock

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
PLAYED = (ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillVisuals.cpp").read_text(encoding="utf-8")


def tables(name: str):
    """The script, loaded with nothing behind `unreal`: only what it states is read, and nothing is built."""
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        spec.loader.exec_module(module)
    return module


MATERIALS = tables("generate_effect_materials")
EFFECTS = tables("generate_skill_effects")
with mock.patch.dict(sys.modules, {"generate_effect_materials": MATERIALS, "generate_skill_effects": EFFECTS}):
    REAPER = tables("generate_reaper_glow")
EMITTERS = [pytest.param(spec, id=f"{system} {name}")
            for system, emitters in {**EFFECTS.SYSTEMS, REAPER.SYSTEM: REAPER.GLOW}.items()
            for name, spec in emitters.items()]


def test_each_picture_a_material_uses_is_committed():
    for name in MATERIALS.PICTURES:
        assert (ROOT / "game" / "SourceArt" / "Effects" / f"{name}.png").is_file(), name
    used = set()
    for name, (shape, noise, numbers) in MATERIALS.INSTANCES.items():
        assert set(numbers) <= set(MATERIALS.SCALARS), name
        assert MATERIALS.PICTURES[noise], f"{name}: a noise has to repeat at its edges, or its sliding shows a seam"
        used |= {shape, noise}
    assert used == set(MATERIALS.PICTURES)


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_wears_a_material_the_other_script_builds_or_is_a_light(spec):
    assert spec.get("material") in {*MATERIALS.INSTANCES, "M_FX_Haze", REAPER.POOL_MATERIAL} if "light" not in spec else "material" not in spec


@pytest.mark.parametrize("spec", EMITTERS)
def test_nothing_is_constant_over_a_particles_life(spec):
    """`docs/Niagara_Conventions.md` section 5A: at least two of size, colour, alpha and rotation change."""
    assert "{age}" in spec["alpha"] and ("{age}" in spec["grow"] or "light" in spec)


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_makes_its_particles_at_once_or_by_the_second(spec):
    assert ("burst" in spec) != ("rate" in spec)


@pytest.mark.parametrize("spec", EMITTERS)
def test_every_number_inside_rand_has_a_point(spec):
    """`rand(25)` is another function than `rand(25.0)`: it put every particle ten thousand kilometres up."""
    whole = [text for text in spec.values() if isinstance(text, str) and re.search(r"rand\(\d+\)", text)]
    assert not whole


def test_what_ends_by_itself_and_what_lasts():
    lasts = {name for name, emitters in EFFECTS.SYSTEMS.items() if any("rate" in spec for spec in emitters.values())}
    assert lasts == {"NS_Body_Glow"}


@pytest.mark.parametrize("name", list(EFFECTS.SYSTEMS))
def test_an_effect_has_a_flash_something_that_runs_and_something_that_falls_or_cools(name):
    """The coordinator's judgement of 2026-12-22: shapes that only stand there look flat beside the V1 pack."""
    emitters = EFFECTS.SYSTEMS[name].values()
    assert any(spec["life"][1] <= 0.12 for spec in emitters), "no flash of a few frames"
    assert any("drag" in spec or spec.get("material") == "MI_FX_Slash" for spec in emitters), "nothing runs and slows down"
    assert any("falls" in spec or spec.get("material") in ("MI_FX_Scorch", "MI_FX_Smoke") for spec in emitters)


def test_the_game_plays_only_systems_the_script_builds():
    built = {f"{EFFECTS.FOLDER}/{name}" for name in EFFECTS.SYSTEMS}
    assert set(re.findall(r'TEXT\("(/Game/Effects/Systems/Skills/\w+)\.', PLAYED)) <= built


def test_the_reapers_glow_is_the_one_the_game_puts_on_and_is_never_left_out():
    """Issue #3502. One hit of the Reaper kills, so its light has to be seen first, and further than its scythe reaches."""
    wraith = (ROOT / "game/Source/Cataclysm/Character/CataclysmWraithCharacter.cpp").read_text(encoding="utf-8")
    assert f"{REAPER.FOLDER}/{REAPER.SYSTEM}.{REAPER.SYSTEM}" in wraith
    assert f"{MATERIALS.MATERIALS}/{REAPER.MATERIAL}.{REAPER.MATERIAL}" in wraith
    assert REAPER.EFFECT_TYPE.endswith("FXT_MustBeSeen")
    assert REAPER.GLOW["Pool"]["wide"][0] / 2 >= 450 and set(REAPER.POOL_NUMBERS) <= set(MATERIALS.SCALARS)
