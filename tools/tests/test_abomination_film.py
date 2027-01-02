"""The film of Death's boss, `tools/abomination_film.py`, against the game's half. No game is started."""
from __future__ import annotations

import pathlib
import re
import sys

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import abomination_film as film  # noqa: E402

GAME = (ROOT / "game" / "Source" / "Cataclysm" / "Character" / "CataclysmAbominationFilm.cpp").read_text(encoding="utf-8").replace("\r\n", "\n")


def test_the_two_halves_use_the_same_names(tmp_path):
    command = film.command(ROOT, tmp_path, "lair")
    for flag in ("-CataclysmAbominationFilm=", "-CataclysmAbominationFilmOf=", "-UserDir="):
        assert f'TEXT("{flag}")' in GAME and flag in command, flag
    assert " /Game/Maps/L_Dungeon -game -RenderOffscreen " in command
    assert 'TEXT("ABOMINATION FILM: done. %s")' in GAME and 'TEXT("ABOMINATION FILM FAILED: %s")' in GAME
    assert f"FramesPerSecond = {2 * film.PICTURES_A_SECOND};" in GAME and "FramesAPicture = 2;" in GAME


def test_each_scene_the_game_films_is_joined():
    table = GAME[GAME.index("TArray<FScene> ScenesOf("):GAME.index("bool Enter(")]
    parts = re.split(r'if \(Of == TEXT\("(\w+)"\)\)', table)
    told = {of: tuple(re.findall(r'\{TEXT\("(\w+)"\), [\d.]+f', code)) for of, code in zip(parts[1::2], parts[2::2], strict=True)}
    assert told == film.SCENES


def test_a_sheet_shows_eight_moments_round_the_blow_the_log_names(tmp_path):
    log = ("LogCataclysm: Display: ABOMINATION FILM: SCENE sweep\nLogCataclysm: Display: ABOMINATION FILM: BLOW sweep 20\n"
           "LogCataclysm: Display: ABOMINATION FILM: BLOW sweep 90\nLogCataclysm: Display: ABOMINATION FILM: BLOW fall 7\n")
    assert film.blows(log) == {"sweep": [20, 90], "fall": [7]}
    there = []
    for n in range(40):
        there.append(tmp_path / f"{n:04d}.png")
        Image.new("RGB", (16, 9), (6 * n, 0, 0)).save(there[-1])
    shown = film.sheet(there, "sweep", 20)
    assert shown.size == (2560, 720)
    reds = [shown.getpixel(((n % 4) * 640 + 320, (n // 4) * 360 + 200))[0] // 6 for n in range(8)]
    # 0.05 s is a picture and a half; what lies past the last picture is the last.
    assert reds == [8, 17, 22, 24, 29, 35, 39, 39]
