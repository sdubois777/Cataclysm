"""`tools/generate_film_stone.py`: the films' own stone. No editor is started."""
from __future__ import annotations

import pathlib
import sys
from unittest import mock

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]


@pytest.fixture
def stones(monkeypatch):
    monkeypatch.syspath_prepend(str(ROOT / "tools"))
    before = set(sys.modules)
    with mock.patch.dict(sys.modules, {"unreal": mock.MagicMock()}):
        import generate_film_stone
        monkeypatch.setattr(generate_film_stone.fx, "stop", mock.Mock(side_effect=SystemExit))
        yield generate_film_stone
    for name in set(sys.modules) - before:
        del sys.modules[name]


def test_the_film_lays_what_the_script_makes(stones, monkeypatch, tmp_path):
    import skill_film

    monkeypatch.setenv(skill_film.ON_PALE_STONE, "1")
    assert skill_film.stone(tmp_path) == ""
    for name in stones.STONES:
        made = tmp_path / "game" / "Content" / stones.HERE.removeprefix("/Game/") / f"M_Film_{name}.uasset"
        made.parent.mkdir(parents=True, exist_ok=True)
        made.write_bytes(b"")
    assert skill_film.stone(tmp_path).split() == ["-CataclysmSkillFilmFloor=/Game/Film/M_Film_Floor.M_Film_Floor",
                                                  "-CataclysmSkillFilmWalls=/Game/Film/M_Film_Wall.M_Film_Wall"]


def test_a_missing_picture_is_named_before_anything_is_removed(stones, monkeypatch, tmp_path):
    for kind in stones.KINDS:
        (tmp_path / f"stone_floor_{kind}.png").write_bytes(b"")
    removed = mock.Mock()
    monkeypatch.setattr(stones, "replace", removed)
    with pytest.raises(SystemExit):
        stones.pictures(tmp_path)
    assert "stone_wall_normal.png" in stones.fx.stop.call_args[0][0] and "stone_floor" not in stones.fx.stop.call_args[0][0]
    assert not removed.called


def test_the_packaged_game_does_not_take_the_stone_in(stones):
    cooked = (ROOT / "game" / "Config" / "DefaultGame.ini").read_text(encoding="utf-8")
    assert f'(Path="{stones.HERE}' not in cooked
