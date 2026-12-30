"""Film two of Death's dungeon modifiers out of the game itself: a section of the floor that falls into a pit of bones, and the fog low over the floor.

    python tools/death_grounds_film.py <worktree root> <a new or empty folder>

It needs a build, and the pictures of `tools/generate_death_modifier_grounds.py`. The folder gets the single pictures, at the owner's size, and the game's log;
the last line says whether the section fell in and both looks were there. `CataclysmDeathGroundsFilm.cpp` is the game's half.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import time

from effect_shots import EDITOR, outside_the_repository
from model_look_shots import MAP, wait_until_nobody_plays

MOST_SECONDS = 1500.0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    log = folder / "film.log"
    wait_until_nobody_plays()
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ResX=2560 -ResY=1080 '
        f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={log}" "-UserDir={(folder / "user").as_posix()}/" '
        f'"-CataclysmDeathGrounds={folder.as_posix()}"')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    said = re.findall(r"DEATH GROUNDS FILM.*", log.read_text(encoding="utf-8", errors="replace")) if log.is_file() else []
    pictures = len(list(folder.glob("death_grounds_*.png")))
    print(f"{pictures} pictures in {folder}. {said[-1] if said else 'THE GAME SAID NOTHING.'}")
    return 0 if pictures and said and "done." in said[-1] else 1


if __name__ == "__main__":
    raise SystemExit(main())
