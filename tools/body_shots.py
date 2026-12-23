"""Take pictures of War's machines, the iron jaw and the lantern staff on a dungeon floor, from the game's own camera.

    python tools/body_shots.py <worktree root> <a new or empty folder> [scene+scene]

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build. The game is started
once, without a window and without sound, with `-CataclysmBodyShots=<folder>` (`CataclysmBodyShots.cpp` says what is in each
scene) and quits by itself. Only a game this script started is ever ended by it.

IT WAITS WHILE SOMEBODY PLAYS: it starts nothing until `Cataclysm.exe` has not run for a minute. After a quarter of an hour of
play it gives up and says so, because it holds Unreal while it waits.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: the floor in the pictures may wear a bought pack.
"""
from __future__ import annotations

import pathlib
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository

MAP = "/Game/Maps/L_Dungeon"
WIDTH, HEIGHT = 1920, 1080
MOST_SECONDS = 2700.0
#: What `CataclysmBodyShots.cpp` saves of the scene `film`.
PICTURES_A_SECOND = 30
QUIET_SECONDS = 60.0
MOST_SECONDS_OF_WAITING = 900.0


def somebody_plays() -> bool:
    listed = subprocess.run(["tasklist", "/fi", "imagename eq Cataclysm.exe", "/fo", "csv", "/nh"], capture_output=True, text=True)
    return "cataclysm.exe" in listed.stdout.lower()


def wait_until_nobody_plays(plays=somebody_plays, now=time.monotonic, sleep=time.sleep) -> bool:
    """True once `plays` has said no for a whole minute, and False when that took too long."""
    began = quiet_since = now()
    while now() - quiet_since < QUIET_SECONDS:
        if plays():
            quiet_since = now()
            if quiet_since - began > MOST_SECONDS_OF_WAITING:
                return False
        sleep(5)
    return True


def play(root: pathlib.Path, folder: pathlib.Path, scenes: str) -> str:
    """Start the game once and wait until it has quit. Answers its log."""
    log = folder / "shots.log"
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={log}" '
        f'"-UserDir={(folder / "user").as_posix()}/" "-CataclysmBodyShots={folder.as_posix()}"'
        + (f" -Scenes={scenes}" if scenes else ""))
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
    if not wait_until_nobody_plays():
        print("Somebody plays the game: no pictures were taken. Start this again when it has been closed.")
        return 3
    lines = [line for line in play(root, folder, words[2] if len(words) == 3 else "").splitlines() if "BODY SHOTS" in line]
    print("\n".join(lines))
    print("\n".join(str(one) for one in sorted(folder.glob("*.png"))))
    pictures = sorted((folder / "film").glob("*.png"))
    if pictures:
        film = folder / "film.mp4"
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(folder / "film" / "%04d.png"),
                        "-an", "-c:v", "libx264", "-preset", "slow", "-crf", "20", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                        str(film)], check=True)
        print(f"{film}: {len(pictures)} pictures, {film.stat().st_size / 1e6:.1f} MB")
    # A MINION WITHOUT ITS BODY IS AN ERROR IN THE LOG, and the picture is not the one that was asked for.
    return 0 if any("BODY SHOTS: done" in line for line in lines) and not any("Error:" in line for line in lines) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
