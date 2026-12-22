"""`tools/skill_film.py`: what it refuses, and the films it joins from pictures. No game is started."""
from __future__ import annotations

import pathlib
import re
import shutil
import sys

import pytest
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import skill_film  # noqa: E402

COMMAND = ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem" / "CataclysmSkillFilm.cpp"


def test_the_script_and_the_game_name_the_same_films():
    text = COMMAND.read_text(encoding="utf-8")
    assert re.findall(r'^\t\tAdd\(\{TEXT\("(\w+)"\), [\d.]+f,', text, re.M) == list(skill_film.TAKES)
    modes = re.search(r"ModeNames\[\] = \{([^}]*)\}", text)
    assert modes and tuple(re.findall(r'"(\w+)"', modes[1])) == skill_film.MODES
    second = re.search(r"FramesPerSecond = (\d+);", text)
    picture = re.search(r"FramesPerPicture = (\d+);", text)
    assert second and picture and int(second[1]) / int(picture[1]) == skill_film.PICTURES_A_SECOND


def test_films_may_not_go_into_the_repository():
    inside = ROOT / "game" / "Saved" / "a_folder_no_test_may_make"
    assert skill_film.run(ROOT, inside) == 2
    assert not inside.exists()


def test_a_run_without_the_older_packs_is_refused(tmp_path, capsys):
    assert skill_film.run(tmp_path / "a_worktree", tmp_path / "out") == 2
    assert "Knife_light" in capsys.readouterr().out
    assert not (tmp_path / "out").exists()


def test_a_missing_picture_is_named_and_makes_no_film(tmp_path, capsys):
    for mode in ("before", "after"):
        (tmp_path / mode / "echo").mkdir(parents=True)
        for n in (0, 1, 3):
            Image.new("RGB", (32, 18)).save(tmp_path / mode / "echo" / f"{n:04d}.png")
    assert skill_film.missing(skill_film.pictures(tmp_path, "before", "echo")) == [2]
    assert not skill_film.film(tmp_path, "echo")
    assert "2 missing" in capsys.readouterr().out


def test_before_is_on_the_left_and_after_on_the_right():
    whole = skill_film.beside(Image.new("RGB", (1280, 720), (200, 0, 0)), Image.new("RGB", (1280, 720), (0, 0, 200)), "Echo")
    assert whole.size == (1920, 540)
    assert whole.getpixel((400, 400)) == (200, 0, 0)
    assert whole.getpixel((1500, 400)) == (0, 0, 200)


def test_the_warning_is_shown_where_the_effect_is_brightest(tmp_path):
    files = []
    for n, bright in enumerate((40, 250, 90)):
        files.append(tmp_path / f"{n:04d}.png")
        Image.new("RGB", (64, 36), (bright, 30, 10)).save(files[-1])
    assert skill_film.brightest(files) == files[1]


@pytest.mark.skipif(shutil.which("ffmpeg") is None, reason="ffmpeg is not installed here")
def test_a_whole_set_of_pictures_becomes_two_films_a_skill_and_the_warnings_sheet(tmp_path):
    for mode in skill_film.MODES:
        for take in skill_film.TAKES:
            (tmp_path / mode / take).mkdir(parents=True)
            for n in range(6):
                Image.new("RGB", (64, 36), (n * 40, 30, 10)).save(tmp_path / mode / take / f"{n:04d}.png")
    assert skill_film.join(tmp_path) == 0
    films = tmp_path / "films"
    assert {one.suffix for one in films.iterdir()} == {".mp4", ".gif", ".png"}
    assert len(list(films.glob("*.mp4"))) == len(list(films.glob("*.gif"))) == 5
    assert all(0 < one.stat().st_size < skill_film.MOST_BYTES for one in films.iterdir())
