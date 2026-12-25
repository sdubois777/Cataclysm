"""Show every thing a rule places on a floor, in every state it has, out of the game itself, or measure what thirty of them cost.

    python tools/placed_thing_shots.py run <worktree root> <a new or empty folder>
    python tools/placed_thing_shots.py rules <worktree root> <a new or empty folder>       # the altar, the gates and the seal at the stairs, and two bearers
    python tools/placed_thing_shots.py blood <worktree root> <a new or empty folder>       # of the rules only the blood from four sides, and one bearer
    python tools/placed_thing_shots.py stairs <worktree root> <a new or empty folder>      # the stairs open, shut and opening; `side` is from 12 m
    python tools/placed_thing_shots.py tentacles <worktree root> <a new or empty folder>   # the arms of Grasping Tentacles in all they do
    python tools/placed_thing_shots.py cost <worktree root> <a new or empty folder>
    python tools/placed_thing_shots.py read <a folder a run filled>        # the sheets again, without the game

IT STARTS THE GAME, without a window and without sound, so run it only while holding the Unreal lock (`tools/unreal_lock.py`), after a build and
after `tools/models/object_import.py`. The game quits by itself. Run `cost` while nothing else works on this machine.

`--only SupplyWagon` after `run` shows only the things whose name begins so, `--only BonePyre+Portal` two of them.

WHAT COMES OUT: `<thing>_<state>_<sun or shade>_<game or near>.png`, from the game's own camera 8 m away and from 3 m, and in `<folder>/sheets`
one sheet for each thing. Of the rules: `_stairs_` at the stairs of a real floor, and `_run_` for a creature that carries a quarter, also from its `side`. `CataclysmPlacedThingShots.cpp` says what is shown when.

THE FOLDER MUST BE OUTSIDE THE REPOSITORY, which is public.
"""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
import time

from effect_shots import EDITOR, outside_the_repository
from model_look_shots import MAP, wait_until_nobody_plays
from PIL import Image, ImageDraw

WIDTH, HEIGHT = 2560, 1080
MOST_SECONDS = 2400.0
SAYS = re.compile(r"(?:Display|Error|Warning): ((?:PLACED THING (?:SHOTS|COST)).*)")


#: What each kind of run adds to the command line, and the order of the lights and the eyes in the sheets.
FLAGS = {"run": "", "rules": " -CataclysmPlacedRules", "blood": " -CataclysmPlacedRules -CataclysmPlacedBlood",
         "stairs": " -CataclysmPlacedRules -CataclysmPlacedStairs", "tentacles": " -CataclysmPlacedRules -CataclysmPlacedTentacles", "cost": " -CataclysmPlacedCost"}
LIGHTS, EYES = ("sun", "shade", "stairs", "run"), ("game", "near", "side")


def play(root: pathlib.Path, folder: pathlib.Path, what: str, only: str = "") -> str:
    log = folder / "things.log"
    wait_until_nobody_plays()
    game = subprocess.Popen(
        f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ResX={WIDTH} -ResY={HEIGHT} '
        f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={log}" "-UserDir={(folder / "user").as_posix()}/" '
        f'"-CataclysmPlacedThings={folder.as_posix()}" "-CataclysmPlacesFile={(root / "tools/models/object_places.json").as_posix()}"'
        + FLAGS[what] + (f" -CataclysmPlacedOnly={only}" if only else ""))
    give_up = time.monotonic() + MOST_SECONDS
    while game.poll() is None and time.monotonic() < give_up:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {MOST_SECONDS:.0f} seconds and was ended.")
    return log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""


def things(folder: pathlib.Path) -> dict[str, dict[str, list[pathlib.Path]]]:
    """Each thing's pictures by its state, those of the sun first and in each those of the game's camera first."""
    found: dict[str, dict[str, list[pathlib.Path]]] = {}
    for file in folder.glob("*.png"):
        if there := re.fullmatch(rf"([A-Za-z]+)_(\d_\w+?)_({'|'.join(LIGHTS)})_({'|'.join(EYES)})(?:_(\d))?", file.stem):
            name, state, light, eye, number = there.groups()
            found.setdefault(name, {}).setdefault(state, []).append((LIGHTS.index(light), EYES.index(eye), number or "", file))
    return {name: {state: [one[-1] for one in sorted(files)] for state, files in sorted(states.items())} for name, states in sorted(found.items())}


def sheets(folder: pathlib.Path) -> int:
    size, made = (WIDTH // 2, HEIGHT // 2), 0
    (folder / "sheets").mkdir(exist_ok=True)
    for name, states in things(folder).items():
        for light in LIGHTS:
            rows = [files for files in ([one for one in all_ if f"_{light}_" in one.stem] for all_ in states.values()) if files]
            if not rows:
                continue
            files = [one for row in rows for one in row]
            whole = Image.new("RGB", (size[0] * 2, size[1] * -(-len(files) // 2)))
            for at, file in enumerate(files):
                one = Image.open(file).convert("RGB").resize(size, Image.Resampling.LANCZOS)
                ImageDraw.Draw(one).text((12, 10), file.stem, fill="white", stroke_width=2, stroke_fill="black")
                whole.paste(one, (at % 2 * size[0], at // 2 * size[1]))
            whole.save(folder / "sheets" / f"{name}_{light}.jpg", quality=90)
            made += 1
    return made


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    what = parser.add_subparsers(dest="what", required=True)
    for word in FLAGS:
        one = what.add_parser(word)
        one.add_argument("root", type=pathlib.Path)
        one.add_argument("folder", type=pathlib.Path)
        one.add_argument("--only", default="", help="only the things whose name begins so; for `run`")
    what.add_parser("read").add_argument("folder", type=pathlib.Path)
    asked = parser.parse_args(argv)
    folder = asked.folder.resolve()
    if asked.what == "read":
        return 0 if sheets(folder) else 1
    if not outside_the_repository(folder):
        print(f"{folder} is inside the repository, which is public. Choose a folder outside it.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.iterdir()):
        print(f"{folder} is not empty; a run needs a folder of its own")
        return 2
    log = play(asked.root.resolve(), folder, asked.what, asked.only)
    print("\n".join(SAYS.findall(log)))
    if asked.what != "cost":
        print(f"{sheets(folder)} sheets in {folder / 'sheets'}")
    return 0 if "PLACED THING SHOTS: done" in log else 1


if __name__ == "__main__":
    sys.exit(main())
