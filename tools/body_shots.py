"""Take pictures of War's machines, the iron jaw, the lantern staff and Death's servants on a dungeon floor, from the game's own camera.

    python tools/body_shots.py <worktree root> <a new or empty folder> [scene+scene]

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build. The game is started
once, without a window and without sound, with `-CataclysmBodyShots=<folder>` (`CataclysmBodyShots.cpp` says what is in each
scene) and quits by itself. Only a game this script started is ever ended by it.

IT TAKES NOTHING WHILE SOMEBODY PLAYS: it looks for a minute whether `Cataclysm.exe` runs, and gives up the moment it does. It
does not wait for the game to be closed, because Unreal is held meanwhile.

CATACLYSM_SHOTS_SIZE=2560x1080 takes them at another size than 1920 x 1080.

CATACLYSM_NO_GENERAL_EFFECTS=1 leaves out the general hit, shot, swing, cast and zone effects, for a checkout that lacks the files they are made of.

A RUN OF NOTHING BUT COSTS (`cost_imps+cost_mages`) IS MEASURED AS A PACKAGED GAME PLAYS: see `measures_like_a_package`.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: the floor in the pictures may wear a bought pack.
"""
from __future__ import annotations

import os
import pathlib
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository

MAP = "/Game/Maps/L_Dungeon"
#: The films' own stone. It is there only while somebody has made it for a run (`generate_film_stone.py`).
STONE = "-CataclysmBodyShotsFloor=/Game/Film/M_Film_Floor.M_Film_Floor -CataclysmBodyShotsWalls=/Game/Film/M_Film_Wall.M_Film_Wall"
WIDTH, HEIGHT = (int(one) for one in os.environ.get("CATACLYSM_SHOTS_SIZE", "1920x1080").split("x"))
MOST_SECONDS = 2700.0
#: What `CataclysmBodyShots.cpp` saves of a scene that is filmed, in a folder of the scene's name.
PICTURES_A_SECOND = 30
QUIET_SECONDS = 60.0


def somebody_plays() -> bool:
    listed = subprocess.run(["tasklist", "/fi", "imagename eq Cataclysm.exe", "/fo", "csv", "/nh"], capture_output=True, text=True)
    return "cataclysm.exe" in listed.stdout.lower()


def nobody_plays_for_a_minute(plays=somebody_plays, now=time.monotonic, sleep=time.sleep) -> bool:
    began = now()
    while now() - began < QUIET_SECONDS:
        if plays():
            return False
        sleep(5)
    return True


def measures_like_a_package(scenes: str) -> bool:
    """Whether the bodies play their packed clips in this run, as in a packaged game.

    They do in a run of nothing but costs. In pictures they must not: a weapon would leave its place in the hand
    (`CataclysmCreatureAnimInstance.cpp`), and the editor's unpacked clips, which keep it there, cost many times as much.
    """
    return bool(scenes) and all(scene.startswith("cost_") for scene in scenes.split("+"))


def play(root: pathlib.Path, folder: pathlib.Path, scenes: str) -> str:
    """Start the game once and wait until it has quit. Answers its log."""
    log = folder / "shots.log"
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={log}" '
        f'"-UserDir={(folder / "user").as_posix()}/" "-CataclysmBodyShots={folder.as_posix()}" {STONE}'
        + (f" -Scenes={scenes}" if scenes else "") + (" -CataclysmMeasureLikeAPackage" if measures_like_a_package(scenes) else "")
        + (" -NoGeneralEffects" if os.environ.get("CATACLYSM_NO_GENERAL_EFFECTS") else ""))
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def main(words: list[str]) -> int:
    if len(words) not in (2, 3):
        print(__doc__)
        return 2
    root, folder = (pathlib.Path(word).resolve() for word in words[:2])
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    scenes = words[2] if len(words) == 3 else ""
    if (not scenes or "cost_" in scenes) and not measures_like_a_package(scenes):
        print("COSTS BESIDE PICTURES ARE TOO HIGH: the bodies play the editor's unpacked clips. Measure them in a run of their own.")
    if not nobody_plays_for_a_minute():
        print("Somebody plays the game: no pictures were taken. Start this again when it has been closed.")
        return 3
    lines = [line for line in play(root, folder, scenes).splitlines() if "BODY SHOTS" in line]
    print("\n".join(lines))
    print("\n".join(str(one) for one in sorted(folder.glob("*.png"))))
    for scene in sorted({one.parent for one in folder.glob("*/0000.png")}):
        film = folder / f"{scene.name}.mp4"
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(scene / "%04d.png"),
                        "-an", "-c:v", "libx264", "-preset", "slow", "-crf", "20", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                        str(film)], check=True)
        print(f"{film}: {len(list(scene.glob('*.png')))} pictures, {film.stat().st_size / 1e6:.1f} MB")
    # A MINION WITHOUT ITS BODY IS AN ERROR IN THE LOG, and the picture is not the one that was asked for.
    return 0 if any("BODY SHOTS: done" in line for line in lines) and not any("Error:" in line for line in lines) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
