"""The looks of the Void's spear agree with what was approved and ordered: how far its floor may be shifted, how dark the dark is, where it begins, how long a clip's event lasts.

The materials and the C++ are read here and not run: what they do in the game is `CataclysmVoidSpearLookTests.cpp`, and how it looks is judged in the film.
"""
from __future__ import annotations

import csv
import importlib
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
CLIPS = importlib.import_module("own_movements_void_spear")
TEXTS = importlib.import_module("void_spear_texts")
ABILITY = ROOT / "game/Source/Cataclysm/AbilitySystem"
ROWS = (ABILITY / "CataclysmSkillVisualsVoid.cpp").read_text(encoding="utf-8")
MOVES = (ABILITY / "CataclysmSkillMovementsVoid.cpp").read_text(encoding="utf-8")
LOOK = (ABILITY / "CataclysmVoidSpearLook.h").read_text(encoding="utf-8")
DRAWN = (ABILITY / "CataclysmVoidSpearLook.cpp").read_text(encoding="utf-8")
FILM = (ABILITY / "CataclysmVoidSpearFilm.cpp").read_text(encoding="utf-8")
SKILLS = {"Support": ("Start",), "Heavy": ("Start",), "Ultimate": ("Start", "Otherwise"), "Movement": ("End", "Otherwise"), "Special": ("Start",)}


def number(name: str) -> float:
    return float(re.search(rf"\b{name} = ([\d.]+)f?;", LOOK)[1])


def test_the_floor_under_the_axis_is_shifted_by_at_most_twelve_centimetres():
    """The coordinating session, 2027-01-01. The pull is held between -1 and 1 before it is multiplied."""
    assert TEXTS.SHIFT_CM <= 12.0
    assert f"clamp(Pull * 2.3, -1, 1) * {TEXTS.SHIFT_CM} *" in TEXTS.TURNS
    assert TEXTS.TURNS.count("Along *") == 1


def test_no_two_folds_of_it_are_alike_and_none_goes_all_the_way_round():
    sets = dict(re.findall(r"(\w+)\[7\] = \{([^}]*)\}", TEXTS.FOLDS))
    assert set(sets) == {"Base", "Wide", "Tall", "Curl", "Starts", "Ends"}
    for name, said in sets.items():
        numbers = [float(one) for one in said.split(",")]
        assert len(set(numbers)) == 7, name
        assert name not in ("Tall", "Ends") or max(numbers) <= 1.0
    between = sorted(float(one) for one in sets["Base"].split(","))
    gaps = [b - a for a, b in zip(between, between[1:] + [between[0] + 6.2832], strict=True)]
    assert max(gaps) - min(gaps) > 0.4
    # OF LIGHT AND SHADE ALONE: seven violet ones read as a flower.
    assert "Violet" not in TEXTS.TURNS_SKIN


def test_what_moves_the_outline_never_asks_the_cameras_own_node():
    """It is there for pixels alone, and the material did not compile with it (5.9, 2027-01-01)."""
    made = (ROOT / "tools/generate_void_spear.py").read_text(encoding="utf-8")
    assert "CameraVectorWS" not in made and '"FromCamera": from_camera(g)' in made and "FromCamera" in TEXTS.FAR_MOVES


def test_the_dark_begins_where_the_rule_begins_and_takes_less_than_half_of_the_light():
    assert TEXTS.DARK_FROM == number("DarkFromMetres") * 100.0 and TEXTS.DARK_FULL > TEXTS.DARK_FROM
    assert TEXTS.DARK_MOST <= 0.45
    with open(ROOT / "game/Data/WeaponSkills.csv", encoding="utf-8-sig", newline="") as table:
        row = next(row for row in csv.DictReader(table) if "Void_Spear_Support" in row.values())
    assert {float(metres) for metres in re.findall(r"beyond_metres/(\d+)", " ".join(row.values()))} == {number("DarkFromMetres")}


def test_what_stands_by_its_rule_takes_less_than_a_third_of_the_light():
    """Axis' floor is wider than three metres and lies for six seconds."""
    assert "Dark = min(Dark, 0.30);" in TEXTS.TURNS_SKIN


def test_the_scratch_is_drawn_as_long_as_the_clip_draws_it():
    assert abs(CLIPS.SCRATCH_TO - CLIPS.SCRATCH_FROM - float(re.search(r"Since = t / ([\d.]+) -", TEXTS.LONG_DARK)[1])) < 1e-6
    circle = CLIPS.CLIPS["PM_Own_Spear_Circle"]
    spins = {key["at"]: key["spins"] for key in circle["keys"] if "spins" in key}
    assert circle["strike"] == CLIPS.SCRATCH_FROM and spins[CLIPS.SCRATCH_FROM] == 0.0 and spins[CLIPS.SCRATCH_TO] == 360.0
    # GONE AT 0.8 SECONDS.
    assert "smoothstep(0.8, 0.6, t)" in TEXTS.LONG_DARK


def test_the_body_is_hidden_no_longer_than_ordered_and_the_lance_is_shut_in_time():
    assert number("HiddenSeconds") <= 0.12
    assert number("LanceOpenSeconds") + 0.35 <= 0.9
    assert number("ThrownSeconds") == CLIPS.FLIES_FOR


def test_every_skill_has_movements_of_its_own():
    made = {skill: re.findall(rf'\{{TEXT\("Void_Spear_{skill}"\), EPart::(\w+), OURS\("(\w+)"\)', MOVES) for skill in SKILLS}
    assert {skill: tuple(sorted({part for part, _ in rows})) for skill, rows in made.items()} == {skill: tuple(sorted(parts)) for skill, parts in SKILLS.items()}
    clips = {clip for rows in made.values() for _, clip in rows}
    assert len(clips) == 7 and {f"PM_Own_{clip}" if not clip.startswith("PM_") else clip for clip in clips} == set(CLIPS.CLIPS)


def test_the_clips_do_what_the_approved_lines_say():
    lunge = [key for key in CLIPS.CLIPS["PM_Own_Spear_Long"]["keys"] if key.get("lean", 0.0) >= 30.0]
    # "A long lunge with both hands": one foot far ahead of the other, and neither hand lets go.
    assert lunge and all(key["foot_l"][1] - key["foot_r"][1] >= 80.0 and not key.get("by_key_l") for key in lunge)
    steep = CLIPS.CLIPS["PM_Own_Spear_Steep"]["keys"]
    # "Leans far back, then throws the spear steeply down."
    assert min(key.get("lean", 0.0) for key in steep) <= -28.0 and max(key.get("lean", 0.0) for key in steep) >= 40.0


def test_no_basic_attack_of_the_spear_is_given_a_look_here():
    assert "Void_Spear_Basic" not in ROWS + MOVES + LOOK + DRAWN


def test_the_film_shows_each_enchantment_beside_the_skill_without_it():
    worn = re.findall(r'To\.Add\(TEXT\("worn_(\w+)"\)', FILM)
    assert len(worn) == 7 and [f"plain_{one}" for one in worn] == re.findall(r'AndPlain\(TEXT\("(\w+)"\)\)', FILM)
    with open(ROOT / "game/Data/EnchantmentsPositive.csv", encoding="utf-8-sig", newline="") as table:
        known = {row["Name"] for row in csv.DictReader(table) if {"Item.Weapon.Spear", "Element.Void"} <= {tag.strip() for tag in row["Tags"].split(",")}}
    assert set(re.findall(r'TEXT\("(Positive_\w+)"\)', FILM)) == known and len(known) == 7
    # ON ONE AS LARGE AS A FLOOR'S BOSS, and while running; no scene is seven seconds long.
    assert "Giant(" in FILM and len(re.findall(r'To\.Runs\(TEXT\("runs_', FILM)) == 2
    assert all(float(seconds) < 7.0 for seconds in re.findall(r'Add\((?:TEXT\("\w+"\)|Name), ([\d.]+)f', FILM))
