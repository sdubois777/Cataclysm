"""The film of the Void's four floor looks, `tools/void_dungeons_film.py`, against the game's half. No game is started."""
from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import void_dungeons_film as film  # noqa: E402

GAME = (ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmVoidDungeonsFilm.cpp").read_text(encoding="utf-8").replace("\r\n", "\n")
#: What a picture of each scene is named for, by the scene's name in the game's half.
NAMES = dict(re.findall(r'case EScene::(\w+): return TEXT\("(\w+)"\);', GAME))
LAST = re.search(r'default: return TEXT\("(\w+)"\);', GAME).group(1)


def pictured() -> dict[str, bool]:
    """Each scene by the name its pictures get, and whether a frame of it takes one."""
    step = GAME[GAME.index("\tbool Step(UWorld& World"):GAME.index("\tbool Tick(float)")]
    parts = re.split(r"\n\t\t(?:case EScene::(\w+)|default):\n", step)
    return {NAMES.get(scene, LAST): "Picture();" in code for scene, code in zip(parts[1::2], parts[2::2], strict=True)}


def test_the_two_halves_use_the_same_names(tmp_path):
    command = film.command(ROOT, tmp_path)
    assert 'FParse::Value(FCommandLine::Get(), TEXT("-CataclysmVoidDungeons="), Film.Folder)' in GAME
    assert f'"-CataclysmVoidDungeons={tmp_path.as_posix()}"' in command
    # THE GAME SAVES THIS RUN AS IT SAVES ANY, so it refuses to start without a folder of its own for that.
    assert 'TEXT("-UserDir=")' in GAME and f'"-UserDir={(tmp_path / "user").as_posix()}/"' in command
    assert " /Game/Maps/L_Dungeon -game -RenderOffscreen -windowed -ResX=2560 -ResY=1080 " in command
    assert 'TEXT("void_dungeons_%04d_%s.png")' in GAME and film.PICTURES == "void_dungeons_*.png"
    assert film.scene_of(pathlib.Path("void_dungeons_0012_chasm_past_at_7m.png")) == "chasm_past_at_7m"
    assert 'TEXT("VOID DUNGEONS FILM: done. %s")' in GAME and 'TEXT("VOID DUNGEONS FILM FAILED: %s")' in GAME
    for line in ("VOID DUNGEONS FILM: done. 130 pictures.", "VOID DUNGEONS FILM FAILED: no fog"):
        assert re.fullmatch(film.SAID, line)


def test_every_scene_of_a_look_takes_pictures_and_none_while_its_shaders_are_made():
    scenes = pictured()
    assert len(scenes) == len(NAMES) + 1 == 20
    for scene, takes in scenes.items():
        assert takes == (scene.split("_")[0] in film.LOOKS and not scene.endswith("_settles")), scene
    # WHAT THE COORDINATING SESSION ASKED TO SEE, 2026-12-30.
    for asked in ("chasm_standing_at_10m", "chasm_past_at_7m", "chasm_past_at_5m", "chasm_leapt_out", "dark_standing", "dark_walking", "dark_fighting",
                  "seal_untouched", "seal_held", "seal_shut", "light_stood_in"):
        assert scenes[asked], asked
    for look in film.LOOKS:
        assert f"{look}_settles" in scenes, look


def test_it_is_done_only_with_a_picture_of_each_look_and_the_games_last_word(tmp_path):
    seen = ("chasm_standing_at_10m", "dark_standing", "seal_shut", "light_stood_in")
    for index, scene in enumerate(seen):
        (tmp_path / f"void_dungeons_{index:04d}_{scene}.png").write_bytes(b"")
    log = tmp_path / "film.log"
    log.write_text("LogCataclysm: Display: VOID DUNGEONS FILM: seal_shut from picture 2 on.\n"
                   "LogCataclysm: Display: VOID DUNGEONS FILM: done. 4 pictures.\n", encoding="utf-8")
    code, lines = film.report(tmp_path)
    assert code == 0 and lines[0] == "VOID DUNGEONS FILM: seal_shut from picture 2 on." and lines[1] == "VOID DUNGEONS FILM: done. 4 pictures."
    assert lines[-1].startswith("4 pictures in ") and "1 of seal_shut" in lines[-1]

    log.write_text("LogCataclysm: Error: VOID DUNGEONS FILM FAILED: the seal did not shut\n", encoding="utf-8")
    assert film.report(tmp_path)[0] == 1

    log.write_text("LogCataclysm: Display: VOID DUNGEONS FILM: done. 3 pictures.\n", encoding="utf-8")
    (tmp_path / "void_dungeons_0002_seal_shut.png").unlink()
    code, lines = film.report(tmp_path)
    assert code == 1 and "NO PICTURE OF: seal." in lines

    log.unlink()
    code, lines = film.report(tmp_path)
    assert code == 1 and lines[-1] == "THE GAME SAID NOTHING."


def test_the_game_is_ended_after_four_minutes():
    """The coordinating session, 2026-12-30: "At most four minutes of machine time in all"."""
    assert film.MOST_SECONDS == 240.0
