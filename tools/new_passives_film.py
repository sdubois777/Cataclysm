"""Take pictures of the owner's new passives of 2027-01-01 out of the game itself: the stairs and the marked prey on the map, Double Time's line, Clean Sweep's
marks and its item, an enemy that gets up again, a floor that ends with a boss, and The High Roller's line.

    python tools/new_passives_film.py <worktree root> <a new or empty folder> [--place village|field]

It needs a build. The folder gets the single pictures, at the owner's size, and the game's log; the last line names what was missing.
`CataclysmNewPassivesFilm.cpp` is the game's half.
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
    parser.add_argument("--place", choices=["village", "field"], default="village", help="Death's village, which is dark, or War's battlefield, which is light")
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
        f'-CataclysmNewPassivesPlace={asked.place} "-CataclysmNewPassives={folder.as_posix()}"')
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    said = re.findall(r"NEW PASSIVES FILM.*", log.read_text(encoding="utf-8", errors="replace")) if log.is_file() else []
    pictures = len(list(folder.glob("*.png")))
    print(f"{pictures} pictures in {folder}. {said[-1] if said else 'THE GAME SAID NOTHING.'}")
    return 0 if pictures and said and "done." in said[-1] else 1


if __name__ == "__main__":
    raise SystemExit(main())
