"""Whole floors of the Void's town in the game: their pictures, a walk and what they cost, beside the pictures the owner approved.

    python tools/void_town_floor.py <worktree root> <a new or empty folder> [--approved <street.png> <square.png> <chapel.png>] [--only pictures|cost]

It needs a build and what `tools/generate_void_town.py` makes. `CataclysmTownFloorFilm.cpp` is the game's half. This script starts it twice, once for the
pictures and once for the cost, and then

- lays each approved picture and the same place of two floors beside each other, the same part at the same scale: `street_beside.png` and so on;
- lays every place of a floor on one sheet, `seed1.png` and `seed2.png`, and the town's light with two harder ones on `light.png`, `street_lights.png` and `square_lights.png`;
- says how light and how blue the paving beside the figure, its joints and the depth are, there and here;
- joins the two walks into `walk.mp4` and `walk_edge.mp4`, and prints every line the game said.

Exit code 0: both games ended by themselves, every picture is there, all states were measured and no material failed.
"""
from __future__ import annotations

import argparse
import pathlib
import re

from effect_shots import outside_the_repository
from village_film import VILLAGE_MAP, broken, join_the_walk, play

SAID = re.compile(r"(?:TOWN FLOOR(?: VIEW| LIGHT| COST| BUILT)?|Town: the ground raised|Town: sown).*")
PLACES = ("start", "street", "square", "chapel", "edge", "chapel_inside", "chapel_outside", "arm", "arm_house", "arm_beside", "things", "above")
#: The last floor of a dungeon: the burning city under it, the chapel kept for the boss.
LAST = ("last_city", "last_chapel", "last_above")
LIGHTS = ("light", "light_hard", "light_harder")
#: The same two harder lights where houses stand and where the square is open.
HARDER = ("seed1_street_hard", "seed1_street_harder", "seed1_square_hard", "seed1_square_harder")
VIEWS = (*LIGHTS, *(f"seed{seed}_{place}" for seed in (1, 2) for place in PLACES), *HARDER, *LAST)
STATES = 12
#: The part of a picture 2560 by 1440 that is compared, and the paving right of the figure (left, top, right, bottom).
PART, PAVING, EDGE, ARMS = (640, 180, 1920, 1260), (1420, 560, 1700, 800), (1280, 360, 2560, 1440), (0, 180, 1280, 1260)


def read(path: pathlib.Path):
    from PIL import Image

    return Image.open(path).convert("RGB")


def sheet(pictures, path: pathlib.Path, high: int, across: int) -> None:
    """Pictures of one height in rows, each with its name."""
    from PIL import Image, ImageDraw

    sized = [(name, one.resize((round(one.width * high / one.height), high), Image.Resampling.LANCZOS)) for name, one in pictures]
    wide, rows = max(one.width for _, one in sized) + 8, -(-len(sized) // across)
    made = Image.new("RGB", (wide * min(across, len(sized)) - 8, (high + 8) * rows - 8), (90, 90, 90))
    for number, (name, one) in enumerate(sized):
        at = (number % across * wide, number // across * (high + 8))
        made.paste(one, at)
        ImageDraw.Draw(made).text((at[0] + 12, at[1] + 10), name, fill=(235, 235, 235), font_size=26)
    made.save(path)


def told(name: str, picture) -> str:
    """The paving beside the figure and the depth, as red, green and blue of 255."""
    import numpy as np

    def rgb(values) -> str:
        return ", ".join(f"{one:.0f}" for one in values)

    paving = np.asarray(picture.crop(PAVING), dtype=float).reshape(-1, 3)
    order = np.argsort(paving @ (0.299, 0.587, 0.114))
    part = len(order) * 15 // 100
    whole = np.asarray(picture, dtype=float).reshape(-1, 3)
    depth = whole[(whole[:, 2] > 1.5 * whole[:, 0]) & (whole[:, 2] > 1.8 * whole[:, 1]) & (whole[:, 2] > 14)]
    line = f"TOWN FLOOR COLOURS: {name}: beside the figure {rgb(paving.mean(0))}, its lightest {rgb(paving[order[-part:]].mean(0))}, its joints {rgb(paving[order[:part]].mean(0))}"
    if len(depth) > len(whole) // 50:
        lightness = np.argsort(depth.sum(1))
        dark, light = depth[lightness[:len(depth) // 10]], depth[lightness[-(len(depth) // 50):]]
        line += f"; the depth {rgb(depth.mean(0))}, its middle {rgb(np.median(depth, 0))}, its darkest tenth {rgb(dark.mean(0))}, its brightest fiftieth {rgb(light.mean(0))}"
    return line


def sheets(folder: pathlib.Path, approved: list[pathlib.Path]) -> None:
    for place, path in zip(("street", "square", "chapel"), approved, strict=False):
        row = [(f"{place}: seed {seed}", read(folder / f"seed{seed}_{place}.png")) for seed in (1, 2)]
        if path.is_file():
            row.insert(0, (f"{place}: approved", read(path)))
        else:
            print(f"THE APPROVED PICTURE IS NOT THERE: {path}")
        for name, one in row:
            print(told(name, one))
        sheet([(name, one.crop(PART)) for name, one in row], folder / f"{place}_beside.png", 1080, 3)
    if approved and approved[0].is_file():
        # THE APPROVED PICTURE OF THE STREET HAS THE EDGE, in its lower right part.
        edge = [("edge: approved", read(approved[0]).crop(EDGE)), *((f"edge: seed {seed}", read(folder / f"seed{seed}_edge.png").crop(PART)) for seed in (1, 2))]
        print(told("edge: approved", read(approved[0])))
        sheet(edge, folder / "edge_beside.png", 1080, 3)
    if len(approved) > 2 and all(path.is_file() for path in (approved[0], approved[2])):
        # THE APPROVED STREET HAS AN ARM ROUND A HOUSE in its left half, and the approved chapel its wall with what breeds there.
        for name, path in (("chapel_inside", approved[2]), ("chapel_outside", approved[2]), ("arm", approved[0]), ("arm_house", approved[0])):
            row = [(f"{name}: approved", read(path).crop(ARMS))]
            row += [(f"{name}: seed {seed}", read(folder / f"seed{seed}_{name}.png").crop(PART)) for seed in (1, 2)]
            sheet(row, folder / f"{name}_beside.png", 1080, 3)
    for seed in (1, 2):
        sheet([(place, read(folder / f"seed{seed}_{place}.png")) for place in PLACES], folder / f"seed{seed}.png", 720, 2)
        print(told(f"edge: seed {seed}", read(folder / f"seed{seed}_edge.png")))
    sheet([(name, read(folder / f"{name}.png")) for name in LAST], folder / "last.png", 1080, 2)
    sheet([(name, read(folder / f"{name}.png")) for name in LIGHTS], folder / "light.png", 720, 3)
    # THREE LIGHTS SIDE BY SIDE, the approved picture first.
    for place, path in zip(("street", "square"), approved, strict=False):
        row = [(f"{place}: approved", read(path))] if path.is_file() else []
        row += [(name, read(folder / f"{name}.png")) for name in (f"seed1_{place}", f"seed1_{place}_hard", f"seed1_{place}_harder")]
        sheet([(name, one.crop(PART)) for name, one in row], folder / f"{place}_lights.png", 1080, 2)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--approved", type=pathlib.Path, nargs="*", default=[], help="the approved street, square and chapel")
    parser.add_argument("--only", choices=("pictures", "cost"), help="one of the two games alone")
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    folder.mkdir(parents=True, exist_ok=True)
    good = True
    for kind in (asked.only,) if asked.only else ("pictures", "cost"):
        own = folder if kind == "pictures" else folder / "cost"
        own.mkdir(exist_ok=True)
        log = play(root, own, VILLAGE_MAP, f"Cataclysm.TownFloor {own.as_posix()} {kind}", high=1440 if kind == "pictures" else 1080)
        lines, wrong = list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log))), broken(log)
        print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
        ended = any(line.startswith("TOWN FLOOR: ended with") and "NOT as it should" not in line for line in lines)
        good = good and ended and not wrong
        if not ended:
            print(f"THE GAME DID NOT END AS IT SHOULD ({kind}).")
        if kind == "cost":
            measured = sum(line.startswith("TOWN FLOOR COST") for line in lines)
            print(f"{measured} of {STATES} states measured")
            good = good and measured == STATES
            continue
        missing = [view for view in VIEWS if not (folder / f"{view}.png").is_file()]
        walk, edge = join_the_walk(folder), join_the_walk(folder, "walk_edge.mp4", "walk_edge")
        print(f"{len(VIEWS) - len(missing)} of {len(VIEWS)} pictures{' (missing: ' + ', '.join(missing) + ')' if missing else ''}, {walk} pictures of the walk and {edge} of the one along an edge, in {folder}")
        good = good and not missing and walk > 0 and edge > 0
        if not missing:
            sheets(folder, asked.approved)
    return 0 if good else 1


if __name__ == "__main__":
    raise SystemExit(main())
