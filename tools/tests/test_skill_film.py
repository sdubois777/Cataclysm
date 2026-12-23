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


def seconds_of_each_take(text):
    """The game's scenes that stand outside every weapon's own branch, and how long each lasts: the Dagger's, and some for any weapon."""
    return {take: float(s) for take, s in re.findall(r'^\t\tAdd\(\{TEXT\("(\w+)"\), ([\d.]+)f,', text, re.M)}


def test_the_game_has_each_film_the_script_joins_in_its_order():
    """THE GAME HAS MORE than this script joins: what enchantments do to a skill, and what a trap and a gadget cast."""
    text = COMMAND.read_text(encoding="utf-8")
    joined = [*skill_film.TAKES, skill_film.WALKING]
    assert [take for take in seconds_of_each_take(text) if take in joined] == joined
    modes = re.search(r"ModeNames\[\] = \{([^}]*)\}", text)
    named = (*skill_film.MODES, *(mode for mode in skill_film.SHOWN if mode not in skill_film.MODES))
    assert modes and tuple(re.findall(r'"(\w+)"', modes[1])) == named
    second = re.search(r"FramesPerSecond = (\d+);", text)
    picture = re.search(r"FramesPerPicture = (\d+);", text)
    assert second and picture and int(second[1]) / int(picture[1]) == skill_film.PICTURES_A_SECOND
    close = re.search(r"NearFramesPerSecond = (\d+);", text)
    assert close and int(close[1]) == skill_film.NEAR_PICTURES_A_SECOND == 3 * skill_film.PICTURES_A_SECOND


def test_the_near_half_shows_seconds_its_take_has_and_the_whole_film_stays_under_a_minute():
    text = COMMAND.read_text(encoding="utf-8")
    lasts = {take: s for take, s in seconds_of_each_take(text).items() if take in skill_film.NEAR}
    assert list(skill_film.NEAR) == list(lasts) == [*skill_film.TAKES, skill_film.WALKING]
    assert all(0 <= start < end <= lasts[take] for take, parts in skill_film.NEAR.items() for start, end in parts)
    slow = sum(end - start for parts in skill_film.NEAR.values() for start, end in parts) * 3
    assert sum(lasts.values()) + slow < 60


def test_the_near_half_takes_the_pictures_round_the_blows():
    there = [pathlib.Path(f"{n:04d}.png") for n in range(300)]
    chosen = [int(one.stem) for one in skill_film.near(there, "echo")]
    assert (chosen[0], chosen[-1]) == (23, 225)
    assert 100 not in chosen
    assert len(chosen) == len(set(chosen))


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


def test_the_warning_is_shown_at_its_moment_and_a_missing_picture_is_named(tmp_path, capsys):
    text = COMMAND.read_text(encoding="utf-8")
    seconds = dict(re.findall(r'^\t\tAdd\(\{TEXT\("(\w+)"\), ([\d.]+)f,', text, re.M))
    assert list(skill_film.WARNED_AT) == list(skill_film.TAKES)
    assert all(0.3 < at < float(seconds[take]) for take, at in skill_film.WARNED_AT.items())
    assert not skill_film.warnings(tmp_path)
    assert "emberpierce: no picture with a warning at 0.8 s" in capsys.readouterr().out


@pytest.mark.skipif(shutil.which("ffmpeg") is None, reason="ffmpeg is not installed here")
def test_a_whole_set_of_pictures_becomes_two_films_a_skill_and_the_warnings_sheet(tmp_path, monkeypatch):
    monkeypatch.setattr(skill_film, "WARNED_AT", dict.fromkeys(skill_film.TAKES, 0.1))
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
