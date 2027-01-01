"""Whole floors of War's battlefield in the game: their pictures, a walk with two fights, and what they cost.

    python tools/war_field_floor.py <worktree root> <a new or empty folder> [--approved <picture>] [--only pictures|cost]

It needs a build and what `tools/generate_war_field.py` makes. `CataclysmFieldFloorFilm.cpp` is the game's half. This script starts it twice, once for the
pictures with the walk and once for the cost, and then

- lays every place of the two floors on one sheet each, `seed1.png` and `seed2.png`, and the approved picture beside the places nearest to it, `beside.png`;
- joins the walk into `walk.mp4` and lays 24 moments of it side by side, `moments.png`: by them the floor is judged, and not by single pictures;
- says how light and how brown the ground of each place is, and prints every line the game said.

Exit code 0: every game ended by itself, every picture is there, all states were measured and no material failed.
"""
from __future__ import annotations

import argparse
import pathlib
import re

from effect_shots import outside_the_repository
from village_film import VILLAGE_MAP, join_the_walk, play
from void_town_floor import read, sheet

SAID = re.compile(r"(?:FIELD FLOOR(?: VIEW| LIGHT| COST| BUILT)?|War field: the ground raised).*")
BROKEN = re.compile(r"[^\n]*(?:Failed to compile Material|LogCataclysm: Error: (?:FIELD FLOOR|War field))[^\n]*")
PLACES = ("start", "boards", "engine", "crater", "brow", "sword", "stakes", "tents", "gate", "above")
VIEWS = ("light", *(f"seed{seed}_{place}" for seed in (1, 2) for place in PLACES))
STATES = 7
MOMENTS = 24


def told(name: str, picture) -> str:
    """The middle of a picture's ground, of 255, and its darkest and lightest tenth."""
    import numpy as np

    points = np.asarray(picture, dtype=float).reshape(-1, 3)
    light = points @ (0.299, 0.587, 0.114)
    low, middle, high = np.percentile(light, (10, 50, 90))
    red, _, blue = np.median(points, 0)
    return f"FIELD FLOOR COLOURS: {name}: the middle {middle:.0f} of 255, the darkest tenth under {low:.0f}, the lightest over {high:.0f}, red to blue {red / max(blue, 1):.2f}"


def moments(walk: list[pathlib.Path], path: pathlib.Path) -> None:
    """Pictures spread evenly over a walk."""
    chosen = [walk[round(number * (len(walk) - 1) / (MOMENTS - 1))] for number in range(MOMENTS)]
    sheet([(one.stem, read(one)) for one in chosen], path, 360, 4)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--approved", type=pathlib.Path, help="the picture the owner approved")
    parser.add_argument("--only", choices=("pictures", "cost"), help="one of the two games alone")
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    good = True
    for kind in (asked.only,) if asked.only else ("pictures", "cost"):
        own = folder if kind == "pictures" else folder / kind
        own.mkdir(exist_ok=True)
        log = play(root, own, VILLAGE_MAP, f"Cataclysm.FieldFloor {own.as_posix()} {kind}", high=1440 if kind == "pictures" else 1080)
        lines, wrong = list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log))), list(dict.fromkeys(line.strip()[:400] for line in BROKEN.findall(log)))
        print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
        ended = any(line.startswith("FIELD FLOOR: ended with") and "NOT as it should" not in line for line in lines)
        good = good and ended and not wrong
        if not ended:
            print(f"THE GAME DID NOT END AS IT SHOULD ({kind}).")
        if kind == "cost":
            measured = sum(line.startswith("FIELD FLOOR COST") for line in lines)
            print(f"{measured} of {STATES} states measured")
            good = good and measured == STATES
            continue
        missing = [view for view in VIEWS if not (folder / f"{view}.png").is_file()]
        print(f"{len(VIEWS) - len(missing)} of {len(VIEWS)} pictures{' (missing: ' + ', '.join(missing) + ')' if missing else ''} in {folder}")
        joined, walk = join_the_walk(folder), sorted((folder / "walk").glob("*.png"))
        print(f"{joined} pictures of the walk")
        good = good and not missing and len(walk) >= MOMENTS
        if len(walk) >= MOMENTS:
            moments(walk, folder / "moments.png")
        if missing:
            continue
        for view in VIEWS:
            print(told(view, read(folder / f"{view}.png")))
        for seed in (1, 2):
            sheet([(place, read(folder / f"seed{seed}_{place}.png")) for place in PLACES], folder / f"seed{seed}.png", 720, 2)
        if asked.approved and asked.approved.is_file():
            print(told("approved", read(asked.approved)))
            sheet([("approved", read(asked.approved)), *((f"seed{seed}_{place}", read(folder / f"seed{seed}_{place}.png")) for seed, place in ((1, "boards"), (2, "boards"), (1, "engine")))], folder / "beside.png", 1080, 2)
    return 0 if good else 1


if __name__ == "__main__":
    raise SystemExit(main())
