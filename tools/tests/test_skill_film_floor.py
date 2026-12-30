"""Which floor `tools/skill_film.py` films on. No game is started."""
from __future__ import annotations

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import skill_film  # noqa: E402


def test_a_film_stands_on_the_games_own_floor(monkeypatch):
    monkeypatch.delenv(skill_film.ON_PALE_STONE, raising=False)
    assert all((ROOT / "game" / "Content" / f"{one}.uasset").is_file() for one in skill_film.STONE), "without the files this shows nothing"
    assert skill_film.stone(ROOT) == ""


def test_the_older_pale_stone_is_laid_when_it_is_asked_for(monkeypatch, tmp_path):
    monkeypatch.setenv(skill_film.ON_PALE_STONE, "1")
    told = skill_film.stone(ROOT)
    assert "-CataclysmSkillFilmFloor=/Game/Film/M_Film_Floor.M_Film_Floor " in told
    assert "-CataclysmSkillFilmWalls=/Game/Film/M_Film_Wall.M_Film_Wall " in told
    assert skill_film.stone(tmp_path) == "", "and never when its files are not there"
