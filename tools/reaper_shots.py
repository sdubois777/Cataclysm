"""Take pictures of the Reaper and of ordinary Wraiths on a dungeon floor, from the game's own camera. Issue #3502.

    python tools/reaper_shots.py <worktree root> <a new or empty folder> [scene+scene]

IT STARTS THE GAME, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build. The game is started
once, without sound, with `-CataclysmReaperShots=<folder>` (`CataclysmReaperShots.cpp` says what is in each scene) and quits by
itself. Only a game this script started is ever ended by it.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public: no picture of a bought pack's creature may go into it.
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
#: What `CataclysmReaperShots.cpp` saves of the scenes `film` and `swing`.
PICTURES_A_SECOND = 30


def play(root: pathlib.Path, folder: pathlib.Path, scenes: str) -> str:
    """Start the game once and wait until it has quit. Answers its log."""
    log = folder / "shots.log"
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ForceRes -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={log}" '
        f'"-UserDir={(folder / "user").as_posix()}/" "-CataclysmReaperShots={folder.as_posix()}"'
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
    log = play(root, folder, words[2] if len(words) == 3 else "")
    for line in log.splitlines():
        if "REAPER SHOTS" in line or "Wraith" in line and "Warning" in line:
            print(line)
    print("\n".join(str(one) for one in sorted(folder.glob("*.png"))))
    for pictures in sorted(one for kind in ("film*", "swing*") for one in folder.glob(kind) if one.is_dir()):
        film = folder / f"{pictures.name}.mp4"
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(PICTURES_A_SECOND), "-i", str(pictures / "%04d.png"),
                        "-an", "-c:v", "libx264", "-preset", "slow", "-crf", "20", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                        str(film)], check=True)
        print(f"{film}: {len(list(pictures.glob('*.png')))} pictures, {film.stat().st_size / 1e6:.1f} MB")
    return 0 if "REAPER SHOTS: done" in log else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
