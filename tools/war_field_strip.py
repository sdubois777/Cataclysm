"""Twenty-four metres of War's battlefield in the game: its light, its pictures beside the approved one, and what its ground costs.

    python tools/war_field_strip.py <worktree root> <a new or empty folder> --approved <war_1_trench_and_great_sword.png>

It needs a build and what `tools/generate_war_field.py` makes. `CataclysmFieldStripFilm.cpp` is the game's half. This script starts it twice, once for the
pictures and once for the cost, and then

- lays the approved picture and the game beside each other at one scale: `beside_<place>.png`, and from 3 m `beside_near_prints.png`;
- lays the mud with its relief a third weaker, as it is and a third stronger beside the approved one: `relief_<place>.png`;
- says how much contrast lumps of 2, 4, 8, 16 and 32 points have on bare mud, for each picture and for the approved one;
- says how dark the prints are in the sun and in a wall's shadow, with and without the shade that is baked into the pictures, and lays the four on `shade.png`;
- says what colour the water, a red warning's ground and the mud have;
- prints every line the game said.

Exit code 0: both games ended by themselves, every picture is there, all states were measured and no material failed.
"""
from __future__ import annotations

import argparse
import math
import pathlib
import re

from effect_shots import outside_the_repository
from village_film import VILLAGE_MAP, broken, play

SAID = re.compile(r"FIELD STRIP(?: VIEW| LIGHT| COST)?: .*")
WRONG = re.compile(r"[^\n]*LogCataclysm: Error: FIELD STRIP[^\n]*")
PLACES = ("crossing", "troops", "puddle", "crater", "trench")
SHADES = ("sun_baked", "sun_plain", "shade_baked", "shade_plain")
RELIEFS = ("_weaker", "", "_stronger")
VIEWS = (*PLACES, "near_prints", "near_groove", *SHADES, "red_on_water", *(f"{place}{relief}" for relief in ("_weaker", "_stronger") for place in ("crossing", "troops", "near_prints")))
STATES = 1
#: Of a picture 2560 by 1440: how large the compared pieces are, and where each begins on ours and on the approved one (left, top).
PIECE = (1240, 700)
PIECES = {"crossing": ((620, 300), (250, 0)), "troops": ((660, 420), (1320, 480)), "puddle": ((1100, 420), (0, 30)), "crater": ((400, 620), (0, 740)), "trench": ((900, 60), (1320, 60))}
#: BARE MUD in the sun (left, top, wide, high) on ours and on the approved one, and the sizes of the blurs whose differences are measured.
BARE = {"troops": (1900, 950, 500, 350), "crossing": (1900, 950, 500, 350), "puddle": (1500, 1000, 500, 300), "picture 1, right": (1880, 500, 400, 300), "picture 1, below": (1900, 950, 400, 250)}
BLURS = (1.5, 3, 6, 12, 24)
#: The crater's water, and where the body stands then.
CRATER, AT_THE_CRATER = ((290, 280), (370, 360)), (420, 620)
#: The ground that the wall's shadow falls on, as it lies in the strip (up, to the right, in cm), and where the body stands then.
IN_THE_SHADOW, STOOD = ((1130, 400), (1290, 580)), (1000, 760)
#: The puddle's water and smooth mud below it, seen from the puddle's place.
WATER, MUD, AT_THE_PUDDLE = ((560, 1900), (620, 1960)), ((250, 1700), (330, 1850)), (520, 1760)


def on_the_screen(up: float, right: float, body: tuple[float, float]) -> tuple[float, float]:
    """Where a place of the strip is seen by the game's camera: 8 m from a body, looking down by 60 degrees, 90 degrees wide."""
    down = math.radians(60)
    x, y, z = up - body[0] + 800 * math.cos(down), right - body[1], -(90 + 800 * math.sin(down))
    far = x * math.cos(down) - z * math.sin(down)
    return 1280 + 1280 * y / far, 720 - 1280 * (x * math.sin(down) + z * math.cos(down)) / far


def piece_of(picture, place, body):
    corners = [on_the_screen(up, right, body) for up in (place[0][0], place[1][0]) for right in (place[0][1], place[1][1])]
    xs, ys = zip(*corners, strict=True)
    return picture.crop((round(min(xs)), round(min(ys)), round(max(xs)), round(max(ys))))


def beside(named, path: pathlib.Path) -> None:
    from PIL import Image, ImageDraw

    high, wide = max(one.height for _, one in named), sum(one.width + 8 for _, one in named) - 8
    made, at = Image.new("RGB", (wide, high), (90, 90, 90)), 0
    for name, one in named:
        made.paste(one, (at, 0))
        ImageDraw.Draw(made).text((at + 12, 10), name, fill=(235, 235, 235), font_size=26)
        at += one.width + 8
    made.save(path)


def measured(piece) -> tuple[float, float, str]:
    """A piece's middle light, how light its darkest tenth is as a part of that, and its mean colour."""
    from PIL import ImageStat

    greys = sorted(piece.convert("L").tobytes())
    middle = greys[len(greys) // 2]
    red, green, blue = ImageStat.Stat(piece).mean
    return middle, sum(greys[: len(greys) // 10]) / max(1, len(greys) // 10) / max(middle, 1), f"({red:.0f}, {green:.0f}, {blue:.0f}), red to blue {red / max(blue, 1):.2f}"


def contrast(picture, place) -> str:
    """How much lumps of about 2, 4, 8, 16 and 32 points stand out on a piece, in hundredths of its middle light."""
    import numpy as np

    left, top, wide, high = place
    piece = np.asarray(picture.convert("L"), float)[top : top + high, left : left + wide]

    def blurred(by):
        reach = int(4 * by + 0.5)
        bell = np.exp(-(np.arange(-reach, reach + 1) ** 2) / (2 * by * by))
        made = np.pad(piece, reach, "reflect")
        for axis in (0, 1):
            made = np.apply_along_axis(np.convolve, axis, made, bell / bell.sum(), "valid")
        return made

    steps = [piece, *(blurred(by) for by in BLURS)]
    return " ".join(f"{100 * (fine - coarse).std() / piece.mean():.1f}" for fine, coarse in zip(steps[:-1], steps[1:], strict=True))


def sheets(folder: pathlib.Path, approved: pathlib.Path) -> None:
    from PIL import Image

    def read(name):
        return Image.open(folder / f"{name}.png").convert("RGB")

    picture = Image.open(approved).convert("RGB")
    for place, (ours, theirs) in PIECES.items():
        pair = [(f"the game: {place}", read(place).crop((*ours, ours[0] + PIECE[0], ours[1] + PIECE[1]))), ("picture 1", picture.crop((*theirs, theirs[0] + PIECE[0], theirs[1] + PIECE[1])))]
        for name, one in pair:
            middle, dark, colour = measured(one)
            print(f"FIELD STRIP PIECE: {name}: middle {middle} of 255, its darkest tenth {dark:.2f} of that, mean {colour}")
        beside(pair, folder / f"beside_{place}.png")
    for name, place in BARE.items():
        if name.startswith("picture"):
            print(f"FIELD STRIP CONTRAST: {name}: {contrast(picture, place)}")
            continue
        for relief in RELIEFS if name != "puddle" else ("",):
            print(f"FIELD STRIP CONTRAST: {name}{relief}: {contrast(read(name + relief), place)}")
    # THREE METRES AGAINST EIGHT: the approved picture is enlarged by as much.
    near = picture.crop((1560, 480, 2520, 1020)).resize((2560, 1440), Image.Resampling.LANCZOS)
    beside([("the game, from 3 m", read("near_prints").resize((1280, 720))), ("picture 1, enlarged", near.resize((1280, 720)))], folder / "beside_near_prints.png")
    for place in ("troops", "crossing", "near_prints"):
        left, top = PIECES.get(place, ((900, 500), None))[0]
        four = [(f"{place}{relief}", read(place + relief).crop((left + 200, top + 100, left + 1000, top + 700))) for relief in RELIEFS]
        theirs = near if place == "near_prints" else picture
        begins = (900, 500) if place == "near_prints" else PIECES[place][1]
        beside([*four, ("picture 1", theirs.crop((begins[0] + 200, begins[1] + 100, begins[0] + 1000, begins[1] + 700)))], folder / f"relief_{place}.png")
    four = []
    for name in SHADES:
        one = piece_of(read(name), IN_THE_SHADOW, STOOD)
        middle, dark, colour = measured(one)
        print(f"FIELD STRIP SHADE: {name}: the same prints: middle {middle} of 255, their darkest tenth {dark:.2f} of that, mean {colour}")
        four.append((name, one.resize((one.width * 3, one.height * 3), Image.Resampling.LANCZOS)))
    beside(four, folder / "shade.png")
    for name, view, place, body in (("the puddle's water", "puddle", WATER, AT_THE_PUDDLE), ("the mud below it", "puddle", MUD, AT_THE_PUDDLE), ("the crater's water", "crater", CRATER, AT_THE_CRATER)):
        middle, _, colour = measured(piece_of(read(view), place, body))
        print(f"FIELD STRIP WATER: {name}: middle {middle} of 255, mean {colour}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=(__doc__ or "").splitlines()[0])
    parser.add_argument("root", type=pathlib.Path)
    parser.add_argument("folder", type=pathlib.Path)
    parser.add_argument("--approved", type=pathlib.Path, required=True, help="the approved picture of the trench and the great sword")
    parser.add_argument("--only", choices=("pictures", "cost"), help="one of the two games alone")
    asked = parser.parse_args(argv)
    root, folder = asked.root.resolve(), asked.folder.resolve()
    if not outside_the_repository(folder):
        parser.error("the folder must lie outside the repository")
    if not asked.approved.is_file():
        parser.error(f"{asked.approved} is not there")
    folder.mkdir(parents=True, exist_ok=True)
    good = True
    for kind in (asked.only,) if asked.only else ("pictures", "cost"):
        own = folder if kind == "pictures" else folder / "cost"
        own.mkdir(exist_ok=True)
        log = play(root, own, VILLAGE_MAP, f"Cataclysm.FieldStrip {own.as_posix()} {kind}", high=1440 if kind == "pictures" else 1080)
        lines = list(dict.fromkeys(match.group(0).strip() for match in SAID.finditer(log)))
        wrong = list(dict.fromkeys([*broken(log), *(match.group(0).strip()[:400] for match in WRONG.finditer(log))]))
        print("\n".join(lines + wrong) or "THE GAME SAID NOTHING.")
        ended = any(line.startswith("FIELD STRIP: ended with") and "NOT as it should" not in line for line in lines)
        good = good and ended and not wrong
        if not ended:
            print(f"THE GAME DID NOT END AS IT SHOULD ({kind}).")
        if kind == "cost":
            states = sum(line.startswith("FIELD STRIP COST") for line in lines)
            print(f"{states} of {STATES} states measured")
            good = good and states == STATES
            continue
        missing = [view for view in VIEWS if not (folder / f"{view}.png").is_file()]
        print(f"{len(VIEWS) - len(missing)} of {len(VIEWS)} pictures{' (missing: ' + ', '.join(missing) + ')' if missing else ''} in {folder}")
        good = good and not missing
        if not missing:
            sheets(folder, asked.approved)
    return 0 if good else 1


if __name__ == "__main__":
    raise SystemExit(main())
