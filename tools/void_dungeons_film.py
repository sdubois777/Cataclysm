"""Film the Void's four floor looks out of the game itself: a chasm and its pull, the dark floor's fog, a seal, and a cleansing light.

    python tools/void_dungeons_film.py <worktree root> <a new or empty folder>

It needs a build, and the looks of `tools/generate_void_dungeons.py`. The folder gets the single pictures, at the owner's size and each named
for its scene, and the game's log; every line the film said is printed, and the last says what was seen. `CataclysmVoidDungeonsFilm.cpp` is
the game's half and says what is staged.

THE GAME IS ENDED AFTER FOUR MINUTES, which is what the machine has for this film; `--most-seconds` gives it more. The minute this script
first waits, until nobody plays, is not part of them.
"""
from __future__ import annotations

import argparse
import collections
import pathlib
import re
import subprocess
import time

from effect_shots import EDITOR, outside_the_repository
from model_look_shots import MAP, wait_until_nobody_plays

MOST_SECONDS = 240.0
#: What the game's half names the pictures and begins its lines with.
PICTURES = "void_dungeons_*.png"
SAID = r"VOID DUNGEONS FILM.*"
#: The four the film is for, by the first word of a picture's scene, in the order they are filmed.
LOOKS = ("chasm", "dark", "seal", "light")


def scene_of(picture: pathlib.Path) -> str:
    """`void_dungeons_0012_chasm_past_at_7m.png` is of the scene `chasm_past_at_7m`."""
    return picture.stem.split("_", 3)[-1]


def command(root: pathlib.Path, folder: pathlib.Path) -> str:
    """ONE STRING, as the other films start the game: the engine reads the quotes itself."""
    return (f'"{EDITOR}" "{root / "game" / "Cataclysm.uproject"}" {MAP} -game -RenderOffscreen -windowed -ResX=2560 -ResY=1080 '
            f'-unattended -nosplash -nosound -FixedSeed -LiveCoding=false "-abslog={folder / "film.log"}" '
            f'"-UserDir={(folder / "user").as_posix()}/" "-CataclysmVoidDungeons={folder.as_posix()}"')


def report(folder: pathlib.Path) -> tuple[int, list[str]]:
    """The exit code and the lines to print: 0 only with a picture of each of the four looks and a last line that says done."""
    log = folder / "film.log"
    said = re.findall(SAID, log.read_text(encoding="utf-8", errors="replace")) if log.is_file() else []
    scenes = collections.Counter(scene_of(picture) for picture in sorted(folder.glob(PICTURES)))
    lines = [line.rstrip() for line in said]
    lines.append(f"{sum(scenes.values())} pictures in {folder}: " + (", ".join(f"{count} of {scene}" for scene, count in scenes.items()) or "none") + ".")
    missing = [look for look in LOOKS if not any(scene.split("_")[0] == look for scene in scenes)]
    if missing:
        lines.append("NO PICTURE OF: " + ", ".join(missing) + ".")
    if not said:
        lines.append("THE GAME SAID NOTHING.")
    return (0 if not missing and said and "done." in said[-1] else 1), lines


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--most-seconds", type=float, default=MOST_SECONDS)
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    if any(folder.glob(PICTURES)) or (folder / "film.log").exists():
        parser.error("the folder holds an earlier film; name a new or empty one")
    wait_until_nobody_plays()
    began = time.monotonic()
    game = subprocess.Popen(command(root, folder))
    while game.poll() is None and time.monotonic() - began < asked.most_seconds:
        time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait(60)
        print(f"The game was still running after {asked.most_seconds:.0f} seconds and was ended.")
    code, lines = report(folder)
    print("\n".join(lines))
    print(f"{time.monotonic() - began:.0f} seconds of the machine.")
    return code


if __name__ == "__main__":
    raise SystemExit(main())
