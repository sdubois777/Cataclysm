"""The script that builds the enemies' effects, and the camera that films them. Neither the editor nor the game is started.

What the effects look like is judged in the camera's pictures (`tools/enemy_film.py`).
"""
import importlib.util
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
SKILLS = tables("generate_skill_effects")
ENEMIES = tables("generate_enemy_effects", generate_skill_effects=SKILLS)
EMITTERS = [pytest.param(spec, id=f"{system} {name}") for system, emitters in ENEMIES.SYSTEMS.items() for name, spec in emitters.items()]


@pytest.mark.parametrize("spec", EMITTERS)
def test_an_emitter_is_one_the_builder_can_make(spec):
    assert spec.get("material") in MATERIALS.INSTANCES if "light" not in spec else "material" not in spec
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
    assert soulfire["Smoke"]["colour"] == ENEMIES.SOOT and soulfire["Smoke"]["life"][1] > 1.5 * siege["Haze"]["life"][1]
    assert not [name for name, spec in soulfire.items() if ENEMIES.FIRE in spec["colour"].replace(ENEMIES.DEEP, "").replace(ENEMIES.WHITE, "")]
    assert not [name for name, spec in siege.items() if ENEMIES.DEEP in spec["colour"]]
    assert siege["Lump"]["material"] == "MI_FX_Chunk" and "falls" in siege["Drops"]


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
