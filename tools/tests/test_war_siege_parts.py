"""The moving parts of War's siege weapons: that they are the field's own weapons cut up, and that the game turns them where they were cut.

`tools/models/war_siege_parts.py` cuts them, `CataclysmSiegeMotion.cpp` moves them. Neither Blender nor the engine is started.
"""
from __future__ import annotations

import importlib
import pathlib
import re
import sys

import pytest

np = pytest.importorskip("numpy")

ROOT = pathlib.Path(__file__).resolve().parents[2]
MODELS = ROOT / "tools" / "models"
SOURCE = ROOT / "game" / "Source" / "Cataclysm"


@pytest.fixture(scope="module")
def parts():
    sys.path.insert(0, str(MODELS))
    try:
        yield importlib.import_module("war_siege_parts")
    finally:
        sys.path.remove(str(MODELS))


def test_the_parts_of_a_weapon_together_are_the_whole_piece_but_for_what_it_throws(parts):
    """A weapon at rest is the ordinary field's, corner for corner: nothing may be lost, doubled or moved by the cut."""
    for whole, thrown in (("bombard", ()), ("catapult", ("stone",)), ("trebuchet", ("sling",))):
        body = parts.large.piece(whole)
        left_out = [n for mark in thrown for n in body.parts[mark]]
        wanted = np.vstack([corners for n, corners in enumerate(body.corners) if n not in left_out])
        made = np.vstack([np.vstack(parts.part(name).corners) + at for name, (of, _, at) in parts.CUT.items() if of == whole])
        assert len(made) == len(wanted), whole
        key = np.lexsort(np.round(made, 3).T), np.lexsort(np.round(wanted, 3).T)
        assert np.abs(made[key[0]] - wanted[key[1]]).max() < 0.02, whole
        assert all(body.parts[mark] for mark in thrown)


def test_the_game_turns_each_part_about_the_axle_it_was_cut_at(parts):
    text = (SOURCE / "Character" / "CataclysmSiegeMotion.cpp").read_text(encoding="utf-8")
    told = {name: tuple(map(float, numbers.split(","))) for name, numbers in re.findall(r"FCataclysmSiegePose::(\w+)\(([-0-9., ]+)\);", text)}
    cut = parts.axles()
    for name, part in (("WallFoot", "bombard_wall"), ("CatapultAxle", "catapult_arm"), ("TrebuchetAxle", "trebuchet_arm"), ("TrebuchetHangs", "trebuchet_weight")):
        assert told[name] == pytest.approx(cut[part], abs=0.11), name
    # WHAT IS NOT HUNG ON AN AXLE has the weapon's own middle, where the game puts its model.
    assert {cut[name] for name in ("bombard_gun", "catapult_frame", "catapult_hook", "trebuchet_frame")} == {(0.0, 0.0, 0.0)}


def test_the_game_asks_for_the_parts_that_are_made_and_for_no_other(parts):
    text = (SOURCE / "Dungeon" / "CataclysmSiegeEffects.cpp").read_text(encoding="utf-8")
    asked = {name for names in re.findall(r"Parts\(\{(.*?)\}\)", text) for name in re.findall(r'TEXT\("(\w+)"\)', names)}
    # THE BROKEN ONES are pieces of the field itself.
    assert {name for name in asked if not name.endswith("_broken")} == set(parts.CATALOGUE)
    assert {name for name in asked if name.endswith("_broken")} == {"bombard_broken", "catapult_broken", "trebuchet_broken"} <= set(parts.field.CATALOGUE)
    assert not set(parts.CATALOGUE) & set(parts.field.CATALOGUE)


def test_each_part_wears_the_fields_materials_and_is_no_heavier_than_it_must_be(parts):
    told = {name: parts.told(name) for name in parts.CATALOGUE}
    assert {slot for one in told.values() for slot in one["slots"]} <= {"wood", "iron", "camp"}
    for whole in ("bombard", "catapult", "trebuchet"):
        of = [name for name, (piece, *_) in parts.CUT.items() if piece == whole]
        assert sum(told[name]["triangles"] for name in of) <= parts.field.told(whole)["triangles"]
    # UP TO THIRTEEN OF THE LOOSE ONES lie beside each wreck.
    assert max(told[name]["triangles"] for name in parts.LOOSE) < 3000
    # A BALL AND A STONE of the shot are what the warning promises: large enough to be seen the whole way.
    assert all(told[name]["high"][0] - told[name]["low"][0] > 40 for name in ("siege_ball", "siege_stone", "siege_bale"))
