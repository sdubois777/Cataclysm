"""The script that builds the enemies' effects, and the camera that films them. Neither the editor nor the game is started.

What the effects look like is judged in the camera's pictures (`tools/enemy_film.py`).
"""
import importlib.util
import math
import re
import sys
from pathlib import Path
from unittest import mock

import pytest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game/Source/Cataclysm/AbilitySystem"
sys.path.insert(0, str(ROOT / "tools"))

import enemy_film  # noqa: E402


def tables(name, **beside):
    """The script with nothing behind `unreal`: only what it states is read, and nothing is built."""
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock(), **beside}):
        spec.loader.exec_module(module)
    return module


MATERIALS = tables("generate_effect_materials")
MATTER = tables("generate_matter_materials")
#: Every material an emitter can wear.
WORN = {**MATERIALS.INSTANCES, **MATTER.INSTANCES}
SKILLS = tables("generate_skill_effects")
ENEMIES = tables("generate_enemy_effects", generate_skill_effects=SKILLS)
EMITTERS = [pytest.param(spec, id=f"{system} {name}") for system, emitters in ENEMIES.SYSTEMS.items() for name, spec in emitters.items()]


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_is_one_the_builder_can_make(spec):
    assert spec.get("material") in WORN if "light" not in spec else "material" not in spec
    assert ("burst" in spec) != ("rate" in spec)
    assert "{age}" in spec["alpha"] and ("{age}" in spec["grow"] or "light" in spec or "speed" in spec or "spin" in spec or "rate" in spec)


@pytest.mark.parametrize("spec", EMITTERS)
def test_the_engine_reads_its_numbers_as_they_are_meant(spec):
    """`rand(25)` is another function than `rand(25.0)`, and `pow` of a number below nought is no number."""
    words = [text for text in spec.values() if isinstance(text, str)]
    assert not [text for text in words if re.search(r"rand\(\d+\)", text)]
    assert not [text for text in words if re.search(r"pow\((?!\{age\},|1\.0 - \{age\},)", text)]


def test_the_table_names_each_effect_the_script_builds():
    named = {name for path in SOURCE.glob("CataclysmEnemyVisuals*.cpp")
             for name in re.findall(r'CATACLYSM_ENEMY_EFFECT\("(\w+)"\)', path.read_text(encoding="utf-8"))}
    assert named == set(ENEMIES.SYSTEMS)


def test_the_two_fireballs_can_be_told_apart():
    """The owner's pick of 2026-12-23: the Succubus's is dark red with black smoke, the Sentinel's a bright orange lump."""
    soulfire, siege = ENEMIES.SYSTEMS["NS_Soulfire_Flight"], ENEMIES.SYSTEMS["NS_SiegeBolt_Flight"]
    assert soulfire["Smoke"]["colour"] == ENEMIES.SOOT and not [name for name, spec in siege.items() if spec.get("material") == "MI_FX_Billow"]
    # A THIN YELLOW RIM round the white heart is all of it that is not dark red.
    assert [name for name, spec in soulfire.items() if ENEMIES.FIRE in spec["colour"].replace(ENEMIES.DEEP, "").replace(ENEMIES.WHITE, "")] == ["Rim"]
    assert soulfire["Rim"]["wide"][1] < 80 and soulfire["Heart"]["wide"][1] < 50
    assert not [name for name, spec in siege.items() if ENEMIES.DEEP in spec["colour"]]
    # THE LUMP IS 45 CM: its picture reaches 0.8 of its half width on the average.
    assert siege["Lump"]["material"] == "MI_FX_Slag" and ENEMIES.SLAG in siege["Lump"]["colour"] and "falls" in siege["Drops"]
    assert 43.0 <= 0.8 * siege["Lump"]["wide"][1] <= 47.0


def test_siege_bolt_splashes_and_its_splashes_are_dark_within_a_second():
    """The coordinating session, 2026-12-24: 10 to 20 glowing splashes on the floor, in place of a black cloud."""
    strike = ENEMIES.SYSTEMS["NS_SiegeBolt_Strike"]
    assert strike["Spots"]["material"] == "MI_FX_Splash" and strike["Spots"]["floor"]
    assert 10 <= strike["Spots"]["burst"] <= 20 and strike["Spots"]["life"][1] < 1.0
    assert not [name for name, spec in strike.items() if spec["colour"] == ENEMIES.SOOT]


def test_no_smoke_hides_a_person():
    """Soft, half see-through and gone after about half a second; where a shot strikes, below the knee, which is 50 cm high (2026-12-24)."""
    smoke = {(system, name): spec for system, emitters in ENEMIES.SYSTEMS.items() for name, spec in emitters.items()
             if spec.get("material") in ("MI_FX_Billow", "MI_FX_Smoke", "MI_FX_Dust")}
    assert {spec["material"] for spec in smoke.values()} == {"MI_FX_Billow"} and MATTER.INSTANCES["MI_FX_Billow"][2]["Cover"] <= 0.6
    assert {at: spec["life"][1] for at, spec in smoke.items() if spec["life"][1] > 0.8} == {}
    for at in (("NS_Soulfire_Strike", "Smoke"), ("NS_SiegeBolt_Strike", "Dust")):
        assert ENEMIES.LOW in smoke[at]["at"] and 16.0 + smoke[at]["tall"][1] / 2.0 <= 50.0, at


def test_soulfires_light_on_the_floor_is_a_third_of_the_first_films():
    """9, 7 and 14 were the films' of 2026-12-24, in which the floor under it was red like a warning."""
    for system, before in (("NS_Soulfire_Gather", 9.0), ("NS_Soulfire_Flight", 7.0), ("NS_Soulfire_Strike", 14.0)):
        assert float(re.search(r"\* (\d+\.\d+)$", ENEMIES.SYSTEMS[system]["Light"]["colour"])[1]) <= before / 3.0, system


def test_no_shot_wears_a_lamp_and_no_light_reddens_the_floor():
    """The first films, 2026-12-23: a white point in front of Siege Bolt, and a red disc of light under Soulfire like a warning."""
    assert not [name for name, spec in ENEMIES.SYSTEMS["NS_SiegeBolt_Flight"].items() if ENEMIES.WHITE in spec["colour"]]
    for system in ("NS_Soulfire_Flight", "NS_SiegeBolt_Flight", "NS_Mortar_Flight"):
        for name, spec in ENEMIES.SYSTEMS[system].items():
            assert "light" not in spec or (spec["light"] <= 300.0 and float(re.search(r"\* (\d+\.\d+)$", spec["colour"])[1]) <= 8.0), (system, name)


def test_what_burns_in_the_hand_is_gone_a_tenth_of_a_second_after_the_throw():
    hand = ENEMIES.SYSTEMS["NS_Soulfire_Gather"]
    assert hand["Flames"]["life"][1] <= 0.1
    assert max(spec["life"][1] for spec in hand.values() if "burst" in spec) <= 0.56


def test_the_mortar_leaves_nothing_burning():
    """The approved page: a black ball of burning pitch, one pale yellow flash, thick smoke."""
    strike, flight = ENEMIES.SYSTEMS["NS_Mortar_Strike"], ENEMIES.SYSTEMS["NS_Mortar_Flight"]
    dark = (ENEMIES.SOOT, ENEMIES.PITCH, ENEMIES.PITCH_SMOKE)
    assert max(spec["life"][1] for spec in strike.values() if not spec["colour"].startswith(dark)) <= 0.25
    assert not [name for name, spec in strike.items() if spec.get("floor") or "rate" in spec]
    # THICK: many clouds over each other in a ball of smoke, at most 1.2 m high and gone 0.8 seconds after the strike.
    ball = strike["Smoke"]
    assert ball["burst"] >= 25 and ball["after"] + ball["life"][1] <= 0.8 and "rand(80.0)" in ball["at"]
    highest = 16.0 + 24.0 + (20.0 + 25.0) / ball["drag"]
    assert "16.0 + rand(24.0)" in ball["at"] and "20.0 + rand(25.0)" in ball["speed"]
    leaning = math.radians(ball["tilt"])
    half = math.hypot(ball["wide"][1] / 2.0 * math.sin(leaning), ball["tall"][1] / 2.0 * math.cos(leaning)) * 1.05
    assert highest + half <= 120.0
    assert flight["Pitch"]["colour"] == ENEMIES.PITCH and flight["Shadow"]["floor"] and "User.Floor" in flight["Shadow"]["size"]


def test_the_bursting_barrel_harms_nobody_and_is_soon_gone():
    """Two seconds after the burst, by the coordinator's order of 2026-12-23. Nothing lies on the floor, where it would look like a warning."""
    burst = ENEMIES.SYSTEMS["NS_Sentinel_Backfires"]
    assert not [name for name, spec in burst.items() if "rate" in spec or spec.get("floor")]
    assert max(spec.get("after", 0.0) + spec["life"][1] for spec in burst.values()) <= ENEMIES.BACKFIRES_AT + 2.0
    assert ENEMIES.BACKFIRES_AT == 0.55
    assert [name for name, spec in burst.items() if spec["after"] < ENEMIES.BACKFIRES_AT] == ["Coal"]


def test_the_camera_and_the_script_name_the_same_scenes():
    text = (SOURCE / "CataclysmEnemyFilm.cpp").read_text(encoding="utf-8")
    there = re.findall(r'^\t\t\t\{TEXT\("(\w+)"\), ', text, flags=re.MULTILINE)
    assert sorted(there) == sorted([*enemy_film.SCENES, "cost"])


def test_the_sheet_of_the_general_effects_shows_each_while_it_plays():
    text = (SOURCE / "CataclysmEnemyFilm.cpp").read_text(encoding="utf-8")
    begins = {name: float(at) for name, at in re.findall(r"constexpr float (\w+)At = ([\d.]+)f;", text)}
    shown = enemy_film.GENERAL
    assert len(shown) == 12
    for words, name, lasts in (("a blow from the left", "Blow", 0.1), ("a blow of no side", "BlowOfNoSide", 0.35), ("a cast begins", "Cast", 0.44),
                               ("just before it is done", "Cast", 0.44), ("a swing", "Strike", 0.12), ("an area, later", "Area", 0.5), ("a shot", "Shot", 0.4)):
        assert begins[name] < shown[words] < begins[name] + lasts, words
    assert begins["Hurts"] < shown["ground that hurts"] < shown["one second later"] < 7.5


def test_no_editor_builds_more_than_its_memory_allows_and_none_is_left_out(monkeypatch):
    """No memory comes back before an editor ends: one that built all of Death's effects held 29 GB, 2026-12-23."""
    there, builds = set(), []
    unreal, builder = mock.MagicMock(), mock.MagicMock()
    unreal.EditorAssetLibrary.does_asset_exist.side_effect = lambda path: path.rsplit("/", 1)[1] in there
    builder.build.side_effect = lambda: (builds.append(list(builder.SYSTEMS)), there.update(builder.SYSTEMS))
    monkeypatch.setattr(ENEMIES, "unreal", unreal)
    monkeypatch.setattr(ENEMIES, "skills", builder)
    while there != set(ENEMIES.SYSTEMS):
        assert len(builds) < len(ENEMIES.SYSTEMS), builds
        ENEMIES.build()
        assert ("None is left" in unreal.log.call_args.args[0]) == (there == set(ENEMIES.SYSTEMS))
    for names in builds:
        emitters = [len(ENEMIES.SYSTEMS[name]) for name in names]
        assert len(names) == 1 or (len(names) <= 4 and max(emitters) <= 6 and sum(emitters) <= 12), names


def test_no_effect_has_more_emitters_than_one_editor_should_build():
    assert {name: len(emitters) for name, emitters in ENEMIES.SYSTEMS.items() if len(emitters) > 8} == {}


def test_nothing_starts_while_somebody_plays(tmp_path, monkeypatch):
    monkeypatch.setattr(enemy_film, "somebody_plays", lambda: True)
    assert enemy_film.run(ROOT, tmp_path / "film", ("soulfire",), "", (640, 360)) == 3
    assert not (tmp_path / "film").exists()


def test_no_picture_goes_into_the_repository(tmp_path, monkeypatch):
    monkeypatch.setattr(enemy_film, "somebody_plays", lambda: False)
    inside = ROOT / "game" / "Saved" / "a_folder_no_test_may_make"
    assert enemy_film.run(ROOT, inside, ("soulfire",), "", (640, 360)) == 2
    assert not inside.exists()
    (tmp_path / "old.png").write_bytes(b"")
    assert enemy_film.run(ROOT, tmp_path, ("soulfire",), "", (640, 360)) == 2


def test_a_gap_in_the_pictures_is_seen():
    assert enemy_film.missing([Path("0000.png"), Path("0001.png"), Path("0003.png")]) == [2]
    assert enemy_film.missing([]) == []
